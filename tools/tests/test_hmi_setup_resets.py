"""Factory reset parity on disposable PSS images."""
import base64
import gzip
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_system_setup as setup

OUT = setup.OUT / "resets"
# Row indices include the two section headers. The bottom scroll exposes rows 3..8.
ROWS = {"all": 1, "radio": 3, "media": 4, "sound": 5, "system": 6, "phone": 7, "app": 8}


def monitor(q, directory):
    # The stock receiver rejects both full-size App-Connect messages.
    cache = (setup.tuner.HMI.parent / "cmake/CMakeCache.txt").read_text()
    sysroot = pathlib.Path(re.search(r"^RCD330_SYSROOT:[^=]+=(.+)$", cache, re.M)[1])
    binary = directory / "monitor"
    subprocess.run([
        "zig", "cc", "-target", "arm-linux-gnueabi.2.13", "-mcpu=cortex_a9+neon",
        "-mfloat-abi=softfp", "-Os", "-s", "-o", binary,
        pathlib.Path(__file__).with_name("fixtures") / "hmi_reset_monitor.c",
        "-Wl,--no-as-needed,--allow-shlib-undefined", sysroot / "opt/lib/libvmf_client.so",
        sysroot / "lib/librt.so.1", sysroot / "lib/libpthread.so.0",
    ], check=True)
    data = base64.b64encode(gzip.compress(binary.read_bytes())).decode()
    for i in range(0, len(data), 512):
        guest(q, f"printf %s {data[i:i+512]} >>/tmp/monitor.gz.b64")
    guest(q, "/bin/busybox base64 -d /tmp/monitor.gz.b64 | gzip -dc >/tmp/monitor && chmod +x /tmp/monitor")
    guest(q, "LD_LIBRARY_PATH=/opt/lib /tmp/monitor >/tmp/requests 2>/tmp/errors &")
    time.sleep(1)
    if guest(q, "head -1 /tmp/requests").strip() != "ready":
        raise RuntimeError(guest(q, "cat /tmp/errors"))


def commands(log):
    """Select reset requests. Ignore periodic VIP traffic and service broadcasts."""
    for line in log.splitlines()[1:]:
        group, sub, data = line.split(" ")
        key = int(group), int(sub)
        payload = bytes.fromhex(data)
        if key == (143, 34) and payload[:1] == b"\x50":
            yield key, payload[:3].hex()
        elif key == (62, 0) and payload[:1] == b"\x16":
            yield key, payload[:2].hex()
        elif key in ((113, 4), (113, 7), (196, 4), (34, 62), (130, 9)):
            yield key, payload.hex()
        elif key == (140, 1) and payload[:1] == b"\x72":
            # 0x62 carries a newly generated 64-character vehicle identifier.
            if payload[1] == 0x62:
                if not re.fullmatch(rb"[a-zA-Z0-9]{64}", payload[7:]):
                    raise AssertionError("Invalid vehicle identifier")
                payload = payload[:7]
            yield key, payload.hex()


def guest(q, command):
    status, output = q.exec_guest(command)
    if status:
        raise RuntimeError(output)
    return output


def blocks(q):
    return guest(q, """sync
for f in /pss1/HMI_SYSTEM_SETUP_PSS_NEWBLK.pss /pss1/HMI_SYSTEM_APP_CONNECTION_PLIST* \
         /pss1/HMI_ANDROIDAUTO_VEHICLE_ID* /pss1/HMI_ETM_AA_OPTION* /pss1/HMI_EXLAP_SERVER* \
         /pss1/TM_PSS_BT_FRIENDLY_NAME* /pss1/TM_PSS_SYSTEM_ADDSPELLER*; do
    [ -f "$f" ] || continue
    echo "$f"
    /bin/busybox hexdump -v -e '1/1 "%02x"' "$f" || exit 1
    echo
done""")


