#!/usr/bin/env python3
"""Headless QEMU harness for the RCD 330 (-M rcd330) used by the hmi tests.

    with Rcd330Qemu(hmi="build/hmi/hmi") as qemu:
        qemu.wait_serial(r"\\[HMI_START\\]HMI main start", 180)
        qemu.vip("BTN APP 1")
        qemu.screendump("/tmp/screen.ppm")

Boots through tools/run_rcd330.sh --headless (stock firmware tar, cached
rootfs). RCD330_TEST_FW selects a local firmware tar for a test run.
RCD330_TEST_CODING selects its coding file when there is no explicit coding
or profile. hmi=None boots the stock /opt/hmi; otherwise the given binary is
staged over /opt/hmi in a separate cpio. env entries are appended to the
staged /etc/profile as exports, which the variant /opt/launch.sh sources so
pwr_agent and the hmi it spawns inherit them. hmi's log_simple(" ==== HMI ==== ...") lines
reach the serial console through the libhal_gpio_shim.so LD_PRELOAD hook.
"""
import collections
import hashlib
import json
import os
import pathlib
import re
import secrets
import shutil
import signal
import socket
import subprocess
import tempfile
import threading
import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
RUN_SCRIPT = ROOT / "tools/run_rcd330.sh"
# AF_UNIX paths are limited to 104 bytes on macOS (108 on Linux).
MAX_UNIX_PATH = 100


def _free_tcp_port():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def _short_tmpdir():
    tmp = tempfile.mkdtemp(prefix="rcd330-")
    if len(os.path.join(tmp, "monitor.sock")) <= MAX_UNIX_PATH:
        return tmp
    os.rmdir(tmp)
    return tempfile.mkdtemp(prefix="rcd330-", dir="/tmp")


def _parse_sentinel_output(raw, nonce):
    """Extract (rc, output) from raw guest output terminated by __RCD330_RC__:<rc>:<nonce>."""
    pattern = re.compile(rf"__RCD330_RC__:(-?\d+):{re.escape(nonce)}\r?\n")
    match = pattern.search(raw)
    if not match:
        raise ValueError(f"Sentinel __RCD330_RC__:<rc>:{nonce} not found in output: {raw!r}")
    body = raw[:match.start()].replace("\r\n", "\n")
    return int(match.group(1)), body


def _build_exec_guest_payload(cmd, nonce):
    """Wrap `cmd` in a newline-isolated subshell so trailing `# comments` cannot swallow `)`."""
    return f"(\n{cmd}\n) 2>&1; printf '\\n__RCD330_RC__:%d:{nonce}\\n' $?\n".encode("utf-8")


