"""Service Mode and SWDL screen parity on disposable dual-QEMU boots (PQ & MQB).

Tests screens 0xe0 (FM/AM monitors), 0xe1 (Service Mode / Select Release),
0xe2 (SWDL all-show), 0xe3 (SWDL download progress), and 0xe4 (SWDL main)
against stock opt/hmi without ever triggering a real SWDL update or reboot.
"""
import json
import os
import pathlib
import re
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_hmi_phone as phone_test
import test_hmi_sound as sound
import rcd330_coding

tuner, parity = sound.tuner, sound.parity
PROFILE = os.getenv("RCD330_CODING_PROFILE", "pq").lower()
RUN = os.getenv("HMI_SERVICE_RUN", "final")
if not re.fullmatch(r"[a-zA-Z0-9_-]+", RUN):
    raise ValueError("Invalid HMI_SERVICE_RUN")
OUT = tuner.OUT_DIR.parent / "service_etm" / PROFILE / RUN


def service_tx_messages(serial):
    """Extract ordered VMF TX commands on groups 0xBD (189) and 0x8F:0x22 radio monitor."""
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (189|143), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if (group == 0xbd and sub in (5, 6, 7, 8, 9)) or (group == 0x8f and sub == 0x22 and payload[:1] == b"\x30"):
            yield (group, sub, payload.hex())


def _region_slice(pixels, x0, x1, y0, y1, w=800):
    out = bytearray()
    for y in range(y0, y1):
        start = (y * w + x0) * 3
        end = (y * w + x1) * 3
        out.extend(pixels[start:end])
    return bytes(out)


def _avg_luma(pixels, x0, x1, y0, y1, w=800):
    total = 0
    count = 0
    for y in range(y0, y1):
        row = y * w * 3
        for x in range(x0, x1):
            i = row + x * 3
            total += pixels[i] + pixels[i + 1] + pixels[i + 2]
            count += 1
    return total / (3.0 * count) if count else 0.0


def _count_diff_color(pixels, target, x0, x1, y0, y1, thr=25, w=800):
    tr, tg, tb = target
    hits = 0
    for y in range(y0, y1):
        row = y * w * 3
        for x in range(x0, x1):
            i = row + x * 3
            if abs(pixels[i] - tr) + abs(pixels[i + 1] - tg) + abs(pixels[i + 2] - tb) > thr:
                hits += 1
    return hits


def _count_dark_ink(pixels, x0, x1, y0, y1, thr=80, w=800):
    hits = 0
    for y in range(y0, y1):
        row = y * w * 3
        for x in range(x0, x1):
            i = row + x * 3
            if pixels[i] < thr and pixels[i + 1] < thr and pixels[i + 2] < thr:
                hits += 1
    return hits


def _has_amber_bar(pixels):
    # Service Mode / ETM / SWDL header divider at y=62 is amber (0xffd88000) on PQ
    # and blue (0xff1e5aff) on MQB (region 2).
    i = (62 * 800 + 400) * 3
    if PROFILE == "mqb":
        return pixels[i + 2] > 150 and pixels[i + 2] > pixels[i] + 50
    return pixels[i] > 150 and pixels[i] > pixels[i + 2] + 50


def _count_amber_progress(pixels):
    # 50% fill on 0xe3 renders amber (0xffd88000) on PQ or blue (0xff1e5aff) on MQB.
    hits = 0
    for y in range(170, 200):
        row = y * 800 * 3
        for x in range(60, 400):
            i = row + x * 3
            if PROFILE == "mqb":
                if pixels[i + 2] > 150 and pixels[i + 2] > pixels[i] + 50:
                    hits += 1
            elif pixels[i] > 150 and pixels[i] > pixels[i + 2] + 50:
                hits += 1
    return hits


def _hdr_lit(pixels):
    hits = 0
    for y in range(10, 50):
        row = y * 800 * 3
        for x in range(20, 400):
            i = row + x * 3
            if max(pixels[i], pixels[i + 1], pixels[i + 2]) > 40:
                hits += 1
    return hits


