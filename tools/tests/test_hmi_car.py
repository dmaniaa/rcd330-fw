"""Compare stock and recreated Car entry on disposable dual-QEMU guests."""
import json
import os
import pathlib
import re
import socket
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from media_fixture import make_usb_image
import test_hmi_phone as phone
import test_hmi_system_setup as setup

tuner, parity = setup.tuner, setup.parity
RUN = os.getenv("HMI_CAR_RUN", "final")
if not re.fullmatch(r"[a-zA-Z0-9_-]+", RUN):
    raise ValueError("Invalid HMI_CAR_RUN")
PROFILE = setup.sound.OUT.name
OUT = setup.sound.OUT.parent.parent / "car" / PROFILE / RUN


TRIP = {
    "CAR_RANGE 640": "53028000000000",
    "CAR_TRIP 0 1250 95 780 64": "56004000000000000004e20000005f030c0000010101",
    "TEMP 28": "5501180001",
}
TRIP_EXTRA = (
    "CAR_WARN WASHER",
    "CAR_SS 1 52",
    "CAR_TPMS 1",
    "CAR_FPA 3",
)
SERVICE_CMD = "CAR_SVC 12000 300 24000 600"
CLIM_CMD = "CAR_CLIM 44 42 4 11 2 1"


class _BootRetry(Exception):
    """Raised when dual-QEMU fails to boot cleanly (RH850 backlog or I2C probe flake)."""


def capture(hmi, side, case="entry"):
    out = OUT / side / case
    out.mkdir(parents=True, exist_ok=True)
    coding = out / "coding.json"
    config = {"platform": PROFILE.upper(), "language": "en_US"}
    coding.write_text(json.dumps(setup.rcd330_coding.normalize_coding_config(config, "5624_vw")))
    for attempt in range(5):
        with tempfile.TemporaryDirectory() as tmp:
            usb_img = None
            if case == "car_media":
                usb_img = pathlib.Path(tmp) / "usb.img"
                make_usb_image(usb_img)
            try:
                return _capture_in_tmp(hmi, side, case, out, coding, tmp, usb_img)
            except _BootRetry as exc:
                if attempt == 4:
                    raise AssertionError(str(exc)) from exc


