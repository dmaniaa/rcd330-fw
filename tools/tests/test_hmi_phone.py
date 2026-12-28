"""Live 5624 Phone navigation, Bluetooth daemon, HFP replay, and pixel parity tests."""
import base64
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
import unittest

from tools.tests.media_fixture import make_sd_image, make_usb_image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/tests"))
from hmi_qemu import Rcd330Qemu  # noqa: E402
import test_hmi_parity as parity  # noqa: E402

HMI = ROOT / "build/hmi/hmi"
MQB = os.environ.get("RCD330_CODING_PROFILE", "").strip().lower() == "mqb"
PARITY_OUT = ROOT / "build/hmi/phone_parity" / ("mqb" if MQB else "pq")

# Verified stock IGDT touch centers (5624_vw scene graph).
XY_MAIN_SETUP = (742, 438)          # 0x63: Setup button (0x40101e8d)
XY_MAIN_DIAL = (66, 438)            # 0x63: Dial no. button (0x40101e39)
XY_MAIN_ACTIVE_HANGUP = (699, 304)  # 0x63: Active call right 3-btn hangup (0x40101f1b)
XY_SETUP_BLUETOOTH = (401, 166)     # 0x66: Bluetooth row (row 1 when no active call)
XY_BT_NAME = (401, 234)             # 0x5d: Name row -> speller 0xf5
XY_BT_PAIRED = (200, 302)           # 0x5d: Paired devices button -> 0x67
XY_BT_SEARCH = (590, 302)           # 0x5d: Search for devices button -> 0x07
XY_BACK = (749, 31)                 # Standard top-right back button
XY_INCOMING_ACCEPT = (247, 112)     # 0xb9: Accept button (0x401024c9)


def install_replay(qemu, temp):
    """Build and stage the test sender on the guest's writable /tmp."""
    cache = (HMI.parent / "cmake/CMakeCache.txt").read_text()
    sysroot = pathlib.Path(re.search(r"^RCD330_SYSROOT:[^=]+=(.+)$", cache, re.M)[1])
    sender = pathlib.Path(temp) / "hmi_vmf_replay"
    subprocess.run(
        ["zig", "cc", "-target", "arm-linux-gnueabi.2.13", "-mcpu=cortex_a9+neon",
         "-mfloat-abi=softfp", "-Os", "-s", "-o", str(sender),
         str(pathlib.Path(__file__).with_name("fixtures") / "hmi_vmf_replay.c"),
         "-Wl,--no-as-needed,--allow-shlib-undefined", str(sysroot / "opt/lib/libvmf_client.so"),
         str(sysroot / "lib/librt.so.1"), str(sysroot / "lib/libpthread.so.0")],
        check=True,
    )
    encoded = base64.b64encode(sender.read_bytes()).decode("ascii")
    rc, out = qemu.exec_guest(": >/tmp/hmi_vmf_replay.b64", timeout=30)
    if rc != 0:
        raise AssertionError(f"install_replay init failed (rc={rc}): {out!r}")
    for i in range(0, len(encoded), 512):
        chunk = encoded[i:i + 512]
        rc, out = qemu.exec_guest(f"printf %s {chunk} >>/tmp/hmi_vmf_replay.b64", timeout=30)
        if rc != 0:
            raise AssertionError(f"install_replay chunk {i} failed (rc={rc}): {out!r}")
    rc, out = qemu.exec_guest(
        "/bin/busybox base64 -d /tmp/hmi_vmf_replay.b64 >/tmp/hmi_vmf_replay"
        " && chmod +x /tmp/hmi_vmf_replay",
        timeout=30,
    )
    if rc != 0:
        raise AssertionError(f"install_replay decode failed (rc={rc}): {out!r}")


def replay_bt(qemu, sub, payload):
    mark = qemu.mark()
    args = " ".join(str(byte) for byte in (0x1f, sub, *payload))
    rc, out = qemu.exec_guest(f"LD_LIBRARY_PATH=/opt/lib /tmp/hmi_vmf_replay {args}", timeout=30)
    if rc != 0 or "VMF record sent" not in out:
        raise AssertionError(f"replay_bt failed (rc={rc}): {out!r}")
    return mark