def capture_service_swdl(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(hdr_lit={_hdr_lit(last_px)}, mid={_avg_luma(last_px, 350, 450, 250, 320):.1f}, "
                                    f"amber_bar={_has_amber_bar(last_px)}, "
                                    f"btn440={_count_diff_color(last_px, (181, 181, 181), 100, 700, 405, 455)}, "
                                    f"prog_amber={_count_amber_progress(last_px)})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.5, predicate=None,
                             timeout_s=45.0, serial_timeout_s=None):
                        mark = q.mark()
                        action(q)
                        st = serial_timeout_s if serial_timeout_s is not None else max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.6, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(service_tx_messages(log))
                        print(f"[service_etm] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    # Normalize starting screen on FM1 before capturing radio baseline.
                    q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[service_etm] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying boot", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    # 1. Enter Service Mode (0xe1) via SETUP extend-long-press (state 7, >4.0s guest time).
                    # Hold SETUP until ShowPage 225 appears so host CPU load cannot release early into 238.
                    def hold_setup_for_service_mode(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 225(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")
                    step(
                        "service_mode",
                        hold_setup_for_service_mode,
                        expect_page=225,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )
                    service_hdr = _region_slice(frames["service_mode"], 20, 350, 10, 50)
                    service_r1 = _region_slice(frames["service_mode"], 40, 420, 75, 130)

                    # Start VMF TX capture after Service Mode is rendered to avoid console load during boot/entry.
                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 189 143 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    time.sleep(2)

                    # 2. Tap Row 2 ("Radio monitors") -> FM/AM monitor selection (still 0xe1).
                    # Match header + row 1 (stock occasionally leaves row 2 stale at "Radio monitors"
                    # even after 45s on fix2/stock_probe.png).
                    step(
                        "radio_monitors_menu",
                        sound.tap(200, 165),
                        wait_s=2.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) < 20.0
                            and _region_slice(px, 20, 350, 10, 50) != service_hdr
                            and _region_slice(px, 40, 420, 75, 130) != service_r1
                        ),
                    )
                    # Wait briefly for row 2 ("AM monitor") to repaint, ignoring timeout if stock stalls.
                    service_r2 = _region_slice(frames["service_mode"], 40, 420, 140, 195)
                    if _region_slice(frames["radio_monitors_menu"], 40, 420, 140, 195) == service_r2:
                        try:
                            wait_frame(
                                "radio_monitors_menu_r2",
                                lambda px: _region_slice(px, 40, 420, 140, 195) != service_r2,
                                timeout_s=8.0,
                            )
                            path = OUT / f"{side}_radio_monitors_menu.ppm"
                            q.screendump_stable(path, interval=0.6, stable_frames=2)
                            w, h, pixels = parity.read_ppm(path)
                            frames["radio_monitors_menu"] = pixels
                            parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        except AssertionError:
                            pass
                    monitors_hdr = _region_slice(frames["radio_monitors_menu"], 20, 350, 10, 50)
                    monitors_r1 = _region_slice(frames["radio_monitors_menu"], 40, 420, 75, 130)

                    # 3. Tap Row 1 ("FM monitor") -> sends 0x8f:0x22 {0x30, 0x01}; VIP replies 0x6f:0x00 0x3b -> 0xe0.
                    #    Wait 15s for the real VIP 0x3b reply; if opt/vgw dropped the single non-streaming
                    #    reply (vipImage.bin 0x37396/0x31674), replay the captured VIP 0x3b payload so
                    #    both sides still verify real 0x8f:0x22 TX and 0x6f:0x00 0x3b -> 0xe0 handling.
                    def open_fm_monitor(q):
                        m = q.mark()
                        q.tap(200, 98)
                        q.wait_serial(
                            r"@VMF_TEST_RCV: group id is 143, message id is 34\.\s*@VMF_TEST_RCV: data is 48  1",
                            max(60, parity.STEP_TIMEOUT_S),
                            since=m,
                        )
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 224(?![0-9])", 15, since=m)
                        except AssertionError:
                            print(f"[service_etm] {side} VIP dropped 0x3b after 0x8f:0x22 0x30 0x01; replaying captured VIP 0x3b", flush=True)
                            q.vmf_send(0x6f, 0, 59, 126, 34, 0, 0, 0, 0, 0, 0, 0, 0, 99, 0, 1, 1, 0, 4, 34, 0, 0, 0, 1, 86, 60, 0)
                            q.wait_serial(r"VPageManager::ShowPage 224(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                    step(
                        "fm_monitor",
                        open_fm_monitor,
                        expect_serial=r"@VMF_TEST_RCV: group id is 143, message id is 34\.\s*@VMF_TEST_RCV: data is 48  1",
                        expect_page=224,
                        wait_s=1.5,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) > 120.0,
                    )

                    # 4. Back from 0xe0 -> returns to 0xe1 radio monitors menu, then back to service mode root.
                    step(
                        "fm_monitor_back",
                        sound.back,
                        expect_page=225,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )
                    step(
                        "service_mode_root",
                        sound.back,
                        wait_s=1.5,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) < 20.0
                            and _region_slice(px, 20, 350, 10, 50) != monitors_hdr
                            and _region_slice(px, 40, 420, 75, 130) != monitors_r1
                        ),
                    )

                    # 5. Tap Row 1 ("Software update/versions") -> sends 0xBD:0x05 {0x01}.
                    #    Wait for 189:5 and guest opt/sysupdate's initial ShowPage 228 so its
                    #    0xBE:0x00 ("NA") burst finishes before step 6 injects deterministic versions.
                    step(
                        "swdl_request",
                        lambda q: q.tap(200, 98),
                        expect_serial=r"@VMF_TEST_RCV: group id is 189, message id is 5\.",
                        expect_page=228,
                        wait_s=2.0,
                    )

                    # 6. Inject 0xBE:0x00 info (slots 1, 2) -> pushes 0xe4 (SWDL Main).
                    def inject_swdl_main(q):
                        q.vmf_send(0xbe, 0, 1, *b"0241")
                        q.vmf_send(0xbe, 0, 2, *b"C210")
                    step(
                        "swdl_main",
                        inject_swdl_main,
                        expect_page=228,
                        wait_s=2.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _count_diff_color(px, (181, 181, 181), 50, 700, 120, 400) > 23500
                        ),
                    )

                    # 7. Inject 0xBE:0x01 release package list (2 releases) -> pushes 0xe1 select release.
                    def inject_release_list(q):
                        q.vmf_send(0xbe, 1, 2, 1, *b"SWDL_REL_1")
                        q.vmf_send(0xbe, 1, 2, 2, *b"SWDL_REL_2")
                    step(
                        "select_release",
                        inject_release_list,
                        expect_page=225,
                        wait_s=1.5,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )

                    # 8. Tap Release 1 -> sends 0xBD:0x07 {0x00} and pushes 0xe2 ("Meta info...").
                    # Note: guest opt/sysupdate replies immediately with 0xBE:0x02 {2} ("meta info could not be read").
                    step(
                        "swdl_meta_wait",
                        sound.tap(200, 98),
                        expect_serial=r"@VMF_TEST_RCV: group id is 189, message id is 7\.",
                        expect_page=226,
                        wait_s=2.5,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _hdr_lit(px) > 2300
                        ),
                    )

                    # 8b. Close 0xe2 (type 0/2, no 0xBD:0x09 emitted) and confirm screen returned to 0xe1
                    #     before injecting 0xBE:0x01 {3, 1, detail}, preventing ShowPage 226 reuse race.
                    step(
                        "swdl_meta_back",
                        sound.back,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )

                    # 9. Inject 0xBE:0x01 {3, 1, detail} -> constructs fresh 0xe2 confirm-update screen (type 5).
                    step(
                        "swdl_allshow_confirm",
                        lambda q: q.vmf_send(0xbe, 1, 3, 1, *b"5624_TEST"),
                        expect_page=226,
                        wait_s=1.5,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _count_diff_color(px, (181, 181, 181), 100, 700, 405, 455) > 500
                        ),
                    )

                    # 10. Simulate SWDL download progress screen (0xe3) via injected 0xBE frames
                    #     without triggering a real update/reboot (back out cleanly via 0xBE:0x03).
                    #     Send 0xBE:0x04 {50} only after ShowPage 227 so Start()'s UpdateProgress(0)
                    #     cannot overwrite 50%.
                    def open_progress_50(q):
                        mark_p = q.mark()
                        # In disposable QEMU without an SD update package, sysupdate ignores 0xBD:0x08 safely.
                        q.tap(400, 440)
                        q.wait_serial(r"VPageManager::ShowPage 227(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=mark_p)
                        time.sleep(1.5)
                        q.vmf_send(0xbe, 4, 50)
                    step(
                        "swdl_progress_50",
                        open_progress_50,
                        wait_s=1.5,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _count_amber_progress(px) > 200
                        ),
                    )

                    # 11. Exit progress cleanly via 0xBE:0x03 {0} -> pushes 0xe2 result (type 6/7).
                    step(
                        "swdl_done",
                        lambda q: q.vmf_send(0xbe, 3, 0),
                        expect_page=226,
                        wait_s=1.5,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _count_amber_progress(px) < 20
                            and _count_diff_color(px, (181, 181, 181), 100, 700, 405, 455) > 500
                        ),
                    )

                    # 12. Back from 0xe2 -> emits 0xBD:0x09 (UpdateExit) and returns to 0xe1.
                    step(
                        "swdl_exit",
                        sound.back,
                        expect_serial=r"@VMF_TEST_RCV: group id is 189, message id is 9\.",
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


def diag_tx_messages(serial):
    """Extract ordered VMF TX responses on groups 0xA0 (160) and 0xA4 (164)."""
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (160|164), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if (group == 0xa0 and sub == 1) or (group == 0xa4 and sub == 0x14):
            yield (group, sub, payload.hex())


def _is_dominant_color(pixels, target, x0=100, x1=700, y0=100, y1=380):
    tr, tg, tb = target
    hits = 0
    total = 0
    for y in range(y0, y1, 4):
        row = y * 800 * 3
        for x in range(x0, x1, 4):
            i = row + x * 3
            if abs(pixels[i] - tr) <= 40 and abs(pixels[i + 1] - tg) <= 40 and abs(pixels[i + 2] - tb) <= 40:
                hits += 1
            total += 1
    return total > 0 and hits * 10 >= total * 9


def _count_red_pixels(pixels, x0, x1, y0, y1):
    hits = 0
    for y in range(y0, y1):
        row = y * 800 * 3
        for x in range(x0, x1):
            i = row + x * 3
            if pixels[i] > 180 and pixels[i + 1] < 40 and pixels[i + 2] < 40:
                hits += 1
    return hits


def capture_eol_diag_display_test(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[eol_diag] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.5):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(mid={_avg_luma(last_px, 350, 450, 200, 280):.1f})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.5,
                             predicate=None, timeout_s=45.0, stable_frames=2):
                        mark = q.mark()
                        action(q)
                        st = max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.4, stable_frames=stable_frames)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(diag_tx_messages(log))
                        print(f"[eol_diag] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    # Normalize starting screen on FM1 without toggling FM->AM if 249 is already active.
                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[eol_diag] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 160 164 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    time.sleep(2)

                    # 1. PQ Diag Display Test (0x25) enter via 0x73:0x02, then exit via 0x73:0x0f.
                    # Wait specifically for pure red (state 0) so stock and recreated align on the same phase.
                    step(
                        "diag_25_start",
                        lambda q: q.vmf_send(0x73, 0x02, 0xa0, 0x01),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        expect_page=37,
                        wait_s=1.0,
                        predicate=lambda px: _is_dominant_color(px, (255, 0, 0)),
                        timeout_s=120.0,
                        stable_frames=1,
                    )
                    step(
                        "diag_25_exit",
                        lambda q: q.vmf_send(0x73, 0x0f, 0xa0, 0x01),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        wait_s=1.0,
                        predicate=lambda px: (
                            not _is_dominant_color(px, (255, 0, 0))
                            and not _is_dominant_color(px, (0, 255, 0))
                            and not _is_dominant_color(px, (0, 0, 255))
                            and not _is_dominant_color(px, (255, 255, 255))
                            and 20.0 < _avg_luma(px, 350, 450, 200, 280) < 120.0
                        ),
                        timeout_s=90.0,
                    )

                    # 2. MQB Diag Display Test (0x59) via 0x73:0x1a: red (2), green (3), checker (7), stop (0).
                    step(
                        "diag_59_red",
                        lambda q: q.vmf_send(0x73, 0x1a, 0xa0, 0x01, 0x03, 0x00, 0x02),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        expect_page=89,
                        wait_s=0.5,
                        predicate=lambda px: _is_dominant_color(px, (255, 0, 0)),
                        timeout_s=60.0,
                    )
                    step(
                        "diag_59_green",
                        lambda q: q.vmf_send(0x73, 0x1a, 0xa0, 0x01, 0x03, 0x00, 0x03),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        expect_page=89,
                        wait_s=0.5,
                        predicate=lambda px: _is_dominant_color(px, (0, 255, 0)),
                        timeout_s=60.0,
                    )
                    step(
                        "diag_59_checker",
                        lambda q: q.vmf_send(0x73, 0x1a, 0xa0, 0x01, 0x03, 0x00, 0x07),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        expect_page=89,
                        wait_s=0.5,
                        predicate=lambda px: (
                            not _is_dominant_color(px, (0, 255, 0))
                            and not _is_dominant_color(px, (255, 0, 0))
                            and _count_diff_color(px, (128, 128, 128), 100, 700, 100, 380, thr=120) > 50000
                        ),
                        timeout_s=60.0,
                    )
                    checker_body = _region_slice(frames["diag_59_checker"], 20, 780, 70, 400)
                    step(
                        "diag_59_exit",
                        lambda q: q.vmf_send(0x73, 0x1a, 0xa0, 0x01, 0x00, 0x00, 0x00),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        wait_s=1.0,
                        predicate=lambda px: (
                            _region_slice(px, 20, 780, 70, 400) != checker_body
                            and 20.0 < _avg_luma(px, 350, 450, 200, 280) < 120.0
                        ),
                        timeout_s=60.0,
                    )

                    # 3. m_eolTouchBlock (0xa1:0x09) blocks touch while set and restores it when cleared.
                    step(
                        "touch_block_on",
                        lambda q: q.vmf_send(0xa1, 0x09, 0x01),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        wait_s=0.5,
                    )
                    mark_blocked = q.mark()
                    q.tap(740, 440)  # Setup button on FM1 (bottom right) must be ignored while blocked.
                    time.sleep(1.5)
                    blocked_log = q.serial_text()[mark_blocked:]
                    if "VPageManager::ShowPage 250" in blocked_log:
                        raise AssertionError(f"{side}: m_eolTouchBlock failed to block touch on Setup button")
                    step(
                        "touch_block_off",
                        lambda q: q.vmf_send(0xa1, 0x09, 0x00),
                        expect_serial=r"@VMF_TEST_RCV: group id is 160, message id is 1\.",
                        wait_s=0.5,
                    )

                    # 4. EOL Test screen (0x27): 8-color bar pattern (type 7, val 9), then exit (type 11).
                    step(
                        "eol_27_colorbar",
                        lambda q: q.vmf_send(0x7b, 0x08, 0x00, 0x00, 0x07, 0x09),
                        expect_serial=r"@VMF_TEST_RCV: group id is 164, message id is 20\.",
                        expect_page=39,
                        wait_s=0.8,
                        predicate=lambda px: _count_diff_color(px, (0, 0, 0), 50, 750, 100, 380, thr=120) > 100000,
                        timeout_s=60.0,
                    )
                    step(
                        "eol_27_exit",
                        lambda q: q.vmf_send(0x7b, 0x08, 0x00, 0x00, 0x0b, 0x00),
                        expect_serial=r"@VMF_TEST_RCV: group id is 164, message id is 20\.",
                        wait_s=1.0,
                        predicate=lambda px: 20.0 < _avg_luma(px, 350, 450, 200, 280) < 120.0,
                        timeout_s=60.0,
                    )

                    # 5. EOL Touch Panel Test (0x28): push via 0x7b:0x06 {0,0,0x0c}, tap all 5 zones -> clean exit.
                    step(
                        "eol_28_grid",
                        lambda q: q.vmf_send(0x7b, 0x06, 0x00, 0x00, 0x0c),
                        expect_page=40,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _count_red_pixels(px, 0, 80, 0, 80) > 200
                            and _count_red_pixels(px, 360, 440, 200, 280) > 200
                        ),
                        timeout_s=60.0,
                    )

                    def tap_all_five_zones(q):
                        for (zx, zy) in ((40, 40), (760, 40), (40, 440), (760, 440), (400, 240)):
                            q.tap(zx, zy)
                            time.sleep(0.6)

                    step(
                        "eol_28_exit",
                        tap_all_five_zones,
                        expect_serial=r"@VMF_TEST_RCV: group id is 164, message id is 20\.",
                        wait_s=1.0,
                        predicate=lambda px: (
                            _count_red_pixels(px, 0, 80, 0, 80) < 50
                            and 20.0 < _avg_luma(px, 350, 450, 200, 280) < 120.0
                        ),
                        timeout_s=60.0,
                    )

                    # 6. Confirm touch routing works cleanly on restored base page (Setup button -> 250).
                    # FM settings (0xfa) body luma is ~125 vs ~30 on radio, avoiding premature capture on the pressed button.
                    step(
                        "restored_setup_tap",
                        sound.tap(740, 440),
                        expect_page=250,
                        wait_s=1.0,
                        predicate=lambda px: _avg_luma(px, 100, 700, 100, 350) > 80.0,
                        timeout_s=60.0,
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_eol_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_eol_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


def etm_tx_messages(serial):
    """Extract ordered VMF TX commands on group 0x3E (62) loudness."""
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (62), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if sub == 0 and len(payload) >= 3 and payload[0] == 0x11 and payload[1] == 0x3f:
            yield (group, sub, payload.hex())


def capture_etm_main_version_audio(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[etm_t4] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(hdr_lit={_hdr_lit(last_px)}, amber_bar={_has_amber_bar(last_px)}, "
                                    f"mid={_avg_luma(last_px, 350, 450, 250, 320):.1f})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.8,
                             predicate=None, timeout_s=45.0):
                        mark = q.mark()
                        action(q)
                        st = max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_tx_messages(log))
                        print(f"[etm_t4] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[etm_t4] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    # Enter ETM Main (0x39 / 57) via SETUP ultralong-press (state 9).
                    # Ensure Ch 50 engineering mode gate is enabled (0xa1:0x0a {1}).
                    q.vmf_send(0xa1, 0x0a, 0x01)
                    time.sleep(0.5)

                    def hold_setup_for_etm(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 57(?![0-9])", max(90, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")

                    # Use row-count luma bands (row 2 y=215..250, row 4 y=350..385, row 5 y=415..450)
                    # plus header/row-0 slices so Service Mode (0xe1, 2 rows) and stale frames never match.
                    def row_lit(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) > 120.0

                    def row_dark(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) < 20.0

                    step(
                        "etm_main",
                        hold_setup_for_etm,
                        expect_page=57,
                        wait_s=1.5,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=120.0,
                    )
                    etm_main_hdr = _region_slice(frames["etm_main"], 20, 350, 10, 50)
                    etm_main_r0 = _region_slice(frames["etm_main"], 40, 350, 75, 120)

                    # 1. Row 0 ("Versions") -> 0x4e (78, 2 rows), Row 0 ("Version HMI") -> 0x4d (77, 6 visible rows).
                    step(
                        "etm_version_main",
                        sound.tap(200, 98),
                        expect_page=78,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 415, 450)
                            and row_dark(px, 215, 250)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                        ),
                    )
                    ver_main_hdr = _region_slice(frames["etm_version_main"], 20, 350, 10, 50)

                    step(
                        "etm_version_hmi",
                        sound.tap(200, 98),
                        expect_page=77,
                        wait_s=1.2,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != ver_main_hdr
                        ),
                    )

                    # Back from 0x4d -> 0x4e (2 rows) -> 0x39 (6 visible rows).
                    step(
                        "back_to_version_main",
                        sound.back,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 215, 250)
                            and _region_slice(px, 20, 350, 10, 50) == ver_main_hdr
                        ),
                    )
                    step(
                        "back_to_etm_main_1",
                        sound.back,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) == etm_main_hdr
                        ),
                    )

                    # 2. Ensure deterministic PQ App-Connect feature flags (0x8d:0x04 record 1:
                    # avoids boot-order race where fast recreated HMI queries opt/pss before
                    # pss_feature_manager_init populates BT/CP/ML/AA = 0xff), then Row 4 -> 0x3e (62).
                    q.vmf_send(0x8d, 0x04, 0x00, 0x1c, 0x01,
                               0xff, 0xff, 0xff, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                               *([0] * 14))
                    time.sleep(0.3)
                    step(
                        "etm_software",
                        sound.tap(200, 369),
                        expect_page=62,
                        wait_s=1.2,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                            and _region_slice(px, 40, 350, 75, 120) != etm_main_r0
                        ),
                    )
                    sw_hdr = _region_slice(frames["etm_software"], 20, 350, 10, 50)

                    # 3. Deterministic loudness (avoids boot-order race where fast recreated HMI
                    # sends OnGetAllAudioSetting before stock audio_proc connects to VMF), then
                    # Row 1 ("Audio Management") -> 0x2b (43, 4 rows).
                    q.vmf_send(0x3f, 0, 0x11, 1)
                    time.sleep(0.3)
                    step(
                        "etm_audio_manage",
                        sound.tap(200, 165),
                        expect_page=43,
                        wait_s=1.2,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 215, 250)
                            and row_dark(px, 350, 385)
                            and row_dark(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                        ),
                    )
                    audio_mgr_hdr = _region_slice(frames["etm_audio_manage"], 20, 350, 10, 50)

                    # 4. Deterministic audio/BAP values for 0x2c, 0x3f, 0x2a.
                    q.vmf_send(0x3f, 0, 0x00, 10, 14, 7)          # primary vol=10, media=14, phone=7
                    q.vmf_send(0x3f, 0, 0x04, 0, 1, 0, 0)         # user mute active=1
                    q.vmf_send(0x3f, 0, 0x0e, 11)                 # bass +2
                    q.vmf_send(0x3f, 0, 0x0f, 9)                  # mid 0
                    q.vmf_send(0x3f, 0, 0x10, 6)                  # treble -3
                    q.vmf_send(0x3f, 0, 0x0c, 12)                 # fader +3
                    q.vmf_send(0x3f, 0, 0x0b, 8)                  # balance -1
                    q.vmf_send(0x3f, 0, 0x12, 4)                  # GALA 4
                    q.vmf_send(0x3f, 0, 0x15, 0x00, 0x01, 0xa9)   # mic 425mV
                    q.vmf_send(0xa2, 0, 0x1d, 0x4c, 0x00, 0x00)   # speed 7500 -> 75 km/h
                    q.vmf_send(0xa2, 2, 0x01)                     # APS active=1
                    time.sleep(0.8)

                    # 4a. Row 0 ("Volume Level") -> 0x2c (44, 2 rows), then back to 0x2b (4 rows).
                    step(
                        "etm_audio_volume",
                        sound.tap(200, 98),
                        expect_page=44,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 215, 250)
                            and _region_slice(px, 20, 350, 10, 50) != audio_mgr_hdr
                        ),
                    )
                    step(
                        "back_from_volume",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 215, 250)
                            and row_dark(px, 350, 385)
                            and _region_slice(px, 20, 350, 10, 50) == audio_mgr_hdr
                        ),
                    )

                    # 4b. Row 1 ("Sound settings") -> 0x3f (63, 6 rows), then back to 0x2b (4 rows).
                    step(
                        "etm_sound_setting",
                        sound.tap(200, 165),
                        expect_page=63,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != audio_mgr_hdr
                        ),
                    )
                    step(
                        "back_from_sound",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 215, 250)
                            and row_dark(px, 350, 385)
                            and _region_slice(px, 20, 350, 10, 50) == audio_mgr_hdr
                        ),
                    )

                    # 4c. Row 3 ("Audio Framework Service") -> 0x2a (42, 5 rows), then back to 0x2b (4 rows).
                    step(
                        "etm_audio_fw",
                        sound.tap(200, 301),
                        expect_page=42,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 350, 385)
                            and row_dark(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != audio_mgr_hdr
                        ),
                    )
                    step(
                        "back_from_audio_fw",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 215, 250)
                            and row_dark(px, 350, 385)
                            and _region_slice(px, 20, 350, 10, 50) == audio_mgr_hdr
                        ),
                    )

                    # 5. Back stack return: 0x2b -> 0x3e (6 visible rows) -> 0x39 (6 visible rows).
                    step(
                        "back_to_software",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) == sw_hdr
                        ),
                    )
                    step(
                        "back_to_etm_main_2",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) == etm_main_hdr
                        ),
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_etm_t4_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_etm_t4_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


