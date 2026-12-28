"""Compare System Setup routes on disposable dual-QEMU boots."""
import json
import os
import re
import pathlib
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_sound as sound
import rcd330_coding

tuner, parity = sound.tuner, sound.parity
RUN = os.getenv("HMI_SETUP_RUN", "final")
if not re.fullmatch(r"[a-zA-Z0-9_-]+", RUN):
    raise ValueError("Invalid HMI_SETUP_RUN")
OUT = sound.OUT.parent.parent / "system_setup" / sound.OUT.name / RUN


# Stock 0x4b reply with 20 data bytes, English and touch feedback off.
SETUP_REPLY = bytes.fromhex("4b0000000000140000000100010100000000010000000100000000")


def messages(serial, backlight=False):
    """Keep ordered setup writes, their acknowledgments and VIP screen commands."""
    # Console output from other processes can split a receiver header and its data.
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (140|114|143), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if ((group == 140 and sub == 1 and payload[:2] in (b"\x72\x4b", b"\x72\x56", b"\x72\x60"))
                or (group == 114 and sub == 202 and payload[:1] in (b"\x4b", b"\x56", b"\x60"))
                or (group == 143 and sub == 34 and payload[:1] == b"\x50")
                or (backlight and group == 143 and sub == 39 and payload[:1] in (b"\x04", b"\x05"))
                or (backlight and group == 143 and sub == 31 and payload[:1] == b"\x15")
                or (group == 143 and sub == 39 and payload[:1] in (b"\x07", b"\x14"))):
            yield ("rx" if group == 114 else "tx", group, sub, payload.hex())


def check_saved_blocks(output):
    blocks = [bytes.fromhex(line) for line in output.splitlines() if line.strip()]
    if len(blocks) != 4 or blocks[0] != blocks[1] or blocks[2] != blocks[3]:
        raise AssertionError(f"Missing or different PSS mirrors: {output}")
    for block, length in zip(blocks[::2], (20, 3)):
        if (len(block) != length + 8 or int.from_bytes(block[2:4], "big") != length or
                int.from_bytes(block[:2], "big") != rcd330_coding.crc16_ccitt_false(block[8:])):
            raise AssertionError(f"Invalid PSS block: {block.hex()}")
    if blocks[0][10] != 1 or blocks[0][12] != 4 or blocks[2][8:] != bytes((1, 1, 0)):
        raise AssertionError(f"Incorrect tone, language or keyboard flags: {output}")