def saved_blocks(path):
    lines = path.read_text().splitlines()
    result = {}
    if not lines or len(lines) % 2:
        raise AssertionError(f"Missing PSS data in {path}")
    for name, value in zip(lines[::2], lines[1::2]):
        raw = bytes.fromhex(value)
        data = raw[8:]
        if (len(raw) < 8 or int.from_bytes(raw[2:4], "big") != len(data) or
                int.from_bytes(raw[:2], "big") != setup.rcd330_coding.crc16_ccitt_false(data)):
            raise AssertionError(f"Invalid {name} in {path}")
        if "ANDROIDAUTO_VEHICLE_ID" in name:
            if not re.fullmatch(rb"[A-Za-z0-9]{64}", data):
                raise AssertionError(f"Invalid vehicle identifier in {path}")
            data = b"original" if data == b"A" * 64 else b"regenerated"
        result[pathlib.Path(name).name] = data
    return result


def capture(side, hmi, category, image, duplicate=False):
    parity = setup.parity
    path = OUT / f"{side}_{category}"
    frames = {}
    coding = image.with_suffix(".json")
    config = {"platform": setup.sound.OUT.name.upper(), "language": "en_US"}
    coding.write_text(json.dumps(setup.rcd330_coding.normalize_coding_config(config, "5624_vw")))

    scale = max(1.0, parity.STEP_TIMEOUT_S / 30.0)

    def shot(name):
        p = path.with_name(path.name + "_" + name + ".ppm")
        q.screendump_stable(p, interval=0.5 if scale > 1.0 else 0.25,
                            stable_frames=3 if scale > 1.0 else 2)
        w, h, frames[name] = parity.read_ppm(p)
        parity.write_png(p.with_suffix(".png"), w, h, frames[name])

    def tap(x, y, delay=2):
        q.tap(x, y)
        time.sleep(delay * scale)

    def start():
        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
        if "persistent /pss1 + /pss2 backed" not in q.serial_text():
            raise AssertionError("Disposable PSS image missing")
        time.sleep(parity.SETTLE_S)
        q.vip(parity.CLOCK)
        q.press("RADIO")
        time.sleep(2)
        if setup.sound.OUT.name == "mqb":
            q.vmf_send(0xa1, 0x0f, *([0] * 20 + [1, 0, 0, 1]))
            time.sleep(1)

    with setup.tuner.Rcd330Qemu(hmi=hmi, pss_img=image, coding_file=coding) as q:
        start()
        # Supply the same disconnected Phone and App-Connect coding on both guests.
        q.vmf_send(12, 18, 1)
        q.vmf_send(114, 4, 0, 14, 1, 0, 0, 1, *([0] * 8))
        if setup.sound.OUT.name == "mqb":
            q.vmf_send(114, 201, 0x50, 0, 0, 0, 0, 0, 25, *([0] * 16 + [15] + [0] * 8))
        q.vmf_send(140, 200, 2, 0, 0)
        time.sleep(1)
        # Stock initializes absent AA blocks at the next boot. Keep that
        # first-boot behavior separate from changes caused by the reset.
        initial = bytearray(setup.SETUP_REPLY[7:])
        initial[15] = 0
        for block, data in ((0x0b, b"Test Radio".ljust(40, b"\0")), (0x60, b"\1"),
                            (0x61, bytes([1, 1, 0])), (0x62, b"A" * 64), (0x4b, initial)):
            q.vmf_send(140, 1, 114, block, 0, 0, 0, 0, len(data), *data)
        time.sleep(1)
        # Load the seeded state into both services before measuring reset effects.
        q.vmf_send(140, 0, 114, 0x60, 0, 0, 0, 1)
        q.vmf_send(140, 0, 114, 0x4b, 0, 0, 0, 20)
        time.sleep(2)
        q.press("SETUP")
        q.wait_serial("VPageManager::ShowPage 238", max(10, parity.STEP_TIMEOUT_S))
        time.sleep(5)
        for _ in range(7 if setup.sound.OUT.name == "mqb" else 5):
            tap(750, 440, 1.5)
        time.sleep(2)
        tap(200, 300)
        q.wait_serial("VPageManager::ShowPage 235", max(10, parity.STEP_TIMEOUT_S))
        before = blocks(q)
        path.with_suffix(".before").write_text(before)
        monitor(q, image.parent)
        time.sleep(1)
        tap(750, 30)
        tap(200, 300)
        row = ROWS[category]
        if row >= 6:
            for _ in range(3):
                tap(750, 440, 1.5)
            time.sleep(2)
            row -= 3
        shot("list")
        y = 98 + 68 * row
        tap(200, y)
        shot("confirm")
        if frames["list"] == frames["confirm"]:
            raise AssertionError(f"{side} {category} did not open a confirmation")
        tap(210, 135)
        shot("cancel")
        if list(commands(guest(q, "cat /tmp/requests"))) or blocks(q) != before:
            raise AssertionError(f"{side} {category} changed settings on Back or Cancel")
        tap(200, y)
        # Stock repeats the destructive request on a queued second press.
        # Exercise the guard separately so parity uses one press per side.
        if duplicate:
            q.tap(560, 135)
        tap(560, 135, 4)
        shot("result")
        sent = list(commands(guest(q, "cat /tmp/requests")))
        q.vmf_send(114, 202, 0x4b, 10, 0, 0)
        time.sleep(1)
        shot("failed_reply")
        log = guest(q, "cat /tmp/requests")
        path.with_suffix(".log").write_text(log)
        requests = list(commands(log))
        # VMF pads two-byte replies to four bytes. PSS acknowledges each
        # write in order, then receives the injected status-10 reply.
        expected = [data[2:4] + "00" for key, data in requests if key == (140, 1)]
        replies = [line[8:12] for line in log.splitlines() if line.startswith("114 202 ")]
        if replies != expected + ["4b0a"] or requests != sent:
            raise AssertionError(f"{side} {category} unexpected replies or reset retry: {replies}")
        if duplicate:
            return frames, requests
        q.vmf_send(140, 5, 2)
        q.vmf_send(140, 200, 1, 0, 0)
        time.sleep(3)
        after = blocks(q)
        path.with_suffix(".after").write_text(after)
    with setup.tuner.Rcd330Qemu(hmi=hmi, pss_img=image, coding_file=coding) as q:
        start()
        q.vmf_send(140, 200, 2, 0, 0)
        time.sleep(1)
        q.vmf_send(140, 0, 114, 0x4b, 0, 0, 0, 20)
        time.sleep(2)
        q.press("SETUP")
        q.wait_serial("VPageManager::ShowPage 238", max(12, parity.STEP_TIMEOUT_S))
        time.sleep(3 * scale)
        shot("restart")
        # Sample the active marker at the same point as the first boot.
        path.with_suffix(".restart").write_text(blocks(q))
        tap(200, 165, 3)
        q.wait_serial("VPageManager::ShowPage 239", max(12, parity.STEP_TIMEOUT_S))
        time.sleep(2 * scale)
        shot("screen")
    return frames, requests


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class FactoryResetParity(unittest.TestCase):
    def check_category(self, category):
        OUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=OUT) as directory:
            frames, requests = {}, {}
            for side, hmi in (("stock", None), ("ours", str(setup.tuner.HMI))):
                image = pathlib.Path(directory) / (side + ".img")
                frames[side], requests[side] = capture(side, hmi, category, image)
            expected = {"radio": (143, 34), "media": (113, 4), "sound": (62, 0), "phone": (113, 7),
                        "system": (196, 4), "app": (140, 1), "all": (143, 34)}
            self.assertTrue(requests["stock"])
            self.assertEqual(requests["stock"][0][0], expected[category])
            if category == "all":
                self.assertIn((113, 7), [key for key, _ in requests["stock"]])
            self.assertEqual(requests["stock"], requests["ours"])
            setup.SystemSetupParity().compare_frames(frames["stock"], frames["ours"])
            for state in ("before", "after", "restart"):
                stock, ours = [saved_blocks(OUT / f"{side}_{category}.{state}") for side in ("stock", "ours")]
                self.assertEqual(stock, ours, f"{category} {state}")
                block = stock["HMI_SYSTEM_SETUP_PSS_NEWBLK.pss"]
                if state == "before":
                    expected_setup = bytearray(block)
                elif state == "after":
                    for key, payload in requests["stock"]:
                        if key == (140, 1) and payload.startswith("724b"):
                            expected_setup[:] = bytes.fromhex(payload)[7:]
                self.assertEqual(block, expected_setup, f"{category} {state} setup")

    def test_duplicate_media(self):
        OUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=OUT) as directory:
            _, requests = capture("duplicate", str(setup.tuner.HMI), "media",
                                  pathlib.Path(directory) / "media.img", duplicate=True)
        self.assertEqual(requests, [((113, 4), "00000000")])

    def test_categories(self):
        for category in ROWS:
            with self.subTest(category=category):
                self.check_category(category)