def etm_tuner_tx_messages(serial):
    """Extract ordered VMF TX commands on group 0x8F:0x22 for ETM tuner monitor/setup."""
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (143), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if sub == 0x22 and payload[:1] in (b"\x30", b"\x31", b"\x32", b"\x33", b"\x65"):
            yield (group, sub, payload.hex())


def capture_etm_tuner_monitors(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[etm_t5] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(hdr_lit={_hdr_lit(last_px)}, amber_bar={_has_amber_bar(last_px)}, "
                                    f"mid={_avg_luma(last_px, 350, 450, 250, 320):.1f})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.8,
                             predicate=None, timeout_s=45.0):
                        mark = q.mark()
                        action(q)
                        st = max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_tuner_tx_messages(log))
                        print(f"[etm_t5] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[etm_t5] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    q.vmf_send(0xa1, 0x0a, 0x01)
                    time.sleep(0.5)

                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 143 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    time.sleep(1.5)

                    def row_lit(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) > 120.0

                    def row_dark(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) < 20.0

                    def hold_setup_for_etm(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 57(?![0-9])", max(90, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")

                    step(
                        "etm_main",
                        hold_setup_for_etm,
                        expect_page=57,
                        wait_s=1.2,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=120.0,
                    )
                    etm_main_hdr = _region_slice(frames["etm_main"], 20, 350, 10, 50)

                    # 1. Row 2 ("Radio Monitor") -> 0x3d (61, 2 rows).
                    step(
                        "etm_radio_monitor",
                        sound.tap(200, 233),
                        expect_page=61,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 215, 250)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                        ),
                    )
                    rm_hdr = _region_slice(frames["etm_radio_monitor"], 20, 350, 10, 50)

                    # 2. Row 1 ("FM Monitor") -> 0x47 (71). Wait for live VIP 0x3b reply
                    #    (PS updates from "NA" -> "95.8", FS=34, IB=72, ANT=A, Q=99, CO=3).
                    def open_fm_monitor(q):
                        q.tap(200, 165)
                        q.wait_serial(r"VPageManager::ShowPage 71(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                        init_px = wait_frame(
                            "etm_tuner_monitor_fm_init",
                            lambda px: (
                                _has_amber_bar(px)
                                and _avg_luma(px, 350, 450, 250, 320) > 120.0
                                and _region_slice(px, 20, 350, 10, 50) != rm_hdr
                            ),
                            timeout_s=90.0,
                        )
                        init_ps = _region_slice(init_px, 115, 280, 340, 390)
                        wait_frame(
                            "etm_tuner_monitor_fm_data",
                            lambda px: _region_slice(px, 115, 280, 340, 390) != init_ps,
                            timeout_s=45.0,
                        )
                    step(
                        "etm_tuner_monitor_fm",
                        open_fm_monitor,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) > 120.0
                            and _region_slice(px, 20, 350, 10, 50) != rm_hdr
                        ),
                    )

                    # 3. Tap Setup button (0x3d, 0x17c, 0xbc, 0x47) -> 0x49 (73, Tuner Setup Main).
                    step(
                        "etm_tuner_setup_main",
                        sound.tap(150, 415),
                        expect_page=73,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _avg_luma(px, 350, 450, 250, 320) < 20.0
                            and row_dark(px, 415, 450)
                        ),
                    )

                    # 4. Tap "Special Setup" (y=0x15e..0x1a5 = 350..421) -> 0x4a (74).
                    #    Wait until all 46 buttons finish painting (stock takes ~50-60s) and
                    #    VIP's one-shot 0x3c reply updates row 2..5 from zeros, then inject
                    #    our deterministic 0x1a-byte 0x6f:0x00 0x3c payload.
                    def open_special_setup(q):
                        q.tap(180, 385)
                        q.wait_serial(r"VPageManager::ShowPage 74(?![0-9])", max(90, parity.STEP_TIMEOUT_S))
                        init_px = wait_frame(
                            "etm_tuner_special_setup_init",
                            lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                            timeout_s=180.0,
                        )
                        init_r2 = _region_slice(init_px, 530, 640, 205, 265)
                        try:
                            wait_frame(
                                "etm_tuner_special_setup_vip",
                                lambda px: _region_slice(px, 530, 640, 205, 265) != init_r2,
                                timeout_s=20.0,
                            )
                        except AssertionError:
                            pass
                        time.sleep(1.0)
                        settled_path = OUT / f"{side}_etm_tuner_special_setup_settled.ppm"
                        q.screendump(settled_path)
                        _, _, settled_px = parity.read_ppm(settled_path)
                        r2 = _region_slice(settled_px, 530, 640, 205, 265)
                        r3 = _region_slice(settled_px, 530, 640, 275, 335)
                        r4 = _region_slice(settled_px, 530, 640, 340, 400)
                        # [0]=0 (auto off), [1]=5 (IF BW), [2]=3 (HC static -3), [3]=2 (HC dyn),
                        # [4]=10 (soft mute), [5]=0xec (-20 off station), [6]=12 (-3dB limiter),
                        # [7]=92 (AGC), [8]=30 (mono/stereo), [9]=0, [10..11]=15 (blending),
                        # [12]=60 (Q in), [13]=35 (Q out), [14]=16 (AM accept), [15]=40 (NB),
                        # [16]=1 (EQ on), [17]=50 (de-emph), [18..19]=25 (non-RDS sec),
                        # [20..21]=500 (timer msec), [22]=6 (n trigger), [23]=8 (mult FM),
                        # [24]=10 (mult AM), [25]=0
                        q.vmf_send(0x6f, 0, 0x3c,
                                   0, 5, 3, 2, 10, 0xec, 12, 92, 30, 0, 15, 0,
                                   60, 35, 16, 40, 1, 50, 25, 0, 0xf4, 0x01, 6, 8, 10, 0)
                        wait_frame(
                            "etm_tuner_special_setup_data",
                            lambda px: (
                                _region_slice(px, 530, 640, 205, 265) != r2
                                and _region_slice(px, 530, 640, 275, 335) != r3
                                and _region_slice(px, 530, 640, 340, 400) != r4
                            ),
                            timeout_s=45.0,
                        )
                    step(
                        "etm_tuner_special_setup",
                        open_special_setup,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=180.0,
                    )

                    # 5. Page down to Timer row (row 17) via the scrollbar track at (750, 395):
                    #    OnScorllbarbgPress jumps m_visible (6 rows) per click => 2 clicks reach rows 12..17.
                    def open_timer_info(q):
                        prev_px = frames["etm_tuner_special_setup"]
                        prev_r5 = _region_slice(prev_px, 50, 450, 410, 465)
                        for i in range(4):
                            q.tap(750, 395)
                            cur_px = wait_frame(
                                f"etm_tuner_page_down_{i}",
                                lambda px, old=prev_r5: _region_slice(px, 50, 450, 410, 465) != old,
                                timeout_s=45.0,
                            )
                            prev_r5 = _region_slice(cur_px, 50, 450, 410, 465)
                            # Row 17 ("Timer") has solid gray across x=475..535 (no black "<" arrow box).
                            if _avg_luma(cur_px, 475, 535, 410, 465) > 120.0:
                                break
                            time.sleep(0.6)
                        scrolled = OUT / f"{side}_etm_tuner_special_setup_scrolled.ppm"
                        q.screendump(scrolled)
                        w, h, px = parity.read_ppm(scrolled)
                        parity.write_png(scrolled.with_suffix(".png"), w, h, px)
                        q.tap(300, 440)
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 76(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                        except AssertionError:
                            after = OUT / f"{side}_etm_tuner_after_timer_tap.ppm"
                            q.screendump(after)
                            w, h, px = parity.read_ppm(after)
                            parity.write_png(after.with_suffix(".png"), w, h, px)
                            raise
                    step(
                        "etm_tuner_timer_info",
                        open_timer_info,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_dark(px, 415, 450) and row_lit(px, 215, 250),
                        timeout_s=90.0,
                    )

                    # 6. Return cleanly along the stack: 0x4c -> 0x4a -> 0x49 -> 0x47 -> 0x3d.
                    step(
                        "back_to_special_setup",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                    )
                    step(
                        "back_to_setup_main",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) < 20.0,
                    )
                    step(
                        "back_to_tuner_monitor",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and _avg_luma(px, 350, 450, 250, 320) > 120.0,
                    )
                    step(
                        "back_to_radio_monitor",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 215, 250)
                            and _region_slice(px, 20, 350, 10, 50) == rm_hdr
                        ),
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_etm_t5_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_etm_t5_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


