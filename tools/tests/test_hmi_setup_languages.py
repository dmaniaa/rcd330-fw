"""Check language changes across suspended and newly opened pages."""
import os
import pathlib
import tempfile
import sys
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_system_setup as setup
import test_hmi_setup_resets as resets

sound, tuner, parity = setup.sound, setup.tuner, setup.parity
OUT = setup.OUT / "languages"


def capture(side, hmi):
    OUT.mkdir(parents=True, exist_ok=True)
    frames = {}
    mqb = sound.OUT.name == "mqb"
    with tuner.Rcd330Qemu(hmi=hmi) as q:
        try:
            q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
            time.sleep(parity.SETTLE_S)
            q.vip(parity.CLOCK)
            q.press("RADIO")
            time.sleep(2)
            q.vmf_send(0x72, 4, 0, 6, 0, 1, 0, 0)
            time.sleep(2)

            def step(name, action, page=None):
                mark = q.mark()
                action(q)
                if page:
                    q.wait_serial(rf"VPageManager::ShowPage {page}\b", 15, since=mark)
                time.sleep(2.5)
                key = f"{lang}_{name}"
                path = OUT / f"{side}_{key}.ppm"
                q.screendump_stable(path, interval=0.25, stable_frames=2)
                w, h, frames[key] = parity.read_ppm(path)
                parity.write_png(path.with_suffix(".png"), w, h, frames[key])

            for lang, y in (("chinese", 98), ("english", 165)):
                step("setup", lambda q: q.press("SETUP"), 238)
                step("selector", sound.tap(200, 300 if mqb else 235), 237)
                step("selected", sound.tap(200, y if mqb else y + 68))
                step("back", sound.back)
                q.press("RADIO")
                time.sleep(2)
                step("radio", tuner.tuner_resync)
                step("radio_setup", tuner.SCENARIO_SETUP[2][1], 250)
                step("sound", tuner.SCENARIO_SETUP[-1][1], 230)
                step("media", lambda q: q.press("MEDIA"), 82)
                step("phone", lambda q: q.press("PHONE"), 99)
            q.vmf_send(0x72, 4, 0, 6, 0, 2, 0, 0)
            time.sleep(2)
            lang = "international"
            step("setup", lambda q: q.press("SETUP"), 238)
            step("selector", sound.tap(200, 300 if mqb else 235), 237)
            for name, y in (("spanish", 165), ("portuguese", 235), ("russian", 300)):
                step(name, sound.tap(200, y if mqb else y + 68))
            step("back", sound.back)
            if mqb:
                step("scroll", sound.tap(750, 440))
            step("keyboards", sound.tap(200, 440), 233)
            step("add_spanish", sound.tap(200, 98))
            step("keep_russian", sound.tap(200, 235))
        finally:
            serial = q.serial_text()
            (OUT / f"{side}_serial.txt").write_text(serial)
    if serial.count("[HMI_START]HMI main start") != 1:
        raise AssertionError(f"{side} expected one HMI start")
    return frames


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class LanguageParity(unittest.TestCase):
    def test_friendly_name(self):
        default = b"VW Radio"
        write = (140, 1, bytes.fromhex("720b0000000028") + default.ljust(40, b"\0"))
        restore = (34, 62, bytes([len(default)]) + default)
        cases = (
            (0, b"Custom BT", [(34, 62, b"\x09Custom BT")]),
            (0, b"", [write, restore]),
            (3, b"", [write, restore]),
            (10, b"", []),
        )
        with tuner.Rcd330Qemu(hmi=str(tuner.HMI)) as q:
            q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
            time.sleep(parity.SETTLE_S)
            with tempfile.TemporaryDirectory() as directory:
                resets.monitor(q, pathlib.Path(directory))
            def check_request(request, expected):
                before = resets.guest(q, "cat /tmp/requests")
                q.vmf_send(*request)
                time.sleep(2)
                after = resets.guest(q, "cat /tmp/requests")
                self.assertTrue(after.startswith(before))
                packets = [(group, sub, bytes.fromhex(payload))
                           for (group, sub), payload in resets.commands("ready\n" + after[len(before):])
                           if (group, sub) == (34, 62) or ((group, sub) == (140, 1) and payload.startswith("720b"))]
                self.assertEqual(packets, expected, request)

            for status, name, expected in cases:
                check_request((0x72, 0xc9, 0x0b, status, 0, 0, 0, 0, 40, *name.ljust(40, b"\0")), expected)
            if sound.OUT.name == "mqb":
                check_request((0xa1, 0x0e, 0xa0, 0x1d, 0), [])
                mark = q.mark()
                check_request((0xa1, 0x0e, 0xa0, 0x1e, 0), [(140, 1, write[2][:7] + bytes(40))])
                self.assertIn("VDiagProxy::OnResponesToDIAG 160 30 0 1 1", q.serial_text()[mark:])

    def test_round_trip(self):
        stock = capture("stock", None)
        ours = capture("ours", str(tuner.HMI))
        for frames in (stock, ours):
            for lang, locale in (("chinese", "zh_CN"), ("english", "en_US")):
                self.assertEqual(tuner.tuner_language({"radio": frames[f"{lang}_radio"]}), locale)
            self.assertTrue(frames["international_keyboards"] != frames["international_add_spanish"],
                            "The Spanish keyboard must change state")
            self.assertTrue(frames["international_add_spanish"] == frames["international_keep_russian"],
                            "The active Russian keyboard must stay selected")
        for key in stock:
            with self.subTest(step=key):
                # A missing check mark fits inside the full-frame tolerance.
                if key in ("international_keyboards", "international_add_spanish", "international_keep_russian"):
                    for y in range(80, 252):
                        row = slice((y * parity.W + 40) * 3, (y * parity.W + 80) * 3)
                        self.assertEqual(stock[key][row], ours[key][row], f"Keyboard check marks at y={y}")
                match, count, _ = parity.compare(stock[key], ours[key], parity.build_mask([]))
                print(f"{key} {match / count:.3%}")
                self.assertGreaterEqual(match / count, parity.MIN_MATCH)