def connect_phone(qemu, services):
    connect = bytearray(0x8c)
    connect[4] = connect[6] = services
    connect[8:14] = b"\x11\x04Test"
    replay_bt(qemu, 7, connect)


def hfp_record(state):
    record = bytearray(0xf8)
    if state:
        record[1] = state
        # Stock VBTProxy treats the number length field as NUL-terminated.
        record[2:13] = b"\x01\x00\x085550100\x00"
        record[0x24:0x26] = b"\x01\x01"
    return record


def popup_probe_region(qemu, temp):
    frame = pathlib.Path(temp) / "hfp.ppm"
    qemu.screendump_stable(frame)
    width, _, pixels = parity.read_ppm(frame)
    rows = []
    for y in range(45, 145):
        start = (y * width + 170) * 3
        rows.append(pixels[start:start + (630 - 170) * 3])
    return b"".join(rows)


def _phone_main_language(rgb):
    """Detect en_US vs zh_CN from the prompt line on Phone Main disconnected (0x63).

    Works on both PQ and MQB even when stock MQB boots to Anti-theft code (0xe8)
    before PHONE is pressed. Measured width at x=20..450, y=115..155: en_US ~370 px,
    zh_CN ~195 px.
    """
    xs = [x for y in range(115, 155) for x in range(20, 450)
          if min(rgb[(y * parity.W + x) * 3:(y * parity.W + x) * 3 + 3]) > parity.LANG_PROBE_INK]
    if not xs:
        return "unknown"
    return "en_US" if max(xs) - min(xs) > 260 else "zh_CN"