_RH850_WARN_PREFIX = "qemu-system-rh850: warning: RH850 CAN backlog full, dropping ID 0x"
_RH850_WARN_EXACT_RE = re.compile(
    r"qemu-system-rh850: warning: RH850 CAN backlog full, dropping ID 0x[0-9a-fA-F]{3}"
)
_RH850_WARN_END_RE = re.compile(r"dropping ID 0x[0-9a-fA-F]{3}")


def _strip_one_split_rh850_warning(fragment):
    """Strip a single warning with <= 4 spliced guest bytes, or return None if not a match."""
    idx = fragment.find("qemu-system-rh850:")
    end_m = _RH850_WARN_END_RE.search(fragment, idx) if idx >= 0 else None
    if idx < 0 or end_m is None:
        return None
    head = fragment[:idx]
    mid = fragment[idx:end_m.start()]
    tail = fragment[end_m.end():]
    # Walk the fixed prefix up to "dropping ID 0x" conservatively; never eat arbitrary guest text.
    warn_head = _RH850_WARN_PREFIX[:-len("dropping ID 0x")]
    p = 0
    kept = []
    for ch in mid:
        if p < len(warn_head) and ch == warn_head[p]:
            p += 1
        else:
            kept.append(ch)
            if len(kept) > 4:
                return None
    if p != len(warn_head):
        return None
    return head, "".join(kept), tail


def _strip_rh850_backlog_warnings(serial):
    """Strip host qemu-system-rh850 stderr warnings without merging adjacent guest lines."""
    out = []
    in_split = False
    for line in serial.splitlines(True):
        if "qemu-system-rh850:" not in line:
            out.append(line)
            if in_split and line.endswith(("\n", "\r")):
                in_split = False
            continue
        nl = "\r\n" if line.endswith("\r\n") else ("\n" if line.endswith("\n") else "")
        body = line[:-len(nl)] if nl else line
        # Strip every intact or <=4-byte-spliced warning on the line, tracking whether
        # the line ended inside a warning (no guest tail after the last warning).
        cursor = body
        pieces = []
        matched_any = False
        ends_with_warning = False
        while cursor:
            m_exact = _RH850_WARN_EXACT_RE.search(cursor)
            idx_split = cursor.find("qemu-system-rh850:")
            if m_exact is not None and (idx_split < 0 or m_exact.start() <= idx_split):
                pieces.append(cursor[:m_exact.start()])
                cursor = cursor[m_exact.end():]
                matched_any = True
                ends_with_warning = (cursor == "")
                continue
            split = _strip_one_split_rh850_warning(cursor)
            if split is None:
                pieces.append(cursor)
                ends_with_warning = False
                break
            head, kept, tail = split
            pieces.append(head)
            pieces.append(kept)
            cursor = tail
            matched_any = True
            ends_with_warning = (cursor == "")
        if not matched_any:
            out.append(line)
            if nl:
                in_split = False
            continue
        kept_all = "".join(pieces)
        if not ends_with_warning:
            # Non-empty guest tail followed by nl: nl belongs to the guest line.
            out.append(kept_all + nl)
            if nl:
                in_split = False
        elif kept_all:
            # Line ended with a warning after emitting guest bytes: strip warning nl and hold open.
            out.append(kept_all)
            in_split = True
    return "".join(out)


def etm_hw_power_tx_messages(serial):
    """Extract ordered VMF TX commands on 0x8F:0x27 (power/hw) and 0x3E:0x00 (mic level)."""
    serial = _strip_rh850_backlog_warnings(serial)
    serial = re.sub(r"@VMF_TEST_RCV:", "\n@VMF_TEST_RCV:", serial)
    serial = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", serial))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (143|62), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", serial):
        payload = bytes(map(int, data.split()))
        group, sub = int(group), int(sub)
        if group == 0x8f and sub == 0x27 and payload[:1] in (
            b"\x0b", b"\x0c", b"\x0d", b"\x0e", b"\x0f", b"\x10",
            b"\x11", b"\x12", b"\x15", b"\x16", b"\x17", b"\x18",
        ):
            yield (group, sub, payload.hex())
        elif group == 0x3e and sub == 0 and len(payload) >= 3 and payload[0] == 0x14 and payload[1] == 0x3f:
            yield (group, sub, payload.hex())