def capture(hmi, side, language=None, settings=False, route="", pss_img=None):
    OUT.mkdir(parents=True, exist_ok=True)
    for attempt in range(parity.STOCK_ATTEMPTS):
        frames, traffic = {}, {}
        coding = None
        if pss_img:
            coding = pss_img.with_suffix(".json")
            config = {"platform": sound.OUT.name.upper(), "language": "en_US"}
            coding.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))
        with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding) as q:
            try:
                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
                except AssertionError:
                    if attempt + 1 == parity.STOCK_ATTEMPTS:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def step(name, action, delay=2.5):
                    mark = q.mark()
                    action(q)
                    page = {"setup": 238, "screen": 239, "language": 237, "units": 241,
                            "info": 240, "copyright": 234, "factory": 235, "time": 242, "blocked": 12, "keyboards": 233}.get(name)
                    if page:
                        q.wait_serial(rf"VPageManager::ShowPage {page}(?![0-9])", max(15, parity.STEP_TIMEOUT_S), since=mark)
                    if name in ("setup", "screen"):
                        delay = 6
                    if route == "_wake":
                        # Wait for the delayed refresh before attributing the next command.
                        count = {"enabled": 2, "wake": 3, "next": 2, "disable": 2}.get(name)
                        if count:
                            pattern = r"@VMF_TEST_RCV: data is 4  0  0  0  "
                            q.wait_serial(r"[\s\S]*?".join([pattern] * count), max(9, parity.STEP_TIMEOUT_S // 2), since=mark)
                        elif name == "off":
                            q.wait_serial(r"@VMF_TEST_RCV: data is 5  0  0  0  ", max(30, parity.STEP_TIMEOUT_S), since=mark)
                            delay = 1
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    q.screendump_stable(path, interval=0.25, stable_frames=2)
                    w, h, pixels = parity.read_ppm(path)
                    if name in ("setup", "screen", "sound", "back", "sound_back", "keyboard", "close_keyboard",
                                "bluetooth", "bluetooth_back", "copyright_down", "copyright_up", "copyright_back",
                                "info", "info_back", "factory", "confirm", "cancel", "reconfirm", "reset_radio"):
                        previous = next(reversed(frames.values()))
                        deadline = time.monotonic() + max(10, parity.STEP_TIMEOUT_S)
                        while pixels == previous and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=0.5, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    log = q.serial_text()[mark:]
                    if page and f"VPageManager::ShowPage {page}" not in log:
                        raise AssertionError(f"{side} did not reach {name}")
                    traffic[name] = list(messages(log, route == "_wake"))
                    return log

                if pss_img:
                    q.vmf_send(0x8c, 200, 2, 0, 0)
                    time.sleep(1)
                    q.vmf_send(0x8c, 0, 0x72, 0x4b, 0, 0, 0, 20)
                    q.vmf_send(0x8c, 0, 0x72, 0x56, 0, 0, 0, 3)
                    time.sleep(2)
                if pss_img or route in ("_wake", "_main", "_lower", "_knob"):
                    # Independent images can boot on different bands after a restart.
                    q.press("RADIO")
                    time.sleep(2)
                    tuner.tuner_resync(q)
                    time.sleep(1)
                    # Match the FM1 status on both boots, including frequency and preset.
                    step("radio", lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32]*8), 0, 0xff, 1, 0))
                else:
                    step("radio", lambda q: q.press("RADIO"))
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue
                if pss_img:
                    if "persistent /pss1 + /pss2 backed" not in q.serial_text():
                        raise AssertionError("Guest did not mount disposable PSS storage")
                    if sound.OUT.name == "mqb":
                        # Set identical time and unit visibility before selecting rows.
                        q.vmf_send(0xa1, 0x0f, *([0] * 20 + [1, 0, 0, 1]))
                        time.sleep(1)
                    step("setup", lambda q: q.press("SETUP"))
                    step("screen", sound.tap(200, 165))
                    if route == "_save":
                        step("tone", sound.tap(180, 235))
                    step("back", sound.back)
                    mqb = sound.OUT.name == "mqb"
                    step("language", sound.tap(200, 300 if mqb else 235))
                    if route == "_save":
                        step("spanish", sound.tap(200, 165 if mqb else 235))
                    step("language_back", sound.back)
                    if mqb:
                        step("scroll", sound.tap(750, 440))
                    step("keyboards", sound.tap(200, 440))
                    if route == "_save":
                        step("portuguese", sound.tap(200, 165))
                        # PSS commits deferred blocks on WS_RUNNING -> WS_IDLE
                        # (0x9a78, 0xa480, 0xb97c). sync alone cannot drain its cache.
                        q.vmf_send(0x8c, 5, 2)
                        q.vmf_send(0x8c, 200, 1, 0, 0)
                        time.sleep(3)
                    rc, output = q.exec_guest("""sync; for f in /pss[12]/HMI_SYSTEM_SETUP_PSS_NEWBLK.pss /pss[12]/TM_PSS_SYSTEM_ADDSPELLER_LAN_LIST_PSS_BLK.pss; do
                        /bin/busybox hexdump -v -e '1/1 "%02x"' "$f" || exit 1
                        echo
                    done""")
                    (OUT / f"{side}_blocks.txt").write_text(output)
                    if rc:
                        raise RuntimeError(output)
                    check_saved_blocks(output)
                    return frames
                if route == "_language":
                    mqb = sound.OUT.name == "mqb"
                    q.vmf_send(0x72, 4, 0, 6, 0, 1, 0, 0)
                    time.sleep(2)
                    step("setup", lambda q: q.press("SETUP"))
                    step("language", sound.tap(200, 300 if mqb else 235))
                    step("chinese", sound.tap(200, 98 if mqb else 165))
                    step("english", sound.tap(200, 165 if mqb else 235))
                    step("back", sound.back)
                    return frames
                if route == "_clock":
                    q.vmf_send(0x70, 1, 15, 2, 1)
                    q.vmf_send(0x70, 1, 10, 0x48, 1, 5)
                    time.sleep(2)
                    step("setup", lambda q: q.press("SETUP"))
                    step("time", sound.tap(200, 235))
                    step("blocked", sound.tap(550, 160))
                    step("dismiss", sound.tap(560, 90))
                    step("back", sound.back)
                    return frames
                if route == "_units":
                    step("setup", lambda q: q.press("SETUP"))
                    for name, pos in (("scroll", (750, 440)), ("scroll2", (750, 440)),
                                      ("units", (200, 440)), ("distance", (540, 99)),
                                      ("kilometres", (560, 88))):
                        step(name, sound.tap(*pos))
                    return frames
                if route == "_knob":
                    step("setup", lambda q: q.press("SETUP"))
                    step("first", lambda q: q.knob(1))
                    # The disabled unmount row does not take focus.
                    steps = 11 if sound.OUT.name == "mqb" else 9
                    def rotate(q):
                        for _ in range(steps):
                            q.knob(1)
                            time.sleep(0.55)
                    step("last", rotate)
                    step("copyright", lambda q: q.press("TUNE_OK"))
                    step("copyright_back", sound.back)
                    return frames
                if route == "_main":
                    q.vmf_send(0x72, 0xc9, *SETUP_REPLY)
                    q.vmf_send(0x72, 0xc9, 0x60, 0, 0, 0, 0, 0, 1, 1)
                    time.sleep(2)
                    step("setup", lambda q: q.press("SETUP"))
                    step("sound", sound.tap(200, 98))
                    step("sound_back", sound.back)
                    import test_hmi_setup_resets as resets
                    with tempfile.TemporaryDirectory(dir=OUT) as directory:
                        resets.monitor(q, pathlib.Path(directory))
                    y = 370 if sound.OUT.name == "mqb" else 300
                    seen = 1
                    for action in ("disable_server", "enable_server"):
                        step(action, sound.tap(200, y))
                        lines = resets.guest(q, "cat /tmp/requests").splitlines()
                        traffic[action] = [line.rstrip() for line in lines[seen:] if
                                           line.startswith(("196 4 ", "196 5 ", "196 8 ", "140 1 7260", "114 202 60"))]
                        seen = len(lines)
                    step("keyboard", sound.tap(540, y + 68))
                    step("close_keyboard", sound.tap(540, y + 68))
                if route in ("_lower", "_main"):
                    if route == "_lower":
                        rc, output = q.exec_guest("/opt/tools/vmf_rcv 143 >/dev/console 2>&1 &")
                        if rc:
                            raise RuntimeError(output)
                        step("setup", lambda q: q.press("SETUP"))
                    def scroll(q):
                        for _ in range(7 if sound.OUT.name == "mqb" else 5):
                            q.tap(750, 440)
                            time.sleep(1.5)
                    step("bottom", scroll)
                    if route == "_main":
                        step("no_device", sound.tap(550, 235))
                        step("bluetooth", sound.tap(200, 165))
                        step("bluetooth_back", sound.back)
                        return frames, traffic
                    for name, pos in (("info", (200, 370)), ("info_back", (750, 30)),
                                      ("copyright", (200, 440)), ("copyright_down", (750, 440)),
                                      ("copyright_up", (750, 95)), ("copyright_top", (750, 95)),
                                      ("copyright_back", (750, 30)),
                                      ("factory", (200, 300)), ("confirm", (200, 300)),
                                      ("cancel", (210, 135)), ("reconfirm", (200, 300)),
                                      ("reset_radio", (560, 135))):
                        step(name, sound.tap(*pos))
                    if (frames["copyright_down"] == frames["copyright"] or
                            frames["copyright_top"] != frames["copyright_up"]):
                        raise AssertionError(f"{side} copyright scroll or upper limit failed")
                    # The receiver pads a three-byte radio command to four bytes.
                    resets = [(name, msg[3][:6]) for name, events in traffic.items()
                              for msg in events if msg[1:3] == (143, 34)]
                    if resets != [("reset_radio", "500000")]:
                        raise AssertionError(f"{side} unexpected radio reset commands {resets}")
                    return frames
                if settings or route == "_wake":
                    # MQB boots with no setup block. Replay the same successful
                    # 20-byte stock read on both guests before testing edits.
                    q.vmf_send(0x72, 0xc9, *SETUP_REPLY)
                    time.sleep(2)
                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 140 114 143 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    time.sleep(1)
                    step("setup", lambda q: q.press("SETUP"))
                    step("screen", sound.tap(200, 165))
                    if route == "_wake":
                        step("enabled", sound.tap(200, 98))
                        step("off", lambda q: None)
                        step("wake", sound.tap(180, 235))
                        step("next", sound.tap(180, 235))
                        step("disable", sound.tap(200, 98))
                        step("back", sound.back)
                        return frames, traffic
                    for name, pos in (("brightness", (540, 165)), ("darkest", (500, 440)),
                                      ("reopen", (540, 165)), ("brightest", (500, 98)),
                                      ("tone", (180, 235)), ("restore_tone", (180, 235)),
                                      ("clock", (180, 300)), ("restore_clock", (180, 300)),
                                      ("back", (750, 30))):
                        step(name, sound.tap(*pos))
                    step("language", sound.tap(200, 300 if sound.OUT.name == "mqb" else 235))
                    step("language_back", sound.back)
                    return frames, traffic
                for source in ("radio", "media", "phone"):
                    if source != "radio":
                        step(source, lambda q: q.press(source.upper()))
                    log = step(source + "_setup", lambda q: q.press("SETUP"))
                    if "VPageManager::ShowPage 238" not in log:
                        raise AssertionError(f"{side} SETUP from {source} did not open page 238")
                    step(source + "_repeat", lambda q: q.press("SETUP"))
                    step(source + "_back", sound.back)
                step("hold", lambda q: q.press("SETUP", hold_s=2))
                step("rotate", lambda q: q.knob(1))
                step("select", lambda q: q.press("TUNE_OK"))
                step("return", sound.back)
                return frames
            finally:
                (OUT / f"{side}_{attempt}_vmf.json").write_text(json.dumps(traffic, indent=2))
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


