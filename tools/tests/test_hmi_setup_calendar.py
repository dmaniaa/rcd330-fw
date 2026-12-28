"""Calendar and unit editor parity on the MQB profile."""
import json
import os
import pathlib
import re
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_system_setup as setup

parity, tuner = setup.parity, setup.tuner
OUT = setup.OUT / "editors"


def capture(hmi, side, units=False, image=None, reply=None):
    OUT.mkdir(parents=True, exist_ok=True)
    results = {}
    coding = None
    if image:
        coding = image.with_suffix(".json")
        config = {"platform": "MQB", "language": "en_US"}
        coding.write_text(json.dumps(setup.rcd330_coding.normalize_coding_config(config, "5624_vw")))
    with tuner.Rcd330Qemu(hmi=hmi, pss_img=image, coding_file=coding) as q:
        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
        time.sleep(parity.SETTLE_S)
        q.vip(parity.CLOCK)
        # Apply the same MQB time and unit coding before the first Setup frame.
        q.vmf_send(0xa1, 0x0f, *([0] * 20 + [1, 0, 0, 1]))
        time.sleep(1)
        rc, output = q.exec_guest("/opt/tools/vmf_rcv 143 >/dev/console 2>&1 &")
        if rc:
            raise RuntimeError(output)
        if image and "persistent /pss1 + /pss2 backed" not in q.serial_text():
            raise AssertionError("Guest did not mount disposable PSS storage")
        if reply is None:
            q.vmf_send(0x70, 1, 15, 2, 1)
        for payload in ((10, 0x48, 2, 0), (10, 0x47, 2, 0),
                        (10, 0x45, 2, 0), (13, 7, 232, 2, 29), (14, 11, 59)):
            q.vmf_send(0x70, 1, *payload)
        time.sleep(2)

        def step(name, x, y):
            mark = q.mark()
            if name == "vehicle":
                q.vmf_send(0x70, 1, 15, *reply)
            elif x:
                q.tap(x, y)
            else:
                q.press("SETUP")
            page = {"setup": 238, "calendar": 242, "time": 243, "date": 231, "units": 241}.get(name)
            if page:
                q.wait_serial(rf"VPageManager::ShowPage {page}\b", 15, since=mark)
            if name in ("hour", "minute", "meridiem", "year", "month", "day", "select",
                        "date_select") or name.endswith("_change"):
                q.wait_serial(r"@VMF_TEST_RCV: group id is 143, message id is 36\.", 15, since=mark)
            time.sleep(3.5 if not page else 2.5)
            route = "units" if units else "calendar"
            tag = "before_reply" if reply is not None and name == "calendar" and "vehicle" not in results else name
            path = OUT / f"{side}_{route}_{tag}.ppm"
            q.screendump_stable(path, interval=0.7, stable_frames=3)
            w, h, frame = parity.read_ppm(path)
            parity.write_png(path.with_suffix(".png"), w, h, frame)
            log = q.serial_text()[mark:]
            path.with_suffix(".txt").write_text(log)
            commands = re.findall(r"@VMF_TEST_RCV: group id is 143, message id is 36\.\s*"
                                  r"@VMF_TEST_RCV: data is ([\d ]+)", log)
            commands = [bytes(map(int, command.split())).hex() for command in commands]
            results[name] = frame, commands
            print(side, name, commands)

        step("setup", 0, 0)
        if units:
            step("scroll", 750, 440)
            step("scroll2", 750, 440)
            step("units", 200, 440)
            for i, (name, choice) in enumerate((("distance", 1), ("speed", 2),
                                               ("temperature", 3), ("volume", 4),
                                               ("consumption", 1), ("pressure", 4))):
                step(name, 540, 98 + 68*i)
                step(name + "_change", 560, 98 + 68*choice)
            step("units_back", 750, 30)
            return results
        step("calendar", 200, 235)
        if image:
            if reply is None:
                step("format", 550, 160)
                step("select", 560, 225)
                step("date_format", 550, 300)
                step("date_select", 560, 365)
                step("back", 750, 30)
                q.vmf_send(0x8c, 5, 2)
                q.vmf_send(0x8c, 200, 1, 0, 0)
                time.sleep(3)
                rc, output = q.exec_guest("sync")
                if rc:
                    raise RuntimeError(output)
            else:
                results["before_reply"] = results.pop("calendar")
                step("vehicle", 0, 0)
                step("back", 750, 30)
                step("calendar", 200, 235)
            return results
        step("time", 200, 98)
        step("hour", 110, 180)
        step("minute", 220, 180)
        step("meridiem", 340, 180)
        step("time_back", 750, 30)
        step("date", 200, 235)
        step("year", 110, 180)
        step("month", 220, 180)
        step("day", 340, 180)
        step("date_back", 750, 30)
        step("format", 550, 160)
        step("select", 560, 225)
        step("date_format", 550, 300)
        step("date_select", 560, 365)
        step("date_format_us", 550, 300)
        step("day_first_change", 560, 165)
    return results


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1" and setup.sound.OUT.name == "mqb",
                     "MQB dual-QEMU only")
