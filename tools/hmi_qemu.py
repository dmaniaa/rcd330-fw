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
import json
import os
import pathlib
import re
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


class Rcd330Qemu:
    def __init__(self, hmi=None, env=None, sd_img=None, usb_img=None, vip_dflash=None, coding_file=None):
        self.hmi = None if hmi is None else str((ROOT / hmi).resolve())
        self.env = dict(env or {})
        self.sd_img = None if sd_img is None or os.fspath(sd_img) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(sd_img)))
        self.usb_img = None if usb_img is None or os.fspath(usb_img) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(usb_img)))
        self.vip_dflash = None if vip_dflash is None or os.fspath(vip_dflash) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(vip_dflash)))
        self.coding_file = None if coding_file is None or os.fspath(coding_file) == "" else os.path.abspath(os.path.join(ROOT, os.fspath(coding_file)))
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
        self._tmpdir = None
        self.vip_port = None
        self.monitor_path = None
        self.qmp_path = None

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
               "--vip-dflash", vip_dflash]
        firmware = os.environ.get("RCD330_TEST_FW")
        if firmware:
            cmd += ["--fw", firmware]
        if coding_file is None:
            coding_file = os.environ.get("RCD330_TEST_CODING")
        vip_image = os.environ.get("RCD330_VIP_IMAGE")
        # The PQ RH850 firmware reports PQ even with an MQB coding file.
        if not vip_image and profile == "mqb":
            vip_image = str(ROOT / "extracted-fw" / "5532_280b" / "vipImage.bin")
        if vip_image:
            cmd += ["--vip-image", vip_image]
        if coding_file is not None:
            cmd += ["--coding-file", coding_file]
        if self.hmi is not None:
            cmd += ["--hmi", self.hmi]
        if self.sd_img is not None:
            cmd += ["--sd", self.sd_img]
        if self.usb_img is not None:
            cmd += ["--usb", self.usb_img]
        for key, val in self.env.items():
            cmd += ["--profile-env", f"{key}={val}"]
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

    def wait_serial(self, pattern, timeout, since=0):
        """Wait for pattern in the serial output from offset since (a mark())."""
        regex = re.compile(pattern)
        deadline = time.monotonic() + timeout
        while True:
            text = self.serial_text()
            match = regex.search(text, since)
            if match:
                return match.group(0)
            if self._proc.poll() is not None:
                raise AssertionError(
                    f"QEMU exited (rc={self._proc.returncode}) before /{pattern}/ appeared; "
                    f"serial tail:\n{text[-3000:]}")
            if time.monotonic() > deadline:
                raise AssertionError(f"/{pattern}/ not seen on serial within {timeout}s; serial tail:\n{text[-3000:]}")
            time.sleep(0.5)

    def wait_hmi_ready(self, banner_timeout=240, page_timeout=120):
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
        self.wait_serial(r"\[HMI_START\]HMI main start", banner_timeout)
        self.wait_serial(r"VPageManager::ShowPage 249\b[\s\S]*gl_fb_shim: eglSwapBuffers #1\b", page_timeout)
        self.wait_serial(r"VPowerProxy::WS_RUNNING[\s\S]*wangqin cur main = ", page_timeout)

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

    def tuner_trace(self, on: bool, timeout=10.0):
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

    def _drain_vip(self, sock):
        # Demux unsolicited async notices & EVT TUNER* traces from synchronous command replies.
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

    def press(self, button, hold_s=0.3):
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

    def touch(self, x, y, hold_s=0.15):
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

    def _qmp_cmd(self, payload, timeout=10.0):
        """Run one QMP command on a fresh connection; returns its reply."""
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
            s.settimeout(timeout)
            s.connect(self.qmp_path)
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

    def screendump(self, path, timeout=10.0):
        """Write the current display as PPM via the QEMU monitor."""
        path = os.path.abspath(path)
        if os.path.exists(path):
            os.remove(path)
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as mon:
            mon.settimeout(timeout)
            mon.connect(self.monitor_path)
            self._read_until_prompt(mon)
            mon.sendall(f"screendump {path}\n".encode())
            reply = self._read_until_prompt(mon)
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
