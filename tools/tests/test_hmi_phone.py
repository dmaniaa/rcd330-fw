"""Live 5624 Phone navigation, Bluetooth daemon and HFP replay tests."""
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
from hmi_qemu import Rcd330Qemu  # noqa: E402
from tools.tests.test_hmi_parity import read_ppm

HMI = ROOT / "build/hmi/hmi"
MQB = os.environ.get("RCD330_CODING_PROFILE", "").strip().lower() == "mqb"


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
    encoded = base64.b64encode(sender.read_bytes())
    mark = qemu.mark()
    qemu.send_serial(b"\n: >/tmp/hmi_vmf_replay.b64\n")
    for i in range(0, len(encoded), 192):
        chunk = encoded[i:i + 192]
        qemu.send_serial(b"printf %s " + chunk + b" >>/tmp/hmi_vmf_replay.b64\n")
        # Acknowledge each block before filling the emulated UART again.
        sentinel = f"replay-block-{i}".encode()
        qemu.send_serial(b"printf '\\n%s\\n' " + sentinel + b"\n")
        qemu.wait_serial(r"\n" + sentinel.decode() + r"\r?\n", 5, since=mark)
        mark = qemu.mark()
    qemu.send_serial(
        b"/bin/busybox base64 -d /tmp/hmi_vmf_replay.b64 >/tmp/hmi_vmf_replay"
        b" && chmod +x /tmp/hmi_vmf_replay && printf '\\nreplay-ready\\n'\n"
    )
    qemu.wait_serial(r"\nreplay-ready\r?\n", 10, since=mark)


def replay_bt(qemu, sub, payload):
    mark = qemu.mark()
    args = " ".join(str(byte) for byte in (0x1f, sub, *payload))
    qemu.send_serial(f"LD_LIBRARY_PATH=/opt/lib /tmp/hmi_vmf_replay {args}\n".encode())
    qemu.wait_serial(r"VMF record sent\b", 15, since=mark)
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
        record[2:12] = b"\x01\x00\x075550100"
        record[0x24:0x26] = b"\x01\x01"
    return record


def panel_background(qemu, temp):
    frame = pathlib.Path(temp) / "hfp.ppm"
    qemu.screendump_stable(frame)
    width, _, pixels = read_ppm(frame)
    pos = (135 * width + 140) * 3
    return pixels[pos:pos + 3]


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
            qemu.tap(680, 420)
            qemu.wait_serial(r"VPageManager::ShowPage 102\b", 15, since=mark)
            setup = pathlib.Path(temp) / "setup.ppm"
            qemu.screendump_stable(setup)
            self.assertNotEqual(phone.read_bytes(), setup.read_bytes())

            mark = qemu.mark()
            qemu.tap(120, 132)
            qemu.wait_serial(r"VPageManager::ShowPage 93\b", 15, since=mark)
            qemu.wait_serial(r"BT TX 22:26 length=0\b", 15, since=mark)

            mark = qemu.mark()
            qemu.tap(120, 200)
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
            radio_pixel = panel_background(qemu, temp)
            mark = replay_bt(qemu, 9, hfp_record(5))
            qemu.wait_serial(r"VPageManager::ShowPage 185\b", 15, since=mark)
            self.assertNotEqual(panel_background(qemu, temp), radio_pixel)
            qemu.tap(250, 294)
            qemu.wait_serial(r"BT TX 22:0d length=0\b", 15, since=mark)

            mark = replay_bt(qemu, 9, hfp_record(1))
            qemu.wait_serial(r"InsertAudioMode TargetMode=9\b", 15, since=mark)
            self.assertEqual(panel_background(qemu, temp), radio_pixel)
            qemu.press("PHONE")
            qemu.wait_serial(r"VPageManager::ShowPage 99\b", 15, since=mark)
            mark = qemu.mark()
            qemu.tap(120, 262)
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
                install_replay(qemu, temp)
                qemu.wait_serial(r"MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=6\b", 60)
                mark = qemu.mark()
                qemu.press("MEDIA")
                qemu.wait_serial(r"VPageManager::ShowPage 82\b", 15, since=mark)
                if "InsertAudioMode TargetMode=5" not in qemu.serial_text()[mark:]:
                    qemu.press("MEDIA")
                qemu.wait_serial(r"InsertAudioMode TargetMode=5\b", 15, since=mark)
                qemu.wait_serial(r"Media playback active on device 1\b", 15, since=mark)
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