def snapshot_cache_key(*paths):
    """Compute a short SHA-256 fingerprint across snapshot input files (zImage, rootfs, coding)."""
    h = hashlib.sha256()
    for p in paths:
        h.update(b"\x00")
        if p is None or os.fspath(p) == "":
            h.update(b"<none>")
            continue
        fp = pathlib.Path(p)
        if not fp.is_file():
            h.update(b"<missing>")
            continue
        with open(fp, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
    return h.hexdigest()[:16]


class Rcd330Qemu:
    def __init__(self, hmi=None, env=None, sd_img=None, usb_img=None, vip_dflash=None, coding_file=None,
                 snapshot_img=None, pss_img=None):
        self.hmi = None if hmi is None else str((ROOT / hmi).resolve())
        self.env = dict(env or {})
        self.pss_img = str((ROOT / pss_img).resolve()) if pss_img else None
        self.sd_img = None if sd_img is None or os.fspath(sd_img) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(sd_img)))
        self.usb_img = None if usb_img is None or os.fspath(usb_img) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(usb_img)))
        self.vip_dflash = None if vip_dflash is None or os.fspath(vip_dflash) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(vip_dflash)))
        self.coding_file = None if coding_file is None or os.fspath(coding_file) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(coding_file)))
        self.snapshot_img = None if snapshot_img is None or os.fspath(snapshot_img) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(snapshot_img)))
        self._proc = None
        self._serial = bytearray()
        self._serial_lock = threading.Lock()
        self._reader = None
        self._vip_sock = None
        self._vip_drain = None
        self._vip_lock = threading.Lock()
        self._vip_reply_cond = threading.Condition()
        self._vip_replies = collections.deque()
        self._vip_closed = False
        self._tuner_lock = threading.Lock()
        self._tuner_events = []
        self._car_events = []
        self._tmpdir = None
        self.vip_port = None
        self.monitor_path = None
        self.qmp_path = None
        self.cmd_path = None
        self._cmd_sock = None
        self._cmd_lock = threading.Lock()
        self._run_cmd_args = None
        self._resolved_coding_file = None

    def __enter__(self):
        self.start()
        return self

    def __exit__(self, *exc):
        self.close()
        return False

    def start(self):
        if self.hmi is not None and not os.path.isfile(self.hmi):
            raise FileNotFoundError(f"hmi binary not found: {self.hmi} (build it with tools/build_hmi.sh)")
        self._tmpdir = _short_tmpdir()
        self.monitor_path = os.path.join(self._tmpdir, "monitor.sock")
        self.qmp_path = os.path.join(self._tmpdir, "qmp.sock")
        self.cmd_path = os.path.join(self._tmpdir, "cmd.sock")
        self.vip_port = _free_tcp_port()

        vip_dflash = self.vip_dflash if self.vip_dflash is not None else os.path.join(self._tmpdir, "vip_dflash.bin")
        profile = os.environ.get("RCD330_CODING_PROFILE", "").strip().lower()
        coding_file = self.coding_file
        if coding_file is None:
            if profile in ("mqb", "pq"):
                import rcd330_coding
                cfg = rcd330_coding.normalize_coding_config({"platform": profile.upper()}, "5624_vw")
                coding_file = os.path.join(self._tmpdir, f"coding_{profile}.json")
                with open(coding_file, "w", encoding="utf-8") as cf:
                    json.dump(cfg, cf, indent=2)
        cmd = [str(RUN_SCRIPT), "--headless", "--monitor", self.monitor_path, "--qmp", self.qmp_path,
               "--cmd-sock", self.cmd_path, "--vip-dflash", vip_dflash]
        firmware = os.environ.get("RCD330_TEST_FW")
        if firmware:
            cmd += ["--fw", firmware]
        if coding_file is None:
            coding_file = os.environ.get("RCD330_TEST_CODING")
        vip_image = os.environ.get("RCD330_VIP_IMAGE")
        # The PQ RH850 firmware reports PQ even with an MQB coding file.
        # Prefer extracted-fw/5532_280b/vipImage.bin if present; otherwise let
        # run_rcd330.sh auto-resolve an MQB VIP from build/cache or original-fw/.
        if not vip_image and profile == "mqb":
            cand = ROOT / "extracted-fw" / "5532_280b" / "vipImage.bin"
            if cand.is_file():
                vip_image = str(cand)
        if vip_image:
            cmd += ["--vip-image", vip_image]
        if coding_file is not None:
            cmd += ["--coding-file", coding_file]
        self._resolved_coding_file = coding_file
        if self.hmi is not None:
            cmd += ["--hmi", self.hmi]
        if self.sd_img is not None:
            cmd += ["--sd", self.sd_img]
        if self.usb_img is not None:
            cmd += ["--usb", self.usb_img]
        if self.pss_img is not None:
            cmd += ["--pss-img", self.pss_img]
        if self.snapshot_img is not None:
            cmd += ["--snapshot-img", self.snapshot_img]
        for key, val in self.env.items():
            cmd += ["--profile-env", f"{key}={val}"]
        self._run_cmd_args = list(cmd)
        proc_env = dict(os.environ, QEMU_VIP_PORT=str(self.vip_port))
        self._proc = subprocess.Popen(
            cmd, cwd=ROOT, env=proc_env, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True)
        self._reader = threading.Thread(target=self._read_serial, daemon=True)
        self._reader.start()

    def _read_serial(self):
        for chunk in iter(lambda: self._proc.stdout.read1(4096), b""):
            with self._serial_lock:
                self._serial += chunk

    def serial_text(self):
        with self._serial_lock:
            return self._serial.decode("utf-8", errors="replace")

    def mark(self):
        """Current serial length, for wait_serial(since=...)."""
        return len(self.serial_text())

    def send_serial(self, data):
        """Pace console input to fit the guest's emulated UART FIFO."""
        for offset in range(0, len(data), 4):
            self._proc.stdin.write(data[offset:offset + 4])
            self._proc.stdin.flush()
            time.sleep(0.01)

    def wait_serial(self, pattern, timeout, since=0, fail_if=None):
        """Wait for pattern in the serial output from offset since (a mark())."""
        regex = re.compile(pattern)
        deadline = time.monotonic() + timeout
        while True:
            text = self.serial_text()
            match = regex.search(text, since)
            if match:
                return match.group(0)
            if fail_if is not None:
                reason = fail_if(text)
                if reason:
                    raise AssertionError(f"{reason} before /{pattern}/ appeared; serial tail:\n{text[-3000:]}")
            if self._proc.poll() is not None:
                raise AssertionError(
                    f"QEMU exited (rc={self._proc.returncode}) before /{pattern}/ appeared; "
                    f"serial tail:\n{text[-3000:]}")
            if time.monotonic() > deadline:
                raise AssertionError(f"/{pattern}/ not seen on serial within {timeout}s; serial tail:\n{text[-3000:]}")
            time.sleep(0.5)

    def wait_hmi_ready(self, banner_timeout=240, page_timeout=300, fail_if=None):
        """Waits until the hmi takes input, stock or recreated.

        Ready = the boot page (tuner, screen 0xf9) is on screen and pwr_agent's
        WS_IDLE -> WS_RUNNING cycle is done. WS_RUNNING clears VPowerProxy's
        hmi-run flag; the hmi asks the VIP for its audio mode, and the RUN that
        follows recovers the main page (VPowerProxy RecoverSetupMainPage logs
        "wangqin cur main = ..." and re-inserts it if another page is up). Stock
        gets the cycle before its boot page; the recreated hmi starts faster
        and may get it afterwards, when a page opened in between would be
        replaced by the main page again.
        """
        self.wait_serial(r"\[HMI_START\]HMI main start", banner_timeout, fail_if=fail_if)
        self.wait_serial(r"VPageManager::ShowPage 249(?![0-9])[\s\S]*gl_fb_shim: eglSwapBuffers #1(?![0-9])",
                         page_timeout, fail_if=fail_if)
        self.wait_serial(r"VPowerProxy::WS_RUNNING[\s\S]*wangqin cur main = ", page_timeout, fail_if=fail_if)

    def _connect_cmd(self, timeout):
        deadline = time.monotonic() + timeout
        while True:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                s.settimeout(2.0)
                s.connect(self.cmd_path)
                return s
            except OSError as err:
                s.close()
                if time.monotonic() > deadline:
                    raise ConnectionError(f"UART2 cmd socket {self.cmd_path} unreachable: {err}") from err
                time.sleep(0.1)

    @staticmethod
    def _send_cmd_paced(sock, data):
        # Pace writes (8 B / 10 ms) so even coalesced chunks stay well below i.MX6 UART2's 32-byte FIFO overrun threshold.
        for offset in range(0, len(data), 8):
            sock.sendall(data[offset:offset + 8])
            if offset + 8 < len(data):
                time.sleep(0.01)

    def exec_guest(self, cmd, timeout=30.0):
        """Run a non-interactive shell command over UART2 (/dev/ttymxc1) and return (rc, output)."""
        nonce = secrets.token_hex(6)
        sentinel_re = re.compile(rf"__RCD330_RC__:(-?\d+):{re.escape(nonce)}\r?\n")
        payload = _build_exec_guest_payload(cmd, nonce)
        deadline = time.monotonic() + timeout

        with self._cmd_lock:
            if self._cmd_sock is None:
                self._cmd_sock = self._connect_cmd(min(timeout, 15.0))
            sock = self._cmd_sock
            # Drain any stale buffered bytes from an earlier timed-out call.
            sock.setblocking(False)
            try:
                while sock.recv(4096):
                    pass
            except (BlockingIOError, OSError):
                pass
            sock.setblocking(True)

            try:
                self._send_cmd_paced(sock, payload)
            except OSError:
                sock.close()
                self._cmd_sock = self._connect_cmd(max(1.0, deadline - time.monotonic()))
                sock = self._cmd_sock
                self._send_cmd_paced(sock, payload)

            buf = bytearray()
            while True:
                rem = deadline - time.monotonic()
                if rem <= 0:
                    raise TimeoutError(
                        f"exec_guest({cmd!r}) timed out after {timeout}s; "
                        f"partial output: {buf.decode('utf-8', errors='replace')!r}"
                    )
                sock.settimeout(min(rem, 1.0))
                try:
                    chunk = sock.recv(4096)
                except socket.timeout:
                    if self._proc is not None and self._proc.poll() is not None:
                        raise ConnectionError(
                            f"QEMU exited (rc={self._proc.returncode}) during exec_guest({cmd!r})"
                        )
                    continue
                if not chunk:
                    sock.close()
                    self._cmd_sock = None
                    raise ConnectionError(
                        f"UART2 cmd socket closed during exec_guest({cmd!r}); "
                        f"partial output: {buf.decode('utf-8', errors='replace')!r}"
                    )
                buf += chunk
                text = buf.decode("utf-8", errors="replace")
                if sentinel_re.search(text):
                    rc, body = _parse_sentinel_output(text, nonce)
                    if body.endswith("\n"):
                        body = body[:-1]
                    return rc, body

    def vmf_send(self, group, sub, *payload_bytes, timeout=30.0):
        """Inject a VMF frame via /opt/tools/vmf_send over UART2 (/dev/ttymxc1)."""
        g = int(group)
        s = int(sub)
        if not (0 <= g <= 0xFF and 0 <= s <= 0xFF):
            raise ValueError(f"group/sub must be 0..255 (got group={g}, sub={s})")
        if len(payload_bytes) > 100:
            raise ValueError(f"vmf_send payload max is 100 bytes (got {len(payload_bytes)})")
        dec_bytes = []
        for b in payload_bytes:
            iv = int(b)
            if not (0 <= iv <= 0xFF):
                raise ValueError(f"payload byte out of range 0..255: {iv}")
            dec_bytes.append(str(iv))
        args = " ".join([str(g), str(s)] + dec_bytes)
        cmd = (
            f"if [ ! -x /opt/tools/vmf_send ]; then echo __NO_VMF_SEND__; exit 127; fi; "
            f"/opt/tools/vmf_send {args}"
        )
        rc, out = self.exec_guest(cmd, timeout=timeout)
        if rc == 127 and "__NO_VMF_SEND__" in out:
            raise FileNotFoundError(
                "/opt/tools/vmf_send is missing or not executable in this firmware image"
            )
        if rc != 0 or "send message error" in out:
            raise RuntimeError(f"vmf_send {g:#04x}:{s:#04x} failed (rc={rc}): {out!r}")
        return out

    def vip(self, cmd, timeout=10.0):
        """Send one text line to the VIP control socket and return its reply line.

        The connection stays open: the VIP releases all held keys when it closes.
        """
        with self._vip_lock:
            if self._vip_sock is None:
                self._vip_closed = False
                self._vip_sock = self._connect_vip(timeout)
                self._vip_drain = threading.Thread(
                    target=self._drain_vip, args=(self._vip_sock,), daemon=True)
                self._vip_drain.start()
            with self._vip_reply_cond:
                if self._vip_closed:
                    raise ConnectionError(f"VIP control socket closed before {cmd!r}")
                self._vip_replies.clear()
            self._vip_sock.sendall(cmd.encode("ascii") + b"\n")
            deadline = time.monotonic() + timeout
            with self._vip_reply_cond:
                while not self._vip_replies:
                    if self._vip_closed:
                        raise ConnectionError(
                            f"VIP control socket closed while waiting for reply to {cmd!r}")
                    rem = deadline - time.monotonic()
                    if rem <= 0:
                        raise TimeoutError(
                            f"VIP reply timeout after {timeout}s waiting for {cmd!r}")
                    self._vip_reply_cond.wait(timeout=rem)
                return self._vip_replies.popleft()

    def hostcmd(self, grp, sub, payload=b"", timeout=10.0):
        """Inject one host->VIP IPCL payload via the VIP HOSTCMD control command."""
        data = bytes(payload)
        hex_part = (" " + data.hex()) if data else ""
        reply = self.vip(f"HOSTCMD {grp:02x} {sub:02x}{hex_part}", timeout=timeout)
        if reply != "OK HOSTCMD":
            raise RuntimeError(f"HOSTCMD {grp:02x}:{sub:02x} failed: {reply!r}")
        return reply

    def tuner_trace(self, on: bool, timeout=45.0):
        """Enable or disable asynchronous EVT TUNERCMD / EVT TUNER trace lines."""
        reply = self.vip(f"TUNER_TRACE {1 if on else 0}", timeout=timeout)
        if reply != "OK TUNER_TRACE":
            raise RuntimeError(f"TUNER_TRACE failed: {reply!r}")
        return reply

    def tuner_mark(self):
        """Current count of captured tuner trace events, for tuner_events(since=...)."""
        with self._tuner_lock:
            return len(self._tuner_events)

    def tuner_events(self, since=0):
        """Return captured ('CMD'|'RX', payload_bytes) tuples starting from index `since`."""
        start = 0 if since is None else since
        with self._tuner_lock:
            return list(self._tuner_events[start:])

    def _connect_vip(self, timeout):
        deadline = time.monotonic() + timeout
        while True:
            try:
                return socket.create_connection(("127.0.0.1", self.vip_port), timeout=2)
            except OSError as err:
                if time.monotonic() > deadline:
                    raise ConnectionError(f"VIP control port 127.0.0.1:{self.vip_port} unreachable: {err}") from err
                time.sleep(0.2)

    def car_events(self, since=0):
        """Return VIP IPCL 0C:02 payloads received after enabling CAR_TRACE."""
        with self._vip_reply_cond:
            return self._car_events[since:]

    def _drain_vip(self, sock):
        # Separate unsolicited notices and traces from synchronous command replies.
        sock.settimeout(None)
        buf = bytearray()
        try:
            while True:
                chunk = sock.recv(4096)
                if not chunk:
                    break
                buf += chunk
                while True:
                    nl = buf.find(b"\n")
                    if nl < 0:
                        break
                    line = buf[:nl].decode("utf-8", errors="replace").rstrip("\r").strip()
                    del buf[:nl + 1]
                    if not line:
                        continue
                    if line.startswith("EVT TUNERCMD "):
                        payload = bytes.fromhex(line[len("EVT TUNERCMD "):].strip())
                        with self._tuner_lock:
                            self._tuner_events.append(("CMD", payload))
                    elif line.startswith("EVT TUNER "):
                        payload = bytes.fromhex(line[len("EVT TUNER "):].strip())
                        with self._tuner_lock:
                            self._tuner_events.append(("RX", payload))
                    elif line.startswith("EVT CAR "):
                        payload = bytes.fromhex(line[len("EVT CAR "):])
                        with self._vip_reply_cond:
                            self._car_events.append(payload)
                    elif line.startswith(("EVT ", "HOST_TX ", "AUDIO ",
                                          "BACKLIGHT ", "REBOOT ",
                                          "USB_PWR ", "DISP_PWR ")):
                        continue
                    else:
                        with self._vip_reply_cond:
                            self._vip_replies.append(line)
                            self._vip_reply_cond.notify_all()
        except OSError:
            pass
        finally:
            with self._vip_reply_cond:
                self._vip_closed = True
                self._vip_reply_cond.notify_all()

    def press(self, button, hold_s=0.9):
        """Short press of a faceplate button (VIP BTN name: RADIO, APP, ...)."""
        self.vip(f"BTN {button} 1")
        time.sleep(hold_s)
        self.vip(f"BTN {button} 0")

    def tap(self, x, y):
        """A short touch at (x, y); see touch()."""
        self.touch(x, y)

    def knob(self, steps):
        """Rotate the TUNE rotary encoder by steps (+ clockwise, - counter-clockwise)."""
        self.vip(f"ENC TUNE {int(steps)}")

    @staticmethod
    def _abs_xy(x, y):
        if not (0 <= x <= 799 and 0 <= y <= 479):
            raise ValueError(f"touch ({x}, {y}) outside the 800x480 display")
        return int(round(x * 32767 / 799.0)), int(round(y * 32767 / 479.0))

    def touch(self, x, y, hold_s=0.4):
        """Tap screen coordinate (x, y) of the 800x480 display.

        QMP input-send-event (absolute axes 0..32767) reaches the atmel_mxt
        touchscreen model, which maps it through the factory /etc/pointercal
        so tslib in the guest reports (x, y) again.
        """
        ax, ay = self._abs_xy(x, y)
        self._qmp_cmd({"execute": "input-send-event", "arguments": {"events": [
            {"type": "abs", "data": {"axis": "x", "value": ax}},
            {"type": "abs", "data": {"axis": "y", "value": ay}},
            {"type": "btn", "data": {"down": True, "button": "left"}},
        ]}})
        time.sleep(hold_s)
        self._qmp_cmd({"execute": "input-send-event", "arguments": {"events": [
            {"type": "btn", "data": {"down": False, "button": "left"}},
        ]}})

    def drag(self, x0, y0, x1, y1, steps=10, hold_s=0.05, step_delay_s=0.02, release=True):
        """Press at (x0, y0), slide smoothly in `steps` increments to (x1, y1), and
        release (release=False keeps the finger down; lift it with touch_release)."""
        if steps < 1:
            raise ValueError(f"drag steps must be >= 1 (got {steps})")
        ax0, ay0 = self._abs_xy(x0, y0)
        self._abs_xy(x1, y1)
        self._qmp_cmd({"execute": "input-send-event", "arguments": {"events": [
            {"type": "abs", "data": {"axis": "x", "value": ax0}},
            {"type": "abs", "data": {"axis": "y", "value": ay0}},
            {"type": "btn", "data": {"down": True, "button": "left"}},
        ]}})
        if hold_s > 0:
            time.sleep(hold_s)
        for i in range(1, steps + 1):
            frac = i / steps
            xi = int(round(x0 + (x1 - x0) * frac))
            yi = int(round(y0 + (y1 - y0) * frac))
            axi, ayi = self._abs_xy(xi, yi)
            self._qmp_cmd({"execute": "input-send-event", "arguments": {"events": [
                {"type": "abs", "data": {"axis": "x", "value": axi}},
                {"type": "abs", "data": {"axis": "y", "value": ayi}},
            ]}})
            if step_delay_s > 0:
                time.sleep(step_delay_s)
        if release:
            self.touch_release()

    def touch_release(self):
        """Lift the finger left down by drag(release=False)."""
        self._qmp_cmd({"execute": "input-send-event", "arguments": {"events": [
            {"type": "btn", "data": {"down": False, "button": "left"}},
        ]}})

    def _connect_unix_sock(self, path, label, timeout):
        deadline = time.monotonic() + timeout
        while True:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                rem = max(0.5, deadline - time.monotonic())
                s.settimeout(rem)
                s.connect(path)
                return s
            except OSError as err:
                s.close()
                if self._proc is not None and self._proc.poll() is not None:
                    raise ConnectionError(
                        f"QEMU exited (rc={self._proc.returncode}) before {label} socket {path} was ready"
                    ) from err
                if time.monotonic() >= deadline:
                    raise ConnectionError(f"{label} socket {path} unreachable after {timeout}s: {err}") from err
                time.sleep(0.1)

    def _qmp_cmd(self, payload, timeout=10.0):
        """Run one QMP command on a fresh connection; returns its reply."""
        with self._connect_unix_sock(self.qmp_path, "QMP", timeout) as s:
            f = s.makefile("rwb", buffering=0)
            self._qmp_reply(f, "greeting", key="QMP")
            f.write(b'{"execute":"qmp_capabilities"}\n')
            self._qmp_reply(f, "qmp_capabilities")
            f.write(json.dumps(payload).encode("ascii") + b"\n")
            return self._qmp_reply(f, payload)

    @staticmethod
    def _qmp_reply(f, what, key="return"):
        # Asynchronous {"event": ...} lines may come before the reply.
        while True:
            line = f.readline()
            if not line:
                raise ConnectionError(f"QMP closed while waiting for the reply to {what}")
            reply = json.loads(line.decode("utf-8"))
            if "error" in reply:
                raise RuntimeError(f"QMP error for {what}: {reply['error']}")
            if key in reply:
                return reply

    def _qmp_snapshot_job(self, execute, tag, timeout=60.0):
        """Run a QMP snapshot job (`snapshot-save` / `snapshot-load` / `snapshot-delete`) on vmstate-node."""
        job_id = f"{execute}-{secrets.token_hex(4)}"
        args = {"job-id": job_id, "tag": str(tag), "devices": ["vmstate-node"]}
        if execute in ("snapshot-save", "snapshot-load"):
            args["vmstate"] = "vmstate-node"
        with self._connect_unix_sock(self.qmp_path, "QMP", timeout) as s:
            f = s.makefile("rwb", buffering=0)
            self._qmp_reply(f, "greeting", key="QMP")
            f.write(b'{"execute":"qmp_capabilities"}\n')
            self._qmp_reply(f, "qmp_capabilities")
            f.write(json.dumps({"execute": execute, "arguments": args}).encode("ascii") + b"\n")
            got_return = False
            concluded = False
            while not (got_return and concluded):
                line = f.readline()
                if not line:
                    raise ConnectionError(f"QMP closed during {execute}({tag!r})")
                msg = json.loads(line.decode("utf-8"))
                if "error" in msg:
                    raise RuntimeError(f"QMP {execute}({tag!r}) error: {msg['error']}")
                if "return" in msg:
                    got_return = True
                elif (msg.get("event") == "JOB_STATUS_CHANGE" and
                      msg.get("data", {}).get("id") == job_id and
                      msg.get("data", {}).get("status") == "concluded"):
                    concluded = True
            f.write(b'{"execute":"query-jobs"}\n')
            jobs_reply = self._qmp_reply(f, "query-jobs")
            job_err = None
            for job in jobs_reply.get("return", []):
                if job.get("id") == job_id:
                    job_err = job.get("error")
                    break
            f.write(json.dumps({"execute": "job-dismiss", "arguments": {"id": job_id}}).encode("ascii") + b"\n")
            self._qmp_reply(f, "job-dismiss")
            if job_err:
                raise RuntimeError(f"QMP {execute}({tag!r}) failed: {job_err}")

    def _snapshot_meta_path(self):
        if not self.snapshot_img:
            raise RuntimeError("snapshot_img was not configured on Rcd330Qemu")
        return f"{self.snapshot_img}.meta.json"

    def _snapshot_input_paths(self):
        if not self._run_cmd_args:
            return (None, None, self._resolved_coding_file, None)
        out = subprocess.check_output(
            self._run_cmd_args + ["--dry-run"], cwd=ROOT, text=True
        )
        kv = {}
        for line in out.splitlines():
            if "=" in line and not line.startswith("/"):
                k, v = line.split("=", 1)
                kv[k.strip()] = v.strip()
        return (kv.get("ZIMAGE"), kv.get("ROOTFS"), self._resolved_coding_file, kv.get("VIP_IMAGE"))

    def _write_snapshot_meta(self, tag):
        meta_path = self._snapshot_meta_path()
        meta = {}
        if os.path.isfile(meta_path):
            try:
                with open(meta_path, "r", encoding="utf-8") as mf:
                    meta = json.load(mf)
            except (OSError, ValueError):
                meta = {}
        inputs = self._snapshot_input_paths()
        meta[str(tag)] = {"key": snapshot_cache_key(*inputs), "inputs": list(inputs)}
        with open(meta_path, "w", encoding="utf-8") as mf:
            json.dump(meta, mf, indent=2, sort_keys=True)

    def _verify_snapshot_meta(self, tag):
        meta_path = self._snapshot_meta_path()
        if not os.path.isfile(meta_path):
            raise RuntimeError(
                f"Snapshot metadata {meta_path} missing for tag {tag!r}; cannot verify freshness"
            )
        with open(meta_path, "r", encoding="utf-8") as mf:
            meta = json.load(mf)
        entry = meta.get(str(tag))
        if not isinstance(entry, dict) or "key" not in entry:
            raise RuntimeError(f"Snapshot tag {tag!r} missing from metadata {meta_path}")
        expected_key = snapshot_cache_key(*self._snapshot_input_paths())
        if entry["key"] != expected_key:
            raise RuntimeError(
                f"Snapshot {tag!r} is stale (saved key={entry['key']}, current key={expected_key}); "
                f"re-save snapshot after kernel/rootfs/coding/VIP changes"
            )

    def monitor_cmd(self, cmd, timeout=30.0):
        """Send one HMP monitor command and return its reply text (with startup socket retry)."""
        with self._connect_unix_sock(self.monitor_path, "QEMU monitor", timeout) as mon:
            self._read_until_prompt(mon)
            mon.sendall(f"{cmd}\n".encode("utf-8"))
            return self._read_until_prompt(mon)

    def save_snapshot(self, tag, timeout=60.0):
        """Save ARM -M rcd330 VM state to `tag` on vmstate-node (compatible with raw SD/USB/PSS drives).

        Also writes a sidecar `<snapshot_img>.meta.json` fingerprint keyed by
        (zImage, rootfs, coding_file, vipImage). Note: snapshots capture the ARM
        VM only (for intra-session rollback); the co-simulated RH850 VIP stays live.
        """
        if not tag or any(c.isspace() for c in str(tag)):
            raise ValueError(f"Invalid snapshot tag: {tag!r}")
        try:
            self._qmp_snapshot_job("snapshot-save", tag, timeout=timeout)
        except RuntimeError as err:
            if "already exists" not in str(err):
                raise
            self._qmp_snapshot_job("snapshot-delete", tag, timeout=timeout)
            self._qmp_snapshot_job("snapshot-save", tag, timeout=timeout)
        self._write_snapshot_meta(tag)
        return f"OK snapshot-save {tag}"

    def load_snapshot(self, tag, timeout=60.0, verify_key=True):
        """Restore ARM -M rcd330 VM state from `tag` on vmstate-node.

        When `verify_key=True` (default), validates `<snapshot_img>.meta.json`
        against current (zImage, rootfs, coding_file, vipImage) fingerprints
        before loading so stale snapshots are rejected. Note: restores the ARM
        VM only (for intra-session rollback); the co-simulated RH850 VIP stays live.
        """
        if not tag or any(c.isspace() for c in str(tag)):
            raise ValueError(f"Invalid snapshot tag: {tag!r}")
        if verify_key:
            self._verify_snapshot_meta(tag)
        self._qmp_snapshot_job("snapshot-load", tag, timeout=timeout)
        return f"OK snapshot-load {tag}"

    def screendump(self, path, timeout=10.0):
        """Write the current display as PPM via the QEMU monitor."""
        path = os.path.abspath(path)
        if os.path.exists(path):
            os.remove(path)
        reply = self.monitor_cmd(f"screendump {path}", timeout=timeout)
        if not os.path.isfile(path):
            raise RuntimeError(f"screendump did not write {path}; monitor said: {reply!r}")

    def screendump_stable(self, path, timeout=30.0, interval=1.0, stable_frames=3):
        """Dump until `stable_frames` consecutive dumps are byte-identical.

        A single dump can catch the stock UI mid-transition (e.g. a page
        redraw or language switch after the first frame). Raises
        RuntimeError if the display keeps changing for `timeout` seconds.
        """
        path = os.path.abspath(path)
        deadline = time.monotonic() + timeout
        previous, same = None, 1
        while True:
            self.screendump(path)
            with open(path, "rb") as f:
                current = f.read()
            same = same + 1 if current == previous else 1
            if same >= stable_frames:
                return
            if time.monotonic() >= deadline:
                raise RuntimeError(f"display did not stabilize within {timeout}s "
                                   f"({stable_frames} identical frames {interval}s apart needed)")
            previous = current
            time.sleep(interval)

    @staticmethod
    def _read_until_prompt(mon):
        buf = b""
        while not buf.endswith(b"(qemu) "):
            chunk = mon.recv(4096)
            if not chunk:
                raise ConnectionError(f"QEMU monitor closed; got {buf!r}")
            buf += chunk
        return buf.decode(errors="replace")

    def close(self):
        if self._cmd_sock is not None:
            try:
                self._cmd_sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self._cmd_sock.close()
            self._cmd_sock = None
        if self._vip_sock is not None:
            try:
                self._vip_sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self._vip_sock.close()
            self._vip_sock = None
        if self._vip_drain is not None:
            self._vip_drain.join(timeout=2)
            self._vip_drain = None
        if self._proc is not None:
            if self._proc.poll() is None:
                os.killpg(self._proc.pid, signal.SIGTERM)
                try:
                    self._proc.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    os.killpg(self._proc.pid, signal.SIGKILL)
                    self._proc.wait()
            if self._proc.stdin is not None:
                self._proc.stdin.close()
            self._reader.join(timeout=5)
            self._proc.stdout.close()
            self._proc = None
        if self._tmpdir is not None:
            shutil.rmtree(self._tmpdir, ignore_errors=True)
            self._tmpdir = None