def _capture_phone_parity_side(hmi_path, side, out_dir, want_lang=None):
    """Boot stock or recreated HMI and capture 9 Phone/BT screens for pixel parity."""
    out_dir.mkdir(parents=True, exist_ok=True)
    for _ in range(1, 5):
        frames = {}
        lang = "unknown"
        serial = ""
        with Rcd330Qemu(hmi=hmi_path) as qemu, tempfile.TemporaryDirectory() as temp:
            try:
                qemu.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
                qemu.vip(parity.CLOCK)

                def grab(name, settle=2.0):
                    time.sleep(settle)
                    ppm = out_dir / f"{side}_{name}.ppm"
                    qemu.screendump_stable(ppm)
                    w, h, rgb = parity.read_ppm(ppm)
                    if (w, h) != (parity.W, parity.H):
                        raise AssertionError(f"{ppm}: {w}x{h}, expected {parity.W}x{parity.H}")
                    frames[name] = rgb

                mark = qemu.mark()
                qemu.press("PHONE")
                qemu.wait_serial(r"VPageManager::ShowPage 99\b", 20, since=mark)
                grab("01_phone_main_disc", 2.5)
                lang = _phone_main_language(frames["01_phone_main_disc"])
                serial = qemu.serial_text()
                if (
                    lang not in parity.KNOWN_LANGUAGES
                    or not parity.boot_order_ok(serial)
                    or (want_lang is not None and lang != want_lang)
                ):
                    continue

                mark = qemu.mark()
                qemu.tap(*XY_MAIN_SETUP)
                qemu.wait_serial(r"VPageManager::ShowPage 102\b", 20, since=mark)
                grab("02_phone_setup", 2.0)

                mark = qemu.mark()
                qemu.tap(*XY_SETUP_BLUETOOTH)
                qemu.wait_serial(r"VPageManager::ShowPage 93\b", 20, since=mark)
                grab("03_bt_setup", 2.0)

                mark = qemu.mark()
                qemu.tap(*XY_BT_NAME)
                qemu.wait_serial(r"VPageManager::ShowPage 245\b", 20, since=mark)
                grab("04_bt_name_speller", 2.0)

                qemu.tap(*XY_BACK)
                time.sleep(1.5)

                mark = qemu.mark()
                qemu.tap(*XY_BT_PAIRED)
                qemu.wait_serial(r"VPageManager::ShowPage 103\b", 20, since=mark)
                grab("05_paired_devices", 2.0)

                for _ in range(3):
                    qemu.tap(*XY_BACK)
                    time.sleep(1.2)

                install_replay(qemu, temp)
                qemu.vip(parity.CLOCK)
                connect_phone(qemu, 2)
                grab("06_phone_main_conn", 2.5)

                mark = qemu.mark()
                qemu.tap(*XY_MAIN_DIAL)
                qemu.wait_serial(r"VPageManager::ShowPage 6\b", 20, since=mark)
                grab("07_dialpad", 2.0)

                qemu.tap(*XY_BACK)
                time.sleep(1.5)

                qemu.vip(parity.CLOCK)
                replay_bt(qemu, 9, hfp_record(5))
                grab("08_incoming_call_main", 2.5)

                qemu.vip(parity.CLOCK)
                replay_bt(qemu, 9, hfp_record(1))
                grab("09_active_call", 2.5)
                return frames, lang
            finally:
                (out_dir / f"{side}_serial.txt").write_text(qemu.serial_text())
    raise parity.LanguageRace(f"{side} did not match boot order / language {want_lang} in 4 boots")


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class PhoneQemuTest(unittest.TestCase):
    def test_phone_key_setup_and_return_to_radio(self):
        with Rcd330Qemu(hmi=str(HMI)) as qemu, tempfile.TemporaryDirectory() as temp:
            qemu.wait_hmi_ready()
            mark = qemu.mark()
            qemu.press("PHONE")
            qemu.wait_serial(r"VPageManager::ShowPage 99\b", 15, since=mark)
            phone = pathlib.Path(temp) / "phone.ppm"
            qemu.screendump_stable(phone)

            mark = qemu.mark()
            qemu.tap(*XY_MAIN_SETUP)
            qemu.wait_serial(r"VPageManager::ShowPage 102\b", 15, since=mark)
            setup = pathlib.Path(temp) / "setup.ppm"
            qemu.screendump_stable(setup)
            self.assertNotEqual(phone.read_bytes(), setup.read_bytes())

            mark = qemu.mark()
            qemu.tap(*XY_SETUP_BLUETOOTH)
            qemu.wait_serial(r"VPageManager::ShowPage 93\b", 15, since=mark)
            qemu.wait_serial(r"BT TX 22:26 length=0\b", 15, since=mark)

            mark = qemu.mark()
            qemu.tap(*XY_BT_SEARCH)
            qemu.wait_serial(r"VPageManager::ShowPage 7\b", 15, since=mark)
            qemu.wait_serial(r"BT TX 22:03 length=0\b", 15, since=mark)

            mark = qemu.mark()
            qemu.press("RADIO")
            qemu.wait_serial(r"VPageManager::ShowPage 249\b|VTunerMainPage::ShowManualTuneBar", 15, since=mark)

    def test_retail_daemon_delivers_avrcp_metadata(self):
        with Rcd330Qemu(hmi=str(HMI)) as qemu:
            qemu.wait_hmi_ready()
            self.assertEqual(qemu.vip("BT CONNECT TestPhone 02:00:00:00:00:01"), "OK BT CONNECT")
            mark = qemu.mark()
            self.assertEqual(qemu.vip("BT A2DP TestTitle|TestArtist|TestAlbum"), "OK BT A2DP")
            qemu.wait_serial(r"BT RX 20:0b length=243\b", 15, since=mark)

    def test_incoming_call_answer_hangup_and_disconnect(self):
        with Rcd330Qemu(hmi=str(HMI)) as qemu, tempfile.TemporaryDirectory() as temp:
            qemu.wait_hmi_ready()
            install_replay(qemu, temp)
            connect_phone(qemu, 2)
            radio_region = popup_probe_region(qemu, temp)
            mark = replay_bt(qemu, 9, hfp_record(5))
            qemu.wait_serial(r"VPageManager::ShowPage 185\b", 15, since=mark)
            self.assertNotEqual(popup_probe_region(qemu, temp), radio_region)
            qemu.tap(*XY_INCOMING_ACCEPT)
            qemu.wait_serial(r"BT TX 22:0d length=0\b", 15, since=mark)

            mark = replay_bt(qemu, 9, hfp_record(1))
            qemu.wait_serial(r"InsertAudioMode TargetMode=9\b", 15, since=mark)
            self.assertEqual(popup_probe_region(qemu, temp), radio_region)
            qemu.press("PHONE")
            qemu.wait_serial(r"VPageManager::ShowPage 99\b", 15, since=mark)
            mark = qemu.mark()
            qemu.tap(*XY_MAIN_ACTIVE_HANGUP)
            qemu.wait_serial(r"BT TX 22:0c length=0\b", 15, since=mark)

            disconnect = bytearray(0x8c)
            disconnect[10] = 17
            mark = replay_bt(qemu, 8, disconnect)
            qemu.wait_serial(r"InsertAudioMode TargetMode=1\b", 15, since=mark)
            qemu.press("RADIO")
            qemu.wait_serial(r"VPageManager::ShowPage 249\b", 15, since=mark)

    def test_hfp_releases_media_audio_focus(self):
        with tempfile.TemporaryDirectory() as temp:
            sd = pathlib.Path(temp) / "sd.img"
            usb = pathlib.Path(temp) / "usb.img"
            make_sd_image(sd)
            make_usb_image(usb)
            with Rcd330Qemu(hmi=str(HMI), sd_img=sd, usb_img=usb) as qemu:
                qemu.wait_hmi_ready()
                qemu.wait_serial(r"MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=6\b", 60)
                mark = qemu.mark()
                qemu.press("MEDIA")
                qemu.wait_serial(r"VPageManager::ShowPage 82\b", 15, since=mark)
                time.sleep(2)
                if "InsertAudioMode TargetMode=5" not in qemu.serial_text()[mark:]:
                    qemu.press("MEDIA")
                qemu.wait_serial(r"InsertAudioMode TargetMode=5\b", 15, since=mark)
                qemu.wait_serial(r"Media playback active on device 1\b", 15, since=mark)
                install_replay(qemu, temp)
                connect_phone(qemu, 2)
                self._interrupt_media(qemu, 5)

                connect_phone(qemu, 0x0a)
                self.assertEqual(qemu.vip("BT A2DP ReplayTitle|ReplayArtist|ReplayAlbum"), "OK BT A2DP")
                mark = qemu.mark()
                qemu.tap(66, 438)
                time.sleep(1)
                qemu.tap(155, 366 if MQB else 305)
                qemu.wait_serial(r"InsertAudioMode TargetMode=8\b", 15, since=mark)
                self._interrupt_media(qemu, 8)

    def _interrupt_media(self, qemu, channel):
        mark = replay_bt(qemu, 9, hfp_record(5))
        qemu.wait_serial(r"VPageManager::ShowPage 185\b", 15, since=mark)
        mark = replay_bt(qemu, 9, hfp_record(1))
        qemu.wait_serial(r"InsertAudioMode TargetMode=9\b", 15, since=mark)
        if channel == 5:
            mark = qemu.mark()
            qemu.tap(66, 438)
            time.sleep(1)
            qemu.tap(155, 245 if MQB else 183)
            qemu.wait_serial(r"VPageManager::ShowPage 127\b", 15, since=mark)
            self.assertNotIn("InsertAudioMode TargetMode=7", qemu.serial_text()[mark:])
        mark = replay_bt(qemu, 9, hfp_record(0))
        qemu.wait_serial(rf"InsertAudioMode TargetMode={channel}\b", 15, since=mark)


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class PhoneParityQemuTest(unittest.TestCase):
    def test_phone_and_bt_screens_pixel_parity(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        try:
            ours, lang = _capture_phone_parity_side(str(HMI), "ours", PARITY_OUT)
            stock, _ = _capture_phone_parity_side(None, "stock", PARITY_OUT, want_lang=lang)
        except parity.LanguageRace as exc:
            self.skipTest(str(exc))
        mask = parity.build_mask([])
        failures = []
        for name in sorted(stock):
            matching, compared, diff = parity.compare(stock[name], ours[name], mask)
            ratio = matching / compared
            if ratio < parity.MIN_MATCH:
                parity.write_png(PARITY_OUT / f"diff_{name}.png", parity.W, parity.H, diff)
                failures.append(f"{name}: {ratio * 100:.2f}% ({matching}/{compared})")
        self.assertFalse(failures, "Phone/BT pixel parity below 99.5%: " + "; ".join(failures))