def _capture_in_tmp(hmi, side, case, out, coding, tmp, usb_img):
    frames, events = {}, {}
    with tuner.Rcd330Qemu(
            hmi=hmi, coding_file=coding, usb_img=usb_img,
            pss_img=None if case == "source_return" else pathlib.Path(tmp) / "pss.img") as q:
        start = time.monotonic()

        last_frame_rgb = [None]

        def _region_changed(prev_rgb, cur_rgb, x0, x1, y0, y1, min_diffs=1200):
            diffs = 0
            for y in range(y0, y1):
                row = y * 800 * 3
                a = prev_rgb[row + x0 * 3:row + x1 * 3]
                b = cur_rgb[row + x0 * 3:row + x1 * 3]
                if a != b:
                    for i in range(0, len(a), 3):
                        if abs(a[i] - b[i]) > 4 or abs(a[i + 1] - b[i + 1]) > 4 or abs(a[i + 2] - b[i + 2]) > 4:
                            diffs += 1
                    if diffs >= min_diffs:
                        return True
            return False

        def _non_black(cur_rgb, x0, x1, y0, y1, limit):
            non_black = 0
            for y in range(y0, y1):
                row = y * 800 * 3
                for x in range(x0, x1):
                    o = row + x * 3
                    if cur_rgb[o] > 16 or cur_rgb[o + 1] > 16 or cur_rgb[o + 2] > 16:
                        non_black += 1
                        if non_black >= limit:
                            return True
            return False

        def _bright_px(cur_rgb, x0, x1, y0, y1, thresh=300):
            count = 0
            for y in range(y0, y1):
                row = y * 800 * 3
                for x in range(x0, x1):
                    o = row + x * 3
                    if cur_rgb[o] + cur_rgb[o + 1] + cur_rgb[o + 2] > thresh:
                        count += 1
            return count

        def _clock_visible(cur_rgb):
            # PQ top-center clock (x=360..440, y=8..32 excludes the divider at y>=35).
            # Measured: 0 bright px when hidden, 381..443 bright px when drawn.
            return _bright_px(cur_rgb, 360, 440, 8, 32) >= 200

        def _wait_radio_ready(allow_reselect=True):
            q.vip(parity.CLOCK)
            clk_ppm = pathlib.Path(tmp) / "radio_ready.ppm"
            retried_clock = 0
            retried_preset = 0
            start_t = time.monotonic()
            deadline = start_t + 75
            while time.monotonic() < deadline:
                q.screendump(clk_ppm)
                cur = parity.read_ppm(clk_ppm)[2]
                # PQ draws top-center 12:00 clock; MQB Radio has no top-center clock.
                clk_ok = (PROFILE != "pq") or _clock_visible(cur)
                # Preset bar y=270..355: ~630 bright px when blank/AM, ~3005 px when FM drawn.
                presets_ok = _bright_px(cur, 20, 780, 270, 355) >= 1500
                if clk_ok and presets_ok:
                    last_frame_rgb[0] = cur
                    return
                elapsed = time.monotonic() - start_t
                if not clk_ok:
                    if retried_clock == 0 and elapsed >= 15:
                        retried_clock = 1
                        q.vip(parity.CLOCK)
                    elif retried_clock == 1 and elapsed >= 25:
                        retried_clock = 2
                        q.vmf_send(0x0b, 3, 0x0c, 0x09, 0x09)
                    elif retried_clock == 2 and elapsed >= 35:
                        retried_clock = 3
                        q.vmf_send(0x0c, 0x09, 1, 1, 0)
                if allow_reselect and not presets_ok:
                    if retried_preset == 0 and elapsed >= 12:
                        retried_preset = 1
                        # Re-send AmfmCmdGetCurrentInfo (0x8f:0x22 0x3d) directly if boot query dropped.
                        q.vmf_send(0x8f, 0x22, 0x3d)
                    elif retried_preset == 1 and elapsed >= 25:
                        retried_preset = 2
                        # Fallback: switch away and back to Radio with enough time for Media to draw.
                        q.press("MEDIA")
                        time.sleep(5.0)
                        q.press("RADIO")
                        time.sleep(5.0)
                time.sleep(0.5)

        def _title_changed(prev_rgb, cur_rgb, min_diffs=1200):
            # Compare only the page title strip (x=15..640, y=8..58). Every page
            # transition changes the title by >2000 px, while clock ticks (x>=680),
            # Back button presses (x>=719), and body/bottom button highlights (y>=64)
            # change 0 pixels here. Ignore blank transition frames before the title draws.
            if not _non_black(cur_rgb, 15, 640, 8, 58, 500):
                return False
            return _region_changed(prev_rgb, cur_rgb, 15, 640, 8, 58, min_diffs)

        def _wait_page_drawn(path, before_rgb, bottom_overlay=False, body_non_black=None,
                             full_body=False, min_diffs=1200, timeout=None):
            if before_rgb is None:
                return
            deadline = time.monotonic() + (timeout if timeout is not None else (45 if bottom_overlay else 90))
            while time.monotonic() < deadline:
                q.screendump(path)
                cur = parity.read_ppm(path)[2]
                if full_body:
                    changed = _region_changed(before_rgb, cur, 0, 800, 64, 420, min_diffs)
                elif bottom_overlay:
                    changed = _region_changed(before_rgb, cur, 0, 800, 300, 480, min_diffs)
                else:
                    changed = _title_changed(before_rgb, cur, min_diffs)
                if changed and (body_non_black is None or _non_black(cur, *body_non_black)):
                    return
                time.sleep(0.25 if bottom_overlay else 0.5)

        current_page = ["249"]
        warm_temp_band = [None]

        def step(name, action, expect_page=None):
            before_rgb = None
            if (expect_page is not None or name.endswith("_back") or case == "entry"
                    or name in TRIP
                    or name in ("seat_dismiss", "dismiss_call", "dismiss_setup", "ops_close", "ops_cancel",
                                "ops_kl15_off", "pdc_expand", "factory_all_pop",
                                "factory_all_pop2", "factory_cancel", "factory_confirm",
                                "down", "down2", "distance", "miles", "temperature", "fahrenheit",
                                "usb_miniplayer", "radio_miniplayer")):
                pre = pathlib.Path(tmp) / "pre.ppm"
                q.screendump(pre)
                before_rgb = parity.read_ppm(pre)[2]
            mark = q.mark()
            first = len(q.car_events())
            event = events[name] = {"start": time.monotonic() - start}
            reply = action()
            event["end"] = time.monotonic() - start
            if case == "units" and name in ("down", "down2", "units", "distance", "miles", "temperature", "fahrenheit"):
                for _attempt in range(2):
                    try:
                        q.wait_serial(r"hmi_wrapper_igdt_touch_event", 10, since=mark)
                        break
                    except AssertionError:
                        if _attempt == 1:
                            raise _BootRetry(f"{side} touchscreen dropped tap on {name}")
                        action()
            if name in TRIP or name in TRIP_EXTRA or name in (SERVICE_CMD, CLIM_CMD):
                event["reply"] = reply
                if reply != "OK " + name.split()[0]:
                    raise RuntimeError(f"{name} rejected: {reply}")
                if name in TRIP:
                    want = bytes.fromhex(TRIP[name])
                    for attempt in range(3):
                        t_end = time.monotonic() + 15
                        while time.monotonic() < t_end and want not in q.car_events(first):
                            time.sleep(0.25)
                        if want in q.car_events(first):
                            break
                        if attempt < 2:
                            action()
                    if want not in q.car_events(first):
                        raise _BootRetry(f"{side} VIP did not emit {name} ({TRIP[name]})")
                    want_re = r" +".join(map(str, want))
                    try:
                        q.wait_serial(rf"data is {want_re}\b", 20, since=mark)
                    except AssertionError:
                        action()
                        try:
                            q.wait_serial(rf"data is {want_re}\b", 25, since=mark)
                        except AssertionError as exc:
                            raise _BootRetry(f"{side} VGW did not forward {name} to VMF") from exc
                elif name == SERVICE_CMD:
                    for attempt in range(3):
                        t_end = time.monotonic() + 15
                        while (time.monotonic() < t_end
                               and not any(p.hex().startswith("1c02012c") for p in q.car_events(first))):
                            time.sleep(0.25)
                        if any(p.hex().startswith("1c02012c") for p in q.car_events(first)):
                            break
                        if attempt < 2:
                            action()
                    if not any(p.hex().startswith("1c02012c") for p in q.car_events(first)):
                        raise _BootRetry(f"{side} VIP did not emit {name}")
            elif case in ("entry", "trip") and not name.endswith(("_setup", "_back", "_trip")):
                q.wait_serial(r"ev_key.value = 1[\s\S]*?ev_key.value = 0", 15, since=mark)
                if case == "entry":
                    rel = "6" if name.endswith("_hold") else "4"
                    q.wait_serial(rf"HandleLPCLHardKey.*(?:state=|msg\.para\[3\]=){rel}(?![0-9])",
                                  max(30, parity.STEP_TIMEOUT_S), since=mark)
            if expect_page is not None:
                try:
                    if name in ("cover_call", "voice", "setup", "service_page"):
                        try:
                            q.wait_serial(rf"VPageManager::ShowPage {expect_page}(?![0-9])", 30, since=mark)
                        except AssertionError:
                            action()
                            q.wait_serial(rf"VPageManager::ShowPage {expect_page}(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=mark)
                    else:
                        q.wait_serial(rf"VPageManager::ShowPage {expect_page}(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=mark)
                except AssertionError as exc:
                    try:
                        q.screendump(out / f"fail_{name.replace(' ', '_')}.ppm")
                    except Exception:
                        pass
                    if expect_page == 241 and "VPageManager::ShowPage 12" in q.serial_text()[mark:]:
                        raise _BootRetry(f"{side} Units popped ShowPage 12 (VMF packet dropped during boot)") from exc
                    raise
            elif name in ("sight_toggle", "range_plus", "pdc_plus", "pdc_auto", "ops_mute", "ops_cancel", "factory_confirm"):
                q.wait_serial(r"group id is 143, message id is 36\.", 20, since=mark)
            elif case == "units" and name in ("miles", "fahrenheit"):
                want_hex = "170100" if name == "miles" else "5502ba0101"
                want = bytes.fromhex(want_hex)
                t_end = time.monotonic() + 25
                while time.monotonic() < t_end and want not in q.car_events(first):
                    time.sleep(0.25)
                if want not in q.car_events(first):
                    evs = [p.hex() for p in q.car_events(0)[-10:]]
                    raise _BootRetry(f"{side} VIP did not emit {name} ({want_hex}); total_car={len(q.car_events(0))} tail={evs}")
                want_re = r" +".join(map(str, want))
                q.wait_serial(rf"data is {want_re}\b", 20, since=mark)
            elif case == "units" and name == "control":
                q.wait_serial(r"group id is 112, message id is 1\.\s*@VMF_TEST_RCV: data is 48\s+1\b", 20, since=mark)
            elif name == "units" and side == "stock":
                q.wait_serial(r"ReleaseAppVideo.*cruPageId = 241(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=mark)
            if name == "seat_req":
                q.wait_serial(r"vClimate_seatheater_popup Start", max(35, parity.STEP_TIMEOUT_S), since=mark)
            elif name == "seat_dismiss":
                q.wait_serial(r"vClimate_seatheater_popup End", max(35, parity.STEP_TIMEOUT_S), since=mark)
            elif expect_page == 26:
                q.wait_serial(r"vcar_ops page Start", max(35, parity.STEP_TIMEOUT_S), since=mark)
            elif name in ("ops_close", "ops_kl15_off"):
                q.wait_serial(r"vcar_ops Page End", max(35, parity.STEP_TIMEOUT_S), since=mark)
            path = out / f"{name.replace(' ', '_')}.ppm"
            if case == "headline":
                # Wait for RefreshHeadlineTemperature() (20-tick interval) to draw the
                # requested temperature state. On PQ, periodic A2:05 broadcasts require
                # paced re-sends (at most every 1.5-2.0s); on MQB a single 70:01 0x55 persists.
                def _temp_band(rgb):
                    return b"".join(rgb[(y * 800 + 680) * 3:(y + 1) * 800 * 3] for y in range(40))
                def _temp_matches(rgb):
                    total = _bright_px(rgb, 680, 800, 0, 40)
                    if name == "invalid":
                        return total < 50
                    if name == "fahrenheit":
                        # Middle horizontal bar of 'F' (x=768..780, y=19..22): 21 px for °F, 0 px for °C.
                        return total >= 150 and _bright_px(rgb, 768, 780, 19, 22) >= 10
                    if name == "recovery":
                        return warm_temp_band[0] is not None and _temp_band(rgb) == warm_temp_band[0]
                    return total >= 150 and (prev_band is None or _temp_band(rgb) != prev_band)
                prev_band = _temp_band(last_frame_rgb[0]) if last_frame_rgb[0] is not None else None
                last_send = time.monotonic()
                deadline = time.monotonic() + 60
                while time.monotonic() < deadline:
                    time.sleep(0.5)
                    q.screendump(path)
                    cur_rgb = parity.read_ppm(path)[2]
                    if _temp_matches(cur_rgb):
                        break
                    if PROFILE == "pq" and time.monotonic() - last_send >= 2.0:
                        action()
                        last_send = time.monotonic()
                # For PQ invalid/fahrenheit, VIP's periodic ~1s Celsius broadcast fights the
                # injected A2:05 override, so confirm 1 matching poll (0.3s) while other steps
                # confirm 2 matching polls (0.5s each).
                override = PROFILE == "pq" and name in ("invalid", "fahrenheit")
                poll_s = 0.3 if override else 0.5
                need_stable = 1 if override else 2
                time.sleep(poll_s)
                q.screendump(path)
                previous = path.read_bytes()
                stable = 0
                settle_deadline = time.monotonic() + 30
                while time.monotonic() < settle_deadline:
                    if override and time.monotonic() - last_send >= 1.5:
                        action()
                        last_send = time.monotonic()
                    time.sleep(poll_s)
                    q.screendump(path)
                    current = path.read_bytes()
                    cur_rgb = parity.read_ppm(path)[2]
                    if current == previous and _temp_matches(cur_rgb):
                        stable += 1
                        if stable >= need_stable:
                            break
                    else:
                        stable = 0
                        previous = current
                        if PROFILE == "pq" and not _temp_matches(cur_rgb) and time.monotonic() - last_send >= 1.2:
                            action()
                            last_send = time.monotonic()
                else:
                    raise AssertionError(f"{side} unstable headline at {name}")
                if name == "warm":
                    warm_temp_band[0] = _temp_band(parity.read_ppm(path)[2])
            elif name == "pers_rename":
                # Speller has a 500 ms blinking text cursor; wait for full keyboard draw then capture.
                _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=15000, timeout=180)
                time.sleep(2)
                q.screendump(path)
            elif name == "seat_req":
                # Seat-heater popup draws at y=304..480 over Radio and auto-hides after 5s; wait until
                # Radio body AND both left/right upper seat rows have finished compositing.
                deadline = time.monotonic() + 45
                while time.monotonic() < deadline:
                    q.screendump(path)
                    cur = parity.read_ppm(path)[2]
                    if (_region_changed(before_rgb, cur, 0, 800, 300, 480)
                            and _non_black(cur, 200, 600, 50, 200, 200)
                            and _non_black(cur, 15, 340, 320, 380, 200)
                            and _non_black(cur, 450, 785, 320, 380, 200)):
                        break
                    time.sleep(0.25)
                time.sleep(0.4)
                q.screendump(path)
            elif name == "seat_dismiss":
                # Wait until igdtTask has redrawn Radio over the closed seat-heater popup (both
                # upper popup band y=320..380 and footer y=410..475 must change from the popup).
                deadline = time.monotonic() + 45
                while time.monotonic() < deadline:
                    q.screendump(path)
                    cur = parity.read_ppm(path)[2]
                    if (_region_changed(before_rgb, cur, 15, 340, 320, 380, 1000)
                            and _region_changed(before_rgb, cur, 0, 800, 410, 475, 1000)
                            and _non_black(cur, 200, 600, 50, 200, 200)):
                        break
                    time.sleep(0.25)
                time.sleep(0.5)
                q.screendump(path)
            elif name in ("clim_req", "clim_req2", "clim_setup_back"):
                # Climate popup has a 5s-10s auto-hide timer; capture promptly once drawn.
                _wait_page_drawn(path, before_rgb)
                time.sleep(1)
                q.screendump(path)
            else:
                if name == "pdc_expand" and before_rgb is not None:
                    # Wait for the expanded slider body (y=205..265) to slide open before settling.
                    deadline = time.monotonic() + 30
                    while time.monotonic() < deadline:
                        q.screendump(path)
                        cur = parity.read_ppm(path)[2]
                        if _region_changed(before_rgb, cur, 22, 700, 205, 265, 3000):
                            break
                        time.sleep(0.5)
                elif expect_page == 26 or name in ("ops_close", "ops_kl15_off"):
                    _wait_page_drawn(path, before_rgb, full_body=True)
                elif name in TRIP and before_rgb is not None:
                    # Wait for trip/temperature update to render on Car page (exclude clock bar for range/trip).
                    deadline = time.monotonic() + 60
                    while time.monotonic() < deadline:
                        q.screendump(path)
                        cur = parity.read_ppm(path)[2]
                        if name == "TEMP 28":
                            changed = _region_changed(before_rgb, cur, 680, 800, 0, 40, 50)
                        else:
                            changed = _region_changed(before_rgb, cur, 0, 800, 64, 420, 50)
                        if changed:
                            break
                        time.sleep(0.5)
                elif name in ("factory_all_pop", "factory_all_pop2", "factory_cancel", "factory_confirm"):
                    _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=30000)
                elif case == "units" and name in ("down", "down2"):
                    _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=15000)
                elif case == "units" and name in ("distance", "miles", "temperature", "fahrenheit"):
                    _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=1000)
                elif case == "car_media" and name in ("car_with_usb", "car_with_radio"):
                    # Wait until Car bottom bar (View | Media/Radio) replaces Media/Radio AND
                    # top-left 'Normal' + 'Since start' are full brightness (not dimmed by Error: USB 81).
                    deadline = time.monotonic() + 180
                    while time.monotonic() < deadline:
                        q.screendump(path)
                        cur = parity.read_ppm(path)[2]
                        if (_region_changed(before_rgb, cur, 0, 300, 400, 475, 1000)
                                and _bright_px(cur, 20, 130, 8, 35) >= 150
                                and _bright_px(cur, 300, 500, 50, 105, thresh=600) >= 800):
                            break
                        time.sleep(0.5)
                elif case == "car_media" and name in ("usb_miniplayer", "radio_miniplayer"):
                    # Wait up to 60s for Tap #1 PRESS->RELEASE->miniplayer draw; check the bright
                    # white left border of the miniplayer box (x=23..27, y=270..395) so Error: USB
                    # undimming cannot trigger a false positive. Retry once if Error: USB ate Tap #1.
                    tap_mark = mark
                    for attempt in range(2):
                        opened = False
                        deadline = time.monotonic() + 60
                        while time.monotonic() < deadline:
                            q.screendump(path)
                            cur = parity.read_ppm(path)[2]
                            if ("hmi_wrapper_igdt_touch_event b_hardkey_permit = true" in q.serial_text()[tap_mark:]
                                    and _bright_px(cur, 329, 334, 275, 390, thresh=300) >= 80):
                                opened = True
                                break
                            time.sleep(0.5)
                        if opened or attempt == 1:
                            break
                        # Wait for any transient Error: USB banner to clear before retrying tap.
                        clear_deadline = time.monotonic() + 15
                        while time.monotonic() < clear_deadline:
                            q.screendump(path)
                            if _bright_px(parity.read_ppm(path)[2], 20, 130, 8, 35) >= 150:
                                break
                            time.sleep(0.5)
                        tap_mark = q.mark()
                        action()
                elif name == "dismiss_call" and before_rgb is not None:
                    # Wait for incoming-call popup (ShowPage 185, x=170..630, y=45..155) to close.
                    deadline = time.monotonic() + 30
                    while time.monotonic() < deadline:
                        q.screendump(path)
                        if _region_changed(before_rgb, parity.read_ppm(path)[2], 170, 630, 45, 155, 2000):
                            break
                        time.sleep(0.5)
                elif name == "service_page":
                    _wait_page_drawn(path, before_rgb)
                    if side == "stock":
                        q.wait_serial(r"UpdateOilInfo\(\)", 35, since=mark)
                    # Wait for Oil change value row (x=60..430, y=290..340) dark text on gray card.
                    deadline = time.monotonic() + 35
                    while time.monotonic() < deadline:
                        q.screendump(path)
                        cur = parity.read_ppm(path)[2]
                        dark = 0
                        for y in range(290, 340):
                            row = y * 800 * 3
                            for x in range(60, 430):
                                o = row + x * 3
                                if cur[o] + cur[o + 1] + cur[o + 2] < 300:
                                    dark += 1
                        if dark >= 400:
                            break
                        time.sleep(0.5)
                elif (expect_page is not None and str(expect_page) != current_page[0]) or name.endswith("_back") or name == "dismiss_setup":
                    # ShowPage logs before page construction (and *_back pops async); wait for the new page to draw.
                    body_check = (200, 600, 120, 175, 200) if name == "timer_range_open" else None
                    if expect_page in (10, 82, 185, 249):
                        _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=15000, timeout=150)
                    else:
                        _wait_page_drawn(path, before_rgb, body_non_black=body_check)
                slow_settle = (name in ("ops_360", "ops_fault", "ops_4k_trailer",
                                        "sight_open", "sight_toggle", "pdc_auto",
                                        "service_page", "usb_miniplayer", "radio_miniplayer")
                               or (case == "entry" and PROFILE == "mqb"
                                   and name.endswith(("_voice", "_hold", "_repeat"))))
                time.sleep(5 if case == "units" else (6 if slow_settle else 4))
                if case == "entry":
                    # ShowPage prints ~0.5-1.5s after HandleLPCLHardKey release; check after the
                    # settle sleep and wait for the new page to finish eglSwapBuffers before the
                    # next step (so *_hold never fires while VControlTask is still rendering).
                    shown = re.findall(r"VPageManager::ShowPage (\d+)", q.serial_text()[mark:])
                    if shown and shown[-1] != current_page[0]:
                        _wait_page_drawn(path, before_rgb, full_body=True, min_diffs=15000)
                if slow_settle:
                    q.screendump_stable(path, interval=1.0, stable_frames=3)
                else:
                    q.screendump_stable(path, interval=0.5, stable_frames=3)
                if case == "car_media" and name in ("car_with_usb", "car_with_radio"):
                    # If transient Error: USB (81) dimmed the screen during settle, wait for it to dismiss.
                    undim_deadline = time.monotonic() + 25
                    while (time.monotonic() < undim_deadline
                           and (_bright_px(parity.read_ppm(path)[2], 20, 130, 8, 35) < 150
                                or _bright_px(parity.read_ppm(path)[2], 300, 500, 50, 105, thresh=600) < 800)):
                        time.sleep(0.5)
                        q.screendump(path)
                    q.screendump_stable(path, interval=0.5, stable_frames=2)
            cur_rgb = parity.read_ppm(path)[2]
            last_frame_rgb[0] = cur_rgb
            log = q.serial_text()[mark:]
            event["ipcl_0c_02"] = [payload.hex() for payload in q.car_events(first)]
            event["pages"] = re.findall(r"VPageManager::ShowPage (\d+)", log)
            if event["pages"]:
                current_page[0] = event["pages"][-1]
            elif name.endswith("_back"):
                current_page[0] = None
            event["trace"] = [line for line in log.splitlines() if any(
                token in line for token in ("@VMF_TEST_RCV", "ev_key", "HandleLPCLHardKey",
                                           "InsertPage", "PopPage", "AudioMode", "ShowPage",
                                           "vcar_ops"))]
            frames[name] = cur_rgb

        try:
            def _boot_wedged(text):
                if text.count("Can't receive audio mode form vip, retry") >= 150:
                    return "VIP audio mode retry loop during boot"
                if text.count("RH850 CAN backlog full") >= 400:
                    return "RH850 CAN backlog full during boot"
                return None

            try:
                q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
            except AssertionError as exc:
                raise _BootRetry(str(exc)) from exc
            if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                raise _BootRetry(f"{side} touchscreen I2C probe failed on boot")
            groups = "112 143" if case == "units" else "60 62 112 143"
            time.sleep(parity.SETTLE_S)
            rc, output = q.exec_guest(f"/opt/tools/vmf_rcv {groups} >/dev/console 2>&1 &")
            if rc:
                raise RuntimeError(output)
            time.sleep(1)
            if PROFILE == "mqb" and q.vip("CAR_TRACE 1") != "OK CAR_TRACE":
                raise RuntimeError("VIP rejected CAR_TRACE")
            q.vip(parity.CLOCK)
            if re.findall(r"VPageManager::ShowPage (\d+)", q.serial_text())[-1:] != ["249"]:
                raise AssertionError(f"{side} did not boot to Radio")
            init_ppm = pathlib.Path(tmp) / "init.ppm"
            q.screendump(init_ppm)
            last_frame_rgb[0] = parity.read_ppm(init_ppm)[2]
            if case == "units":
                # Wait for MQB VIP's 24-LSG BAP boot flood (1700+ EVT CAR frames) to go quiet
                # so LSG 0x13 (UnitMaster) is ready and /tmp/127.2.198.1 is not saturated.
                quiet_deadline = time.monotonic() + 180
                last_count = len(q.car_events(0))
                last_change = time.monotonic()
                while time.monotonic() < quiet_deadline:
                    time.sleep(0.5)
                    cur_count = len(q.car_events(0))
                    if cur_count != last_count:
                        last_count = cur_count
                        last_change = time.monotonic()
                    elif time.monotonic() - last_change >= (3.0 if cur_count > 0 else 10.0):
                        break
                # Supply the Phase 3e permissions only. VIP generates the replies.
                def _seed_units_perm():
                    adapt = [0] * 48
                    adapt[0x14] = 7
                    adapt[0x17] = 7
                    q.vmf_send(0xa1, 15, *adapt)
                    time.sleep(0.25)
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.25)
                    for index in (0x48, 0x47, 0x45, 0x49, 0x4a, 0x4b, 0x4c, 0x4d):
                        q.vmf_send(0x70, 1, 10, index, 2, 0)
                        time.sleep(0.25)
                    time.sleep(1.0)
                _seed_units_perm()
                step("setup", lambda: q.press("SETUP"), expect_page=238)
                # Re-apply Units permissions + FSG availability right after Setup opens (after diag
                # boot traffic settles) and BEFORE scrolling (0xa1:15 / 0x70:1 0x0a rebuilds Setup).
                _seed_units_perm()
                for name, x, y, pg in (("down", 750, 440, None), ("down2", 750, 440, None),
                                       ("units", 200, 440, 241),
                                       ("distance", 540, 98, None), ("miles", 560, 166, None),
                                       ("temperature", 540, 234, None), ("fahrenheit", 560, 302, None)):
                    step(name, lambda: q.tap(x, y), expect_page=pg)
                step("control", lambda: q.hostcmd(0x0c, 1, bytes.fromhex("2301")))
            if case == "headline":
                # Inject VMF reports independently of the simulator's IPCL path.
                _wait_radio_ready(allow_reselect=True)
                if PROFILE == "mqb":
                    q.vmf_send(0x70, 1, 0x0a, 0x16, 2, 0)
                    time.sleep(0.5)
                for name, celsius, unit, valid in (
                        ("warm", 28, 0, 1), ("cold", -10, 0, 1), ("invalid", 0, 0, 0),
                        ("fahrenheit", 10, 1, 1), ("recovery", 28, 0, 1)):
                    if PROFILE == "mqb":
                        value = (celsius * 9 // 5 + 32 if unit else celsius) * 10
                        packet = (0x70, 1, 0x55, value >> 8 & 255, value & 255, unit, valid)
                    else:
                        if valid == 1 and unit == 0:
                            q.vip(f"TEMP {celsius}")
                        packet = (0xa2, 5, 0, 100 + celsius * 2, unit, 1 - valid, 0, 0, 0)
                    step(name, lambda: q.vmf_send(*packet))
            if case == "trip":
                _wait_radio_ready(allow_reselect=True)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                for command in TRIP:
                    step(command, lambda: q.vip(command))
                for command in TRIP_EXTRA:
                    step(command, lambda: q.vip(command))
                step("next_trip", lambda: q.tap(748, 80))
            if case == "car_menu_coding":
                # Enable Tires (0x0b), Interior/Exterior Light (0x01/0x06),
                # Mirrors/Wipers (0x21/0x0c), Open/Close (0x07/0x0f), Service (0x0d).
                adapt = [0] * 48
                for idx in (0x01, 0x06, 0x07, 0x0b, 0x0c, 0x0d, 0x0f, 0x21):
                    adapt[idx] = 7
                q.vmf_send(0x70, 1, 0x70, *adapt)
                for fsg_id in (0x0b, 0x40, 0x0c, 0x0d, 0x0e,
                               0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15,
                               0x44, 0x43, 0x6d, 0x6e, 0x6f):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                q.vmf_send(0x70, 1, 0x6e, 1, 1, 1)
                q.vmf_send(0x70, 1, 0xac, 1, 1, 1)
                q.vmf_send(0x70, 1, 0x2c, 0, 0, 0)
                time.sleep(1)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                # Re-apply adaptation after voice in case diag delivered 0xa1:0x0f during boot settle.
                q.vmf_send(0x70, 1, 0x70, *adapt)
                time.sleep(0.5)
                step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                # Rows: 0=Tires(98), 1=Personalization(166), 2=Lights(234), 3=Mirrors&wipers(302), 4=Open&close(370)
                step("tires_open", lambda: q.tap(300, 98), expect_page=27)
                step("tires_back", lambda: q.tap(750, 30))
                step("light_open", lambda: q.tap(300, 234), expect_page=88)
                step("light_back", lambda: q.tap(750, 30))
                step("openclose_open", lambda: q.tap(300, 370), expect_page=15)
                step("openclose_back", lambda: q.tap(750, 30))
                # Run Mirrors & wipers last so MQB VIP LSG 0x0E handshake is always complete.
                # Re-seed 0x2c=0,0,0 after LSG 0x0E init so stock and ours start with the same checkbox state.
                q.vmf_send(0x70, 1, 0x2c, 0, 0, 0)
                time.sleep(0.5)
                step("sight_open", lambda: q.tap(300, 302), expect_page=24)
                # Mirrors header is row 0 (98), Sync adjustment is row 1 (166)
                step("sight_toggle", lambda: q.tap(300, 166))
                step("sight_back", lambda: q.tap(750, 30))
            if case == "personalization":
                adapt = [0] * 48
                adapt[0x0f] = 7
                q.vmf_send(0x70, 1, 0x70, *adapt)
                q.vmf_send(0xa2, 9, 5, 1, 0, 0)
                for fsg_id in (0x74, 0x85):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                q.vmf_send(0x70, 1, 0xaa, 1, 0)
                q.vmf_send(0x70, 1, 0xa9, 1)
                # Populate 3 user names: Driver 1, Driver 2, Guest
                rec = [0x99, 1, 0, 0, 0, 3]
                for utype, uname in ((1, b"Driver 1"), (1, b"Driver 2"), (2, b"Guest")):
                    rec.extend([utype, len(uname)])
                    rec.extend(uname)
                q.vmf_send(0x70, 1, *rec)
                time.sleep(1.5)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                q.vmf_send(0x70, 1, 0x70, *adapt)
                time.sleep(0.5)
                q.vmf_send(0xa2, 9, 5, 1, 0, 0)
                time.sleep(1.5)
                step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                # Row 0 (98): Personalization
                step("pers_open", lambda: q.tap(300, 98), expect_page=17)
                # Edit button on Driver 1 (row 3: y=302, x=660)
                step("pers_edit", lambda: q.tap(660, 302), expect_page=19)
                # Copy settings row 1 (y=166)
                step("pers_copy", lambda: q.tap(300, 166), expect_page=18)
                step("pers_copy_back", lambda: q.tap(750, 30))
                # Rename row 0 (y=98) -> speller 0xf5
                step("pers_rename", lambda: q.tap(300, 98), expect_page=245)
                step("pers_rename_back", lambda: q.tap(750, 30))
                step("pers_edit_back", lambda: q.tap(750, 30))
                step("pers_back", lambda: q.tap(750, 30))
            if case == "car_factory":
                adapt = [0] * 48
                adapt[0x0a] = 7
                adapt[0x0d] = 7
                q.vmf_send(0x70, 1, 0x70, *adapt)
                for fsg_id in (0x19, 0x1e, 0x45):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                time.sleep(1)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                q.vmf_send(0x70, 1, 0x70, *adapt)
                time.sleep(0.5)
                step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                # Rows: 0=MFA(98), 1=Service(166), 2=Factory settings(234)
                step("factory_open", lambda: q.tap(300, 234), expect_page=11)
                # Row 0 is header ("All settings and data"); row 1=All settings(166)
                # Confirm popup buttons for All settings sit at y=0x61..0xa6 (center 132)
                step("factory_all_pop", lambda: q.tap(300, 166))
                step("factory_cancel", lambda: q.tap(180, 132))
                # Row 1 again -> confirm popup -> Reset (520, 132)
                step("factory_all_pop2", lambda: q.tap(300, 166))
                step("factory_confirm", lambda: q.tap(520, 132))
                step("factory_back", lambda: q.tap(750, 30))
            if case == "service":
                _wait_radio_ready(allow_reselect=True)
                # Enable Service (adapt 0x0d) and all 4 service FSGs (0x1e..0x21).
                adapt = [0] * 48
                adapt[0x0d] = 1
                adapt[0x0a] = 1
                q.vmf_send(0x70, 1, 0x70, *adapt)
                for fsg_id in (0x1e, 0x1f, 0x20, 0x21):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                time.sleep(1)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                q.vmf_send(0x70, 1, 0x70, *adapt)
                time.sleep(0.5)
                step(SERVICE_CMD, lambda: q.vip(SERVICE_CMD))
                # Re-apply narrowed adaptation and service FSG availability right before Car Setup
                # in case diag sent boot 0xa1:0x0f or VIP LSG handshake cleared 0x1e..0x21.
                q.vmf_send(0x70, 1, 0x70, *adapt)
                for fsg_id in (0x1e, 0x1f, 0x20, 0x21):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                time.sleep(0.5)
                step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                # Only Instrument cluster (0x0a), Service (0x0d), Factory are shown; Service is row 1 (y=166).
                step("service_page", lambda: q.tap(300, 166), expect_page=22)
                step("service_back", lambda: q.tap(750, 30))
            if case == "car_media":
                try:
                    q.wait_serial(r"MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=[26]\b", 120)
                except AssertionError as exc:
                    raise _BootRetry(str(exc)) from exc
                time.sleep(8)
                step("media", lambda: q.press("MEDIA"), expect_page=82)
                step("car_with_usb", lambda: q.press("VOICE"), expect_page=10)
                step("usb_miniplayer", lambda: q.tap(198, 438))
                step("radio", lambda: q.press("RADIO"), expect_page=249)
                time.sleep(3)
                step("car_with_radio", lambda: q.press("VOICE"), expect_page=10)
                step("radio_miniplayer", lambda: q.tap(198, 438))
            if case == "source_return":
                _wait_radio_ready(allow_reselect=True)
                phone.install_replay(q, tmp)
                # Pin BT coding + BT ON so stock VBTProxy::GetBtOnStatus() (0xc32d0) is 1
                # when incoming-call 0x1f:0x1c arrives (0xab170 -> 0xcb0f4 -> ShowPage 185).
                q.vmf_send(0x0c, 0x12, 1)
                time.sleep(0.3)
                q.vmf_send(0x20, 0x16, 0, 0, 0, 0)
                time.sleep(0.5)
                phone.connect_phone(q, 2)
                time.sleep(1)
                q.vip(parity.CLOCK)
                step("car_open", lambda: q.press("VOICE"), expect_page=10)
                step("cover_setup", lambda: q.press("SETUP"), expect_page=238)
                step("cover_call", lambda: (
                    phone.replay_bt(q, 9, phone.hfp_record(5)),
                    phone.replay_bt(q, 0x1c, [1, 0, 0, 0]),
                ), expect_page=185)
                step("dismiss_call", lambda: phone.replay_bt(q, 9, phone.hfp_record(0)))
                step("dismiss_setup", lambda: q.tap(750, 30), expect_page=10)
                step("switch_media", lambda: q.press("MEDIA"), expect_page=82)
                step("return_car_media", lambda: q.press("VOICE"), expect_page=10)
                step("switch_radio", lambda: q.press("RADIO"), expect_page=249)
                step("return_car_radio", lambda: q.press("VOICE"), expect_page=10)
            if case == "climate_route":
                adapt = [0] * 48
                adapt[0x08] = 7
                adapt[0x09] = 7

                def _send_route_setup(clim_flag):
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.35)
                    for fsg_id in (0x02, 0x30, 0x31, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x51, 0x79, 0x7a, 0x80):
                        q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                        time.sleep(0.25)
                    for payload in (
                        (0x61, 1, 1, 0, 1),
                        (0x5b, clim_flag),
                        (0x5c, 0),
                        (0x3b, 0x00, 0xdc, 0),
                        (0x3c, 0x00, 0xd2, 0),
                        (0x3d, 1, 1, 0, 3, 4),
                        (0x3e, 1, 1, 0, 3, 4),
                    ):
                        q.vmf_send(0x70, 1, *payload)
                        time.sleep(0.25)
                    time.sleep(1.0)

                def _route_handshake(b2, b3, b4, b5):
                    for attempt in range(2):
                        m = q.mark()
                        q.vmf_send(0x70, 1, 0x4c, 1, b2, b3, b4, b5)
                        try:
                            q.wait_serial(rf"data is 74  3  {b2}  {b3}  {b4}  {b5}\b", 12, since=m)
                            break
                        except AssertionError:
                            if attempt == 1:
                                raise
                            time.sleep(4)
                            _send_route_setup(1)
                    try:
                        q.wait_serial(rf"data is 76  2  {b2}  {b3}  {b4}  {b5}\b", 8, since=m)
                    except AssertionError:
                        q.vmf_send(0x70, 1, 0x4c, 2, b2, b3, b4, b5)

                _send_route_setup(0)
                step(CLIM_CMD, lambda: q.vip(CLIM_CMD))
                # 1. Manual climate route: Car -> Setup -> Climate (screen 0x08 = 8)
                step("voice", lambda: q.press("VOICE"), expect_page=10)
                q.vmf_send(0x70, 1, 0x70, *adapt)
                q.vmf_send(0x70, 1, 0x5b, 0)
                time.sleep(0.5)
                step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                # Only Climate (0x08) and Factory settings are shown; Climate is row 0 (y=98).
                step("car_climate_open", lambda: q.tap(300, 98), expect_page=8)
                step("car_climate_back", lambda: q.tap(750, 30))
                # 2. Full Climatronic popup route (screen 0x1f = 31) via VIP 0x4c handshake
                _send_route_setup(1)
                step("clim_req", lambda: _route_handshake(6, 0x0f, 0x0f, 0x0f), expect_page=31)
                # Tap Setup button on bottom-right of Climate Main (x=740, y=435) -> screen 0x20 (32)
                step("clim_setup_open", lambda: q.tap(740, 435), expect_page=32)
                step("clim_setup_back", lambda: q.tap(750, 30), expect_page=31)
                # Dismiss Climate Main via RADIO key
                step("clim_dismiss", lambda: q.press("RADIO"), expect_page=249)
            if case == "climate_limits":
                adapt = [0] * 48
                adapt[0x08] = 7
                adapt[0x09] = 7

                def _send_climate_setup():
                    # Pace vmf_send calls (0.45s) so 1-vCPU TCG does not starve stock opt/hmi's
                    # VMF receive socket (/tmp/127.2.198.1) during boot.
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.45)
                    for fsg_id in (0x02, 0x30, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f,
                                   0x51, 0x79, 0x7a, 0x80):
                        q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                        time.sleep(0.45)
                    for payload in (
                        (0x0f, 0, 0),
                        (0x61, 1, 1, 0, 1),
                        (0x5c, 0),
                        (0x2f, 1),
                        (0x30, 0),
                        (0x31, 0, 0, 0, 0),
                        (0x32, 0),
                        (0x3b, 0x00, 0xdc, 0),
                        (0x3c, 0x00, 0xd2, 0),
                        (0x3d, 1, 1, 0, 3, 4),
                        (0x3e, 1, 1, 0, 3, 4),
                        (0x4e, 10, 10),
                        (0x4f, 2),
                        (0x50, 1),
                        (0x51, 0),
                        (0x52, 0),
                        (0x76, 0, 0),
                    ):
                        q.vmf_send(0x70, 1, *payload)
                        time.sleep(0.45)
                    time.sleep(2.0)

                def _wait_clock():
                    q.vip(parity.CLOCK)
                    clk_ppm = pathlib.Path(tmp) / "clk.ppm"
                    deadline = time.monotonic() + 15
                    while time.monotonic() < deadline:
                        q.screendump(clk_ppm)
                        if _non_black(parity.read_ppm(clk_ppm)[2], 360, 440, 8, 52, 100):
                            return
                        time.sleep(0.5)

                def _clim_handshake(b2, b3, b4, b5):
                    for attempt in range(2):
                        m = q.mark()
                        q.vmf_send(0x70, 1, 0x4c, 1, b2, b3, b4, b5)
                        try:
                            q.wait_serial(rf"data is 74  3  {b2}  {b3}  {b4}  {b5}\b", 12, since=m)
                            break
                        except AssertionError:
                            if attempt == 1:
                                raise
                            # Early boot VMF burst can fill opt/hmi's socket; let it drain, then re-apply.
                            time.sleep(5)
                            _send_climate_setup()
                    # VIP normally echoes 76 2 over CAN; if RH850's CAN backlog drops it,
                    # deliver the ack directly so the HMI test does not flake under load.
                    try:
                        q.wait_serial(rf"data is 76  2  {b2}  {b3}  {b4}  {b5}\b", 8, since=m)
                    except AssertionError:
                        q.vmf_send(0x70, 1, 0x4c, 2, b2, b3, b4, b5)

                step(CLIM_CMD, lambda: q.vip(CLIM_CMD))
                _send_climate_setup()
                _wait_clock()
                # Trigger seat-heater popup overlay (screen 0xa5 = 165) via VIP 0x4c handshake
                step("seat_req", lambda: _clim_handshake(2, 2, 0x0f, 0x0f), expect_page=165)
                # Tap RADIO to dismiss overlay cleanly
                step("seat_dismiss", lambda: q.press("RADIO"))
                _wait_clock()
                # Trigger Climate Main -> Parkheater -> Timer Config -> Timer Range (10..60 bounds)
                step("clim_req2", lambda: _clim_handshake(6, 0x0f, 0x0f, 0x0f), expect_page=31)
                # Parkheater button is index 4 (x=460..572) when OFF/SYNC/REAR/CLEAN AIR/Parkheater/Heater/Setup are shown.
                step("park_open", lambda: q.tap(516, 435), expect_page=33)
                # Adjust row in Parkheater right-hand list (row 2: y=234, x=550) -> Timer Config 0x23 (35)
                step("timer_cfg_open", lambda: q.tap(550, 234), expect_page=35)
                # Duration row (row 3: y=350, x=300) -> Timer Range 0x24 (36)
                step("timer_range_open", lambda: q.tap(300, 350), expect_page=36)
                # Tap '-' at 10 min (should clamp at 10), then '+' (20 min)
                step("range_minus_min", lambda: q.tap(57, 217))
                step("range_plus", lambda: q.tap(742, 217))
                step("range_back", lambda: q.tap(750, 30))
            if case == "ops_geometry":
                adapt = [0] * 48
                adapt[2] = 7

                def _seed_ops():
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.35)
                    for fsg_id in (0x22, 0x26, 0x2d, 0x2e, 0x7b, 0x81, 0x82):
                        q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                        time.sleep(0.35)
                    q.vmf_send(0xa1, 0x13, 0, 0, 0, 1)
                    time.sleep(0.35)
                    for payload in (
                        (0x42, 5, 5),
                        (0x43, 5, 5),
                        (0xa0, 0),
                        (0xa6, 0),
                        (0x00, 0),
                        (0x09, 0),
                        (0x0c, 4, 4, 0, 0),
                        (0x01, 15, 30, 45, 60),
                        (0x03, 16, 31, 75, 255),
                        (0x05, 1, 1, 1, 1),
                        (0x06, 2, 2, 2, 2),
                        (0x07, 1, 1, 1, 1),
                        (0x08, 2, 2, 2, 2),
                    ):
                        q.vmf_send(0x70, 1, *payload)
                        time.sleep(0.35)
                    time.sleep(2.0)

                def _open_ops_retry(mode):
                    for attempt in range(3):
                        m = q.mark()
                        q.vmf_send(0x70, 1, 0x4b, 2, mode, 0)
                        try:
                            q.wait_serial(r"vcar_ops page Start", 45, since=m)
                            return
                        except AssertionError as exc:
                            if attempt == 2:
                                raise _BootRetry(str(exc)) from exc
                            time.sleep(3)
                            _seed_ops()

                # Wait for Radio's boot clock & FM presets to settle before opening OPS so
                # closing OPS back to Radio compares settled frames on both sides.
                _wait_radio_ready(allow_reselect=True)
                _seed_ops()
                # 1. 8K layout with threshold distances
                step("ops_8k", lambda: _open_ops_retry(1), expect_page=26)

                # 2. 360-degree layout with side bars (side stat=2 -> red/amber, front/rear stat=1 -> gray)
                def _to_360():
                    m = q.mark()
                    q.vmf_send(0x70, 1, 0x0c, 4, 4, 4, 4)
                    time.sleep(0.5)
                    q.vmf_send(0x70, 1, 0x02, 10, 25, 40, 55)
                    time.sleep(0.5)
                    q.vmf_send(0x70, 1, 0x04, 15, 30, 60, 255)
                    if side == "stock":
                        q.wait_serial(r"MSG_BAP_IPCL_PARK_SPACE_LEFT:lsv = 15[\s\S]*?setLSH", 45, since=m)
                    else:
                        q.wait_serial(r"data is 4\s+15\s+30\s+60\s+255\b", 30, since=m)
                        time.sleep(0.5)
                step("ops_360", _to_360)

                # 3. Defect (0x0f) & blocked (0x0d) sensor faults + warning banner
                def _to_fault():
                    m = q.mark()
                    q.vmf_send(0x70, 1, 0x05, 0x0f, 0x0d, 1, 1)
                    time.sleep(0.5)
                    q.vmf_send(0x70, 1, 0x08, 1, 0x0d, 0x0f, 1)
                    if side == "stock":
                        q.wait_serial(r"MSG_BAP_IPCL_SENSOR_LEFT:lsv = 1, lsvm = 13[\s\S]*?setLSH", 45, since=m)
                    else:
                        q.wait_serial(r"data is 8\s+1\s+13\s+15\s+1\b", 30, since=m)
                        time.sleep(0.5)
                step("ops_fault", _to_fault)

                # 4. 4K + trailer
                def _to_4k_trailer():
                    m = q.mark()
                    for p in (
                        (0x0c, 0, 0, 0, 0),
                        (0x05, 1, 1, 1, 1),
                        (0x07, 1, 1, 1, 1),
                        (0x08, 1, 1, 1, 1),
                        (0x09, 1),
                    ):
                        q.vmf_send(0x70, 1, *p)
                        time.sleep(0.6)
                    if side == "stock":
                        q.wait_serial(r"MSG_BAP_IPCL_TRAILER_CONNECTED", 45, since=m)
                    else:
                        q.wait_serial(r"data is 9\s+1\b", 30, since=m)
                        time.sleep(1.0)
                step("ops_4k_trailer", _to_4k_trailer)

                # 5. Malformed sensor count -> 4K fallback
                def _to_malformed():
                    q.vmf_send(0x70, 1, 0x09, 0)
                    time.sleep(0.2)
                    q.vmf_send(0x70, 1, 0x0c, 5, 0, 0xff, 0)
                step("ops_malformed", _to_malformed)

                # Close OPS cleanly
                step("ops_close", lambda: q.vmf_send(0x70, 1, 0x4b, 2, 0, 0))

                # 6. On MQB, exercise PDC Setup (0x10)
                if PROFILE == "mqb":
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.2)
                    q.vmf_send(0x70, 1, 0x0c, 4, 4, 0, 0)
                    time.sleep(0.2)
                    q.vmf_send(0x70, 1, 0x42, 5, 5)
                    time.sleep(0.2)
                    q.vmf_send(0x70, 1, 0xa0, 0)
                    time.sleep(0.5)
                    step("voice", lambda: q.press("VOICE"), expect_page=10)
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.4)
                    step("car_setup", lambda: q.tap(750, 440), expect_page=23)
                    # Only Parking & manoeuvring (adapt[2]=7) + Factory settings shown; row 0 (y=98)
                    step("pdc_open", lambda: q.tap(300, 98), expect_page=16)
                    # Row 1 (y=166): Front volume expand slider
                    step("pdc_expand", lambda: q.tap(300, 166))
                    # Plus button with scrollbar shown: x=0x273..0x2c3 (center 667), y=192..267 (center 229)
                    step("pdc_plus", lambda: q.tap(667, 229))
                    # Row 0 (y=98): Activate automatically toggle
                    step("pdc_auto", lambda: q.tap(300, 98))
                    step("pdc_back", lambda: q.tap(750, 30))
            if case == "ops_priority":
                _wait_radio_ready(allow_reselect=True)
                adapt = [0] * 48
                adapt[2] = 7
                q.vmf_send(0x70, 1, 0x70, *adapt)
                time.sleep(0.25)
                for fsg_id in (0x22, 0x26, 0x2d, 0x2e, 0x7b, 0x81, 0x82):
                    q.vmf_send(0x70, 1, 0x0a, fsg_id, 2, 0)
                    time.sleep(0.2)
                for payload in (
                    (0x0c, 4, 4, 0, 0),
                    (0x00, 0),
                    (0x09, 0),
                    (0x01, 30, 45, 60, 75),
                    (0x03, 30, 45, 60, 75),
                    (0x05, 1, 1, 1, 1),
                    (0x07, 1, 1, 1, 1),
                ):
                    q.vmf_send(0x70, 1, *payload)
                    time.sleep(0.2)
                time.sleep(1.0)
                if PROFILE == "mqb":
                    step("voice", lambda: q.press("VOICE"), expect_page=10)
                    q.vmf_send(0x70, 1, 0x70, *adapt)
                    time.sleep(0.4)
                # Open OPS popup (mode 1)
                step("ops_open", lambda: q.vmf_send(0x70, 1, 0x4b, 2, 1, 0), expect_page=26)
                # Tap Mute (x=58, y=391) -> 8f:24 01 01
                step("ops_mute", lambda: q.tap(58, 391))
                # Tap Cancel (x=750, y=31) -> 8f:24 49 04 01; VIP may or may not echo 0x4b 2 0 0
                step("ops_cancel", lambda: q.tap(750, 31))
                # Deliver close ack if VIP did not close OPS automatically, then confirm underlying page
                if not re.search(r"vcar_ops Page End", "\n".join(events["ops_cancel"]["trace"])):
                    step("ops_close", lambda: q.vmf_send(0x70, 1, 0x4b, 2, 0, 0))
                # Reopen OPS (mode 2) and drop KL_15 via PA_OUT_DEV_STS (0x0c:0x04 -> ACC=1, IGN=0)
                step("ops_reopen", lambda: q.vmf_send(0x70, 1, 0x4b, 2, 2, 0), expect_page=26)
                step("ops_kl15_off", lambda: q.vmf_send(0x0c, 4, 0x01, 0x00))
                # Restore KL_15 (ACC=1, IGN=1)
                q.vmf_send(0x0c, 4, 0x05, 0x00)
                time.sleep(0.5)
            if case == "entry":
                _wait_radio_ready(allow_reselect=True)
                # pwr_agent sends 0x0c:0x12 [bt_coding] at wakeState=2, and opt/bt sends
                # 0x20:0x16 (TM_BT_ON_NOTIFY_MSGID) asynchronously during boot. Pin both
                # deterministically on both sides to remove boot races (146 vs 99 / BT off).
                q.vmf_send(0x0c, 0x12, 1)
                time.sleep(0.3)
                q.vmf_send(0x20, 0x16, 0, 0, 0, 0)
                time.sleep(0.5)
            def _hold_voice():
                # Hold VOICE until the guest's 2000 ms long-press timer actually fires
                # (immune to 1-vCPU TCG guest-clock skew vs fixed wall-clock sleep).
                m = q.mark()
                q.vip("BTN VOICE 1")
                try:
                    q.wait_serial(r"hard_key_long_press", 20, since=m)
                finally:
                    q.vip("BTN VOICE 0")

            sources = ("RADIO", "MEDIA", "PHONE") if case == "entry" else ()
            for source in sources:
                step(source, lambda: q.press(source))
                step(source + "_voice", lambda: q.press("VOICE"), expect_page=10 if PROFILE == "mqb" else None)
                step(source + "_hold", _hold_voice, expect_page=10 if PROFILE == "mqb" else None)
                step(source + "_repeat", lambda: q.press("VOICE"), expect_page=10 if PROFILE == "mqb" else None)
                if PROFILE == "mqb":
                    step(source + "_setup", lambda: q.tap(750, 440), expect_page=23)
                    step(source + "_back", lambda: q.tap(750, 30))
            if not any("@VMF_TEST_RCV: data is" in line for event in events.values()
                       for line in event["trace"]):
                raise AssertionError(f"{side} recorded no VMF traffic")
            if q.serial_text().count("[HMI_START]HMI main start") != 1:
                raise AssertionError(f"{side} unexpected HMI start count")
        except AssertionError as exc:
            if "RH850 CAN backlog full" in q.serial_text():
                raise _BootRetry(f"{side} RH850 CAN backlog full: {exc}") from exc
            raise
        finally:
            (out / "serial.txt").write_text(q.serial_text())
            (out / "events.json").write_text(json.dumps(events, indent=2))
    return frames, events


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class CarParity(unittest.TestCase):
    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_vehicle_round_trip(self):
        stock, expected = capture(None, "stock", "units")
        ours, actual = capture(str(tuner.HMI), "ours", "units")
        for label, events in (("stock", expected), ("ours", actual)):
            self.assertEqual(events["units"]["pages"][-1:], ["241"])
            for name, event in events.items():
                with self.subTest(side=label, step=name):
                    traffic = [(int(g), int(s), bytes(map(int, data.split())).hex())
                               for g, s, data in re.findall(
                                   r"group id is (143|112), message id is (36|1)\.\s*"
                                   r"@VMF_TEST_RCV: data is ([0-9 ]+)", "\n".join(event["trace"]))]
                    if name in ("miles", "fahrenheit", "control"):
                        tx, replies = {"miles": ("03010000", ["170100"]),
                                       "fahrenheit": ("02010000", ["1601", "5502ba0101"]),
                                       "control": (None, ["3001"])}[name]
                        self.assertEqual(event["ipcl_0c_02"], replies)
                        ordered = [(143, 36, tx)] if tx else []
                        ordered.extend((112, 1, data.ljust(8, "0")) for data in replies)
                        self.assertEqual(traffic, ordered)
                    else:
                        self.assertFalse(any(g == 143 and s == 36 for g, s, _ in traffic))
        for name in ("miles", "fahrenheit"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    def test_car_headline(self):
        stock, _ = capture(None, "stock", "headline")
        ours, _ = capture(str(tuner.HMI), "ours", "headline")

        def headline(frame):
            return b"".join(frame[(y * 800 + 680) * 3:(y + 1) * 800 * 3] for y in range(40))

        self.assertEqual(len({headline(frame) for frame in stock.values()}), 4)
        self.assertTrue(headline(stock["warm"]) == headline(stock["recovery"]))
        for name, pixels in stock.items():
            with self.subTest(step=name):
                match, count, _ = parity.compare(pixels, ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)
                self.assertTrue(headline(pixels) == headline(ours[name]), "temperature pixels differ")

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_trip_status(self):
        stock, expected = capture(None, "stock", "trip")
        ours, actual = capture(str(tuner.HMI), "ours", "trip")
        for label, side in (("stock", expected), ("ours", actual)):
            for command, payload in TRIP.items():
                with self.subTest(side=label, command=command):
                    self.assertIn(payload, side[command]["ipcl_0c_02"])
                    data = r" +".join(map(str, bytes.fromhex(payload)))
                    self.assertRegex("\n".join(side[command]["trace"]) + "\n",
                                     r"@VMF_TEST_RCV: group id is 112, message id is 1\.\s*"
                                     r"@VMF_TEST_RCV: data is " + data + r" *\n")
        previous = stock["voice"]
        for command in TRIP:
            with self.subTest(frame=command):
                self.assertTrue(stock[command] != previous, "stale stock frame")
                match, count, _ = parity.compare(stock[command], ours[command], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)
            previous = stock[command]
        for command in (*TRIP_EXTRA, "next_trip"):
            with self.subTest(frame=command):
                match, count, _ = parity.compare(stock[command], ours[command], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)
        self.assertEqual(expected["voice"]["pages"][-1:], ["10"])
        self.assertEqual(actual["voice"]["pages"][-1:], ["10"])

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_car_menu_coding(self):
        stock, expected = capture(None, "stock", "car_menu_coding")
        ours, actual = capture(str(tuner.HMI), "ours", "car_menu_coding")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["tires_open"]["pages"][-1:], ["27"])
                self.assertEqual(side["sight_open"]["pages"][-1:], ["24"])
                self.assertEqual(side["openclose_open"]["pages"][-1:], ["15"])
                self.assertEqual(side["light_open"]["pages"][-1:], ["88"])
                tx = re.findall(r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)",
                                "\n".join(side["sight_toggle"]["trace"]))
                self.assertTrue(tx, f"{label} sight_toggle sent no 8f:24 command")
        for name in ("car_setup", "tires_open", "sight_open", "sight_toggle",
                     "openclose_open", "light_open"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_personalization(self):
        stock, expected = capture(None, "stock", "personalization")
        ours, actual = capture(str(tuner.HMI), "ours", "personalization")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["pers_open"]["pages"][-1:], ["17"])
                self.assertEqual(side["pers_edit"]["pages"][-1:], ["19"])
                self.assertEqual(side["pers_copy"]["pages"][-1:], ["18"])
                self.assertEqual(side["pers_rename"]["pages"][-1:], ["245"])
                # Must not write Setup PSS
                all_trace = "\n".join(line for ev in side.values() for line in ev["trace"])
                self.assertNotIn("group id is 62", all_trace)
        for name in ("car_setup", "pers_open", "pers_edit", "pers_copy", "pers_rename"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_car_factory(self):
        stock, expected = capture(None, "stock", "car_factory")
        ours, actual = capture(str(tuner.HMI), "ours", "car_factory")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["factory_open"]["pages"][-1:], ["11"])
                tx_cancel = re.findall(r"group id is 143, message id is 36\.",
                                       "\n".join(side["factory_cancel"]["trace"]))
                self.assertFalse(tx_cancel, f"{label} Cancel sent a BAP command")
                tx_ok = re.findall(r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)",
                                   "\n".join(side["factory_confirm"]["trace"]))
                self.assertTrue(tx_ok, f"{label} Reset sent no 8f:24 command")
                all_trace = "\n".join(line for ev in side.values() for line in ev["trace"])
                self.assertNotIn("group id is 62", all_trace)
        for name in ("car_setup", "factory_open", "factory_all_pop", "factory_cancel", "factory_confirm"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_service_interval(self):
        stock, expected = capture(None, "stock", "service")
        ours, actual = capture(str(tuner.HMI), "ours", "service")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                ev = side[SERVICE_CMD]["ipcl_0c_02"]
                self.assertTrue(any(p.startswith("1c02012c") for p in ev), f"missing oil days in {ev}")
                self.assertEqual(side["service_page"]["pages"][-1:], ["22"])
        for name in ("car_setup", "service_page", "service_back"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_car_media(self):
        stock, expected = capture(None, "stock", "car_media")
        ours, actual = capture(str(tuner.HMI), "ours", "car_media")
        for name in ("car_with_usb", "usb_miniplayer", "car_with_radio", "radio_miniplayer"):
            with self.subTest(frame=name):
                # Ignore async GStreamer USB error popups (ShowPage 81) whose timing varies.
                self.assertEqual([p for p in actual[name]["pages"] if p != "81"],
                                 [p for p in expected[name]["pages"] if p != "81"])
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    def test_entry(self):
        stock, expected = capture(None, "stock")
        ours, actual = capture(str(tuner.HMI), "ours")
        for name, pixels in stock.items():
            with self.subTest(step=name):
                pages = expected[name]["pages"]
                if name.endswith(("_voice", "_hold", "_repeat")):
                    key = 3 if PROFILE == "mqb" else 5
                    states = re.findall(rf"HandleLPCLHardKey msg.para\[2\]={key},msg.para\[3\]=(\d+)",
                                        "\n".join(expected[name]["trace"]))
                    self.assertTrue(states, f"missing translated stock key {key}")
                    if name.endswith("_hold"):
                        # Release (2) can arrive between long press (5) and long release (6).
                        self.assertEqual([s for s in states if s in ("5", "6")], ["5", "6"])
                if PROFILE == "mqb":
                    if name == "PHONE_voice" and expected["PHONE"]["pages"][-1:] == ["146"]:
                        # VOICE dismisses PhoneNotInstalled over Car without a new ShowPage.
                        self.assertEqual(pages, [])
                    elif name.endswith(("_voice", "_repeat", "_hold")):
                        self.assertEqual(pages[-1:], ["10"])
                    elif name.endswith("_setup"):
                        self.assertEqual(pages[-1:], ["23"])
                if PROFILE == "pq":
                    self.assertNotIn("10", pages)
                if name.endswith(("_setup", "_back")):
                    previous = name.rsplit("_", 1)[0] + ("_repeat" if name.endswith("_setup") else "_setup")
                    self.assertTrue(pixels != stock[previous], f"stale stock frame at {name}")
                    self.assertTrue(ours[name] != ours[previous], f"stale recreated frame at {name}")
                self.assertEqual(actual[name]["pages"], pages)
                modes = r"InsertAudioMode TargetMode=(\d+)"
                self.assertEqual(re.findall(modes, "\n".join(actual[name]["trace"])),
                                 re.findall(modes, "\n".join(expected[name]["trace"])))
                match, count, _ = parity.compare(pixels, ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_climate_route(self):
        stock, expected = capture(None, "stock", "climate_route")
        ours, actual = capture(str(tuner.HMI), "ours", "climate_route")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["car_climate_open"]["pages"][-1:], ["8"])
                self.assertEqual(side["clim_req"]["pages"][-1:], ["31"])
                self.assertEqual(side["clim_setup_open"]["pages"][-1:], ["32"])
                tx = re.findall(r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)",
                                "\n".join(side["clim_req"]["trace"]))
                self.assertTrue(tx, f"{label} clim_req sent no 8f:24 handshake ack")
        for name in ("car_climate_open", "clim_req", "clim_setup_open", "clim_dismiss"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB vehicle simulator only")
    def test_climate_limits(self):
        stock, expected = capture(None, "stock", "climate_limits")
        ours, actual = capture(str(tuner.HMI), "ours", "climate_limits")
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["seat_req"]["pages"][-1:], ["165"])
                self.assertEqual(side["park_open"]["pages"][-1:], ["33"])
                self.assertEqual(side["timer_cfg_open"]["pages"][-1:], ["35"])
                self.assertEqual(side["timer_range_open"]["pages"][-1:], ["36"])
                tx_plus = re.findall(r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)",
                                     "\n".join(side["range_plus"]["trace"]))
                self.assertTrue(tx_plus, f"{label} range_plus sent no 8f:24 duration command")
        for name in ("seat_req", "seat_dismiss", "park_open", "timer_cfg_open", "timer_range_open", "range_plus"):
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    def test_ops_geometry(self):
        stock, expected = capture(None, "stock", "ops_geometry")
        ours, actual = capture(str(tuner.HMI), "ours", "ops_geometry")
        bap_re = r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)"
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["ops_8k"]["pages"][-1:], ["26"])
                if PROFILE == "mqb":
                    self.assertEqual(side["pdc_open"]["pages"][-1:], ["16"])
                    tx_plus = re.findall(bap_re, "\n".join(side["pdc_plus"]["trace"]))
                    tx_auto = re.findall(bap_re, "\n".join(side["pdc_auto"]["trace"]))
                    self.assertTrue(any(t.strip().startswith("17 ") for t in tx_plus),
                                    f"{label} pdc_plus missing 0x11 TX: {tx_plus}")
                    self.assertTrue(any(t.strip().startswith("170 ") for t in tx_auto),
                                    f"{label} pdc_auto missing 0xaa TX: {tx_auto}")
        if PROFILE == "mqb":
            self.assertEqual(
                [t.strip() for t in re.findall(bap_re, "\n".join(actual["pdc_plus"]["trace"]))],
                [t.strip() for t in re.findall(bap_re, "\n".join(expected["pdc_plus"]["trace"]))],
            )
            self.assertEqual(
                [t.strip() for t in re.findall(bap_re, "\n".join(actual["pdc_auto"]["trace"]))],
                [t.strip() for t in re.findall(bap_re, "\n".join(expected["pdc_auto"]["trace"]))],
            )
        frames = ["ops_8k", "ops_360", "ops_fault", "ops_4k_trailer", "ops_malformed", "ops_close"]
        if PROFILE == "mqb":
            frames.extend(["pdc_open", "pdc_expand", "pdc_plus", "pdc_auto", "pdc_back"])
        for name in frames:
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    def test_ops_priority(self):
        stock, expected = capture(None, "stock", "ops_priority")
        ours, actual = capture(str(tuner.HMI), "ours", "ops_priority")
        bap_re = r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)"
        aud_re = r"group id is 60, message id is (\d+)\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)"
        for label, side in (("stock", expected), ("ours", actual)):
            with self.subTest(side=label):
                self.assertEqual(side["ops_open"]["pages"][-1:], ["26"])
                self.assertEqual(side["ops_reopen"]["pages"][-1:], ["26"])
                tx_mute = [t.strip() for t in re.findall(bap_re, "\n".join(side["ops_mute"]["trace"]))]
                tx_cancel = [t.strip() for t in re.findall(bap_re, "\n".join(side["ops_cancel"]["trace"]))]
                tx_kl15 = [t.strip() for t in re.findall(bap_re, "\n".join(side["ops_kl15_off"]["trace"]))]
                self.assertTrue(any(re.match(r"^1\s+1\b", t) for t in tx_mute),
                                f"{label} ops_mute missing 01 01 TX: {tx_mute}")
                self.assertTrue(any(re.match(r"^73\s+4\s+1\b", t) for t in tx_cancel),
                                f"{label} ops_cancel missing 49 04 01 TX: {tx_cancel}")
                self.assertFalse(tx_kl15, f"{label} ops_kl15_off sent unexpected BAP TX: {tx_kl15}")
        for key in ("ops_mute", "ops_cancel"):
            self.assertEqual(
                [t.strip() for t in re.findall(bap_re, "\n".join(actual[key]["trace"]))],
                [t.strip() for t in re.findall(bap_re, "\n".join(expected[key]["trace"]))],
            )
        self.assertEqual(
            re.findall(aud_re, "\n".join(actual["ops_kl15_off"]["trace"])),
            re.findall(aud_re, "\n".join(expected["ops_kl15_off"]["trace"])),
        )
        frames = ["ops_open", "ops_mute", "ops_cancel", "ops_reopen", "ops_kl15_off"]
        if "ops_close" in stock and "ops_close" in ours:
            frames.insert(3, "ops_close")
        for name in frames:
            with self.subTest(frame=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)

    @unittest.skipUnless(PROFILE == "mqb", "MQB Car route")
    def test_car_source_return(self):
        stock, expected = capture(None, "stock", "source_return")
        ours, actual = capture(str(tuner.HMI), "ours", "source_return")
        self.assertEqual(expected["car_open"]["pages"][-1:], ["10"])
        self.assertEqual(expected["cover_setup"]["pages"][-1:], ["238"])
        self.assertEqual(expected["cover_call"]["pages"][-1:], ["185"])
        self.assertTrue(stock["dismiss_setup"] != stock["cover_setup"], "SETUP did not dismiss")
        self.assertTrue(stock["return_car_media"] != stock["switch_media"], "Car did not return after Media")
        self.assertTrue(stock["return_car_radio"] != stock["switch_radio"], "Car did not return after Radio")
        modes = r"InsertAudioMode TargetMode=(\d+)"
        for name, pixels in stock.items():
            with self.subTest(step=name):
                self.assertEqual(actual[name]["pages"], expected[name]["pages"])
                self.assertEqual(re.findall(modes, "\n".join(actual[name]["trace"])),
                                 re.findall(modes, "\n".join(expected[name]["trace"])))
                match, count, _ = parity.compare(pixels, ours[name], parity.build_mask([]))
                self.assertGreaterEqual(match / count, 0.995)


class CarTrace(unittest.TestCase):
    def test_interleaved_events(self):
        q = tuner.Rcd330Qemu()
        sender, receiver = socket.socketpair()
        with sender, receiver:
            sender.sendall(b"EVT CAR 53020280\r\nOK CAR_RANGE\nEVT TUNER 0102\nEVT CAR 1c02012c\n")
            sender.shutdown(socket.SHUT_WR)
            q._drain_vip(receiver)
        self.assertEqual(list(q._vip_replies), ["OK CAR_RANGE"])
        self.assertEqual(q.tuner_events(), [("RX", b"\x01\x02")])
        self.assertEqual(q.car_events(), [bytes.fromhex("53020280"), bytes.fromhex("1c02012c")])
        self.assertEqual(q.car_events(1), [bytes.fromhex("1c02012c")])