class SetupEvidence(unittest.TestCase):
    def test_persistent_mirrors(self):
        setup = "43240014000004000000010104010100000000000000000000000000"
        keyboard = "c89d000300000400010100"
        check_saved_blocks("\n".join((setup, setup, keyboard, keyboard)))
        for bad in (setup[:-2], "0000" + setup[4:], setup[:4] + "0013" + setup[8:]):
            with self.assertRaises(AssertionError):
                check_saved_blocks("\n".join((bad, bad, keyboard, keyboard)))
        with self.assertRaises(AssertionError):
            check_saved_blocks("\n".join((setup, setup, keyboard, keyboard[:-2] + "01")))

    def test_interleaved_feedback(self):
        serial = ("@VMF_TEST_RCV: group id is 143, message id is 31.\n"
                  " ==== HMI ==== INFO: unrelated message\n"
                  "@VMF_TEST_RCV: data is 21  0  0  0  82  \n"
                  "@VMF_TEST_RCV: group id is 143, message id is 39.\n"
                  "@VMF_TEST_RCV: data is 4  0  0  0  \n")
        self.assertEqual(list(messages(serial, True)),
                         [("tx", 143, 31, "1500000052"), ("tx", 143, 39, "04000000")])


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class SystemSetupParity(unittest.TestCase):
    def test_routes(self):
        self.compare_route("")

    def test_knob_limits(self):
        self.compare_route("_knob")

    def test_main_actions(self):
        stock, expected = capture(None, "stock_main", route="_main")
        ours, actual = capture(str(tuner.HMI), "ours_main", tuner.tuner_language(stock), route="_main")
        self.compare_frames(stock, ours)
        for action, sub in (("disable_server", 5), ("enable_server", 4)):
            commands = [f"196 {sub} 00000000"]
            if sub == 4:
                commands.append("196 8 00000000")
            commands.extend([f"140 1 72600000000001{5-sub:02x}", "114 202 60000000"])
            self.assertEqual(commands, expected[action])
            self.assertEqual(expected[action], actual[action])

    def test_information_and_factory(self):
        self.compare_route("_lower")

    @unittest.skipUnless(sound.OUT.name == "mqb", "PQ hides Time and date")
    def test_clock(self):
        self.compare_route("_clock")

    def test_restart(self):
        OUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=OUT) as directory:
            for route in ("_save", "_restore"):
                frames = {}
                for side, hmi in (("stock", None), ("ours", str(tuner.HMI))):
                    image = pathlib.Path(directory) / (side + ".img")
                    frames[side] = capture(hmi, side + route, route=route, pss_img=image)
                self.compare_frames(frames["stock"], frames["ours"])

    def test_language(self):
        self.compare_route("_language")

    @unittest.skipUnless(sound.OUT.name == "mqb", "PQ hides Units")
    def test_units(self):
        self.compare_route("_units")

    def compare_route(self, suffix):
        stock = capture(None, "stock" + suffix, route=suffix)
        ours = capture(str(tuner.HMI), "ours" + suffix, tuner.tuner_language(stock), route=suffix)
        self.compare_frames(stock, ours)

    def compare_frames(self, stock, ours):
        for name in stock:
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                print(f"{name} {match / count:.3%}")
                self.assertGreaterEqual(match / count, parity.MIN_MATCH)

    def test_display_off(self):
        stock, expected = capture(None, "stock_wake", route="_wake")
        ours, actual = capture(str(tuner.HMI), "ours_wake", tuner.tuner_language(stock), route="_wake")
        self.compare_frames(stock, ours)
        self.assertIn(("tx", 143, 39, "05000000"), expected["off"])
        self.assertFalse(any(m[1] == 140 for m in expected["wake"]))
        self.assertTrue(any(m[1] == 140 for m in expected["next"]))
        self.assertTrue(any(m[3].startswith("15") for m in expected["disable"]))
        self.compare_messages(expected, actual)

    def test_settings(self):
        stock, expected = capture(None, "stock_settings", settings=True)
        ours, actual = capture(str(tuner.HMI), "ours_settings", tuner.tuner_language(stock), settings=True)
        self.compare_frames(stock, ours)
        self.compare_messages(expected, actual)
        self.assertIn(("tx", 143, 39, "07040000"), expected["darkest"])
        self.assertTrue(any(msg[1] == 140 for msg in expected["tone"]))

    def compare_messages(self, expected, actual):
        for name in expected:
            with self.subTest(messages=name):
                # PSS acknowledgments can arrive before or after a VIP request.
                for direction in ("tx", "rx"):
                    self.assertEqual([m for m in expected[name] if m[0] == direction],
                                     [m for m in actual[name] if m[0] == direction])
