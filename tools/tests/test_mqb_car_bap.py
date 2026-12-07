import os
import select
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QEMU_ARM = ROOT / "qemu" / "build" / "qemu-system-arm"
QEMU_RH850 = ROOT / "qemu" / "build" / "qemu-system-rh850"
VIP_5532 = ROOT / "extracted-fw" / "5532_280b" / "vipImage.bin"
VIP_8599 = ROOT / "extracted-fw" / "8599_cr222" / "vipImage.bin"


def wait_for_path(path, timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if os.path.exists(path):
            return True
        time.sleep(0.05)
    return False


class CtlClient:
    """Line-buffered client for rcd330-vip control socket (collects async EVT lines)."""

    def __init__(self, sock_path, timeout=4.0):
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.sock.settimeout(timeout)
        self.sock.connect(sock_path)
        self.buf = b""
        self.events = []

    def close(self):
        self.sock.close()

    def _read_lines(self, wait_s=0.1):
        r, _, _ = select.select([self.sock], [], [], wait_s)
        if not r:
            return []
        chunk = self.sock.recv(8192)
        if not chunk:
            return []
        self.buf += chunk
        out = []
        while b"\n" in self.buf:
            line, self.buf = self.buf.split(b"\n", 1)
            out.append(line.decode("ascii", errors="replace").strip())
        return out

    def drain_events(self, duration_s=0.25):
        deadline = time.monotonic() + duration_s
        while time.monotonic() < deadline:
            for ln in self._read_lines(wait_s=0.05):
                if ln.startswith("EVT "):
                    self.events.append(ln)

    def send_cmd(self, cmd, timeout=3.0):
        self.sock.sendall((cmd + "\n").encode("ascii"))
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            for ln in self._read_lines(wait_s=0.1):
                if ln.startswith("EVT "):
                    self.events.append(ln)
                elif ln:
                    return ln
        raise TimeoutError(f"no response to command: {cmd!r}")


class TestMqbCarBap(unittest.TestCase):
    def test_mqb_bap_c_unit_suite(self):
        with tempfile.TemporaryDirectory(prefix="mqb_bap_ut_", dir="/tmp") as td:
            bin_path = os.path.join(td, "test_mqb_bap_engine")
            subprocess.check_call([
                "cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "qemu" / "include"),
                str(ROOT / "tools" / "tests" / "test_mqb_bap_engine.c"),
                str(ROOT / "qemu" / "hw" / "misc" / "rcd330_mqb_bap.c"),
                "-o", bin_path,
            ])
            out = subprocess.check_output([bin_path], text=True)
            self.assertIn("ALL MQB BAP ENGINE TESTS PASSED", out)

    def test_car_commands_rejected_on_pq(self):
        with tempfile.TemporaryDirectory(prefix="pq_car_gate_", dir="/tmp") as td:
            br_sock = os.path.join(td, "vip_br.sock")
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
                "-global", "rcd330-vip.platform=1",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            br = None
            ctl = None
            try:
                self.assertTrue(wait_for_path(ctl_sock), "control socket not created")
                self.assertTrue(wait_for_path(br_sock), "bridge socket not created")
                br = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                br.connect(br_sock)
                ctl = CtlClient(ctl_sock)

                self.assertEqual(ctl.send_cmd("PING"), "PONG rcd330-vip")
                for cmd in (
                    "CAR_RANGE 500",
                    "CAR_TRIP 0 1250 95 780 64",
                    "CAR_DRIVE 1",
                    "CAR_WARN low_fuel",
                    "CAR_SS 2 0",
                    "CAR_TPMS 1",
                    "CAR_SVC 15000 365 30000 730",
                    "CAR_CLIM 43 43 3 3 0 0",
                    "CAR_FPA 2",
                ):
                    resp = ctl.send_cmd(cmd)
                    self.assertEqual(
                        resp, "ERR MQB_ONLY",
                        f"expected ERR MQB_ONLY for {cmd!r}, got {resp!r}",
                    )
            finally:
                if ctl is not None:
                    ctl.close()
                if br is not None:
                    br.close()
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)

    def _run_mqb_vip_roundtrip(self, vip_path):
        with tempfile.TemporaryDirectory(prefix="mqb_car_e2e_", dir="/tmp") as td:
            br_sock = os.path.join(td, "vip_br.sock")
            ctl_sock = os.path.join(td, "vip_ctl.sock")
            arm_p = subprocess.Popen([
                str(QEMU_ARM),
                "-M", "rcd330",
                "-display", "none",
                "-serial", "none",
                "-monitor", "none",
                "-chardev", f"socket,id=vipctl,path={ctl_sock},server=on,wait=off",
                "-global", "rcd330-vip.chardev=vipctl",
                "-chardev", f"socket,id=vipbr,path={br_sock},server=on,wait=off",
                "-global", "rcd330-vip.bridge-chr=vipbr",
                "-global", "rcd330-vip.platform=2",
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            rh_p = None
            ctl = None
            try:
                self.assertTrue(wait_for_path(br_sock), "ARM bridge socket missing")
                self.assertTrue(wait_for_path(ctl_sock), "ARM control socket missing")
                ctl = CtlClient(ctl_sock)
                self.assertEqual(ctl.send_cmd("CAR_TRACE 1"), "OK CAR_TRACE")

                rh_p = subprocess.Popen([
                    str(QEMU_RH850),
                    "-M", "rh850-f1l",
                    "-display", "none",
                    "-serial", "none",
                    "-monitor", "none",
                    "-kernel", str(vip_path),
                    "-chardev", f"socket,id=vipbr,path={br_sock}",
                    "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

                # Emulate Linux pwr_agent + vgw IPCL startup sync (no bypass: real SPI IPCL)
                time.sleep(1.5)
                self.assertEqual(ctl.send_cmd("HOSTCMD 01 01 01"), "OK HOSTCMD")
                self.assertEqual(ctl.send_cmd("HOSTCMD 01 03 04"), "OK HOSTCMD")
                time.sleep(0.5)
                self.assertEqual(ctl.send_cmd("HOSTCMD 0c 01 57"), "OK HOSTCMD")

                # Wait for MQB boot phases (0B3D/0B3C EOL + ClearDTC + BAP handshakes)
                deadline = time.monotonic() + 8.0
                while time.monotonic() < deadline:
                    ctl.drain_events(0.25)
                    car_ids = {
                        int(ev.split()[2][:2], 16)
                        for ev in ctl.events
                        if ev.startswith("EVT CAR ") and len(ev.split()) >= 3
                    }
                    # 0x53 = MFA Range, 0x56 = Since Start Trip
                    if 0x53 in car_ids and 0x56 in car_ids:
                        break

                # Now drive CAR_* + TEMP controls and verify genuine RH850 SPI IPCL 0x0C:0x02 output
                n_before = len(ctl.events)
                self.assertEqual(ctl.send_cmd("TEMP 28"), "OK TEMP")
                self.assertEqual(ctl.send_cmd("CAR_RANGE 640"), "OK CAR_RANGE")
                self.assertEqual(ctl.send_cmd("CAR_TRIP 0 1250 95 780 64"), "OK CAR_TRIP")
                self.assertEqual(ctl.send_cmd("CAR_WARN BOGUS"), "ERR CAR_WARN")
                self.assertEqual(ctl.send_cmd("CAR_WARN WASHER"), "OK CAR_WARN")
                self.assertEqual(ctl.send_cmd("CAR_SS 1 52"), "OK CAR_SS")
                self.assertEqual(ctl.send_cmd("CAR_TPMS 1"), "OK CAR_TPMS")
                self.assertEqual(ctl.send_cmd("CAR_SVC 12000 300 24000 600"), "OK CAR_SVC")
                self.assertEqual(ctl.send_cmd("CAR_CLIM 44 42 4 11 2 1"), "OK CAR_CLIM")
                self.assertEqual(ctl.send_cmd("CAR_FPA 3"), "OK CAR_FPA")

                # Collect live RH850 IPCL 0x0C:0x02 frames
                ctl.drain_events(2.0)
                live_payloads = [
                    bytes.fromhex(ev.split()[2])
                    for ev in ctl.events[n_before:]
                    if ev.startswith("EVT CAR ") and len(ev.split()) >= 3
                ]
                live_ids = {p[0] for p in live_payloads if p}
                # 0x55 = OutdoorTemperature (LSG 0x0F:0x20 -> 28.0 C = 280 = 0x0118 BE, unit=0, valid=1)
                self.assertIn(0x55, live_ids, f"expected OutdoorTemp IPCL 0x55, saw {[hex(x) for x in sorted(live_ids)]}")
                temp_pkts = [p for p in live_payloads if p and p[0] == 0x55]
                self.assertTrue(
                    any(len(p) >= 5 and p[1:5] == b"\x01\x18\x00\x01" for p in temp_pkts),
                    f"expected 28.0 C valid (01180001) in 0x55 IPCL, saw {[p.hex() for p in temp_pkts]}",
                )
                # 0x53 = Range 640 (0x0280 BE in IPCL 0x0C:0x02)
                self.assertIn(0x53, live_ids, f"expected MFA Range IPCL 0x53, saw {[hex(x) for x in sorted(live_ids)]}")
                range_pkts = [p for p in live_payloads if p and p[0] == 0x53]
                self.assertTrue(
                    any(b"\x02\x80" in p for p in range_pkts),
                    f"expected Range=640 (0x0280) in 0x53 IPCL payloads, saw {[p.hex() for p in range_pkts]}",
                )
                # 0x56 = Since Start Trip (125.0 km = 0x04e2, 95 min = 0x5f, 78.0 km/h = 0x030c)
                self.assertIn(0x56, live_ids, f"expected Since Start Trip IPCL 0x56, saw {[hex(x) for x in sorted(live_ids)]}")
                trip_pkts = [p for p in live_payloads if p and p[0] == 0x56]
                self.assertTrue(
                    any(b"\x04\xe2" in p and b"\x03\x0c" in p for p in trip_pkts),
                    f"expected 125.0km/78.0kmh in 0x56 IPCL, saw {[p.hex() for p in trip_pkts]}",
                )
                # Service (0x1B..0x1E) with status=2 (visible countdown in HMI!)
                self.assertTrue(
                    {0x1B, 0x1C, 0x1D, 0x1E}.issubset(live_ids),
                    f"expected all 4 Service IPCLs 0x1B..0x1E, saw {[hex(x) for x in sorted(live_ids)]}",
                )
                svc_oil_d = [p for p in live_payloads if p and p[0] == 0x1C]
                self.assertTrue(
                    any(len(p) >= 4 and p[1] == 0x02 and p[2:4] == b"\x01\x2c" for p in svc_oil_d),
                    f"expected Oil Days status=2 val=300 in 0x1C, saw {[p.hex() for p in svc_oil_d]}",
                )
                self.assertIn(0x3B, live_ids)
                self.assertIn(0x3C, live_ids)
                self.assertIn(0x28, live_ids)
                self.assertIn(0x9D, live_ids)

                # Full-duplex touchscreen SetGet round-trip:
                # HOSTCMD 0c 01 23 01 (UnitMaster Distance=1) -> RH850 RSCAN0 CAN TX
                # -> rcd330_mqb_bap SetGet -> CAN RX Status -> RH850 IPCL 0x0C:0x02 30 01
                n_sg = len(ctl.events)
                self.assertEqual(ctl.send_cmd("HOSTCMD 0c 01 23 01"), "OK HOSTCMD")
                ctl.drain_events(1.5)
                sg_payloads = [
                    bytes.fromhex(ev.split()[2])
                    for ev in ctl.events[n_sg:]
                    if ev.startswith("EVT CAR ") and len(ev.split()) >= 3
                ]
                self.assertTrue(
                    any(p[:2] == b"\x30\x01" for p in sg_payloads),
                    f"expected SetGet round-trip IPCL 0x30 0x01, saw {[p.hex() for p in sg_payloads]}",
                )
            finally:
                if ctl is not None:
                    ctl.close()
                for proc in (rh_p, arm_p):
                    if proc is not None and proc.poll() is None:
                        proc.terminate()
                        proc.wait(timeout=5)

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1" and VIP_5532.is_file(),
        "Set RCD330_QEMU_TESTS=1 with extracted-fw/5532_280b/vipImage.bin to run",
    )
    def test_mqb_car_bap_end_to_end_5532(self):
        self._run_mqb_vip_roundtrip(VIP_5532)

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1" and VIP_8599.is_file(),
        "Set RCD330_QEMU_TESTS=1 with extracted-fw/8599_cr222/vipImage.bin to run",
    )
    def test_mqb_car_bap_end_to_end_8599(self):
        self._run_mqb_vip_roundtrip(VIP_8599)


if __name__ == "__main__":
    unittest.main()
