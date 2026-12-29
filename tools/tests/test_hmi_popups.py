"""Compare popup screens and priority arbitration on disposable dual-QEMU boots."""
import os
import pathlib
import re
import sys
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_phone as phone_test
import test_hmi_sound as sound

tuner, parity = sound.tuner, sound.parity
RUN = os.getenv("HMI_POPUP_RUN", "final")
if not re.fullmatch(r"[a-zA-Z0-9_-]+", RUN):
    raise ValueError("Invalid HMI_POPUP_RUN")
OUT = sound.OUT.parent.parent / "popups" / sound.OUT.name / RUN


def capture_system_popups(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _popup_band(pixels, w):
                    # Rows y=45..175 cover the popup box while excluding the top clock bar (y=0..40).
                    return pixels[45 * w * 3 : 175 * w * 3]

                def _popup_roi(pixels, w):
                    # Rows y=15..45, cols x=150..340 hold popup line 0 text while staying
                    # clear of the radio clock (x=360..440), frequency (y=60..110), and temp.
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def _has_border_y(pixels, w, y):
                    off = (y * w + 50) * 3
                    return pixels[off] > 80 and pixels[off + 1] > 80 and pixels[off + 2] > 80

                def step(name, action, expect_page=None, delay=8.0, wait_change=True, timeout=None,
                         stable_interval=0.75, stable_frames=3, expect_band_from=None,
                         use_roi=False, expect_border_y=None, retry_action=False, wait_pred=None):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    if wait_pred is not None:
                        q.screendump(path)
                        w, h, pixels = parity.read_ppm(path)
                        wait_timeout = timeout or max(30, parity.STEP_TIMEOUT_S)
                        deadline = time.monotonic() + wait_timeout
                        while not wait_pred(pixels, w) and time.monotonic() < deadline:
                            time.sleep(stable_interval)
                            q.screendump(path)
                            w, h, pixels = parity.read_ppm(path)
                        if not wait_pred(pixels, w):
                            raise RuntimeError(f"[{side}] step {name!r}: wait_pred timed out after {wait_timeout}s")
                    else:
                        q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                        w, h, pixels = parity.read_ppm(path)
                        region = _popup_roi if use_roi else _popup_band
                        if expect_band_from is not None and expect_band_from in frames:
                            target = region(frames[expect_band_from], w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            last_retry = time.monotonic()
                            while region(pixels, w) != target and time.monotonic() < deadline:
                                if retry_action and time.monotonic() - last_retry >= 10.0:
                                    action(q)
                                    last_retry = time.monotonic()
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                        elif wait_change and frames:
                            prev = region(next(reversed(frames.values())), w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            while (region(pixels, w) == prev or
                                   (expect_border_y is not None and not _has_border_y(pixels, w, expect_border_y))) \
                                    and time.monotonic() < deadline:
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                # Sync to FM1 tuner screen on both boots so base layer is identical.
                tuner.tuner_resync(q)
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                step("radio", lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                     delay=12.0, wait_change=True, timeout=45)
                frames.pop("_pre", None)
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue

                # 1. Show OPS error popup (0x66 -> screen 0x95 = 149, prio 25, dismiss=0)
                # via BAP 0x70:0x01 {0x0a, 0x25, 0x01, 0x01}.
                step("ops_error", lambda q: q.vmf_send(0x70, 1, 0x0a, 0x25, 0x01, 0x01),
                     expect_page=149, delay=10.0, timeout=60, use_roi=True)

                # 2. Preempt OPS error (prio 25, dismiss=0) with higher-priority thermal
                # high warning (0x69 -> screen 0x98 = 152, prio 20) via 0x0c:0x07.
                step("thermal_high", lambda q: q.vmf_send(0x0c, 7, 0, 80, 0, 0, 0, 40, 0, 40, 3),
                     expect_page=152, delay=10.0, timeout=60, use_roi=True, expect_border_y=102)

                # 3. Return temperature to normal (state 2, disp=40) -> closes 0x69 (after 2s hold)
                # and restores OPS error popup (screen 149) underneath.
                step("ops_restored", lambda q: q.vmf_send(0x0c, 7, 0, 40, 0, 0, 0, 40, 0, 40, 2),
                     delay=8.0, timeout=60, expect_band_from="ops_error")

                # 4. Dismiss OPS error by tapping its OK button (x=71..729, y=97..166).
                q.vip(parity.CLOCK)
                step("ops_dismissed", lambda q: q.tap(400, 131), delay=6.0, timeout=60,
                     expect_band_from="radio", retry_action=True)

                # 5. Battery low confirm (0x6b -> screen 0xbe = 190, prio 35) via 0xa2:0x06.
                # On PQ (platform 1), battery popups require ignition=0; switch VIP to CL_S
                # (IGN 1 = ACC on, KL.15 off) so periodic VIP CAN status keeps ign=0.
                if sound.OUT.name == "pq":
                    q.vip("IGN 1")
                    time.sleep(2)
                    q.vmf_send(0x0c, 4, 0x01, 0x00, 0x00, 0x00)
                    time.sleep(1)

                def _send_battery(warn1, warn2):
                    return lambda q: q.vmf_send(0xa2, 6, 0, 0, warn1, warn2, *([0] * 28))

                step("battery_confirm", _send_battery(1, 0), expect_page=190,
                     delay=4.5, stable_interval=0.6, stable_frames=2, use_roi=True)

                # 6. Escalate to battery shutdown alert (0x64 -> screen 0x93 = 147, prio 20),
                # which closes 0x6b and shows 0x64 (5 s auto-close: capture promptly once text draws).
                def _shutdown_drawn(pixels, w):
                    if not _has_border_y(pixels, w, 102):
                        return False
                    roi_bright = sum(
                        1 for y in range(55, 92) for x in range(180, 620, 2)
                        if pixels[(y * w + x) * 3] > 80 or pixels[(y * w + x) * 3 + 1] > 80
                        or pixels[(y * w + x) * 3 + 2] > 80
                    )
                    return roi_bright >= 60

                step("battery_shutdown", _send_battery(1, 1), expect_page=147,
                     delay=0.3, stable_interval=0.25, wait_pred=_shutdown_drawn, timeout=20)

                # 7. Clear battery warnings -> closes 0x64 and restores radio.
                q.vip(parity.CLOCK)
                step("battery_cleared", _send_battery(0, 0), delay=6.0, timeout=45,
                     expect_band_from="radio")

                return frames
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


def capture_safecode_flow(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _full_band(pixels, w):
                    return pixels[45 * w * 3 : 480 * w * 3]

                def _popup_roi(pixels, w):
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def step(name, action, expect_page=None, delay=6.0, wait_change=True, timeout=None,
                         stable_interval=0.6, stable_frames=2, expect_band_from=None, use_roi=False,
                         wait_pred=None):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    if wait_pred is not None:
                        q.screendump(path)
                        w, h, pixels = parity.read_ppm(path)
                        wait_timeout = timeout or max(30, parity.STEP_TIMEOUT_S)
                        deadline = time.monotonic() + wait_timeout
                        while not wait_pred(pixels, w) and time.monotonic() < deadline:
                            time.sleep(stable_interval)
                            q.screendump(path)
                            w, h, pixels = parity.read_ppm(path)
                        if not wait_pred(pixels, w):
                            raise RuntimeError(f"[{side}] step {name!r}: wait_pred timed out after {wait_timeout}s")
                    else:
                        q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                        w, h, pixels = parity.read_ppm(path)
                        region = _popup_roi if use_roi else _full_band
                        if expect_band_from is not None and expect_band_from in frames:
                            target = region(frames[expect_band_from], w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            while region(pixels, w) != target and time.monotonic() < deadline:
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                        elif wait_change and frames:
                            prev = region(next(reversed(frames.values())), w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            while region(pixels, w) == prev and time.monotonic() < deadline:
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                # Sync to FM1 tuner screen on both boots so base layer is identical.
                tuner.tuner_resync(q)
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                step("radio", lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                     delay=12.0, wait_change=True, timeout=45)
                frames.pop("_pre", None)
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue

                # Switch App-Connect coding to region mode 2 (ROW, where SafeCode is active)
                # and seed SafeCode PIN "1234", remaining attempts = 2, assembly count = 5.
                q.vmf_send(0x72, 0x04, 0, 4, 0, 2, 0, 0)
                time.sleep(1.0)
                q.vmf_send(0x72, 0xc9, 0x58, 0, 0, 0, 0, 0, 5, 0, 1, 2, 3, 4)
                q.vmf_send(0x72, 0xc9, 0x59, 0, 0, 0, 0, 0, 1, 2)
                q.vmf_send(0x72, 0xc9, 0x5c, 0, 0, 0, 0, 0, 2, 1, 5)
                time.sleep(1.0)

                # 1. Lock SafeCode via BAP 0xa2:0x09 {1, 1} -> shows VSystemSafecodeInputPage (0xe8 = 232).
                def _safecode_keypad_drawn(pixels, w):
                    # SafeCode keypad draws a gray PIN box at y=80..120, x=220..500 and orange header line at y=60.
                    box_gray = sum(
                        1 for y in range(85, 115, 3) for x in range(250, 480, 10)
                        if 35 <= pixels[(y * w + x) * 3] <= 90
                        and 35 <= pixels[(y * w + x) * 3 + 1] <= 90
                        and 35 <= pixels[(y * w + x) * 3 + 2] <= 90
                    )
                    return box_gray >= 150

                step("safecode_input", lambda q: q.vmf_send(0xa2, 9, 1, 1),
                     expect_page=232, delay=1.0, stable_interval=0.5,
                     wait_pred=_safecode_keypad_drawn, timeout=60)

                # 2. Verify non-SafeCode popup (OPS error 0x66 -> screen 149) is blocked while locked.
                block_mark = q.mark()
                q.vmf_send(0x70, 1, 0x0a, 0x25, 0x01, 0x01)
                time.sleep(2.5)
                if "VPageManager::ShowPage 149" in q.serial_text()[block_mark:]:
                    raise AssertionError(f"{side}: OPS error popup 149 was not blocked while SafeCode locked")

                # 3. Enter wrong PIN "1111" (digit '1' at x=265, y=183) and tap OK (x=538, y=424)
                # -> shows VSafecodeIncorrectPopupPage (0x71 -> screen 0xd9 = 217, 2 s auto-close).
                def _enter_wrong_pin_and_ok(q):
                    for _ in range(4):
                        q.tap(265, 183)
                        time.sleep(1.0)
                    q.tap(538, 424)

                def _safecode_incorrect_drawn(pixels, w):
                    # "Code incorrect." banner replaces the left-aligned "Anti-theft code" title
                    # with centered text (x=300..500, y=15..45) and leaves x=25..150 black.
                    left_bright = sum(
                        1 for y in range(15, 45) for x in range(25, 150, 2)
                        if pixels[(y * w + x) * 3] > 80
                    )
                    if left_bright >= 20:
                        return False
                    mid_bright = sum(
                        1 for y in range(15, 45) for x in range(300, 500, 2)
                        if pixels[(y * w + x) * 3] > 80
                    )
                    return mid_bright >= 60

                step("safecode_incorrect", _enter_wrong_pin_and_ok,
                     expect_page=217, delay=0.2, stable_interval=0.2,
                     wait_pred=_safecode_incorrect_drawn, timeout=20)

                # Wait for 0xd9 (2 s auto-close) to dismiss back to 0xe8, then tap OK again
                # (input still holds "1111"; attempts 1 -> 0 -> 0xd9 -> on End opens 0xda = 218 locked).
                time.sleep(3.5)
                step("safecode_locked", lambda q: q.tap(538, 424),
                     expect_page=218, delay=4.0, timeout=60, use_roi=True)

                # 4. Unlock via BAP 0xa2:0x09 {1, 0} -> closes 0xda and 0xe8, restoring radio.
                q.vip(parity.CLOCK)
                step("safecode_unlocked", lambda q: q.vmf_send(0xa2, 9, 1, 0),
                     delay=6.0, timeout=45, expect_band_from="radio")

                return frames
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


def capture_mqb_fpa_and_tpms_popups(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        tx_cmds = []
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _full_band(pixels, w):
                    return pixels[45 * w * 3 : 480 * w * 3]

                def _popup_roi(pixels, w):
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def _text_drawn_in_banner(pixels, w):
                    # Count bright pixels in popup line-0 text area (y=15..45, x=150..340).
                    n = 0
                    for y in range(15, 45):
                        for x in range(150, 340):
                            off = (y * w + x) * 3
                            if pixels[off] > 80 or pixels[off + 1] > 80 or pixels[off + 2] > 80:
                                n += 1
                    return n >= 150

                def step(name, action, expect_page=None, delay=6.0, wait_change=True, timeout=None,
                         stable_interval=0.6, stable_frames=2, expect_band_from=None, use_roi=False,
                         wait_pred=None):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                    w, h, pixels = parity.read_ppm(path)
                    region = _popup_roi if use_roi else _full_band
                    if wait_pred is not None:
                        wait_timeout = timeout or max(45, parity.STEP_TIMEOUT_S)
                        deadline = time.monotonic() + wait_timeout
                        while not wait_pred(pixels, w) and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                        if not wait_pred(pixels, w):
                            raise RuntimeError(f"[{side}] step {name!r}: wait_pred timed out after {wait_timeout}s")
                    elif expect_band_from is not None and expect_band_from in frames:
                        target = region(frames[expect_band_from], w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        while region(pixels, w) != target and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    elif wait_change and frames:
                        prev = region(next(reversed(frames.values())), w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        while region(pixels, w) == prev and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                # Start vmf_rcv on groups 112 (0x70 BAP RX) and 143 (0x8f BAP TX) to capture exact 8F:24 commands.
                rc, out_rcv = q.exec_guest("/opt/tools/vmf_rcv 112 143 >/dev/console 2>&1 &")
                if rc:
                    raise RuntimeError(out_rcv)
                time.sleep(1.0)

                # Sync to FM1 tuner screen on both boots so base layer (95.8 MHz + Empty presets) is identical.
                tuner.tuner_resync(q)
                q.vmf_send(0x6f, 0, 0x3f, *([0] * 72))
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                step("radio", lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                     delay=12.0, wait_change=True, timeout=60,
                     wait_pred=lambda px, w: (
                         tuner.preset_labels_drawn(px) and _full_band(px, w) != _full_band(pre_pixels, w)
                     ))
                frames.pop("_pre", None)
                if ("VPageManager::ShowPage 249" not in q.serial_text() or
                        not tuner.preset_labels_drawn(frames["radio"]) or
                        (language and tuner.tuner_language(frames) != language)):
                    continue

                # Enable FPA adaptation bit 0x11 = 0x07, FSG[1] = 2 (available),
                # available profiles = {Comfort, Normal, Sport, Eco, Individual}, active = Sport (3).
                q.vip("CAR_FPA 3")
                q.vip("CAR_TPMS 1")
                time.sleep(1.0)
                adapt = [0] * 48
                adapt[0x11] = 0x07
                q.vmf_send(0x70, 1, 0x70, *adapt)
                q.vmf_send(0x70, 1, 0x0a, 0x01, 0x02, 0x00)
                q.vmf_send(0x70, 1, 0x60, 1, 1, 1, 0, 1, 0, 1)
                q.vmf_send(0x70, 1, 0x49, 3)
                time.sleep(1.0)

                # Capture 8F:24 (group 143, sub 36) VMF TX commands from serial @VMF_TEST_RCV trace.
                tx_mark = q.mark()

                def _fpa_drawn(pixels, w):
                    # VCarFpaPage draws a white border around the popup at x=30..770, y=276.
                    n = 0
                    for x in range(100, 700, 10):
                        off = (276 * w + x) * 3
                        if pixels[off] > 100 and pixels[off + 1] > 100 and pixels[off + 2] > 100:
                            n += 1
                    return n >= 30

                def _fpa_normal_active(pixels, w):
                    # Active Normal button (center box x=345..455, y=195..220) fills with light gray.
                    n = 0
                    for y in range(195, 220, 2):
                        for x in range(345, 455, 5):
                            off = (y * w + x) * 3
                            if pixels[off] > 100 and pixels[off + 1] > 100 and pixels[off + 2] > 100:
                                n += 1
                    return n >= 80

                # 1. FPA popup request (0x4d, 1, 1) -> HMI responds 8F:24 {0x4b, 3, 1} = "75 3 1 0",
                # then FPA popup ack (0x4d, 2, 1) -> shows VCarFpaPage (0x9f = 159).
                def _open_fpa(q):
                    q.vmf_send(0x70, 1, 0x4d, 0x01, 0x01)
                    time.sleep(0.5)
                    q.vmf_send(0x70, 1, 0x4d, 0x02, 0x01)

                step("fpa_sport", _open_fpa, expect_page=159, delay=2.0, timeout=60,
                     wait_pred=_fpa_drawn)

                # 2. Tap Normal profile button (index 2 of 5 visible profiles -> x=0x140+80=400, y=0x57+80=167)
                # -> HMI emits 8F:24 {0x47, 2} = "71 2 0 0"; then echo 0x49=2 to highlight Normal.
                def _select_normal(q):
                    q.tap(400, 167)
                    time.sleep(0.8)
                    q.vmf_send(0x70, 1, 0x49, 2)

                step("fpa_normal", _select_normal, delay=2.0, timeout=45,
                     wait_pred=_fpa_normal_active)

                # Collect deterministic 8F:24 commands emitted during FPA open + profile selection:
                # 75 3 1 ... (0x4b accept) and 71 2 ... (0x47 select Normal). Exclude non-deterministic
                # 75 4 1 ... (10 s / 3 s display-timeout close) which depends on QEMU frame capture speed.
                bap_re = r"group id is 143, message id is 36\.\s*@VMF_TEST_RCV: data is ([0-9 ]+)"
                for payload in re.findall(bap_re, q.serial_text()[tx_mark:]):
                    p = " ".join(payload.split())
                    if p.startswith("75 3 ") or p.startswith("71 "):
                        tx_cmds.append(p)

                # 3. Close FPA via BAP ack (0x4d, 2, 0) -> restores radio.
                q.vip(parity.CLOCK)
                step("fpa_closed", lambda q: q.vmf_send(0x70, 1, 0x4d, 0x02, 0x00),
                     delay=4.0, timeout=45, expect_band_from="radio")

                # 4. TPMS calc result popup (0x44, 2 -> pop_id 0x94 -> screen 0xa0 = 160, 5 s auto-close).
                step("tpms_stored", lambda q: q.vmf_send(0x70, 1, 0x44, 2),
                     expect_page=160, delay=1.5, stable_interval=0.4, stable_frames=2,
                     wait_pred=_text_drawn_in_banner, timeout=15)

                # 5. Dismiss TPMS calc result by tapping screen -> restores radio.
                q.vip(parity.CLOCK)
                step("tpms_dismissed", lambda q: q.tap(400, 300),
                     delay=4.0, timeout=45, expect_band_from="radio")

                return frames, tx_cmds
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


def capture_bt_confirm_and_progress_popups(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        tx_cmds = []
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _popup_band(pixels, w):
                    return pixels[45 * w * 3 : 240 * w * 3]

                def _popup_roi(pixels, w):
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def step(name, action, expect_page=None, delay=6.0, wait_change=True, timeout=None,
                         stable_interval=0.6, stable_frames=2, expect_band_from=None, use_roi=False,
                         animated=False):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    if animated:
                        q.screendump(path)
                    else:
                        q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                    w, h, pixels = parity.read_ppm(path)
                    region = _popup_roi if use_roi else _popup_band
                    if not animated and expect_band_from is not None and expect_band_from in frames:
                        target = region(frames[expect_band_from], w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        while region(pixels, w) != target and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    elif not animated and wait_change and frames:
                        prev = region(next(reversed(frames.values())), w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        while region(pixels, w) == prev and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                # Install VMF replay helper (supports >100B BT payloads) and start vmf_rcv on 0x22 (34).
                phone_test.install_replay(q, OUT)
                rc, out_rcv = q.exec_guest("/opt/tools/vmf_rcv 34 >/dev/console 2>&1 &")
                if rc:
                    raise RuntimeError(out_rcv)
                time.sleep(1.0)

                # Sync to FM1 tuner screen on both boots so base layer is identical.
                tuner.tuner_resync(q)
                q.vmf_send(0x6f, 0, 0x3f, *([0] * 72))
                q.vip(parity.CLOCK)
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                step("radio", lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                     delay=12.0, wait_change=True, timeout=45)
                frames.pop("_pre", None)
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue

                tx_mark = q.mark()
                name_bytes = b"TestPhone"

                def _tap_until_serial(q, x, y, pattern, timeout=60):
                    mark = q.mark()
                    deadline = time.monotonic() + timeout
                    while time.monotonic() < deadline:
                        q.tap(x, y)
                        try:
                            q.wait_serial(pattern, 20.0, since=mark)
                            return
                        except AssertionError:
                            pass
                    raise AssertionError(f"/{pattern}/ not seen after tapping ({x}, {y}) for {timeout}s")

                def _has_popup_border(pixels, w, y_lo, y_hi):
                    # Popup box has a bright white horizontal bottom border across x=120..680.
                    for y in range(y_lo, y_hi + 1):
                        n = 0
                        for x in range(120, 680, 10):
                            off = (y * w + x) * 3
                            if pixels[off] > 100 and pixels[off + 1] > 100 and pixels[off + 2] > 100:
                                n += 1
                        if n >= 40:
                            return True
                    return False

                # 1. BT service request progress popup (0x1f:0x3d, 0x94 bytes, status=0, mode=1)
                # -> shows VProgressBTServReqPop (pop 0x58 -> screen 0xd4 = 212).
                serv_on = bytearray(0x94)
                serv_on[4] = 1
                serv_on[0x10] = len(name_bytes)
                serv_on[0x11 : 0x11 + len(name_bytes)] = name_bytes
                step("bt_serv_req", lambda q: phone_test.replay_bt(q, 0x3d, serv_on),
                     expect_page=212, delay=4.0, timeout=45, animated=True)
                path_srv = OUT / f"{side}_bt_serv_req.ppm"
                w_r, h_r, px_r = parity.read_ppm(path_srv)
                dl = time.monotonic() + 30.0
                while not _has_popup_border(px_r, w_r, 158, 174) and time.monotonic() < dl:
                    time.sleep(1.0)
                    q.screendump(path_srv)
                    w_r, h_r, px_r = parity.read_ppm(path_srv)
                frames["bt_serv_req"] = px_r
                parity.write_png(path_srv.with_suffix(".png"), w_r, h_r, px_r)

                # 2. Dismiss service request progress popup (0x1f:0x3d, status=0, mode=0) -> restores radio.
                serv_off = bytearray(0x94)
                q.vip(parity.CLOCK)
                step("bt_serv_req_closed", lambda q: phone_test.replay_bt(q, 0x3d, serv_off),
                     delay=4.0, timeout=45, expect_band_from="radio")

                # 3. External BT SSP pairing request (0x1f:0x05, 0x90 bytes, passcode 123456, "TestPhone")
                # -> shows VBTExtReqPop (pop 0x47 -> screen 0x76 = 118).
                ssp_payload = bytearray(0x90)
                ssp_payload[0:4] = bytes([0x40, 0xe2, 0x01, 0x00])  # 123456 LE
                ssp_payload[4:12] = bytes([0x11, 0x22, 0x33, 0x00, 0x44, 0x55, 0x66, 0x00])
                ssp_payload[0x0c] = len(name_bytes)
                ssp_payload[0x0d : 0x0d + len(name_bytes)] = name_bytes

                step("bt_ext_req", lambda q: phone_test.replay_bt(q, 5, ssp_payload),
                     expect_page=118, delay=4.0, timeout=60, use_roi=True)

                # 4. Tap Connect on VBTExtReqPop (x=564, y=131)
                # -> closes 0x47 and opens VBTBondingSSPPop (pop 0x43 -> screen 0x75 = 117).
                step("bt_bonding_ssp",
                     lambda q: _tap_until_serial(q, 564, 131, r"VPageManager::ShowPage 117(?![0-9])"),
                     delay=4.0, timeout=60, use_roi=True)
                path_ssp = OUT / f"{side}_bt_bonding_ssp.ppm"
                w_s, h_s, px_s = parity.read_ppm(path_ssp)
                dl = time.monotonic() + 30.0
                while not _has_popup_border(px_s, w_s, 236, 250) and time.monotonic() < dl:
                    q.screendump_stable(path_ssp, interval=0.6, stable_frames=2)
                    w_s, h_s, px_s = parity.read_ppm(path_ssp)
                frames["bt_bonding_ssp"] = px_s
                parity.write_png(path_ssp.with_suffix(".png"), w_s, h_s, px_s)

                # 5. Tap Cancel on VBTBondingSSPPop (x=235, y=211)
                # -> emits 0x22:0x1b (message id 27 = reject) and closes 0x43.
                _tap_until_serial(q, 235, 211, r"group id is 34, message id is 27\.")
                time.sleep(2.0)

                bt_re = r"group id is 34, message id is (\d+)\."
                for mid in re.findall(bt_re, q.serial_text()[tx_mark:]):
                    if int(mid) in (0x1a, 0x1b):
                        tx_cmds.append(int(mid))

                return frames, tx_cmds
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


def capture_bt_alert_popups(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _popup_band(pixels, w):
                    return pixels[45 * w * 3 : 240 * w * 3]

                def _popup_roi(pixels, w):
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def step(name, action, expect_page=None, delay=5.0, wait_change=True, timeout=None,
                         stable_interval=0.6, stable_frames=2, expect_band_from=None, use_roi=False,
                         retry_action=False):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                    w, h, pixels = parity.read_ppm(path)
                    region = _popup_roi if use_roi else _popup_band
                    if expect_band_from is not None and expect_band_from in frames:
                        target = region(frames[expect_band_from], w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        last_retry = time.monotonic()
                        while region(pixels, w) != target and time.monotonic() < deadline:
                            if retry_action and time.monotonic() - last_retry >= 10.0:
                                action(q)
                                last_retry = time.monotonic()
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    elif wait_change and frames:
                        prev = region(next(reversed(frames.values())), w)
                        deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                        while region(pixels, w) == prev and time.monotonic() < deadline:
                            q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                phone_test.install_replay(q, OUT)

                # Sync to FM1 tuner screen on both boots so base layer is identical.
                tuner.tuner_resync(q)
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                def _sync_radio(q):
                    q.vip(parity.CLOCK)
                    q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0)

                step("radio", _sync_radio,
                     delay=12.0, wait_change=True, timeout=45)
                frames.pop("_pre", None)
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue

                name_bytes = b"TestPhone"

                # 1. Connect fail alert (0x1f:0x2b -> pop 0x32 -> screen 0x82 = 130, prio 90).
                conn_fail = bytearray(0x84)
                conn_fail[0] = 1
                conn_fail[1] = len(name_bytes)
                conn_fail[2 : 2 + len(name_bytes)] = name_bytes
                step("bt_connect_fail", lambda q: phone_test.replay_bt(q, 0x2b, conn_fail),
                     expect_page=130, delay=4.0, timeout=60, use_roi=True)

                # 2. Tap OK on VAlertGeneralErrorPop (x=400, y=131) -> restores radio.
                q.vip(parity.CLOCK)
                step("bt_connect_fail_dismissed", lambda q: q.tap(400, 131),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)

                # 3. Pair timeout alert (0x1f:0x3c, status=0x0e -> pop 0x35 -> screen 0x85 = 133, prio 90).
                pair_timeout = bytearray(0x90)
                pair_timeout[0] = 0x0e
                pair_timeout[0x0d] = len(name_bytes)
                pair_timeout[0x0e : 0x0e + len(name_bytes)] = name_bytes
                step("bt_pair_timeout", lambda q: phone_test.replay_bt(q, 0x3c, pair_timeout),
                     expect_page=133, delay=4.0, timeout=60, use_roi=True)
                # Stock VAlertPairTimeoutPop::Start inserts screen 0x85 before InitDataToDynamicWare
                # resizes it from 0xbc (border y=121) to 0xe4 (border y=161); wait for the resized border.
                path_pt = OUT / f"{side}_bt_pair_timeout.ppm"
                w_pt, h_pt, px_pt = parity.read_ppm(path_pt)
                def _has_border_161(pixels, w):
                    for y in range(158, 166):
                        n = sum(1 for x in range(120, 680, 10)
                                if pixels[(y * w + x) * 3] > 100 and pixels[(y * w + x) * 3 + 1] > 100
                                and pixels[(y * w + x) * 3 + 2] > 100)
                        if n >= 40:
                            return True
                    return False
                dl = time.monotonic() + 45.0
                while not _has_border_161(px_pt, w_pt) and time.monotonic() < dl:
                    q.screendump_stable(path_pt, interval=0.6, stable_frames=2)
                    w_pt, h_pt, px_pt = parity.read_ppm(path_pt)
                frames["bt_pair_timeout"] = px_pt
                parity.write_png(path_pt.with_suffix(".png"), w_pt, h_pt, px_pt)

                # 4. Tap OK on VAlertPairTimeoutPop (x=400, y=131) -> restores radio.
                q.vip(parity.CLOCK)
                step("bt_pair_timeout_dismissed", lambda q: q.tap(400, 131),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)

                # 5. Bonding service error alert (0x1f:0x3d, status=1, mode=0 -> pop 0x36 -> screen 0x86 = 134, prio 100).
                serv_err = bytearray(0x94)
                serv_err[0] = 1
                serv_err[4] = 0
                serv_err[0x10] = len(name_bytes)
                serv_err[0x11 : 0x11 + len(name_bytes)] = name_bytes
                step("bt_service_error", lambda q: phone_test.replay_bt(q, 0x3d, serv_err),
                     expect_page=134, delay=4.0, timeout=60, use_roi=True)

                # 6. Tap OK on VAlertBondingServiceErrorPop (left button: x=235, y=171) -> restores radio.
                q.vip(parity.CLOCK)
                step("bt_service_error_dismissed", lambda q: q.tap(235, 171),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)

                return frames
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


def capture_phone_and_voice_popups(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    attempts = max(8, parity.STOCK_ATTEMPTS)
    for attempt in range(attempts):
        frames = {}
        with tuner.Rcd330Qemu(hmi=hmi) as q:
            try:
                def _boot_wedged(text):
                    if text.count("Can't receive audio mode form vip, retry") >= 150:
                        return "VIP audio mode retry loop during boot"
                    if text.count("RH850 CAN backlog full") >= 400:
                        return "RH850 CAN backlog full during boot"
                    return None

                try:
                    q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(240, parity.FRAME_TIMEOUT_S), fail_if=_boot_wedged)
                except AssertionError:
                    if attempt + 1 == attempts:
                        raise
                    continue
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)

                def _popup_band(pixels, w):
                    return pixels[45 * w * 3 : 240 * w * 3]

                def _popup_roi(pixels, w):
                    out = bytearray()
                    for y in range(15, 45):
                        out += pixels[(y * w + 150) * 3 : (y * w + 340) * 3]
                    return bytes(out)

                def _banner_popup_drawn(y_lo=15, y_hi=52):
                    def _pred(pixels, w):
                        # Full-width top banner popups (0xc0..0xc3, 0xc7) cover the 21.0°C temp
                        # (x=710..780, y=15..45 -> all black) and draw text strictly above the
                        # bottom border line (y=60 for 1-line, y=102 for 2-line).
                        temp_bright = sum(
                            1 for y in range(15, 45) for x in range(710, 780)
                            if pixels[(y * w + x) * 3] > 80 or pixels[(y * w + x) * 3 + 1] > 80
                            or pixels[(y * w + x) * 3 + 2] > 80
                        )
                        if temp_bright >= 20:
                            return False
                        roi_bright = sum(
                            1 for y in range(y_lo, y_hi) for x in range(150, 340)
                            if pixels[(y * w + x) * 3] > 80 or pixels[(y * w + x) * 3 + 1] > 80
                            or pixels[(y * w + x) * 3 + 2] > 80
                        )
                        return roi_bright >= 60
                    return _pred

                def _dialog_popup_drawn(y_lo, y_hi):
                    def _pred(pixels, w):
                        if not _has_border(pixels, w, y_lo, y_hi):
                            return False
                        roi_bright = sum(
                            1 for y in range(15, 80) for x in range(150, 340)
                            if pixels[(y * w + x) * 3] > 80 or pixels[(y * w + x) * 3 + 1] > 80
                            or pixels[(y * w + x) * 3 + 2] > 80
                        )
                        return roi_bright >= 80
                    return _pred

                def step(name, action, expect_page=None, delay=4.0, wait_change=True, timeout=None,
                         stable_interval=0.5, stable_frames=2, expect_band_from=None, use_roi=False,
                         retry_action=False, wait_pred=None):
                    mark = q.mark()
                    action(q)
                    if expect_page is not None:
                        q.wait_serial(
                            rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=mark,
                        )
                    if delay > 0:
                        time.sleep(delay)
                    path = OUT / f"{side}_{name}.ppm"
                    if wait_pred is not None:
                        q.screendump(path)
                        w, h, pixels = parity.read_ppm(path)
                        wait_timeout = timeout or max(45, parity.STEP_TIMEOUT_S)
                        deadline = time.monotonic() + wait_timeout
                        while not wait_pred(pixels, w) and time.monotonic() < deadline:
                            time.sleep(stable_interval)
                            q.screendump(path)
                            w, h, pixels = parity.read_ppm(path)
                        if not wait_pred(pixels, w):
                            raise RuntimeError(f"[{side}] step {name!r}: wait_pred timed out after {wait_timeout}s")
                    else:
                        q.screendump_stable(path, interval=stable_interval, stable_frames=stable_frames)
                        w, h, pixels = parity.read_ppm(path)
                        region = _popup_roi if use_roi else _popup_band
                        if expect_band_from is not None and expect_band_from in frames:
                            target = region(frames[expect_band_from], w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            last_retry = time.monotonic()
                            while region(pixels, w) != target and time.monotonic() < deadline:
                                if retry_action and time.monotonic() - last_retry >= 10.0:
                                    action(q)
                                    last_retry = time.monotonic()
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                        elif wait_change and frames:
                            prev = region(next(reversed(frames.values())), w)
                            deadline = time.monotonic() + (timeout or max(45, parity.STEP_TIMEOUT_S))
                            while region(pixels, w) == prev and time.monotonic() < deadline:
                                q.screendump_stable(path, interval=stable_interval, stable_frames=2)
                                w, h, pixels = parity.read_ppm(path)
                    frames[name] = pixels
                    parity.write_png(path.with_suffix(".png"), w, h, frames[name])
                    return q.serial_text()[mark:]

                phone_test.install_replay(q, OUT)

                # Sync to FM1 tuner screen on both boots so base layer is identical.
                tuner.tuner_resync(q)
                q.vmf_send(0x6f, 0, 0x3f, *([0] * 72))
                q.vip(parity.CLOCK)
                time.sleep(2)
                pre_path = OUT / f"{side}_pre_radio.ppm"
                q.screendump(pre_path)
                _, _, pre_pixels = parity.read_ppm(pre_path)
                frames["_pre"] = pre_pixels
                def _sync_radio(q):
                    q.vip(parity.CLOCK)
                    q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0)

                step("radio", _sync_radio, delay=12.0, wait_change=True, timeout=45)
                frames.pop("_pre", None)
                if "VPageManager::ShowPage 249" not in q.serial_text() or (
                        language and tuner.tuner_language(frames) != language):
                    continue

                def _has_border(pixels, w, y_lo, y_hi):
                    for y in range(y_lo, y_hi + 1):
                        n = sum(1 for x in range(120, 680, 10)
                                if pixels[(y * w + x) * 3] > 100 and pixels[(y * w + x) * 3 + 1] > 100
                                and pixels[(y * w + x) * 3 + 2] > 100)
                        if n >= 40:
                            return True
                    return False

                # Connect an HFP phone ("TestPhone") so battery/contact/service/voice popups are active.
                name_bytes = b"TestPhone"
                conn_hfp = bytearray(0x8c)
                conn_hfp[4] = 2  # uiService = HFP
                conn_hfp[6] = 2  # uiConnectedService = HFP
                conn_hfp[8] = 1  # devId = 1
                conn_hfp[9] = len(name_bytes)
                conn_hfp[10 : 10 + len(name_bytes)] = name_bytes
                phone_test.replay_bt(q, 7, conn_hfp)
                time.sleep(1.0)

                # 1. Dial failed alert (0x1f:0x48 -> pop 0x27 -> screen 0x90 = 144).
                # Stock VPhoneDialFailedPop::Start inserts screen 0x90 before resizing from 0xbc
                # to 0x10c (bottom border y=199..205); wait for the resized border before capturing.
                dial_fail = bytearray(0x21)
                dial_fail[0] = 1  # reason 1 (No network)
                num_bytes = b"5550100"
                dial_fail[1] = len(num_bytes)
                dial_fail[2 : 2 + len(num_bytes)] = num_bytes
                step("phone_dial_failed", lambda q: phone_test.replay_bt(q, 0x48, dial_fail),
                     expect_page=144, delay=3.0, timeout=60, use_roi=True)
                path_df = OUT / f"{side}_phone_dial_failed.ppm"
                w_df, h_df, px_df = parity.read_ppm(path_df)
                dl = time.monotonic() + 45.0
                while not _has_border(px_df, w_df, 195, 207) and time.monotonic() < dl:
                    q.screendump_stable(path_df, interval=0.6, stable_frames=2)
                    w_df, h_df, px_df = parity.read_ppm(path_df)
                frames["phone_dial_failed"] = px_df
                parity.write_png(path_df.with_suffix(".png"), w_df, h_df, px_df)

                # Dismiss dial failed by tapping OK (x=400, y=171).
                q.vip(parity.CLOCK)
                step("_dismiss_1", lambda q: q.tap(400, 171),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)
                frames.pop("_dismiss_1", None)

                # 2. Phone battery warning (0x1f:0x27 {0} -> pop 0x4e -> screen 0xc0 = 192).
                step("info_battery_warn", lambda q: phone_test.replay_bt(q, 0x27, bytes([0])),
                     expect_page=192, delay=0.5, stable_interval=0.3,
                     wait_pred=_banner_popup_drawn(55, 85), timeout=30)

                # Clear battery warning (0x1f:0x27 {3}) -> restores radio.
                q.vip(parity.CLOCK)
                step("_dismiss_2", lambda q: phone_test.replay_bt(q, 0x27, bytes([3])),
                     delay=4.0, timeout=60, expect_band_from="radio")
                frames.pop("_dismiss_2", None)

                # 3. Contacts available (0x1f:0x37 -> pop 0x50 -> screen 0xc1 = 193, 5 s auto-close).
                pb_ok = bytearray(0x8c)
                pb_ok[9] = 2  # ucPbdlTypeMask bit 1 (contacts)
                step("info_contact_avail", lambda q: phone_test.replay_bt(q, 0x37, pb_ok),
                     expect_page=193, delay=0.3, stable_interval=0.25,
                     wait_pred=_banner_popup_drawn(15, 52), timeout=20)
                q.vip(parity.CLOCK)
                step("_dismiss_3", lambda q: q.tap(400, 150),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)
                frames.pop("_dismiss_3", None)

                # 4. Contacts incomplete (0x1f:0x56 {0,...} -> pop 0x5b -> screen 0xc2 = 194, 5 s auto-close).
                pb_inc = bytes([0, 0, 0, 0, 5, 0])
                step("info_contact_incomplete", lambda q: phone_test.replay_bt(q, 0x56, pb_inc),
                     expect_page=194, delay=0.3, stable_interval=0.25,
                     wait_pred=_banner_popup_drawn(15, 52), timeout=20)
                q.vip(parity.CLOCK)
                step("_dismiss_4", lambda q: q.tap(400, 150),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)
                frames.pop("_dismiss_4", None)

                # 5. Voice dial not supported (VIP PTT key 0x74:0x01 {0x83, 0x60} with VR unsupported
                # -> pop 0x8a -> screen 0xc7 = 199, 2 s auto-close).
                step("voice_dial_not_supported", lambda q: q.vmf_send(0x74, 1, 0x83, 0x60),
                     expect_page=199, delay=0.2, stable_interval=0.2,
                     wait_pred=_banner_popup_drawn(15, 52), timeout=15)
                q.vip(parity.CLOCK)
                step("_dismiss_5", lambda q: q.tap(400, 150),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)
                frames.pop("_dismiss_5", None)

                # 6. Voice dial error (0x1f:0x2a {1} VR supported, then 0x1f:0x44 {0} -> pop 0xa7 -> screen 0xc6 = 198).
                phone_test.replay_bt(q, 0x2a, bytes([1]))
                time.sleep(0.5)
                step("voice_dial_error", lambda q: phone_test.replay_bt(q, 0x44, bytes([0])),
                     expect_page=198, delay=0.2, stable_interval=0.2,
                     wait_pred=_dialog_popup_drawn(156, 168), timeout=15)
                q.vip(parity.CLOCK)
                step("_dismiss_6", lambda q: q.tap(400, 150),
                     delay=4.0, timeout=60, expect_band_from="radio", retry_action=True)
                frames.pop("_dismiss_6", None)

                # 7. Service connection lost (0x1f:0x08 reason=3 -> pop 0x52 -> screen 0xc3 = 195).
                disc_lost = bytearray(0x8c)
                disc_lost[4] = 3  # link loss
                disc_lost[6] = 2  # HFP disconnected
                disc_lost[8] = 0  # remaining services = 0
                disc_lost[10] = 1
                disc_lost[11] = len(name_bytes)
                disc_lost[12 : 12 + len(name_bytes)] = name_bytes
                step("info_serv_conn_lost", lambda q: phone_test.replay_bt(q, 0x08, disc_lost),
                     expect_page=195, delay=0.3, stable_interval=0.25,
                     wait_pred=_banner_popup_drawn(55, 85), timeout=20)

                return frames
            finally:
                (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
    raise AssertionError(f"{side} failed to reach matching radio page")


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class PopupParity(unittest.TestCase):
    def compare_frames(self, stock, ours):
        for name in stock:
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                print(f"{name} {match / count:.3%}")
                self.assertGreaterEqual(match / count, parity.MIN_MATCH)

    def test_system_thermal_battery_and_priority(self):
        stock = capture_system_popups(None, "stock_system")
        ours = capture_system_popups(str(tuner.HMI), "ours_system", tuner.tuner_language(stock))
        self.compare_frames(stock, ours)

    def test_safecode_flow(self):
        stock = capture_safecode_flow(None, "stock_safecode")
        ours = capture_safecode_flow(str(tuner.HMI), "ours_safecode", tuner.tuner_language(stock))
        self.compare_frames(stock, ours)

    @unittest.skipUnless(sound.OUT.name == "mqb", "MQB FPA/TPMS popups require MQB coding profile")
    def test_mqb_fpa_and_tpms_popups(self):
        stock, stock_tx = capture_mqb_fpa_and_tpms_popups(None, "stock_mqb_fpa_tpms")
        ours, ours_tx = capture_mqb_fpa_and_tpms_popups(
            str(tuner.HMI), "ours_mqb_fpa_tpms", tuner.tuner_language(stock)
        )
        print("8F:24 stock_tx:", stock_tx, "ours_tx:", ours_tx)
        self.compare_frames(stock, ours)
        self.assertTrue(stock_tx, "stock emitted no 8F:24 FPA commands")
        self.assertEqual(ours_tx, stock_tx)

    def test_bt_confirm_and_progress_popups(self):
        stock, stock_tx = capture_bt_confirm_and_progress_popups(None, "stock_bt_popups")
        ours, ours_tx = capture_bt_confirm_and_progress_popups(
            str(tuner.HMI), "ours_bt_popups", tuner.tuner_language(stock)
        )
        print("BT TX stock:", stock_tx, "ours:", ours_tx)
        self.compare_frames(stock, ours)
        self.assertTrue(stock_tx, "stock emitted no BT confirmation commands")
        self.assertEqual(ours_tx, stock_tx)

    def test_bt_alert_popups(self):
        stock = capture_bt_alert_popups(None, "stock_bt_alerts")
        ours = capture_bt_alert_popups(
            str(tuner.HMI), "ours_bt_alerts", tuner.tuner_language(stock)
        )
        self.compare_frames(stock, ours)

    def test_phone_and_voice_popups(self):
        stock = capture_phone_and_voice_popups(None, "stock_phone_voice")
        ours = capture_phone_and_voice_popups(
            str(tuner.HMI), "ours_phone_voice", tuner.tuner_language(stock)
        )
        self.compare_frames(stock, ours)
