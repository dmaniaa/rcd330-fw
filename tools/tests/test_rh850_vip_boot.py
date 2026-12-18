import os
import select
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import rcd330_coding

QEMU_RH850 = ROOT / "qemu" / "build" / "qemu-system-rh850"
QEMU_ARM = ROOT / "qemu" / "build" / "qemu-system-arm"
VIP_5624 = ROOT / "extracted-fw" / "5624_vw" / "vipImage.bin"
VIP_5532 = ROOT / "extracted-fw" / "5532_280b" / "vipImage.bin"
CACHE_MQB_5515 = ROOT / "build" / "cache" / "std_plus_pss-6.5inch_170421-7.4.8.2_VW_MQB_ROW_2513247443"
CACHE_MQB_8599 = ROOT / "build" / "cache" / "std_plus_pss-6.5inch_190410-8.5.9.9_VW_MQB_CR222_sig_2361511913"


def run_rh850_probe(kernel_path, extra_args=(), wait_s=0.25, monitor_cmds="info registers\n"):
    with tempfile.NamedTemporaryFile(prefix="rh850_probe_", suffix=".log", delete=False) as tf:
        log_path = tf.name
    try:
        cmd = [
            str(QEMU_RH850),
            "-M", "rh850-f1l",
            "-display", "none",
            "-serial", "none",
            "-monitor", "stdio",
            "-kernel", str(kernel_path),
            "-d", "unimp,guest_errors,int",
            "-D", log_path,
            *extra_args,
        ]
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE, text=True)
        time.sleep(wait_s)
        out, err = p.communicate(monitor_cmds + "quit\n", timeout=5)
        log = Path(log_path).read_text(errors="replace")
        return p.returncode, out, err, log
    finally:
        if os.path.exists(log_path):
            os.unlink(log_path)


class TestRh850BuildAndLoader(unittest.TestCase):
    def test_both_qemu_binaries_exist_in_unified_build_dir(self):
        self.assertTrue(QEMU_ARM.is_file(), f"missing {QEMU_ARM}")
        self.assertTrue(QEMU_RH850.is_file(), f"missing {QEMU_RH850}")
        out = subprocess.check_output([str(QEMU_RH850), "-M", "help"], text=True)
        self.assertIn("rh850-f1l", out)

    def test_short_raw_binary_loads_and_executes_without_error(self):
        # 4-byte self-branch (jr 0 = 0x00000780 in RH850 32-bit format V: 0x0780 0x0000)
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as tf:
            tf.write(struct.pack("<HH", 0x0780, 0x0000))
            short_bin = tf.name
        try:
            rc, out, err, _ = run_rh850_probe(short_bin, wait_s=0.1,
                                              monitor_cmds="xp/1wx 0x0\ninfo registers\n")
            self.assertEqual(rc, 0, err)
            self.assertIn("00000000: 0x00000780", out)
            self.assertIn("pc=0x00000000", out)
        finally:
            os.unlink(short_bin)

    def test_corrupt_elf_is_rejected_cleanly(self):
        with tempfile.NamedTemporaryFile(suffix=".elf", delete=False) as tf:
            tf.write(b"\x7fELF" + b"\x00" * 60)
            bad_elf = tf.name
        try:
            res = subprocess.run([
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none", "-monitor", "none",
                "-kernel", bad_elf,
            ], capture_output=True, text=True, timeout=5)
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("could not load ELF", res.stderr)
        finally:
            os.unlink(bad_elf)

    def test_build_qemu_help_lists_rh850_and_target_flags(self):
        out = subprocess.check_output(
            [str(ROOT / "tools" / "build_qemu.sh"), "--help"], text=True
        )
        self.assertIn("qemu-system-rh850", out)
        self.assertIn("rh850-f1l", out)
        self.assertIn("--arm-only", out)
        self.assertIn("--rh850-only", out)

    def test_empty_image_is_rejected_and_nonstock_oversized_warns(self):
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as tf:
            empty_bin = tf.name
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as tf:
            # 1 MiB + 16B (not the stock 1 MiB + 12B trailer) -> should warn & truncate
            tf.write(struct.pack("<HH", 0x0780, 0x0000) + b"\xff" * (1024 * 1024 + 12))
            big_bin = tf.name
        try:
            res = subprocess.run([
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none", "-monitor", "none",
                "-kernel", empty_bin,
            ], capture_output=True, text=True, timeout=5)
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("empty", res.stderr)

            rc, out, err, _ = run_rh850_probe(big_bin, wait_s=0.1,
                                              monitor_cmds="info registers\n")
            self.assertEqual(rc, 0, err)
            self.assertIn("exceeds 1 MiB Code Flash", err)
            self.assertIn("pc=0x00000000", out)
        finally:
            os.unlink(empty_bin)
            os.unlink(big_bin)

    def test_signed_mqb_768b_trailer_loads_without_warning(self):
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as tf:
            # 1 MiB + 768 B (stock RSA-2048 signed MQB vipImage.bin) -> silent truncate
            tf.write(struct.pack("<HH", 0x0780, 0x0000) + b"\xff" * (1024 * 1024 + 764))
            signed_bin = tf.name
        try:
            rc, out, err, _ = run_rh850_probe(signed_bin, wait_s=0.1,
                                              monitor_cmds="info registers\n")
            self.assertEqual(rc, 0, err)
            self.assertNotIn("exceeds 1 MiB Code Flash", err)
            self.assertIn("pc=0x00000000", out)
        finally:
            os.unlink(signed_bin)

    def test_mqb_default_coding_config_autodetection(self):
        cfg_5515 = rcd330_coding.default_coding_config("std_plus_pss-6.5inch_170421-7.4.8.2_VW_MQB_ROW")
        self.assertEqual(cfg_5515["platform"], "MQB")
        self.assertEqual(cfg_5515["part_number"], "5GD035280B ")
        self.assertEqual(cfg_5515["coding_hex"], rcd330_coding.DEFAULT_MQB_CODING)

        cfg_8599 = rcd330_coding.default_coding_config("std_plus_pss-6.5inch_190410-8.5.9.9_VW_MQB_CR222_sig")
        self.assertEqual(cfg_8599["platform"], "MQB")
        self.assertEqual(cfg_8599["part_number"], "5GD035280C ")
        self.assertEqual(cfg_8599["coding_hex"], rcd330_coding.DEFAULT_MQB_CODING)

        cfg_pq = rcd330_coding.default_coding_config("std_plus_pss-6.5inch_5624_VW_PQ_ROW")
        self.assertEqual(cfg_pq["platform"], "PQ")
        self.assertEqual(cfg_pq["part_number"], "6RD035187B ")
        self.assertEqual(cfg_pq["coding_hex"], rcd330_coding.DEFAULT_PQ_CODING_VW)

    @unittest.skipUnless(
        (CACHE_MQB_5515 / "vipImage.bin").is_file() or (CACHE_MQB_8599 / "vipImage.bin").is_file(),
        "MQB vipImage.bin cache not staged",
    )
    def test_stock_mqb_vip_images_enter_app(self):
        for cache_dir in (CACHE_MQB_5515, CACHE_MQB_8599):
            vip_path = cache_dir / "vipImage.bin"
            if not vip_path.is_file():
                continue
            rc, out, err, _ = run_rh850_probe(vip_path, wait_s=0.35)
            self.assertEqual(rc, 0, err)
            self.assertNotIn("exceeds 1 MiB Code Flash", err)
            self.assertNotIn("pc=0x0000", out)
            self.assertRegex(out, r"r3 =0xfed[ef]|r3 =0xfee0")

    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_5624_vip_truncates_trailer_and_enters_app(self):
        rc, out, err, _ = run_rh850_probe(VIP_5624, wait_s=0.25)
        self.assertEqual(rc, 0, err)
        # Must have passed Stage 0 BM (0x00000..0x07FFF) and entered Stage 2 APP
        self.assertNotIn("pc=0x0000", out)
        self.assertIn("r3 =0xfedf", out)


class TestRh850F1lIntc(unittest.TestCase):
    def test_rh850_intc_exposes_intc2_imr_offset_with_u2c_default(self):
        out = subprocess.check_output(
            [str(QEMU_RH850), "-device", "rh850-intc,help"], text=True
        )
        self.assertIn("intc2-imr-offset=<uint32>", out)
        self.assertIn("default: 4096", out)

    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_f1l_intc2_imr_writes_are_accepted(self):
        rc, _, err, log = run_rh850_probe(VIP_5624, wait_s=0.25)
        self.assertEqual(rc, 0, err)
        self.assertNotIn("rh850_intc: write of reserved INTC2 offset 0x404", log)