def capture_etm_hw_and_power(hmi, side, language=None):
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[etm_t6] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(hdr_lit={_hdr_lit(last_px)}, amber_bar={_has_amber_bar(last_px)}, "
                                    f"mid={_avg_luma(last_px, 350, 450, 250, 320):.1f})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.8,
                             predicate=None, timeout_s=45.0):
                        mark = q.mark()
                        action(q)
                        st = max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_hw_power_tx_messages(log))
                        print(f"[etm_t6] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[etm_t6] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    q.vmf_send(0xa1, 0x0a, 0x01)
                    time.sleep(0.5)

                    def row_lit(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) > 120.0

                    def row_dark(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) < 20.0

                    def hold_setup_for_etm(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 57(?![0-9])", max(90, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")

                    step(
                        "etm_main",
                        hold_setup_for_etm,
                        expect_page=57,
                        wait_s=1.2,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=120.0,
                    )
                    etm_main_hdr = _region_slice(frames["etm_main"], 20, 350, 10, 50)

                    # Start VMF TX capture after ETM Main renders so 0x8f:0x03 heartbeat spam
                    # cannot stall stock's initial ShowPage 57 draw.
                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 143 62 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    time.sleep(1.5)

                    def dark_cnt(px, x0, y0, x1, y1, thr=80):
                        n = 0
                        for y in range(y0, y1):
                            row = y * 800 * 3
                            for x in range(x0, x1):
                                i = row + x * 3
                                if (px[i] + px[i + 1] + px[i + 2]) < thr * 3:
                                    n += 1
                        return n

                    # 1. Row 1 ("Hardware") -> 0x34 (52, 5 rows). Inject deterministic RAM & reset counts.
                    hw_before = {}
                    def open_hw_main(q):
                        m = q.mark()
                        q.tap(200, 165)
                        q.wait_serial(r"VPageManager::ShowPage 52(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        px0 = wait_frame(
                            "hw_main_init",
                            lambda px: (
                                _has_amber_bar(px)
                                and row_lit(px, 350, 385)
                                and row_dark(px, 415, 450)
                                and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                            ),
                        )
                        hw_before["r1"] = _region_slice(px0, 500, 760, 138, 195)
                        hw_before["r3"] = _region_slice(px0, 680, 760, 272, 328)
                        hw_before["r4"] = _region_slice(px0, 680, 760, 338, 395)
                        q.vmf_send(0x0c, 0x09, 0x00, 0x00, 0x00)
                        q.vmf_send(0x74, 0x01, 0x89, 0x00, 0x03, 0x00, 0x07)
                        q.vmf_send(0x0c, 0x08, 0x02, 0x00, 0x00, 0x80)
                    step(
                        "etm_hardware_main",
                        open_hw_main,
                        expect_serial=r"@VMF_TEST_RCV: group id is 143, message id is 39\.\s*@VMF_TEST_RCV: data is 17",
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 350, 385)
                            and row_dark(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                            and dark_cnt(px, 350, 205, 730, 260) == 0
                            and _region_slice(px, 500, 760, 138, 195) != hw_before["r1"]
                            and _region_slice(px, 680, 760, 272, 328) != hw_before["r3"]
                            and _region_slice(px, 680, 760, 338, 395) != hw_before["r4"]
                        ),
                        timeout_s=60.0,
                    )
                    hw_hdr = _region_slice(frames["etm_hardware_main"], 20, 350, 10, 50)

                    # 2. Row 0 ("Microphones") -> 0x35 (53, 1 row). Inject 425 mV.
                    mic_before = {}
                    def open_hw_mic(q):
                        m = q.mark()
                        q.tap(200, 98)
                        q.wait_serial(r"VPageManager::ShowPage 53(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        px0 = wait_frame(
                            "hw_mic_init",
                            lambda px: (
                                _has_amber_bar(px)
                                and row_dark(px, 145, 190)
                                and _region_slice(px, 20, 350, 10, 50) != hw_hdr
                            ),
                        )
                        mic_before["val"] = _region_slice(px0, 580, 730, 70, 120)
                        q.vmf_send(0x3f, 0x00, 0x15, 0x00, 0x01, 0xa9)
                    step(
                        "etm_hw_microphone",
                        open_hw_mic,
                        expect_serial=r"@VMF_TEST_RCV: group id is 62, message id is 0\.\s*@VMF_TEST_RCV: data is 20\s+63\s+1",
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_dark(px, 145, 190)
                            and _region_slice(px, 20, 350, 10, 50) != hw_hdr
                            and _region_slice(px, 580, 730, 70, 120) != mic_before["val"]
                        ),
                        timeout_s=60.0,
                    )

                    # Return 0x35 -> 0x34 -> 0x39 -> 0x3e (Software System).
                    step(
                        "back_to_hw_main",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 350, 385) and row_dark(px, 415, 450),
                    )
                    step(
                        "back_to_etm_main",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450) and _region_slice(px, 20, 350, 10, 50) == etm_main_hdr,
                    )
                    step(
                        "etm_software",
                        sound.tap(200, 369),
                        expect_page=62,
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450) and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr,
                    )
                    sw_hdr = _region_slice(frames["etm_software"], 20, 350, 10, 50)

                    # 3. Row 0 ("Power Management") -> 0x43 (67, 5 rows). Inject deterministic timers.
                    pwr_before = {}
                    def open_power_manage(q):
                        m = q.mark()
                        q.tap(200, 98)
                        q.wait_serial(r"VPageManager::ShowPage 67(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        px0 = wait_frame(
                            "pwr_init",
                            lambda px: (
                                _has_amber_bar(px)
                                and row_lit(px, 350, 385)
                                and row_dark(px, 415, 450)
                                and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            ),
                        )
                        pwr_before["r0"] = _region_slice(px0, 630, 765, 70, 125)
                        pwr_before["r1"] = _region_slice(px0, 630, 765, 138, 192)
                        pwr_before["r2"] = _region_slice(px0, 630, 765, 205, 260)
                        pwr_before["r3"] = _region_slice(px0, 630, 765, 272, 325)
                        q.vmf_send(0x74, 0x01, 0x8e, 15)
                        q.vmf_send(0x74, 0x01, 0x86, 0x01, 0x2c)
                        q.vmf_send(0x74, 0x01, 0x87, 45)
                        q.vmf_send(0x74, 0x01, 0x8f, 30)
                    step(
                        "etm_power_manage",
                        open_power_manage,
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 350, 385)
                            and row_dark(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            and _region_slice(px, 630, 765, 70, 125) != pwr_before["r0"]
                            and _region_slice(px, 630, 765, 138, 192) != pwr_before["r1"]
                            and _region_slice(px, 630, 765, 205, 260) != pwr_before["r2"]
                            and _region_slice(px, 630, 765, 272, 325) != pwr_before["r3"]
                        ),
                        timeout_s=60.0,
                    )
                    pwr_hdr = _region_slice(frames["etm_power_manage"], 20, 350, 10, 50)

                    # 4. Row 1 ("Standby-Timer") -> 0x44 (68, Power Speller). Enter "300", then cancel via Back!
                    def open_power_speller(q):
                        m = q.mark()
                        q.tap(200, 165)
                        q.wait_serial(r"VPageManager::ShowPage 68(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        px0 = wait_frame(
                            "speller_init",
                            lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) != pwr_hdr,
                        )
                        prev_edit = _region_slice(px0, 205, 510, 75, 135)
                        # Digits: 3 at (535, 183), 0 at (401, 438). Wait for each digit to paint.
                        for idx, (tx, ty) in enumerate(((535, 183), (401, 438), (401, 438))):
                            q.tap(tx, ty)
                            px_cur = wait_frame(
                                f"speller_d{idx}",
                                lambda px, prev=prev_edit: _region_slice(px, 205, 510, 75, 135) != prev,
                                timeout_s=45.0,
                            )
                            prev_edit = _region_slice(px_cur, 205, 510, 75, 135)
                    step(
                        "etm_power_speller",
                        open_power_speller,
                        wait_s=0.6,
                        predicate=lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) != pwr_hdr,
                    )
                    step(
                        "etm_power_speller_cancel",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) == pwr_hdr,
                    )

                    # Return to 0x3e, then Row 2 ("HMI Look and Feel") -> 0x37 (55, 3 rows on PQ).
                    step(
                        "back_to_software",
                        sound.back,
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) == sw_hdr,
                    )
                    step(
                        "etm_hmi_look_feel",
                        sound.tap(200, 233),
                        expect_page=55,
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 215, 250)
                            and row_dark(px, 285, 320)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                        ),
                    )
                    lf_hdr = _region_slice(frames["etm_hmi_look_feel"], 20, 350, 10, 50)

                    # 5. Row 1 ("Touchscreen Test") -> 0x46 (70), tap (320, 210), verify crosshair & X/Y readout.
                    touch_before = {}
                    def open_touch_test(q):
                        m = q.mark()
                        q.tap(200, 165)
                        q.wait_serial(r"VPageManager::ShowPage 70(?![0-9])", max(60, parity.STEP_TIMEOUT_S), since=m)
                        px0 = wait_frame("touch_init", lambda px: not _has_amber_bar(px))
                        touch_before["y"] = _region_slice(px0, 650, 760, 145, 195)
                        q.tap(320, 210)
                    step(
                        "etm_touchscreen_test",
                        open_touch_test,
                        wait_s=0.6,
                        predicate=lambda px: (
                            not _has_amber_bar(px)
                            and dark_cnt(px, 0, 0, 12, 12) == 0
                            and dark_cnt(px, 312, 202, 328, 218) > 0
                            and _region_slice(px, 650, 760, 145, 195) != touch_before["y"]
                        ),
                        timeout_s=60.0,
                    )
                    step(
                        "back_to_hmi_look_feel",
                        lambda q: q.press("MEDIA"),
                        wait_s=0.8,
                        predicate=lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) == lf_hdr,
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_etm_t6_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_etm_t6_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


