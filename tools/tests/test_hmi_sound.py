"""Sound page and audio command parity on the dual-QEMU headunit."""
import os
import pathlib
import re
import sys
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_tuner as tuner
import test_hmi_media as media

parity = tuner.parity
OUT = tuner.OUT_DIR.parent / "sound" / os.getenv("RCD330_CODING_PROFILE", "pq")


def tap(x, y):
    return lambda q: q.tap(x, y)


back = tap(750, 30)
STEPS = [
    ("radio", lambda q: q.press("RADIO")),
    *tuner.SCENARIO_SETUP[1:3], tuner.SCENARIO_SETUP[-1],
    ("volume", tap(200, 99)), ("max_on", tap(200, 99)), ("increase", tap(738, 160)),
    ("collapse", tap(200, 99)), ("gala", tap(200, 165)), ("volume_back", back),
    ("balance", tap(200, 166)), ("right", tap(730, 270)), ("centre", tap(630, 270)),
    # Keep the first move clear of the 150 ms guest centre latch. Each
    # delivered move is observable on VMF, including repeated values.
    ("drag", lambda q: q.drag(230, 272, 310, 190, steps=2, hold_s=1.2, step_delay_s=0.5)),
    ("balance_back", back),
    ("tmb", tap(200, 235)), ("bass", tap(220, 115)), ("middle", tap(468, 420)),
    ("treble", lambda q: q.drag(580, 270, 580, 190, steps=2, hold_s=0.3, step_delay_s=0.3)), ("reset", tap(670, 30)),
    ("tone_back", back), ("sound_back", back), ("radio_back", back),
    ("volume_status", lambda q: q.vmf_send(0x3f, 1, 0, 12, 12, 12, 12, 12)),
    # Inject one VIP volume detent at VPowerProxy (0x5bab4). ENC VOL alone
    # does not reach the HMI in the headless dual-QEMU scenario.
    ("popup", lambda q: q.vmf_send(0x74, 1, 0x8c, 0x15, 1)),
    ("dismiss", None), ("media", lambda q: q.press("MEDIA")),
    ("media_setup", media._tap("setup")), ("media_sound", tap(200, 99)), ("media_back", back),
    # ROW region 2 hides GEQ on both platforms. Replay the region 1 read
    # reply before re-entering Sound so the preset list is constructed.
    ("eq_region", lambda q: q.vmf_send(0x72, 4, 0, 6, 0, 1, 0, 0)),
    ("eq_sound", tap(200, 99)), ("eq_open", tap(580, 235)),
    ("eq_preset", tap(580, 165)), ("eq_reopen", tap(580, 235)),
    ("eq_custom", tap(580, 98)), ("eq_back", back),
]


def commands(serial):
    return [(int(group), int(sub), bytes(map(int, data.split())))
            for group, sub, data in re.findall(
                r"@VMF_TEST_RCV: group id is (60|62), message id is (\d+)\.\s*"
                r"@VMF_TEST_RCV: data is ([\d ]+)", serial)]


def capture(hmi, side, language=None):
    for attempt in range(parity.STOCK_ATTEMPTS):
        result = capture_once(hmi, side, language)
        if result is not None:
            return result
        print(f"{side} boot {attempt + 1} did not reach matching tuner setup")
    raise AssertionError(f"{side} failed to reach tuner setup in the requested language")


def capture_once(hmi, side, language):
    OUT.mkdir(parents=True, exist_ok=True)
    frames = {}
    with tuner.Rcd330Qemu(hmi=hmi) as q:
        try:
            q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
            time.sleep(parity.SETTLE_S)
            q.vip(parity.CLOCK)
            rc, output = q.exec_guest("/opt/tools/vmf_rcv 60 61 62 63 >/dev/console 2>&1 &")
            if rc:
                raise RuntimeError(output)
            time.sleep(1)
            for name, action in STEPS:
                if action:
                    action(q)
                time.sleep(0.35 if name == "popup" else 4 if name == "dismiss" else 2.5)
                path = OUT / f"{side}_{name}.ppm"
                if name == "popup":
                    q.screendump(path)
                else:
                    q.screendump_stable(path, interval=0.25, stable_frames=2)
                w, h, frames[name] = parity.read_ppm(path)
                parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                if name == "open_setup":
                    # Stock can restore a different boot page after RADIO.
                    # Never replay Sound touches against an unrelated screen.
                    if "VPageManager::ShowPage 250" not in q.serial_text():
                        return None
                    if language and tuner.tuner_language(frames) != language:
                        return None
        finally:
            serial = q.serial_text()
            (OUT / f"{side}_serial.txt").write_text(serial)
    return frames, commands(serial)


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class SoundParity(unittest.TestCase):
    def test_sound(self):
        ours, actual = capture(str(tuner.HMI), "ours")
        stock, expected = capture(None, "stock", tuner.tuner_language(ours))
        with self.subTest(step="custom GEQ command"):
            self.assertIn((0x3e, 0, bytes((0x0d, 0x3f, 5, 0))), expected)
        self.assertTrue(any(group == 0x3c for group, _, _ in expected))
        for side, frames in (("stock", stock), ("ours", ours)):
            with self.subTest(side=side):
                serial = (OUT / f"{side}_serial.txt").read_text()
                for screen in (230, 254, 246, 247, 222):
                    self.assertRegex(serial, rf"VPageManager::ShowPage {screen}\b")
                self.assertGreaterEqual(serial.count("VPageManager::ShowPage 230"), 3)
                bar = slice((31 * 800 + 190) * 3, (31 * 800 + 550) * 3)
                self.assertNotEqual(frames["volume_status"][bar], frames["popup"][bar])
                self.assertEqual(frames["volume_status"][bar], frames["dismiss"][bar])
        for name in stock:
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                print(f"{name} {match / count:.3%}")
                self.assertGreaterEqual(match / count, parity.MIN_MATCH)
        self.assertEqual(expected, actual)