class TestRh850F1lFaci(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_vip_completes_fdl_eel_and_persists_dflash(self):
        with tempfile.TemporaryDirectory() as td:
            dflash_path = os.path.join(td, "dflash.bin")
            rc, out, err, log = run_rh850_probe(
                VIP_5624,
                extra_args=("-M", f"rh850-f1l,dflash-file={dflash_path}"),
                wait_s=0.6,
            )
            self.assertEqual(rc, 0, err)
            # Must no longer be stuck in FDL/FACI, RAM FCU-copy, or EEL error loop
            self.assertNotIn("pc=0x00061", out)
            self.assertNotIn("pc=0xfedf", out)
            self.assertNotIn("pc=0x000186a", out)
            self.assertNotIn("offset 0xa10084", log)
            self.assertTrue(os.path.isfile(dflash_path), "dflash-file was not created")
            dflash = Path(dflash_path).read_bytes()
            self.assertEqual(len(dflash), 32 * 1024)
            self.assertTrue(any(b != 0xFF for b in dflash), "EEL did not format DataFlash")

            # Second boot reuses persisted DataFlash cleanly without EEL error hang
            rc2, out2, err2, _ = run_rh850_probe(
                VIP_5624,
                extra_args=("-M", f"rh850-f1l,dflash-file={dflash_path}"),
                wait_s=0.4,
            )
            self.assertEqual(rc2, 0, err2)
            self.assertNotIn("pc=0x00061", out2)
            self.assertNotIn("pc=0x000186a", out2)


class TestRh850F1lMainLoop(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_vip_reaches_main_loop_and_ticks_ostm0(self):
        # 0xFEDEA1F0 = APP_main init-complete flag set to 1 before main loop (0x13de2)
        # 0xFEDEA23C = power state (2 = active, 5 = deep-stop fault)
        # 0xFEDEA2B0 = measured KL30 voltage in mV (computed by periodic ADC task)
        # EIINT ch 76 (cause 0x104c -> handler 0x19c0e) = OSTM0 5ms OS tick
        rc, out, err, log = run_rh850_probe(
            VIP_5624,
            wait_s=0.6,
            monitor_cmds=(
                "xp/1bx 0xfedea1f0\n"
                "xp/1wx 0xfedea23c\n"
                "xp/1hx 0xfedea2b0\n"
                "info registers\n"
            ),
        )
        self.assertEqual(rc, 0, err)
        self.assertIn("fedea1f0: 0x01", out.lower())
        self.assertIn("fedea23c: 0x00000002", out.lower())
        self.assertIn("fedea2b0: 0x313a", out.lower())
        self.assertGreaterEqual(
            log.count("EIINT cause 0x0000104c"),
            5,
            "OSTM0 IRQ 76 did not fire repeatedly",
        )
        self.assertIn("handler 0x00019c0e", log)


VIP_BRIDGE_MAGIC = 0x56495042
VIP_BRIDGE_SPI_REQ = 1
VIP_BRIDGE_SPI_RESP = 2
VIP_BRIDGE_GPIO_SRQ = 3
VIP_BRIDGE_GPIO_REV = 4
VIP_BRIDGE_CAN_RX = 5
VIP_BRIDGE_ADC_SET = 6
VIP_BRIDGE_GPIO_IN = 7
VIP_BRIDGE_VOL_STEP = 8
VIP_BRIDGE_TUNER_SET = 9
VIP_BRIDGE_UART_RX = 10
VIP_BRIDGE_CAN_TX = 11


def recv_exact(sock, n):
    buf = bytearray()
    while len(buf) < n:
        chunk = sock.recv(n - len(buf))
        if not chunk:
            raise EOFError("bridge closed")
        buf.extend(chunk)
    return bytes(buf)


def recv_bridge_msg(sock):
    magic, mtype, flags, length = struct.unpack("<IBBH", recv_exact(sock, 8))
    assert magic == VIP_BRIDGE_MAGIC, f"bad magic 0x{magic:08x}"
    payload = recv_exact(sock, length) if length else b""
    return mtype, flags, payload


def send_bridge_msg(sock, mtype, payload=b"", flags=0):
    hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, mtype, flags, len(payload))
    # Deliberately split header across two writes to test partial-read reassembly
    sock.sendall(hdr[:3])
    sock.sendall(hdr[3:] + payload)


class TestRh850BridgeLoopback(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_csih3_dmac_handles_srq_and_spi_header_burst(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            sock_path = os.path.join(td, "vip.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            p = subprocess.Popen([
                str(QEMU_RH850),
                "-M", "rh850-f1l",
                "-display", "none",
                "-serial", "none",
                "-monitor", "none",
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                "-kernel", str(VIP_5624),
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            conn = None
            try:
                conn, _ = srv.accept()
                conn.settimeout(3.0)
                time.sleep(0.5)

                # Test oversized header safety: should be discarded cleanly without crash
                bad_hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, VIP_BRIDGE_SPI_REQ, 0, 2048)
                conn.sendall(bad_hdr)
                time.sleep(0.05)

                # Poll SPI IPCL header (split write) until stock VIP announces 5-byte sync frame
                saw_srq_low = False
                ipcl_payload = None
                for _ in range(10):
                    send_bridge_msg(conn, VIP_BRIDGE_SPI_REQ, b"\x00\x00")
                    vlen = 0
                    for _ in range(32):
                        mtype, _, payload = recv_bridge_msg(conn)
                        if mtype == VIP_BRIDGE_GPIO_SRQ and payload == b"\x00":
                            saw_srq_low = True
                        elif mtype == VIP_BRIDGE_SPI_RESP:
                            self.assertEqual(len(payload), 2)
                            vlen = struct.unpack(">H", payload)[0]
                            break
                    if 0 < vlen <= 1024:
                        time.sleep(0.03)
                        send_bridge_msg(conn, VIP_BRIDGE_SPI_REQ, b"\x00" * vlen)
                        for _ in range(32):
                            mtype, _, payload = recv_bridge_msg(conn)
                            if mtype == VIP_BRIDGE_GPIO_SRQ and payload == b"\x00":
                                saw_srq_low = True
                            elif mtype == VIP_BRIDGE_SPI_RESP:
                                ipcl_payload = payload
                                break
                        if ipcl_payload is not None:
                            break
                    time.sleep(0.05)

                self.assertTrue(saw_srq_low, "expected VIP_BRIDGE_GPIO_SRQ active-low from VIP")
                self.assertIsNotNone(ipcl_payload, "expected non-empty IPCL payload from VIP")
                self.assertEqual(ipcl_payload, bytes.fromhex("0005012348"))
            finally:
                if conn is not None:
                    conn.close()
                p.terminate()
                p.wait(timeout=5)
                srv.close()


class TestArmVipBridgeProperty(unittest.TestCase):
    def test_arm_rcd330_vip_exposes_bridge_chr_property(self):
        out = subprocess.check_output(
            [str(QEMU_ARM), "-device", "rcd330-vip,help"], text=True
        )
        self.assertIn("bridge-chr=<str>", out)

    def test_arm_rcd330_bridge_chr_nonblocking_silent_peer_and_ipcl_state_machine(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            sock_path = os.path.join(td, "arm_vip.sock")
            p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "stdio",
                "-chardev", f"socket,id=vipbr,path={sock_path},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            cli = None
            try:
                deadline = time.time() + 3.0
                while not os.path.exists(sock_path) and time.time() < deadline:
                    time.sleep(0.05)
                self.assertTrue(os.path.exists(sock_path), "ARM bridge socket not created")
                cli = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                cli.settimeout(3.0)
                cli.connect(sock_path)

                # 1. Assert SRQ(0) -> ARM sends State-2 VIP_BRIDGE_SPI_REQ
                send_bridge_msg(cli, VIP_BRIDGE_GPIO_SRQ, b"\x00")
                mtype, flags, req = recv_bridge_msg(cli)
                self.assertEqual(mtype, VIP_BRIDGE_SPI_REQ)
                self.assertEqual(flags, 1)  # VIP_BRIDGE_FLAG_AUTO_LEN

                # 2. Stay silent (simulating --vip-gdb -S pause) and verify ARM MMIO + monitor
                #    respond immediately without deadlocking under BQL
                p.stdin.write("xp/1wx 0x021fc018\ninfo status\n")
                p.stdin.flush()
                time.sleep(0.1)

                # 3. Reply with VIP frame having 0x10 buffer-full flag in header byte 0 (len=6)
                vip_frame = bytes([0x10, 0x06, 0x01, 0x02, 0xAB, 0xCD])
                send_bridge_msg(cli, VIP_BRIDGE_SPI_RESP, vip_frame)

                # 4. Assert SRQ(0) for State 3 -> ARM must send exact 5-byte IPCL ACK
                send_bridge_msg(cli, VIP_BRIDGE_GPIO_SRQ, b"\x00")
                mtype2, flags2, ack_req = recv_bridge_msg(cli)
                self.assertEqual(mtype2, VIP_BRIDGE_SPI_REQ)
                self.assertEqual(flags2, 0)
                self.assertEqual(ack_req, bytes.fromhex("0005012348"))
                send_bridge_msg(cli, VIP_BRIDGE_SPI_RESP, bytes.fromhex("0005012348"))

                # 5. Abrupt disconnect; verify queued VIP frame length 6 is readable via MMIO
                cli.close()
                cli = None
                out, err = p.communicate("xp/1wx 0x021fc018\nxp/1wx 0x021fc010\nquit\n", timeout=5)
                self.assertEqual(p.returncode, 0, err)
                self.assertIn("VM status:", out)
                self.assertIn("021fc018: 0x00000005", out.lower())
                self.assertIn("021fc010: 0x00000006", out.lower())
            finally:
                if cli is not None:
                    cli.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    def test_rlin_holds_unread_bytes_while_can_fifo_is_full(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td, socket.socket(socket.AF_UNIX) as srv:
            kernel = Path(td) / "loop.bin"
            kernel.write_bytes(struct.pack("<HH", 0x0780, 0))  # jr 0, no ISR
            srv.bind(f"{td}/peer")
            srv.listen(1)
            srv.settimeout(3)
            args = [str(QEMU_RH850), "-M", "rh850-f1l", "-kernel", str(kernel),
                    "-display", "none", "-serial", "none", "-monitor", "stdio",
                    "-chardev", f"socket,id=br,path={td}/peer",
                    "-global", "rh850-f1l-csih-dmac.chardev=br"]
            with subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, text=True) as proc:
                try:
                    with srv.accept()[0] as peer:
                        for cid in range(257):
                            send_bridge_msg(peer, VIP_BRIDGE_CAN_RX, struct.pack("<IB", cid, 0))
                        send_bridge_msg(peer, VIP_BRIDGE_UART_RX, bytes.fromhex("00 ff 07"))
                        time.sleep(0.5)  # 257 frames at one frame per guest millisecond
                        proc.stdin.write("xp/1wx 0xffd000d8\nxp/1hx 0xffcf0026\n")
                        proc.stdin.flush()
                        time.sleep(0.1)
                        out, err = proc.communicate("xp/1hx 0xffcf0026\nquit\n", timeout=3)
                        self.assertEqual(proc.returncode, 0, err)
                        self.assertIn("ffd000d8: 0x0000ff0a", out.lower())
                        self.assertIn("ffcf0026: 0x00ff", out.lower())
                        self.assertIn("ffcf0026: 0x0007", out.lower())
                        self.assertNotIn("backlog full", err)
                finally:
                    if proc.poll() is None:
                        proc.kill()

    def test_bridge_disconnect_timeout_and_ack_retry(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            args = [str(QEMU_ARM), "-M", "rcd330", "-display", "none",
                    "-serial", "none", "-monitor", "none"]
            for name, prop in (("control", "chardev"), ("peer", "bridge-chr")):
                args += ["-chardev", f"socket,id={name},path={td}/{name},server=on,wait=off",
                         "-global", f"rcd330-vip.{prop}={name}"]
            with subprocess.Popen(args) as proc, socket.socket(socket.AF_UNIX) as ctl, \
                    socket.socket(socket.AF_UNIX) as peer:
                try:
                    ctl.settimeout(2)
                    peer.settimeout(2)
                    deadline = time.monotonic() + 3
                    while not os.path.exists(f"{td}/peer") and time.monotonic() < deadline:
                        time.sleep(0.01)
                    ctl.connect(f"{td}/control")
                    for cmd in (b"TEMP 19", b"TIME 2026 12 15 13 40 00"):
                        ctl.sendall(cmd + b"\n")
                        self.assertIn(b"ERR RH850 bridge disconnected", ctl.recv(128))
                    peer.connect(f"{td}/peer")
                    send_bridge_msg(peer, VIP_BRIDGE_GPIO_SRQ, b"\x01")

                    def request(flags):
                        send_bridge_msg(peer, VIP_BRIDGE_GPIO_SRQ, b"\x00")
                        for _ in range(50):
                            kind, actual, payload = recv_bridge_msg(peer)
                            if kind == VIP_BRIDGE_SPI_REQ:
                                self.assertEqual(actual, flags)
                                return payload
                            self.assertNotEqual(kind, VIP_BRIDGE_UART_RX)
                        self.fail("missing SPI request")

                    self.assertEqual(request(1), bytes(2))
                    send_bridge_msg(peer, VIP_BRIDGE_SPI_RESP, bytes(2))
                    ctl.sendall(b"HOSTCMD 08 03 42\n")
                    self.assertIn(b"OK HOSTCMD", ctl.recv(128))
                    time.sleep(0.35)  # Lose the ACK SRQ, then start a new data burst.
                    frame = request(1)
                    self.assertEqual(frame[4:-2], bytes.fromhex("080342"))
                    ack = bytes.fromhex("0005012348")
                    for response in (ack[:-1] + b"\x00", ack):
                        send_bridge_msg(peer, VIP_BRIDGE_SPI_RESP, bytes(2))
                        self.assertEqual(request(0), ack)
                        send_bridge_msg(peer, VIP_BRIDGE_SPI_RESP, response)
                        self.assertEqual(request(1), bytes(2) if response == ack else frame)
                finally:
                    proc.terminate()

    def test_arm_bridge_forwards_gui_can_rx_and_receives_gpio_rev(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            br_sock = os.path.join(td, "arm_vip_br.sock")
            ctl_sock = os.path.join(td, "arm_vip_ctl.sock")
            p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "stdio",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
                "-chardev", f"socket,id=vipbr,path={br_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            br = None
            ctl = None
            try:
                deadline = time.time() + 3.0
                while (not os.path.exists(br_sock) or not os.path.exists(ctl_sock)) and time.time() < deadline:
                    time.sleep(0.05)
                br = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                br.settimeout(3.0)
                br.connect(br_sock)
                ctl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctl.settimeout(3.0)
                ctl.connect(ctl_sock)

                # 1. Explicit CAN command forwards raw VIP_BRIDGE_CAN_RX frame
                ctl.sendall(b"CAN 470 20 00\n")
                self.assertIn(b"OK CAN", ctl.recv(64))
                mtype, _, pay = recv_bridge_msg(br)
                self.assertEqual(mtype, VIP_BRIDGE_CAN_RX)
                can_id, dlc = struct.unpack("<IB", pay[:5])
                self.assertEqual((can_id, dlc, pay[5:]), (0x470, 2, b"\x20\x00"))

                # 2. GUI REV 1 command forwards PQ35 CAN 0x470 [0x20, 0x00]
                ctl.sendall(b"REV 1\n")
                self.assertIn(b"OK REV", ctl.recv(64))
                mtype2, _, pay2 = recv_bridge_msg(br)
                self.assertEqual(mtype2, VIP_BRIDGE_CAN_RX)
                self.assertEqual(struct.unpack("<IB", pay2[:5]), (0x470, 2))
                self.assertEqual(pay2[5:], b"\x20\x00")

                # 3. RH850 -> ARM VIP_BRIDGE_GPIO_REV(0) asserts reverse (clears mmio[0x18] bit 2)
                send_bridge_msg(br, VIP_BRIDGE_GPIO_REV, b"\x00")
                time.sleep(0.05)
                out, err = p.communicate("xp/1wx 0x021fc018\nquit\n", timeout=5)
                self.assertEqual(p.returncode, 0, err)
                # Bit 0 reports the queued PQ camera popup. Bit 2 is active low.
                self.assertIn("021fc018: 0x00000001", out.lower())
            finally:
                for sock in (br, ctl):
                    if sock is not None:
                        sock.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_rh850_f1l_vmstate_migration_save_and_restore_roundtrip(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            mig_file = os.path.join(td, "rh850.state")
            rc, out, err, _ = run_rh850_probe(
                VIP_5624,
                wait_s=0.75,
                monitor_cmds=f"stop\nmigrate file:{mig_file}\ninfo migrate\n",
            )
            self.assertEqual(rc, 0, err)
            self.assertRegex(out, r"Status:\s+completed")
            self.assertGreater(os.path.getsize(mig_file), 64 * 1024)

            # Restore saved VMState into a fresh qemu-system-rh850 instance
            rc2, out2, err2, _ = run_rh850_probe(
                VIP_5624,
                extra_args=("-incoming", f"file:{mig_file}"),
                wait_s=0.2,
                monitor_cmds="xp/1bx 0xfedea1f0\nxp/1wx 0xfedea23c\n",
            )
            self.assertEqual(rc2, 0, err2)
            self.assertIn("fedea1f0: 0x01", out2.lower())
            self.assertIn("fedea23c: 0x00000002", out2.lower())

            # Also verify ARM rcd330-vip VMState migrates cleanly
            arm_mig = os.path.join(td, "arm.state")
            p = subprocess.Popen([
                str(QEMU_ARM), "-M", "rcd330",
                "-display", "none", "-serial", "none", "-monitor", "stdio",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            try:
                out_arm, err_arm = p.communicate(
                    f"stop\nmigrate file:{arm_mig}\ninfo migrate\nquit\n", timeout=10
                )
                self.assertEqual(p.returncode, 0, err_arm)
                self.assertRegex(out_arm, r"Status:\s+completed")
                self.assertGreater(os.path.getsize(arm_mig), 64 * 1024)
            finally:
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()


class TestRunRcd330VipCoSim(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_rh850_hardware_adc_gpio_encoder_and_can_end_to_end(self):
        """Drive real stock 5624_vw/vipImage.bin via ADC, GPIO, quadrature encoder, and PQ35 CAN."""
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            sock_path = os.path.join(td, "vip_hw.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            p = subprocess.Popen([
                str(QEMU_RH850),
                "-M", "rh850-f1l",
                "-display", "none",
                "-serial", "none",
                "-monitor", "stdio",
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                "-kernel", str(VIP_5624),
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            conn = None
            try:
                conn, _ = srv.accept()
                conn.settimeout(0.5)
                # Wait for RH850 FDL/EEL + APP init
                time.sleep(0.55)

                # 1. Battery ADC ch 0 = 14.2V ((14200 << 12) // 0x58f2 = 0x09f5)
                batt_counts = (14200 << 12) // 0x58F2
                send_bridge_msg(conn, VIP_BRIDGE_ADC_SET,
                                struct.pack("<BH", 0, batt_counts))

                # 2. Volume rotary encoder: +2 CW detents then -1 CCW detent
                #    Verify Gray-code shift register 0xfedea4a8 (never cleared by 0x1125e)
                #    and also verify PPR8/PPR0/ADC/CAN state
                send_bridge_msg(conn, VIP_BRIDGE_VOL_STEP, struct.pack("<b", 2))
                time.sleep(0.06)
                send_bridge_msg(conn, VIP_BRIDGE_VOL_STEP, struct.pack("<b", -1))

                # 3. AUX plugged (P8_4=0), eCall muted (P8_1=0), Power btn pressed (P0_6=0)
                send_bridge_msg(conn, VIP_BRIDGE_GPIO_IN, bytes([8, 4, 0]))
                send_bridge_msg(conn, VIP_BRIDGE_GPIO_IN, bytes([8, 1, 0]))
                send_bridge_msg(conn, VIP_BRIDGE_GPIO_IN, bytes([0, 6, 0]))

                # 4. PQ35 CAN frames: 0x575 CL_S|CL_15, 0x470 REV+FL door,
                #    0x527 60 km/h + 20C, 0x35b 1500 RPM, 0x497 handbrake
                can_frames = [
                    (0x575, bytes([0x03])),
                    (0x470, bytes([0x20, 0x04])),
                    (0x527, bytes([0x00, 0xe0, 0x2e, 0x00, 0x00, 0x8c, 0x00, 0x00])),
                    (0x35b, bytes([0x00, 0x70, 0x17, 0x00, 0x00])),
                    (0x497, bytes([0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00])),
                ]
                for can_id, data in can_frames:
                    send_bridge_msg(conn, VIP_BRIDGE_CAN_RX,
                                    struct.pack("<IB", can_id, len(data)) + data)

                # Wait for VIP periodic tasks to process CAN + encoder + ADC
                time.sleep(0.25)

                # Drain bridge messages and verify RH850 drove P9_3 LOW (VIP_BRIDGE_GPIO_REV=0)
                rev_events = []
                while True:
                    ready, _, _ = select.select([conn], [], [], 0.05)
                    if not ready:
                        break
                    mtype, _, pay = recv_bridge_msg(conn)
                    if mtype == VIP_BRIDGE_GPIO_REV and len(pay) >= 1:
                        rev_events.append(pay[0])

                # Inspect RH850 RAM & MMIO via monitor
                cmds = (
                    "xp/1hx 0xfff20100\n"  # ADCA0DR00 (batt counts)
                    "xp/1bx 0xfedea4a8\n"  # Gray-code quadrature shift register
                    "xp/1hx 0xffc10200\n"  # PPR0 (P0_6=0)
                    "xp/1hx 0xffc10220\n"  # PPR8 (P8_0=1, P8_1=0, P8_4=0)
                    "xp/1bx 0xfee00071\n"  # CAN 0x575 CL_15 active gate
                    "xp/2bx 0xfee01118\n"  # CAN 0x470 REV + doors
                    "xp/1bx 0xfee01135\n"  # CAN 0x527 speed lo
                    "xp/1bx 0xfee01139\n"  # CAN 0x527 ext temp
                    "xp/2bx 0xfee0113d\n"  # CAN 0x35b RPM
                    "xp/1bx 0xfee011ba\n"  # CAN 0x497 handbrake
                    "quit\n"
                )
                out, err = p.communicate(cmds, timeout=5)
                self.assertEqual(p.returncode, 0, err)
                low = out.lower()

                self.assertIn(f"fff20100: 0x{batt_counts:04x}", low, out)
                # After +2 CW (00->01->11->10->00) and -1 CCW (00->10->11):
                # last 4 states in 0xfedea4a8 are 10_00_10_11 = 0x8b
                self.assertIn("fedea4a8: 0x8b", low, out)
                # PPR0 bit 6 clear (power button pressed; ignore output pins like P0_8 driven by DSP init)
                import re
                m_p0 = re.search(r"ffc10200:\s*0x([0-9a-f]{4})", low)
                self.assertIsNotNone(m_p0, out)
                self.assertEqual(int(m_p0.group(1), 16) & (1 << 6), 0, out)
                # PPR8: P8_0=1 (KL30 OK), P8_1=0 (eCall muted), P8_4=0 (AUX plugged)
                m_p8 = re.search(r"ffc10220:\s*0x([0-9a-f]{4})", low)
                self.assertIsNotNone(m_p8, out)
                self.assertEqual(int(m_p8.group(1), 16) & 0x13, 0x01, out)
                # CAN active gate open and exact CAN buffers populated
                self.assertIn("fee00071: 0x01", low, out)
                self.assertIn("fee01118: 0x20 0x04", low, out)
                self.assertIn("fee01135: 0xe0", low, out)
                self.assertIn("fee01139: 0x8c", low, out)
                self.assertIn("fee0113d: 0x70 0x17", low, out)
                self.assertIn("fee011ba: 0x80", low, out)
                # RH850 drove reverse GPIO P9_3 LOW -> VIP_BRIDGE_GPIO_REV(0)
                self.assertIn(0, rev_events, f"expected REV=0 from RH850, got {rev_events}")
            finally:
                if conn is not None:
                    conn.close()
                srv.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    def test_arm_vip_forwards_all_gui_controls_over_bridge(self):
        """Verify ARM rcd330-vip encodes every GUI command into the exact VipBridgeMsg frames."""
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            br_sock = os.path.join(td, "arm_all.sock")
            ctl_sock = os.path.join(td, "vip_ctl.sock")
            p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "none",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
                "-chardev", f"socket,id=vipbr,path={br_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
            br = None
            ctl = None
            try:
                deadline = time.time() + 5.0
                while time.time() < deadline and not (os.path.exists(br_sock) and os.path.exists(ctl_sock)):
                    time.sleep(0.02)
                br = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                br.settimeout(3.0)
                br.connect(br_sock)
                ctl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctl.settimeout(3.0)
                ctl.connect(ctl_sock)

                def send_ctl(cmd):
                    ctl.sendall((cmd + "\n").encode())
                    resp = ctl.recv(128)
                    self.assertIn(b"OK ", resp, f"{cmd} -> {resp!r}")

                # Hardware ADC, GPIO & BEM CAN controls
                send_ctl("BATT 142")
                m1, _, p1 = recv_bridge_msg(br)
                m2, _, p2 = recv_bridge_msg(br)
                m3, _, p3 = recv_bridge_msg(br)
                self.assertEqual(m1, VIP_BRIDGE_ADC_SET)
                self.assertEqual(struct.unpack("<BH", p1), (0, ((14200 << 12) + 0x58F1) // 0x58F2))
                self.assertEqual((m2, p2), (VIP_BRIDGE_GPIO_IN, bytes([8, 0, 1])))
                self.assertEqual(m3, VIP_BRIDGE_CAN_RX)
                self.assertEqual(struct.unpack("<IBB", p3[:6]), (0x571, 6, 184))

                send_ctl("ENGMODE 1")
                m_eng, _, p_eng = recv_bridge_msg(br)
                self.assertEqual(m_eng, VIP_BRIDGE_UART_RX)
                # RLIN30 EOL frame: [ch=0, 0xFF, len=0x01, grp=0x03, sub=0x5B, val=0x01, sum8]
                self.assertEqual(p_eng[:6], bytes([0x00, 0xFF, 0x01, 0x03, 0x5B, 0x01]))

                send_ctl("BTN POWER 1")
                self.assertEqual(recv_bridge_msg(br)[0::2], (VIP_BRIDGE_GPIO_IN, bytes([0, 6, 0])))
                send_ctl("BTN POWER 0")
                self.assertEqual(recv_bridge_msg(br)[0::2], (VIP_BRIDGE_GPIO_IN, bytes([0, 6, 1])))

                send_ctl("ENC VOL 3")
                self.assertEqual(recv_bridge_msg(br)[0::2], (VIP_BRIDGE_VOL_STEP, struct.pack("<b", 3)))

                send_ctl("AUX 1")
                self.assertEqual(recv_bridge_msg(br)[0::2], (VIP_BRIDGE_GPIO_IN, bytes([8, 4, 0])))
                send_ctl("ECALL 1")
                self.assertEqual(recv_bridge_msg(br)[0::2], (VIP_BRIDGE_GPIO_IN, bytes([8, 1, 0])))

                # Exact PQ35 CAN frames
                send_ctl("SPEED 60")
                m, _, pay = recv_bridge_msg(br)
                self.assertEqual(m, VIP_BRIDGE_CAN_RX)
                cid, dlc = struct.unpack("<IB", pay[:5])
                self.assertEqual((cid, dlc), (0x527, 8))
                # 60*100 = 6000 = 0x1770 -> b1=(0x70<<1)=0xe0, b2=(6000>>7)=0x2e
                self.assertEqual((pay[5 + 1], pay[5 + 2]), (0xE0, 0x2E))

                send_ctl("RPM 1500")
                m, _, pay = recv_bridge_msg(br)
                self.assertEqual((m, struct.unpack("<IB", pay[:5]), pay[5:10]),
                                 (VIP_BRIDGE_CAN_RX, (0x35B, 5), bytes([0x00, 0x70, 0x17, 0x00, 0x00])))

                send_ctl("DOORS 5")  # FL (bit0) + RL (bit2) -> 0x470 b1 = 0x04 | 0x02 = 0x06
                m, _, pay = recv_bridge_msg(br)
                self.assertEqual((m, struct.unpack("<IB", pay[:5]), pay[5:7]),
                                 (VIP_BRIDGE_CAN_RX, (0x470, 2), bytes([0x00, 0x06])))

                send_ctl("SWC VOL+")
                m, _, pay = recv_bridge_msg(br)
                self.assertEqual((m, struct.unpack("<IB", pay[:5]), pay[5]),
                                 (VIP_BRIDGE_CAN_RX, (0x5C1, 4), 0x06))

                send_ctl("TUNER 10110 TESTFM")
                m, _, pay = recv_bridge_msg(br)
                self.assertEqual(m, VIP_BRIDGE_TUNER_SET)
                self.assertEqual(struct.unpack("<HBB", pay[:4]), (10110, 0, 85))
                self.assertTrue(pay[4:12].startswith(b"TESTFM"))

                # Wait >200ms and verify periodic CAN 0x575 keepalive arrives automatically
                seen_575 = False
                deadline = time.time() + 0.6
                while time.time() < deadline and not seen_575:
                    ready, _, _ = select.select([br], [], [], 0.1)
                    if not ready:
                        continue
                    m, _, pay = recv_bridge_msg(br)
                    if m == VIP_BRIDGE_CAN_RX and len(pay) >= 5:
                        cid, _ = struct.unpack("<IB", pay[:5])
                        if cid == 0x575:
                            seen_575 = True
                self.assertTrue(seen_575, "Periodic CAN 0x575 keepalive did not fire")
            finally:
                for sock in (br, ctl):
                    if sock is not None:
                        sock.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                if p.stderr and not p.stderr.closed:
                    p.stderr.close()

    def test_run_rcd330_requires_rh850_vip_and_rejects_removed_hle_flag(self):
        import tarfile

        fw = ROOT / "original-fw" / "std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if fw.is_file():
            # Default invocation auto-extracts vipImage.bin from .tar and launches RH850 co-sim
            out_default = subprocess.check_output([
                str(ROOT / "tools" / "run_rcd330.sh"),
                "--dry-run", "--headless",
            ], text=True)
            self.assertIn("VIP_IMAGE=", out_default)
            self.assertIn("qemu-system-rh850", out_default)
            self.assertIn("rh850-f1l", out_default)
            self.assertIn("dflash-file=", out_default)
            self.assertIn("rcd330-vip.bridge-chr=vipbr", out_default)

        # Retired --hle-vip flag must be rejected cleanly (no HLE fallback)
        res_hle = subprocess.run([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--dry-run", "--headless", "--hle-vip",
        ], capture_output=True, text=True, timeout=5)
        self.assertNotEqual(res_hle.returncode, 0)
        self.assertIn("--hle-vip", res_hle.stderr)

        # Missing vipImage.bin without --vip-image must fail cleanly instead of falling back to HLE
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            empty_tar = Path(td) / "no_vip_test.tar"
            with tarfile.open(empty_tar, "w"):
                pass
            res_missing = subprocess.run([
                str(ROOT / "tools" / "run_rcd330.sh"),
                "--dry-run", "--headless", "--fw", str(empty_tar),
            ], capture_output=True, text=True, timeout=5)
            self.assertNotEqual(res_missing.returncode, 0)
            self.assertIn("vipImage.bin", res_missing.stderr)

    def test_run_rcd330_dry_run_with_vip_image_emits_both_qemu_cmds(self):
        fw = ROOT / "original-fw" / "std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if not fw.is_file() or not VIP_5624.is_file():
            self.skipTest("local firmware tarball or vipImage.bin not present")
        out = subprocess.check_output([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--dry-run", "--headless",
            "--vip-image", str(VIP_5624),
            "--vip-gdb", "1234",
        ], text=True)
        self.assertIn("qemu-system-rh850", out)
        self.assertIn("rh850-f1l", out)
        self.assertIn("rcd330-vip.bridge-chr=vipbr", out)
        self.assertIn("tcp::1234", out)

    def test_arm_vip_rejects_vehicle_commands_without_rh850_bridge(self):
        """With HLE VIP retired, vehicle commands must fail cleanly when bridge-chr is absent."""
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            ctl_sock = os.path.join(td, "no_bridge_ctl.sock")
            p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "stdio",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            ctl = None
            try:
                deadline = time.time() + 3.0
                while not os.path.exists(ctl_sock) and time.time() < deadline:
                    time.sleep(0.05)
                ctl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctl.settimeout(3.0)
                ctl.connect(ctl_sock)

                ctl.sendall(b"PING\n")
                self.assertEqual(ctl.recv(128), b"PONG rcd330-vip\n")

                for cmd in (
                    "IGN 2", "SPEED 60", "CL58 50", "CL58D 45", "CL58S 75",
                    "OPS 40 30 30 40", "REV 1", "BATT 126", "ENGMODE 1",
                    "CODING 0E000440040013",
                ):
                    with self.subTest(cmd=cmd):
                        ctl.sendall((cmd + "\n").encode())
                        resp = ctl.recv(128)
                        self.assertEqual(resp, b"ERR RH850 bridge not attached\n")

                out, err = p.communicate("quit\n", timeout=5)
                self.assertEqual(p.returncode, 0, err)
            finally:
                if ctl is not None:
                    ctl.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    @unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "slow QEMU test")
    def test_dual_qemu_boot_exchanges_ipcl_with_stock_5624_vip(self):
        fw = ROOT / "original-fw" / "std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if not fw.is_file():
            self.skipTest("local 5624 firmware tarball not present")
        # Launch WITHOUT --vip-image to verify default .tar vipImage.bin auto-extraction + co-sim
        p = subprocess.Popen([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--headless",
            str(fw),
        ], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        buf = []
        deadline = time.time() + 30.0
        try:
            while time.time() < deadline:
                rem = max(0.05, deadline - time.time())
                ready, _, _ = select.select([p.stdout], [], [], min(0.5, rem))
                if not ready:
                    if p.poll() is not None:
                        break
                    continue
                line = p.stdout.readline()
                if not line:
                    break
                buf.append(line)
                if "WS_RUNNING" in line:
                    break
        finally:
            p.terminate()
            p.wait(timeout=5)
            if p.stdout and not p.stdout.closed:
                p.stdout.close()
        joined = "".join(buf)
        self.assertIn("vipImage.bin", joined, "default .tar vipImage.bin co-sim did not start")
        self.assertIn("IPCL_HOST_SW_VERSION", joined, "opt/vgw did not start")
        self.assertIn("hal_shim: opened /dev/spidev", joined, "spidev bridge did not open")
        self.assertIn("WS_RUNNING", joined, "HMI did not reach WS_RUNNING with RH850 VIP")

    @unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "slow QEMU test")
    def test_dual_qemu_all_eight_interactive_controls(self):
        """End-to-end dual-QEMU verification of all 8 interactive VIP controls:
        SafeCode lock, boot+live Coding, EngMode, Outside Temp persistence,
        RDS simulator (RIIC0 SAF775x), BAP PDC OPS popup, Battery/BEM popup, and eCall."""
        cache = ROOT / "build" / "cache" / "std_plus_pss-6.5inch_5624_VW_PQ_ROW"
        zimage = cache / "zImage"
        rootfs = cache / "rootfs.cpio.gz"
        vip_img = cache / "vipImage.bin"
        if not (zimage.is_file() and rootfs.is_file() and vip_img.is_file()):
            self.skipTest("staged 5624_vw cache (zImage, rootfs.cpio.gz, vipImage.bin) not present")

        with tempfile.TemporaryDirectory(prefix="rcd_e2e_", dir="/tmp") as td:
            bridge_sock = os.path.join(td, "bridge.sock")
            ctrl_sock = os.path.join(td, "ctrl.sock")
            rh_mon_sock = os.path.join(td, "rh_mon.sock")
            arm_log = os.path.join(td, "arm.log")

            arm_p = subprocess.Popen([
                str(QEMU_ARM), "-M", "rcd330", "-m", "512M",
                "-kernel", str(zimage),
                "-initrd", str(rootfs),
                "-append", "console=ttymxc0,115200 lpj=1000000 rdinit=/sbin/init",
                "-display", "none",
                "-serial", f"file:{arm_log}",
                "-chardev", f"socket,id=vip_ctrl,path={ctrl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vip_ctrl",
                "-chardev", f"socket,id=vip_bridge,path={bridge_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vip_bridge",
                "-global", "rcd330-vip.coding-hex=01000440040001",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            time.sleep(0.4)
            rh_p = subprocess.Popen([
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-kernel", str(vip_img),
                "-display", "none",
                "-serial", "none",
                "-monitor", f"unix:{rh_mon_sock},server,nowait",
                "-chardev", f"socket,id=vip_bridge,path={bridge_sock},reconnect-ms=100",
                "-global", "rh850-f1l-csih-dmac.chardev=vip_bridge",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

            ctrl = None
            mon = None

            def mon_xp_bytes(addr, count):
                mon.sendall(f"xp /{count}xb 0x{addr:x}\n".encode())
                time.sleep(0.12)
                raw = b""
                mon.settimeout(0.25)
                while True:
                    try:
                        chunk = mon.recv(4096)
                        if not chunk:
                            break
                        raw += chunk
                    except socket.timeout:
                        break
                vals = []
                for line in raw.decode(errors="replace").splitlines():
                    if f"{addr:08x}"[:6] in line.lower() and ":" in line:
                        for tok in line.split(":", 1)[1].split():
                            if tok.startswith("0x"):
                                vals.append(int(tok, 16))
                return bytes(vals[:count])

            def send_ctl(cmd):
                ctrl.sendall((cmd + "\n").encode())
                resp = ctrl.recv(256)
                self.assertIn(b"OK ", resp, f"{cmd} -> {resp!r}")

            def read_log():
                return Path(arm_log).read_text(errors="replace") if os.path.exists(arm_log) else ""

            def expect_hmi(cmd, event, timeout=5):
                offset = len(read_log())
                send_ctl(cmd)
                deadline = time.monotonic() + timeout
                while time.monotonic() < deadline:
                    if event in read_log()[offset:]:
                        return
                    time.sleep(0.1)
                self.fail(f"{cmd} did not produce {event}")

            try:
                deadline = time.time() + 10.0
                while time.time() < deadline and not (os.path.exists(ctrl_sock) and os.path.exists(rh_mon_sock)):
                    time.sleep(0.1)
                ctrl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctrl.settimeout(5.0)
                ctrl.connect(ctrl_sock)
                mon = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                mon.settimeout(0.3)
                mon.connect(rh_mon_sock)
                time.sleep(0.2)
                try:
                    mon.recv(4096)
                except socket.timeout:
                    pass

                # Wait for HMI home screen (ShowPage 249)
                t0 = time.time()
                while time.time() - t0 < 28.0:
                    if "ShowPage 249" in read_log():
                        break
                    time.sleep(0.4)
                time.sleep(2.5)  # allow post-startup coding sync & BAP PDC handshake to settle
                boot_log = read_log()

                # 1. Code lock: unlocked home screen, zero SafeCode lock page (ShowPage 232)
                self.assertIn("ShowPage 249", boot_log, "HMI did not reach Home page")
                self.assertNotIn("ShowPage 232", boot_log, "Unexpected SafeCode lock screen on boot")

                # 2. Boot coding + live coding via RLIN30 EOL (0x25a68)
                # Home can precede PA_INFO_HOST_START_COMPLETE by several seconds.
                deadline = time.monotonic() + 8
                while time.monotonic() < deadline:
                    if mon_xp_bytes(0xFEDEA22F, 1)[0] & 2:
                        break
                else:
                    self.fail("RH850 never received PA_INFO_HOST_START_COMPLETE")
                boot_coding = mon_xp_bytes(0xFEE00410, 7)
                while boot_coding != bytes.fromhex("01000440040001") and time.monotonic() < deadline:
                    boot_coding = mon_xp_bytes(0xFEE00410, 7)
                self.assertEqual(boot_coding, bytes.fromhex("01000440040001"),
                                 f"Boot coding mismatch: {boot_coding.hex()}")
                send_ctl("CODING 01000240020002")
                time.sleep(0.6)
                live_coding = mon_xp_bytes(0xFEE00410, 7)
                self.assertEqual(live_coding, bytes.fromhex("01000240020002"),
                                 f"Live coding mismatch: {live_coding.hex()}")

                # 3. Engineering mode via RLIN30 EOL (0x2593a)
                off_eng = len(read_log())
                send_ctl("ENGMODE 1")
                time.sleep(0.8)
                self.assertEqual(mon_xp_bytes(0xFEE00014, 1), b"\x01", "RH850 eng_mode RAM did not set")
                self.assertIn("group_id=161,event_id=10,pData[0]= 1", read_log()[off_eng:],
                              "HMI did not receive EngMode=1 notification")

                # 4. Outside temperature persistence (>2s CAN timeout)
                send_ctl("TEMP 28")
                time.sleep(0.5)
                self.assertEqual(mon_xp_bytes(0xFEE01139, 1), bytes([0x9C]),
                                 "Outside temp 28C did not reach RH850 0xFEE01139")
                time.sleep(3.2)
                self.assertEqual(mon_xp_bytes(0xFEE01139, 1), bytes([0x9C]),
                                 "Outside temp disappeared after >3s (CAN keepalive failure)")

                # PQ 0x65D carries the clock in the upper 36 bits (VIP 0x2d670).
                send_ctl("TIME 2026 12 15 13 40 00")
                time.sleep(0.5)
                self.assertEqual(mon_xp_bytes(0xFEE010C0, 4), bytes.fromhex("e1d75000"))

                # 5. RDS simulator via RIIC0 SAF775x virtual responder
                self.assertEqual(mon_xp_bytes(0xFEDEB7BA, 1), b"\x01", "SAF775x DSP did not finish boot")
                send_ctl("TUNER 9580 RCD 330")
                time.sleep(2.0)
                tuner_mem = mon_xp_bytes(0xFEE008B8, 10)
                self.assertEqual(tuner_mem[:2], bytes([0x60, 0x22]),
                                 f"Tuner freq mismatch: {tuner_mem[:2].hex()}")
                self.assertEqual(tuner_mem[2:10], b"RCD 330 ",
                                 f"RDS PS mismatch: {tuner_mem[2:10]!r}")

                # 6. OPS via real PQ35 BAP PDC (LSG 0x0A DataSpec 4.1)
                self.assertEqual(mon_xp_bytes(0xFEE011FB, 1), b"\x01", "BAP PDC +0x1b not active")
                off_ops = len(read_log())
                send_ctl("OPS 40 30 30 40")
                ops_deadline = time.time() + 5.0
                while time.time() < ops_deadline and "vcar_ops" not in read_log()[off_ops:]:
                    time.sleep(0.25)
                ops_log = read_log()[off_ops:]
                self.assertIn("ShowPage 26", ops_log, "OPS page (ShowPage 26) did not open")
                self.assertIn("vcar_ops", ops_log, "vcar_ops did not start")
                off_ops_clr = len(read_log())
                send_ctl("OPS 255 255 255 255")
                clr_deadline = time.time() + 4.0
                while time.time() < clr_deadline and "vcar_ops Page End" not in read_log()[off_ops_clr:]:
                    time.sleep(0.2)
                self.assertIn("vcar_ops Page End", read_log()[off_ops_clr:],
                              "OPS page did not close cleanly on OPS 255 255 255 255")
                self.assertEqual(mon_xp_bytes(0xFEDE9E1C, 1), b"\x00", "OPS popup mode did not clear to 0")

                # 7. Battery voltage (ADC + PQ35 BEM 0x571 -> HMI ShowPage 147 under CL_S)
                off_batt = len(read_log())
                send_ctl("IGN 1")
                time.sleep(0.4)
                send_ctl("BATT 102")
                batt_deadline = time.time() + 4.0
                while time.time() < batt_deadline and "ShowPage 147" not in read_log()[off_batt:]:
                    time.sleep(0.25)
                batt_mv = struct.unpack("<H", mon_xp_bytes(0xFEDEA2B0, 2))[0]
                self.assertEqual(batt_mv // 100, 102)
                bem = mon_xp_bytes(0xFEE0110C, 6)
                self.assertEqual((bem[0], bem[3], bem[5]), (104, 0x40, 0x02), f"BEM CAN 0x571 mismatch: {bem.hex()}")
                self.assertIn("ShowPage 147", read_log()[off_batt:], "Low battery popup (ShowPage 147) did not show")
                send_ctl("BATT 126")
                send_ctl("IGN 2")
                time.sleep(0.5)

                self.assertNotIn("pwr client 2 didn't response", read_log(),
                                 "PSS stopped answering power-agent health checks")

                # 8. Emergency call (P8_1 -> RH850 0x166d6 sets DAT_ram_fee00160=1/0 natively)
                expect_hmi("ECALL 1", "Mute Data is 1")
                time.sleep(0.5)
                self.assertEqual(mon_xp_bytes(0xFEE00160, 1), b"\x01",
                                 "RH850 eCall mute state (0xFEE00160) did not assert on P8_1 LOW")
                expect_hmi("ECALL 0", "Mute Data is 0")
                time.sleep(0.5)
                self.assertEqual(mon_xp_bytes(0xFEE00160, 1), b"\x00",
                                 "RH850 eCall mute state (0xFEE00160) did not clear on P8_1 HIGH")

                expect_hmi("REV 1", "vcar_rvc Page Start")
                expect_hmi("REV 0", "vcar_rvc Page End")
                expect_hmi("SAFECODE 1", "ShowPage 232")
                expect_hmi("SAFECODE 0", "OnSendNetworkSafecodeLockState pData[5]=0")
                try:
                    expect_hmi("BTN SETUP 1", "ShowPage 57", timeout=15)
                finally:
                    send_ctl("BTN SETUP 0")
            finally:
                for sock in (ctrl, mon):
                    if sock is not None:
                        sock.close()
                for proc in (arm_p, rh_p):
                    if proc.poll() is None:
                        proc.terminate()
                        try:
                            proc.wait(timeout=4)
                        except subprocess.TimeoutExpired:
                            proc.kill()
                    if proc.stderr and not proc.stderr.closed:
                        proc.stderr.close()

    def test_arm_bridge_mqb_can_and_29bit_ops_frames(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            br_sock = os.path.join(td, "arm_mqb_br.sock")
            ctl_sock = os.path.join(td, "arm_mqb_ctl.sock")
            p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "stdio",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
                "-chardev", f"socket,id=vipbr,path={br_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
                "-global", "rcd330-vip.platform=2",
                "-global", f"rcd330-vip.coding-hex={rcd330_coding.DEFAULT_MQB_CODING}",
            ], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
               stderr=subprocess.PIPE, text=True)
            br = None
            ctl = None
            try:
                deadline = time.time() + 3.0
                while (not os.path.exists(br_sock) or not os.path.exists(ctl_sock)) and time.time() < deadline:
                    time.sleep(0.05)
                br = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                br.settimeout(3.0)
                br.connect(br_sock)
                ctl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctl.settimeout(3.0)
                ctl.connect(ctl_sock)

                def recv_until_can(target_id, limit=20):
                    for _ in range(limit):
                        mt, _, py = recv_bridge_msg(br)
                        if mt == VIP_BRIDGE_CAN_RX and len(py) >= 5:
                            cid, dlc = struct.unpack("<IB", py[:5])
                            if cid == target_id:
                                return dlc, py[5:5 + dlc]
                    raise AssertionError(f"CAN ID 0x{target_id:x} not seen")

                # 1. REV 1 emits MQB Gateway_72 (0x3DB, dlc=5, b4=0x40)
                ctl.sendall(b"REV 1\n")
                self.assertIn(b"OK REV", ctl.recv(64))
                dlc, data = recv_until_can(0x3DB)
                self.assertEqual((dlc, data[4]), (5, 0x40))

                # 2. BATT 110 emits MQB BEM_02 (0x663, dlc=6, b0=0x80)
                ctl.sendall(b"BATT 110\n")
                self.assertIn(b"OK BATT", ctl.recv(64))
                dlc, data = recv_until_can(0x663)
                self.assertEqual((dlc, data[0]), (6, 0x80))

                # 3. OPS emits 29-bit extended BAP PDC (0x17330A10): 0x42 0x92/0x93/0x94/0x95
                ctl.sendall(b"OPS 50 40 40 50\n")
                self.assertIn(b"OK OPS", ctl.recv(64))
                ops_hdrs = set()
                for _ in range(4):
                    dlc, data = recv_until_can(0x17330A10)
                    self.assertEqual(dlc, 8)
                    ops_hdrs.add(data[:2])
                self.assertIn(b"\x42\x92", ops_hdrs)
                self.assertIn(b"\x42\x94", ops_hdrs)
                self.assertIn(b"\x42\x95", ops_hdrs)

                # 4. Live 25-byte MQB CODING emits RLIN30 EOL [0xFF, 0x19, 0x03, 0x51, ...]
                ctl.sendall(f"CODING {rcd330_coding.DEFAULT_MQB_CODING}\n".encode())
                self.assertIn(b"OK CODING", ctl.recv(64))
                saw_eol = False
                for _ in range(20):
                    mt, _, py = recv_bridge_msg(br)
                    if mt == VIP_BRIDGE_UART_RX and len(py) >= 31 and py[0] == 0:
                        if py[1:5] == b"\xff\x19\x03\x51":
                            saw_eol = True
                            break
                self.assertTrue(saw_eol, "MQB 25-byte EOL coding frame (0x03:0x51) not emitted")

                out, err = p.communicate("quit\n", timeout=5)
                self.assertEqual(p.returncode, 0, err)
            finally:
                for sock in (br, ctl):
                    if sock is not None:
                        sock.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1"
        and (CACHE_MQB_8599 / "zImage").is_file()
        and (CACHE_MQB_8599 / "rootfs.cpio.gz").is_file()
        and (CACHE_MQB_8599 / "vipImage.bin").is_file(),
        "Set RCD330_QEMU_TESTS=1 with staged 8599 MQB firmware cache to run",
    )
    def test_dual_qemu_mqb_live_controls(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            br_sock = os.path.join(td, "mqb_br.sock")
            ctl_sock = os.path.join(td, "mqb_ctl.sock")
            rh_mon_sock = os.path.join(td, "mqb_mon.sock")
            dflash = os.path.join(td, "mqb_dflash.bin")
            arm_log = os.path.join(td, "mqb_arm.log")
            arm_p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-kernel", str(CACHE_MQB_8599 / "zImage"),
                "-initrd", str(CACHE_MQB_8599 / "rootfs.cpio.gz"),
                "-append", "console=ttymxc0,115200 root=/dev/ram0 rw rdinit=/sbin/init quiet",
                "-display", "none",
                "-monitor", "none",
                "-serial", f"file:{arm_log}",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
                "-chardev", f"socket,id=vipbr,path={br_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
                "-global", "rcd330-vip.platform=2",
                "-global", f"rcd330-vip.coding-hex={rcd330_coding.DEFAULT_MQB_CODING}",
            ], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            deadline = time.time() + 5.0
            while not os.path.exists(br_sock) and time.time() < deadline:
                time.sleep(0.05)
            rh_p = subprocess.Popen([
                str(QEMU_RH850),
                "-M", f"rh850-f1l,dflash-file={dflash}",
                "-kernel", str(CACHE_MQB_8599 / "vipImage.bin"),
                "-display", "none",
                "-serial", "none",
                "-monitor", f"unix:{rh_mon_sock},server,nowait",
                "-chardev", f"socket,id=vipbr,path={br_sock},reconnect-ms=100",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
            ], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            ctrl = None
            mon = None

            def mon_xp_bytes(addr, count):
                mon.sendall(f"xp /{count}xb 0x{addr:x}\n".encode())
                time.sleep(0.12)
                raw = b""
                mon.settimeout(0.25)
                while True:
                    try:
                        chunk = mon.recv(4096)
                        if not chunk:
                            break
                        raw += chunk
                    except socket.timeout:
                        break
                vals = []
                for line in raw.decode(errors="replace").splitlines():
                    if f"{addr:08x}"[:6] in line.lower() and ":" in line:
                        for tok in line.split(":", 1)[1].split():
                            if tok.startswith("0x"):
                                vals.append(int(tok, 16))
                return bytes(vals[:count])

            def read_log():
                return Path(arm_log).read_text(errors="replace") if os.path.exists(arm_log) else ""

            def send_ctl(cmd):
                ctrl.sendall((cmd + "\n").encode())
                return ctrl.recv(256).decode(errors="replace").strip()

            try:
                deadline = time.time() + 10.0
                while time.time() < deadline and not (os.path.exists(ctl_sock) and os.path.exists(rh_mon_sock)):
                    time.sleep(0.1)
                ctrl = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                ctrl.settimeout(5.0)
                ctrl.connect(ctl_sock)
                mon = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                mon.settimeout(0.3)
                mon.connect(rh_mon_sock)
                time.sleep(0.2)
                try:
                    mon.recv(4096)
                except socket.timeout:
                    pass

                # Mimic Qt6 GUI connect startup burst
                for init_cmd in ("IGN 2", "CL58 50", "OPS_CFG 4 4 0 0"):
                    self.assertIn("OK ", send_ctl(init_cmd))

                t0 = time.time()
                while time.time() - t0 < 28.0:
                    if "ShowPage 249" in read_log():
                        break
                    time.sleep(0.4)
                time.sleep(2.5)
                boot_log = read_log()
                self.assertIn("ShowPage 249", boot_log, "MQB HMI did not reach Home page")
                self.assertNotIn("ShowPage 232", boot_log, "Unexpected SafeCode lock on MQB boot")

                # 1. Vehicle speed (Gateway_71 0x3DA -> RH850 0xFEE018B8)
                self.assertIn("OK SPEED", send_ctl("SPEED 80"))
                time.sleep(0.6)
                gw71 = mon_xp_bytes(0xFEE018B8, 8)
                self.assertEqual(gw71[3:5], bytes([0x40, 0x1F]), f"MQB GW71 speed 80 mismatch: {gw71.hex()}")
                self.assertIn("OK SPEED", send_ctl("SPEED 0"))

                # 2. CL58d & CL58s (Dimmung_01 0x5F0 -> RH850 0xFEE018A8)
                self.assertIn("OK CL58D", send_ctl("CL58D 45"))
                self.assertIn("OK CL58S", send_ctl("CL58S 75"))
                time.sleep(0.6)
                dim = mon_xp_bytes(0xFEE018A8, 4)
                self.assertEqual(dim[:2], bytes([0x2D, 0xCB]), f"MQB Dimmung_01 mismatch: {dim.hex()}")

                # 3. CL15 (Klemmen_Status_01 0x3C0 -> RH850 0xFEE018EC[2] == 0xFEE018EE)
                self.assertIn("OK IGN", send_ctl("IGN 1"))
                time.sleep(0.6)
                self.assertEqual(mon_xp_bytes(0xFEE018EE, 1), b"\x01", "MQB CL15 did not clear on IGN 1")
                self.assertIn("OK IGN", send_ctl("IGN 2"))
                time.sleep(1.5)
                self.assertEqual(mon_xp_bytes(0xFEE018EE, 1), b"\x03", "MQB CL15 did not set on IGN 2")

                # 4. 29-bit BAP OPS (0x17330A10) + 0B3D + 0B3B -> ShowPage 26
                off_ops = len(read_log())
                self.assertIn("OK OPS", send_ctl("OPS 50 50 50 50"))
                ops_deadline = time.time() + 5.0
                while time.time() < ops_deadline and "ShowPage 26" not in read_log()[off_ops:]:
                    time.sleep(0.25)
                ops_log = read_log()[off_ops:]
                self.assertIn("ShowPage 26", ops_log, "MQB OPS page (ShowPage 26) did not open")
                self.assertIn("vla = 50", ops_log)
                off_clr = len(read_log())
                self.assertIn("OK OPS", send_ctl("OPS 255 255 255 255"))
                clr_deadline = time.time() + 4.0
                # The mute event precedes the popup ACK and page teardown.
                while time.time() < clr_deadline and "vcar_ops Page End" not in read_log()[off_clr:]:
                    time.sleep(0.25)
                self.assertIn("mutestatus = 0", read_log()[off_clr:])
                self.assertIn("vcar_ops Page End", read_log()[off_clr:])

                # 5. MQB RVC (Gateway_72 0x3DB + gpio44 + BAP PDC FctId 0x15 [0x21, 0x03]) -> vcar_rvc
                off_rvc = len(read_log())
                self.assertIn("OK REV", send_ctl("REV 1"))
                rvc_deadline = time.time() + 5.0
                while time.time() < rvc_deadline and "vcar_rvc Page Start" not in read_log()[off_rvc:]:
                    time.sleep(0.25)
                rvc_log = read_log()[off_rvc:]
                self.assertIn("CarIfPopupCmd_Acknowledge 3", rvc_log, "MQB RVC popup ack 3 not emitted")
                self.assertIn("HandleCameraRvc 1", rvc_log, "MQB RVC did not invoke HandleCameraRvc 1")
                self.assertIn("vcar_rvc Page Start", rvc_log, "MQB RVC page (vcar_rvc) did not start")
                off_rvc0 = len(read_log())
                self.assertIn("OK REV", send_ctl("REV 0"))
                rvc0_deadline = time.time() + 4.0
                while time.time() < rvc0_deadline and "vcar_rvc Page End" not in read_log()[off_rvc0:]:
                    time.sleep(0.25)
                self.assertIn("vcar_rvc Page End", read_log()[off_rvc0:])

                # 6. AppConnect available on MQB (22AD + FEATURE_MANAGER_PSS_BLK -> ShowPage 4)
                off_app = len(read_log())
                self.assertIn("OK BTN", send_ctl("BTN APP 1"))
                time.sleep(0.1)
                self.assertIn("OK BTN", send_ctl("BTN APP 0"))
                app_deadline = time.time() + 4.0
                while time.time() < app_deadline and "ShowPage 4" not in read_log()[off_app:]:
                    time.sleep(0.25)
                app_log = read_log()[off_app:]
                self.assertIn("ShowPage 4", app_log, "MQB AppConnect page (ShowPage 4) did not open")
                self.assertIn("*cp is 1", app_log, "MQB AppConnect CarPlay not reported available")

                # 7. MQB BEM_02 (0x663) low battery -> ShowPage 190
                off_batt = len(read_log())
                self.assertIn("OK BATT", send_ctl("BATT 110"))
                batt_deadline = time.time() + 4.0
                while time.time() < batt_deadline and "ShowPage 190" not in read_log()[off_batt:]:
                    time.sleep(0.25)
                self.assertIn("ShowPage 190", read_log()[off_batt:])
                send_ctl("BATT 126")

                # 8. MQB EngMode via RLIN30 EOL (0x03:0x5B)
                off_eng = len(read_log())
                self.assertIn("OK ENGMODE", send_ctl("ENGMODE 1"))
                time.sleep(1.0)
                self.assertIn("group_id=161,event_id=10,pData[0]= 1", read_log()[off_eng:])

                # 9. MQB 25-byte live coding via RLIN30 EOL (0x03:0x51)
                off_cod = len(read_log())
                self.assertIn(
                    "OK CODING",
                    send_ctl("CODING 027300000000000000000000000000002F0018000000000000"),
                )
                time.sleep(1.2)
                self.assertIn("group_id=161,event_id=14,pData[0]=160", read_log()[off_cod:])

                # 10. MQB Delivery/Transport mode (Systeminfo_01 0x585) -> ShowPage 38
                off_del = len(read_log())
                self.assertIn("OK DELIVERY", send_ctl("DELIVERY 1"))
                del_deadline = time.time() + 4.0
                while time.time() < del_deadline and "ShowPage 38" not in read_log()[off_del:]:
                    time.sleep(0.25)
                self.assertIn("PWR_STATE_TRANSPORT", read_log()[off_del:])
                self.assertIn("ShowPage 38", read_log()[off_del:])
                send_ctl("DELIVERY 0")
            finally:
                for sock in (ctrl, mon):
                    if sock is not None:
                        sock.close()
                for proc in (arm_p, rh_p):
                    if proc.poll() is None:
                        proc.terminate()
                        try:
                            proc.wait(timeout=4)
                        except subprocess.TimeoutExpired:
                            proc.kill()
                    if proc.stderr and not proc.stderr.closed:
                        proc.stderr.close()


class TestRh850RscanCanTx(unittest.TestCase):
    @unittest.skipUnless(VIP_5532.is_file(), "extracted-fw/5532_280b/vipImage.bin not present")
    def test_mqb_vip_emits_can_tx_frames_over_bridge_without_stalling(self):
        with tempfile.TemporaryDirectory(prefix="rh850_cantx_", dir="/tmp") as td:
            sock_path = os.path.join(td, "bridge.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            cmd = [
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none", "-monitor", "none",
                "-kernel", str(VIP_5532),
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
            ]
            proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            conn = None
            try:
                conn, _ = srv.accept()
                conn.settimeout(0.2)

                def send_can(cid, payload):
                    body = struct.pack("<IB", cid, len(payload)) + payload
                    hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, VIP_BRIDGE_CAN_RX, 0, len(body))
                    conn.sendall(hdr + body)

                # Verify >16 frame RX burst does not overflow/crash
                for _ in range(24):
                    send_can(0x1B000010, bytes([0x10, 0x40, 0, 0, 0, 0, 0, 0]))
                send_can(0x3C0, bytes([0x00, 0x00, 0x03]))
                send_can(0x585, bytes([0x00, 0x08, 0x00]))

                seen_tx = []
                buf = bytearray()
                deadline = time.monotonic() + 3.0
                while time.monotonic() < deadline and len(seen_tx) < 5:
                    send_can(0x1B000010, bytes([0x10, 0x40, 0, 0, 0, 0, 0, 0]))
                    send_can(0x3C0, bytes([0x00, 0x00, 0x03]))
                    try:
                        chunk = conn.recv(4096)
                        if not chunk:
                            break
                        buf.extend(chunk)
                    except socket.timeout:
                        continue
                    while len(buf) >= 8:
                        magic, mtype, _flags, plen = struct.unpack_from("<IBBH", buf, 0)
                        self.assertEqual(magic, VIP_BRIDGE_MAGIC)
                        if len(buf) < 8 + plen:
                            break
                        payload = bytes(buf[8:8 + plen])
                        del buf[:8 + plen]
                        if mtype == VIP_BRIDGE_CAN_TX and plen >= 5:
                            cid, dlc = struct.unpack_from("<IB", payload, 0)
                            seen_tx.append((cid, dlc, payload[5:5 + dlc]))

                # Must observe >= 5 TX frames (proves TMTCSTS0 + IRQ 18 clear & drain queue!)
                self.assertGreaterEqual(len(seen_tx), 5, f"expected >=5 CAN TX frames, got {seen_tx}")
                seen_ids = {cid for cid, _, _ in seen_tx}
                self.assertTrue(
                    seen_ids & {0x1B000073, 0x17F00073, 0x650},
                    f"expected MQB NMH/KN/Radio TX ID, saw {[hex(x) for x in seen_ids]}",
                )
            finally:
                if conn is not None:
                    conn.close()
                proc.terminate()
                proc.wait(timeout=5)
                for fh in (proc.stdout, proc.stderr):
                    if fh and not fh.closed:
                        fh.close()
                srv.close()


if __name__ == "__main__":
    unittest.main()