def etm_bt_tx_messages(serial):
    """Extract ordered VMF TX commands on groups 0x1e (30: error log / auth block) and 0x22 (34: search)."""
    cleaned = _strip_rh850_backlog_warnings(serial)
    cleaned = "\n".join(re.findall(r"@VMF_TEST_RCV:[^\r\n]*", cleaned))
    for group, sub, data in re.findall(
            r"@VMF_TEST_RCV: group id is (30|34), message id is (\d+)\.\s*"
            r"@VMF_TEST_RCV: data is ([\d ]+)", cleaned):
        yield (int(group), int(sub), bytes(map(int, data.split())).hex())


def capture_etm_bt_car_and_media(hmi, side, language=None):
    """Capture ETM Media Monitor/FileInfo (0x3b/0x3a), Car (0x41), Tel (0x45), BT (0x40/0x2f/0x2e/0x2d)."""
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            traffic = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[etm_t7] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=45.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                parity.write_png(OUT / f"{side}_{name}_timeout.png", 800, 480, last_px)
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(hdr_lit={_hdr_lit(last_px)}, amber_bar={_has_amber_bar(last_px)}, "
                                    f"mid={_avg_luma(last_px, 350, 450, 250, 320):.1f})"
                                )
                            time.sleep(interval_s)

                    def step(name, action, expect_page=None, expect_serial=None, wait_s=0.8,
                             predicate=None, timeout_s=45.0):
                        mark = q.mark()
                        action(q)
                        st = max(60, parity.STEP_TIMEOUT_S)
                        if expect_serial is not None:
                            serial_deadline = time.monotonic() + st
                            while not re.search(expect_serial, _strip_rh850_backlog_warnings(q.serial_text()[mark:])):
                                if time.monotonic() >= serial_deadline:
                                    raise AssertionError(
                                        f"{side} {name} expect_serial {expect_serial!r} not met within {st}s"
                                    )
                                time.sleep(0.2)
                        if expect_page is not None:
                            q.wait_serial(
                                rf"VPageManager::ShowPage {expect_page}(?![0-9])",
                                st,
                                since=mark,
                            )
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_bt_tx_messages(log))
                        print(f"[etm_t7] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[etm_t7] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    q.vmf_send(0xa1, 0x0a, 0x01)
                    time.sleep(0.5)

                    def row_lit(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) > 120.0

                    def row_dark(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) < 20.0

                    def hold_setup_for_etm(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 57(?![0-9])", max(90, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")

                    step(
                        "etm_main",
                        hold_setup_for_etm,
                        expect_page=57,
                        wait_s=1.2,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=120.0,
                    )
                    etm_main_hdr = _region_slice(frames["etm_main"], 20, 350, 10, 50)

                    # Start VMF TX listener for groups 0x1e (30: error log / auth block) and 0x22 (34: BT search),
                    # and stage hmi_vmf_replay so we can inject the 144-byte 0x1f:0x02 BT inquiry payload (>100B vmf_send cap).
                    rc, output = q.exec_guest("/opt/tools/vmf_rcv 30 34 >/dev/console 2>&1 &")
                    if rc:
                        raise RuntimeError(output)
                    phone_test.install_replay(q, OUT)
                    time.sleep(1.5)

                    def dark_cnt(px, x0, y0, x1, y1, thr=60):
                        n = 0
                        for y in range(y0, y1):
                            row = y * 800 * 3
                            for x in range(x0, x1):
                                i = row + x * 3
                                if px[i] < thr and px[i + 1] < thr and px[i + 2] < thr:
                                    n += 1
                        return n

                    def tap_for_page(x, y, page_num, timeout_s=80.0):
                        m = q.mark()
                        q.tap(x, y)
                        try:
                            q.wait_serial(rf"VPageManager::ShowPage {page_num}(?![0-9])", 35.0, since=m)
                        except AssertionError:
                            seg = q.serial_text()[m:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t7] {side} tap ({x},{y}) -> page {page_num}: touch seen, waiting", flush=True)
                            else:
                                print(f"[etm_t7] {side} tap ({x},{y}) -> page {page_num}: no touch seen, retrying", flush=True)
                                q.tap(x, y)
                            q.wait_serial(
                                rf"VPageManager::ShowPage {page_num}(?![0-9])",
                                max(35.0, timeout_s - 35.0),
                                since=m,
                            )

                    def back_with_retry(name, expect_hdr, timeout_s=80.0):
                        mark = q.mark()
                        pred = lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) == expect_hdr
                        q.tap(750, 30)
                        try:
                            wait_frame(name, pred, timeout_s=35.0)
                        except AssertionError:
                            seg = q.serial_text()[mark:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t7] {side} {name}: touch seen, waiting without re-tap", flush=True)
                            else:
                                print(f"[etm_t7] {side} {name}: no touch seen, retrying back tap", flush=True)
                                q.tap(750, 30)
                            wait_frame(name, pred, timeout_s=max(35.0, timeout_s - 35.0))
                        time.sleep(0.8)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_bt_tx_messages(log))
                        print(f"[etm_t7] {side} {name}: tx={traffic[name]}", flush=True)
                        return log

                    # 1. Media Monitor (0x3b = 59) from ETM Main row 3 (y=301).
                    step(
                        "etm_media_monitor",
                        lambda q: tap_for_page(200, 301, 59),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 280, 320)
                            and row_dark(px, 350, 390)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                        ),
                    )
                    media_mon_hdr = _region_slice(frames["etm_media_monitor"], 20, 350, 10, 50)

                    # 2. Media File Info (0x3a = 58) from Media Monitor row 3 ("File Information", y=301).
                    step(
                        "etm_media_file_info",
                        lambda q: tap_for_page(200, 301, 58),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 280, 320)
                            and row_dark(px, 350, 390)
                            and _region_slice(px, 20, 350, 10, 50) != media_mon_hdr
                        ),
                    )
                    back_with_retry("back_to_media_mon", media_mon_hdr)
                    back_with_retry("back_to_etm_main", etm_main_hdr)

                    # 3. Deterministic PQ App-Connect feature flags (0x8d:0x04 record 1: avoids
                    #    boot-order race vs opt/pss, matching test_etm_main_version_and_audio), then
                    #    Software System (0x3e = 62) from ETM Main row 4 (y=369).
                    q.vmf_send(0x8d, 0x04, 0x00, 0x1c, 0x01,
                               0xff, 0xff, 0xff, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                               *([0] * 14))
                    time.sleep(0.3)
                    step(
                        "etm_software",
                        lambda q: tap_for_page(200, 369, 62),
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450) and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr,
                    )
                    sw_hdr = _region_slice(frames["etm_software"], 20, 350, 10, 50)

                    # 4. Phone / Tel (0x45 = 69) from Software System row 4 (y=369).
                    step(
                        "etm_tel_main",
                        lambda q: tap_for_page(200, 369, 69),
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450) and _region_slice(px, 20, 350, 10, 50) != sw_hdr,
                    )
                    back_with_retry("back_from_tel", sw_hdr)

                    # 5. Bluetooth (0x40 = 64) from Software System row 5 (y=437).
                    step(
                        "etm_bt_main",
                        lambda q: tap_for_page(200, 437, 64),
                        expect_serial=r"@VMF_TEST_RCV: group id is 34, message id is 3\.",
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450) and _region_slice(px, 20, 350, 10, 50) != sw_hdr,
                    )
                    bt_hdr = _region_slice(frames["etm_bt_main"], 20, 350, 10, 50)

                    # Inject deterministic BT inquiry entry (0x1f:0x02, 0x90 bytes) via hmi_vmf_replay + inquiry done (0x1f:0x03).
                    inq = bytearray(0x90)
                    inq[4:7] = bytes((0x22, 0x11, 0x33))
                    inq[8:11] = bytes((0x66, 0x55, 0x44))
                    inq[0x10:0x19] = b"TestPhone"
                    phone_test.replay_bt(q, 0x02, inq)
                    q.vmf_send(0x1f, 0x03)
                    time.sleep(0.5)

                    # 6. Error Log (0x2f = 47) from BT Main row 5 (y=437). Inject 2 entries via 0x1f:0x4f.
                    #    Note: 0x2f shares the "Bluetooth" header with 0x40, so wait on row-count luma instead of != bt_hdr.
                    def open_err_log(q):
                        tap_for_page(200, 437, 47)
                        time.sleep(0.8)
                        e0 = bytearray(0x12)
                        e0[0] = 1  # CFM ERROR
                        e0[3:17] = b"20261229123456"
                        e1 = bytearray(0x12)
                        e1[0] = 0
                        e1[1] = 1  # SET HFP FAILED
                        e1[3:17] = b"20250107091500"
                        q.vmf_send(0x1f, 0x4f, 0x00, 0x02, *e0, *e1)
                    step(
                        "etm_bt_error_log",
                        open_err_log,
                        expect_serial=r"@VMF_TEST_RCV: group id is 30, message id is 73\.",
                        wait_s=0.8,
                        # Require dark ink inside the value column (x=250..450) so empty "Error code:" shells
                        # (gradient #8c8c8c..#a4a4a4, 0 dark pixels) never match early.
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 70, 125)
                            and row_dark(px, 215, 250)
                            and _count_dark_ink(px, 250, 450, 80, 118, thr=80) > 100
                        ),
                        timeout_s=120.0,
                    )
                    def back_expect_pred(name, pred, timeout_s=80.0):
                        mark = q.mark()
                        q.tap(750, 30)
                        try:
                            wait_frame(name, pred, timeout_s=35.0)
                        except AssertionError:
                            seg = q.serial_text()[mark:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t7] {side} {name}: touch seen, waiting without re-tap", flush=True)
                            else:
                                print(f"[etm_t7] {side} {name}: no touch seen, retrying back tap", flush=True)
                                q.tap(750, 30)
                            wait_frame(name, pred, timeout_s=max(35.0, timeout_s - 35.0))
                        time.sleep(0.8)
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        log = q.serial_text()[mark:]
                        traffic[name] = list(etm_bt_tx_messages(log))
                        print(f"[etm_t7] {side} {name}: tx={traffic[name]}", flush=True)
                        return log
                    back_expect_pred("back_from_err_log", lambda px: _has_amber_bar(px) and row_lit(px, 215, 250) and row_lit(px, 415, 450))

                    # Scroll BT Main down to reveal row 6 ("Devices in Range") at slot 5 (y=415..450).
                    before_scroll = _region_slice(frames["etm_bt_main"], 100, 500, 415, 450)
                    scroll_mark = q.mark()
                    q.tap(750, 442)
                    try:
                        wait_frame(
                            "bt_scroll_1",
                            lambda px: _region_slice(px, 100, 500, 415, 450) != before_scroll,
                            timeout_s=30.0,
                        )
                    except AssertionError:
                        seg = q.serial_text()[scroll_mark:]
                        if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                            print(f"[etm_t7] {side} bt_scroll_1: touch seen, waiting without re-tap", flush=True)
                        else:
                            print(f"[etm_t7] {side} bt_scroll_1: no touch seen, retrying scroll tap", flush=True)
                            q.tap(750, 442)
                        wait_frame(
                            "bt_scroll_1",
                            lambda px: _region_slice(px, 100, 500, 415, 450) != before_scroll,
                            timeout_s=45.0,
                        )
                    time.sleep(0.5)

                    # 7. Devices in Range (0x2e = 46) — after scrolling 1 row down, row 6 sits at row 5 (y=437).
                    #    With 1 injected inquiry entry, row 0 is lit and rows 1..5 are dark.
                    step(
                        "etm_bt_devices",
                        lambda q: tap_for_page(200, 437, 46),
                        expect_serial=r"@VMF_TEST_RCV: group id is 30, message id is 73\.",
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 70, 125) and row_dark(px, 145, 190),
                    )

                    # 8. Device Info (0x2d = 45) from Devices row 0 (y=98) — 6 visible rows.
                    step(
                        "etm_bt_device_info",
                        lambda q: tap_for_page(200, 98, 45),
                        wait_s=1.0,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                    )
                    back_expect_pred("back_from_dev_info", lambda px: _has_amber_bar(px) and row_lit(px, 70, 125) and row_dark(px, 415, 450))
                    back_expect_pred("back_from_devices", lambda px: _has_amber_bar(px) and row_lit(px, 215, 250) and row_lit(px, 415, 450))
                    back_with_retry("back_from_bt", sw_hdr)

                    # 9. Car (0x41 = 65) from Software System row 3 (y=301). Kept last because stock
                    #    0x41 did not emit onSetClickCmd on back taps (750, 30) in QEMU (task-412/555).
                    #    Wait for live RH850 VIP defaults (0 km/h, CL_S=ON, CL_15=ON, CL_58=0, Light sensor=128).
                    step(
                        "etm_car_main",
                        lambda q: tap_for_page(200, 301, 65),
                        wait_s=0.8,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            and dark_cnt(px, 640, 212, 695, 250) > 100
                            and dark_cnt(px, 640, 278, 695, 316) > 100
                        ),
                        timeout_s=60.0,
                    )

                    return frames, traffic
                finally:
                    (OUT / f"{side}_{attempt}_etm_t7_vmf.json").write_text(json.dumps(traffic, indent=2))
                    (OUT / f"{side}_{attempt}_etm_t7_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


def capture_etm_projection_diagnostics(hmi, side, language=None):
    """Capture ETM MirrorLink (0x3c), CarPlay (0x32), Android Auto (0x29), and Device Pref List (0x33)."""
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        coding_file = pathlib.Path(tmp) / f"{side}_coding.json"
        config = {"platform": PROFILE.upper(), "language": "en_US"}
        coding_file.write_text(json.dumps(rcd330_coding.normalize_coding_config(config, "5624_vw")))

        for attempt in range(parity.STOCK_ATTEMPTS):
            pss_img = pathlib.Path(tmp) / f"{side}_{attempt}_pss.img"
            frames = {}
            with tuner.Rcd330Qemu(hmi=hmi, pss_img=pss_img, coding_file=coding_file) as q:
                try:
                    try:
                        q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, max(300, parity.FRAME_TIMEOUT_S))
                    except AssertionError:
                        if attempt + 1 == parity.STOCK_ATTEMPTS:
                            raise
                        continue
                    print(f"[etm_t8] {side} attempt {attempt}: HMI ready", flush=True)
                    time.sleep(parity.SETTLE_S)
                    q.vip(parity.CLOCK)

                    def wait_frame(name, predicate, timeout_s=60.0, interval_s=0.6):
                        probe_path = OUT / f"{side}_{name}_probe.ppm"
                        deadline = time.monotonic() + timeout_s
                        last_px = None
                        while True:
                            q.screendump(probe_path)
                            _, _, last_px = parity.read_ppm(probe_path)
                            if predicate(last_px):
                                return last_px
                            if time.monotonic() >= deadline:
                                raise AssertionError(
                                    f"{side} {name} frame predicate not met within {timeout_s}s "
                                    f"(amber_bar={_has_amber_bar(last_px)}, "
                                    f"r0={_avg_luma(last_px, 200, 500, 70, 125):.1f}, "
                                    f"r1={_avg_luma(last_px, 200, 500, 145, 190):.1f}, "
                                    f"r2={_avg_luma(last_px, 200, 500, 215, 250):.1f}, "
                                    f"r3={_avg_luma(last_px, 200, 500, 280, 320):.1f}, "
                                    f"r4={_avg_luma(last_px, 200, 500, 350, 390):.1f}, "
                                    f"r5={_avg_luma(last_px, 200, 500, 415, 450):.1f})"
                                )
                            time.sleep(interval_s)

                    def row_lit(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) > 120.0

                    def row_dark(px, y0, y1):
                        return _avg_luma(px, 200, 500, y0, y1) < 20.0

                    def capture(name):
                        path = OUT / f"{side}_{name}.ppm"
                        q.screendump_stable(path, interval=0.5, stable_frames=2)
                        w, h, pixels = parity.read_ppm(path)
                        frames[name] = pixels
                        parity.write_png(path.with_suffix(".png"), w, h, pixels)
                        print(f"[etm_t8] {side} captured {name}", flush=True)

                    def step(name, action, wait_s=1.0, predicate=None, timeout_s=60.0):
                        action(q)
                        if wait_s > 0:
                            time.sleep(wait_s)
                        if predicate is not None:
                            wait_frame(name, predicate, timeout_s=timeout_s)
                        capture(name)

                    def tap_for_page(x, y, page_num, timeout_s=80.0):
                        m = q.mark()
                        q.tap(x, y)
                        try:
                            q.wait_serial(rf"VPageManager::ShowPage {page_num}(?![0-9])", 35.0, since=m)
                        except AssertionError:
                            seg = q.serial_text()[m:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t8] {side} tap ({x},{y}) -> page {page_num}: touch seen, waiting", flush=True)
                            else:
                                print(f"[etm_t8] {side} tap ({x},{y}) -> page {page_num}: no touch seen, retrying", flush=True)
                                q.tap(x, y)
                            q.wait_serial(
                                rf"VPageManager::ShowPage {page_num}(?![0-9])",
                                max(35.0, timeout_s - 35.0),
                                since=m,
                            )

                    def back_with_retry(name, expect_hdr, timeout_s=80.0):
                        mark = q.mark()
                        pred = lambda px: _has_amber_bar(px) and _region_slice(px, 20, 350, 10, 50) == expect_hdr
                        q.tap(750, 30)
                        try:
                            wait_frame(name, pred, timeout_s=35.0)
                        except AssertionError:
                            seg = q.serial_text()[mark:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t8] {side} {name}: touch seen, waiting without re-tap", flush=True)
                            else:
                                print(f"[etm_t8] {side} {name}: no touch seen, retrying back tap", flush=True)
                                q.tap(750, 30)
                            wait_frame(name, pred, timeout_s=max(35.0, timeout_s - 35.0))
                        time.sleep(0.8)
                        capture(name)

                    if not re.search(r"VPageManager::ShowPage 249(?![0-9])", q.serial_text()):
                        q.press("RADIO")
                    q.wait_serial(r"VPageManager::ShowPage 249(?![0-9])", max(60, parity.STEP_TIMEOUT_S))
                    if q.serial_text().count("TM_BT_OFF_NOTIFY_MSGID") > 40:
                        continue
                    if "atmel_mxt_ts: probe of 3-004b failed" in q.serial_text():
                        print(f"[etm_t8] {side} attempt {attempt}: atmel_mxt_ts probe failed; retrying", flush=True)
                        continue
                    tuner.tuner_resync(q)
                    step(
                        "radio",
                        lambda q: q.vmf_send(0x6f, 0, 0x3d, 0x6c, 0x25, *([32] * 8), 0, 0xff, 1, 0),
                        wait_s=1.5,
                    )
                    if language and tuner.tuner_language(frames) != language:
                        continue

                    q.vmf_send(0xa1, 0x0a, 0x01)
                    time.sleep(0.5)

                    # Inject deterministic PQ App-Connect flags (ml=1, cp=1, aa=1) before entering ETM.
                    q.vmf_send(0x8d, 0x04, 0x00, 0x1c, 0x01,
                               0xff, 0xff, 0xff, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                               *([0] * 14))
                    time.sleep(0.3)

                    def hold_setup_for_etm(q):
                        m = q.mark()
                        q.vip("BTN SETUP 1")
                        try:
                            q.wait_serial(r"VPageManager::ShowPage 57(?![0-9])", max(90, parity.STEP_TIMEOUT_S), since=m)
                        finally:
                            q.vip("BTN SETUP 0")

                    step(
                        "etm_main",
                        hold_setup_for_etm,
                        wait_s=1.2,
                        predicate=lambda px: _has_amber_bar(px) and row_lit(px, 415, 450),
                        timeout_s=120.0,
                    )
                    etm_main_hdr = _region_slice(frames["etm_main"], 20, 350, 10, 50)

                    # Enter Software System (0x3e = 62) from ETM Main row 4 (y=369).
                    step(
                        "etm_software",
                        lambda q: tap_for_page(200, 369, 62),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and row_lit(px, 415, 450)
                            and _region_slice(px, 20, 350, 10, 50) != etm_main_hdr
                        ),
                    )
                    sw_hdr = _region_slice(frames["etm_software"], 20, 350, 10, 50)

                    # Scroll Software System down 3 rows so Mirrorlink (6), Carplay (7), Androidauto (8)
                    # land at visible slots 3 (y=301), 4 (y=369), and 5 (y=437).
                    prev_bottom = _region_slice(frames["etm_software"], 100, 500, 415, 450)
                    for idx in range(3):
                        sm = q.mark()
                        q.tap(750, 442)
                        try:
                            last_px = wait_frame(
                                f"sw_scroll_{idx + 1}",
                                lambda px, pb=prev_bottom: _region_slice(px, 100, 500, 415, 450) != pb,
                                timeout_s=30.0,
                            )
                        except AssertionError:
                            seg = q.serial_text()[sm:]
                            if "hmi_wrapper_igdt_touch_event" in seg or "onSetClickCmd" in seg:
                                print(f"[etm_t8] {side} sw_scroll_{idx + 1}: touch seen, waiting", flush=True)
                            else:
                                print(f"[etm_t8] {side} sw_scroll_{idx + 1}: no touch seen, retrying", flush=True)
                                q.tap(750, 442)
                            last_px = wait_frame(
                                f"sw_scroll_{idx + 1}",
                                lambda px, pb=prev_bottom: _region_slice(px, 100, 500, 415, 450) != pb,
                                timeout_s=45.0,
                            )
                        prev_bottom = _region_slice(last_px, 100, 500, 415, 450)
                        time.sleep(0.5)
                    capture("etm_software_scrolled")

                    # 1. MirrorLink (0x3c = 60) at slot 3 (y=301): 3 visible rows.
                    step(
                        "etm_mirrorlink_main",
                        lambda q: tap_for_page(200, 301, 60),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            and row_lit(px, 215, 250)
                            and row_dark(px, 280, 320)
                        ),
                    )
                    back_with_retry("back_from_ml", sw_hdr)

                    # 2. CarPlay (0x32 = 50) at slot 4 (y=369): 2 visible rows.
                    step(
                        "etm_carplay",
                        lambda q: tap_for_page(200, 369, 50),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            and row_lit(px, 145, 190)
                            and row_dark(px, 215, 250)
                        ),
                    )
                    back_with_retry("back_from_cp", sw_hdr)

                    # 3. Android Auto (0x29 = 41) at slot 5 (y=437): 5 visible rows.
                    step(
                        "etm_androidauto_main",
                        lambda q: tap_for_page(200, 437, 41),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _region_slice(px, 20, 350, 10, 50) != sw_hdr
                            and row_lit(px, 350, 390)
                            and row_dark(px, 415, 450)
                        ),
                    )
                    aa_hdr = _region_slice(frames["etm_androidauto_main"], 20, 350, 10, 50)

                    # 4. Devices Preference Status List (0x33 = 51) from AA row 4 (y=369): 0 rows with no device.
                    step(
                        "etm_devices_pref",
                        lambda q: tap_for_page(200, 369, 51),
                        wait_s=1.0,
                        predicate=lambda px: (
                            _has_amber_bar(px)
                            and _region_slice(px, 20, 350, 10, 50) != aa_hdr
                            and row_dark(px, 70, 125)
                        ),
                    )
                    back_with_retry("back_from_devices_pref", aa_hdr)
                    back_with_retry("back_from_aa", sw_hdr)
                    back_with_retry("back_to_etm_main", etm_main_hdr)

                    return frames
                finally:
                    (OUT / f"{side}_{attempt}_etm_t8_serial.txt").write_text(q.serial_text())
        raise AssertionError(f"{side} failed to reach matching radio page for profile {PROFILE}")