class CalendarParity(unittest.TestCase):
    def test_editors(self):
        self.compare_route(False)

    def test_units(self):
        self.compare_route(True)

    def test_format_restart(self):
        OUT.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=OUT) as directory:
            captures = []
            for side, hmi in (("stock", None), ("ours", str(tuner.HMI))):
                image = pathlib.Path(directory) / (side + ".img")
                saved = capture(hmi, side + "_save", image=image)
                self.assertEqual(saved["select"][1], ["48020000"])
                self.assertEqual(saved["date_select"][1], ["48010000"])
                self.assertEqual(saved["back"][1], [])
                # The vehicle returns the two format bytes from the accepted command.
                reply = bytes.fromhex(saved["date_select"][1][0])[1:3]
                restored = capture(hmi, side + "_restore", image=image, reply=reply)
                # Stock boots with 24h and DD-MM-YYYY until BAP supplies its format.
                self.assertEqual(restored["before_reply"][1], ["48000000"])
                self.assertEqual(restored["vehicle"][1], [])
                self.assertEqual(restored["back"][1], [])
                self.assertEqual(restored["calendar"][1], ["48010000"])
                for step in ("vehicle", "calendar"):
                    self.assert_frame(step, saved["date_select"][0], restored[step][0])
                captures.append(restored)
            for name, (frame, commands) in captures[0].items():
                self.assertEqual(commands, captures[1][name][1])
                self.assert_frame(name, frame, captures[1][name][0])

    def assert_frame(self, name, stock, ours):
        match, count, _ = parity.compare(stock, ours, parity.build_mask([]))
        print(name, match / count)
        self.assertGreaterEqual(match / count, parity.MIN_MATCH)

    def compare_route(self, units):
        stock = capture(None, "stock", units)
        ours = capture(str(tuner.HMI), "ours", units)
        # vmf_rcv prints a minimum of four bytes, including zero padding.
        expected = ({"distance_change": "03010000", "speed_change": "03010100",
                     "temperature_change": "02010000", "volume_change": "05020000",
                     "consumption_change": "06020000", "pressure_change": "04000000"}
                    if units else
                    {"calendar": "48020100", "hour": "0a0c3b00", "minute": "0a0c0000",
                     "meridiem": "0a000000", "year": "0907e9021c", "month": "0907e9031c",
                     "day": "0907e9031d", "select": "48020000", "date_select": "48010000",
                     "day_first_change": "48000000"})
        for name, (frame, commands) in stock.items():
            with self.subTest(step=name):
                self.assertEqual(commands, [expected[name]] if name in expected else [])
                self.assertEqual(commands, ours[name][1])
                self.assert_frame(name, frame, ours[name][0])


if __name__ == "__main__":
    unittest.main()