@unittest.skipUnless(os.getenv("RCD330_QEMU_TESTS") == "1", "requires dual-QEMU")
class ServiceEtmParity(unittest.TestCase):
    def test_service_mode_and_swdl(self):
        stock, expected = capture_service_swdl(None, "stock")
        ours, actual = capture_service_swdl(str(tuner.HMI), "ours", tuner.tuner_language(stock))
        for name in stock:
            if name in ("radio", "swdl_request"):
                # radio is only a boot/language baseline (covered by test_hmi_tuner.py;
                # stock can defer drawing "Empty" preset labels). swdl_request is a
                # transient TX trigger before opt/sysupdate populates 0xe4 (compared in swdl_main).
                continue
            with self.subTest(step=name):
                regions = []
                if (name == "radio_monitors_menu" and "service_mode" in stock
                        and _region_slice(stock[name], 40, 420, 140, 195)
                        == _region_slice(stock["service_mode"], 40, 420, 140, 195)):
                    # Stock left row 2 stale at "Radio monitors" (fm_monitor_back checks settled AM monitor).
                    regions = [(40, 140, 420, 195)]
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask(regions))
                ratio = match / count
                print(f"{name}: {ratio:.3%}" + (" (stock row-2 stale masked)" if regions else ""))
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
        for name in ("fm_monitor", "swdl_request", "swdl_meta_wait", "swdl_progress_50", "swdl_exit"):
            with self.subTest(tx=name):
                if name == "fm_monitor":
                    # Filter timer-rate-dependent 1 s 0x8f:0x22 {0x30, 0x00} keepalives (0x001e5e38).
                    exp = [m for m in expected[name] if m != (143, 34, "30000000")]
                    act = [m for m in actual[name] if m != (143, 34, "30000000")]
                    self.assertEqual(exp, act)
                else:
                    self.assertEqual(expected[name], actual[name])

    def test_eol_and_diag_display_test(self):
        stock, expected = capture_eol_diag_display_test(None, "stock_eol")
        ours, actual = capture_eol_diag_display_test(str(tuner.HMI), "ours_eol", tuner.tuner_language(stock))
        for name in ("diag_25_start", "diag_25_exit", "diag_59_red", "diag_59_green",
                     "diag_59_checker", "diag_59_exit", "eol_27_colorbar", "eol_27_exit",
                     "eol_28_grid", "eol_28_exit", "restored_setup_tap"):
            with self.subTest(step=name):
                # Mask only the status-bar clock box on restored radio frames because VIP clock ticks
                # arrive asynchronously between stock and recreated boots; keep frequency unit unmasked.
                regions = [(330, 8, 475, 52)] if name.endswith("_exit") else []
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask(regions))
                ratio = match / count
                print(f"{name}: {ratio:.3%}" + (" (clock masked)" if regions else ""))
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
        for name in ("diag_25_start", "diag_25_exit", "diag_59_red", "diag_59_green",
                     "diag_59_checker", "diag_59_exit", "touch_block_on", "touch_block_off",
                     "eol_27_colorbar", "eol_27_exit", "eol_28_exit"):
            with self.subTest(tx=name):
                self.assertEqual(expected[name], actual[name])

    def test_etm_main_version_and_audio(self):
        stock, _ = capture_etm_main_version_audio(None, "stock_etm_t4")
        ours, _ = capture_etm_main_version_audio(str(tuner.HMI), "ours_etm_t4", tuner.tuner_language(stock))
        for name in ("etm_main", "etm_version_main", "etm_version_hmi",
                     "back_to_version_main", "back_to_etm_main_1",
                     "etm_software", "etm_audio_manage",
                     "etm_audio_volume", "back_from_volume",
                     "etm_sound_setting", "back_from_sound",
                     "etm_audio_fw", "back_from_audio_fw",
                     "back_to_software", "back_to_etm_main_2"):
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                ratio = match / count
                print(f"{name}: {ratio:.3%}")
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)

    def test_etm_tuner_monitors(self):
        stock, expected = capture_etm_tuner_monitors(None, "stock_etm_t5")
        ours, actual = capture_etm_tuner_monitors(str(tuner.HMI), "ours_etm_t5", tuner.tuner_language(stock))
        for name in ("etm_radio_monitor", "etm_tuner_monitor_fm",
                     "etm_tuner_setup_main", "etm_tuner_special_setup",
                     "etm_tuner_timer_info",
                     "back_to_special_setup", "back_to_setup_main",
                     "back_to_tuner_monitor", "back_to_radio_monitor"):
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                ratio = match / count
                print(f"{name}: {ratio:.3%}")
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
        for name in ("etm_tuner_monitor_fm", "etm_tuner_special_setup"):
            with self.subTest(tx=name):
                # Filter periodic 1 s 0x8f:0x22 {0x30, 0x00} keepalives driven by m_measure.
                exp = [m for m in expected[name] if m != (143, 34, "30000000")]
                act = [m for m in actual[name] if m != (143, 34, "30000000")]
                self.assertEqual(exp, act)

    def test_etm_hardware_and_power(self):
        stock, expected = capture_etm_hw_and_power(None, "stock_etm_t6")
        ours, actual = capture_etm_hw_and_power(str(tuner.HMI), "ours_etm_t6", tuner.tuner_language(stock))
        for name in ("etm_hardware_main", "etm_hw_microphone",
                     "etm_power_manage", "etm_power_speller", "etm_power_speller_cancel",
                     "etm_hmi_look_feel", "etm_touchscreen_test", "back_to_hmi_look_feel"):
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                ratio = match / count
                print(f"{name}: {ratio:.3%}")
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
        for name in ("etm_hardware_main", "etm_hw_microphone", "etm_power_manage", "etm_power_speller_cancel"):
            with self.subTest(tx=name):
                self.assertEqual(expected[name], actual[name])

    def test_etm_bt_car_and_media(self):
        stock, expected = capture_etm_bt_car_and_media(None, "stock_etm_t7")
        ours, actual = capture_etm_bt_car_and_media(str(tuner.HMI), "ours_etm_t7", tuner.tuner_language(stock))
        for name in ("etm_media_monitor", "etm_media_file_info",
                     "etm_car_main", "etm_tel_main",
                     "etm_bt_main", "etm_bt_error_log",
                     "etm_bt_devices", "etm_bt_device_info"):
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                ratio = match / count
                print(f"{name}: {ratio:.3%}")
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
        for name in ("etm_bt_main", "etm_bt_error_log", "etm_bt_devices"):
            with self.subTest(tx=name):
                self.assertEqual(expected[name], actual[name])

    def test_etm_projection_diagnostics(self):
        stock = capture_etm_projection_diagnostics(None, "stock_etm_t8")
        ours = capture_etm_projection_diagnostics(str(tuner.HMI), "ours_etm_t8", tuner.tuner_language(stock))
        for name in ("etm_mirrorlink_main", "etm_carplay", "etm_androidauto_main",
                     "etm_devices_pref", "back_from_devices_pref", "back_from_aa",
                     "back_to_etm_main"):
            with self.subTest(step=name):
                match, count, _ = parity.compare(stock[name], ours[name], parity.build_mask([]))
                ratio = match / count
                print(f"{name}: {ratio:.3%}")
                self.assertGreaterEqual(ratio, parity.MIN_MATCH)
