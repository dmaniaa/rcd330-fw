#!/usr/bin/env python3
"""QEMU tuner tests for the recreated opt/hmi (Phase 3a).

test_vmf_trace_boot boots the stock hmi, then build/hmi/hmi, each with the
VIP tuner trace (TUNER_TRACE 1, Emulator Plan 3 Task 5) switched on before
wait_hmi_ready(). Both boots must send the same ordered tuner commands
(`EVT TUNERCMD` payloads, the IPCL 05:01 bytes after vgw strips the
`8f 22 00 n` header; see normalise_pair for the one timing difference
allowed), and both must log the seek-mode reply that
VAMFMProxy::RecieveVmfMsg (0x000ae28c, item 0x43) stores with the same value.

Slow (two boots, ~4 min each): skipped unless RCD330_QEMU_TESTS=1. On a
failure the serial logs, traces, frames and diff PNGs are left in
build/hmi/tuner/.
"""
import functools
import json
import os
import pathlib
import re
import sys
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/tests"))
sys.path.insert(0, str(ROOT / "src/hmi/tools"))
from hmi_qemu import Rcd330Qemu  # noqa: E402
import test_hmi_parity as parity  # noqa: E402
import gen_igdt_tables  # noqa: E402

HMI = ROOT / "build/hmi/hmi"
OUT_DIR = ROOT / "build/hmi/tuner"
# The boot trace is complete once WS_RUNNING_CMD, the BOOT_QUERY after it
# and the seek-mode reply log are in.
BOOT_TRACE_TIMEOUT_S = 90
# ... and no further command for this long (late repeats must be counted).
QUIET_S = 3
SEEK_MODE_RE = re.compile(r"VAMFMProxy::RecieveVmfMsg: m_uSeekModeType=(\d+)")
# OnGetCurrentInfoOpera + OnGetTunerListOpera + OnGetSeekmodeOpera: main()
# sends it, and so does every PA_OUT_MODE_CHG RUN that shows the main page
# with the tuner as source (VPowerProxy 0x0005c340).
BOOT_QUERY = [bytes.fromhex("3d000000"), bytes.fromhex("3b000000"), bytes.fromhex("4e000000")]
# VAMFMProxy 0x000af298, sent by VPowerProxy on WS_RUNNING.
WS_RUNNING_CMD = bytes.fromhex("4f000000")


SCREEN_TUNER = 0xf9
SCREEN_SETUP = 0xfa
SCREEN_DELETE_PRESET = 0xf8
SCREEN_STORE_PRESET = 0xfd
SCREEN_AUTOSTORE = 0xdd

# Touch tags on screen 0xf9: the leaf of each control's touch path. The
# controls are created in VTunerMainPageImpl_ (0x0012411c); per tag, the
# control tag it belongs to, the creator and, where the control tag is a
# literal, its literal-pool VA in 0x0012411c, then the slot.
TAG_PREV = 0x40102dc1       # CreateButton 0x0011dce0 (0x40102dc0, no literal) -> OnTuneClicked idx 0 (SeekDn)
TAG_NEXT = 0x40102dcd       # CreateSelectButton 0x40102dcc (literal 0x00125340) -> OnTuneClicked idx 1 (SeekUp)
TAG_TUNE_DOWN = 0x40102de5  # CreateButton 0x0011dce0 (0x40102de4, literal 0x00125334) -> idx 2 (ManualSeekDn)
TAG_TUNE_UP = 0x40102de7    # CreateButton 0x0011dce0 (0x40102de6, no literal) -> idx 3 (ManualSeekUp)
TAG_BAND = 0x40102ddb       # CreateSelectButton 0x40102dda (literal 0x00125258) -> 0x00121008
TAG_SETUP = 0x40102de1      # CreateButton 0x40102de0 (0x0012411c) -> OnControlBarSetupClicked (PushPage 0xfa)
TAG_PUSHUP_FM = 0x40102dee  # push-up row CreateButton 0x40102ded (literal 0x001252a8) -> 0x001217cc
TAG_PUSHUP_AM = 0x40102df1  # push-up row CreateButton 0x40102df0 (literal 0x001252ac) -> 0x00121714
# Bank 1 buttons 1..5 of the presets bar (CreateTunerPresetsBar 0x40102d9c,
# literal 0x00125378): SigPresetClicked / SigPresetLongPress -> 0x00120e24 /
# 0x00120f68.
TAG_PRESET = {n: 0x40102d9e + n - 1 for n in range(1, 6)}


@functools.lru_cache(maxsize=None)
def touch_rects(screen_id):
    """{touch tag: clip rect (x, y, w, h)} for the leaves of screen_id's
    touch paths in the stock 5624 hmi, as gen_igdt_tables reads them
    (load_scene_graph touch paths, SceneWalker.group_clip_rect)."""
    elf = gen_igdt_tables.open_stock_hmi(str(gen_igdt_tables.DEFAULT_HMI))
    graph = gen_igdt_tables.load_scene_graph(elf)
    walker = gen_igdt_tables.SceneWalker(elf)
    nodes = graph["nodes"]
    screen = graph["screens"][screen_id]
    rects = {}
    for k in range(screen["touch_first"], screen["touch_first"] + screen["touch_count"]):
        first, count = graph["touch_paths"][k]
        steps = graph["touch_steps"][first:first + count]
        node = screen["root_first"] + steps[0]
        for step in steps[1:]:
            _, child_count, _, child_first = nodes[node]
            if step >= child_count:
                break
            node = child_first + step
        eidx, _, tag, _ = nodes[node]
        if (tag >> 24) & 0xf == gen_igdt_tables.KIND_GROUP:
            rects[tag] = walker.group_clip_rect(eidx, tag)
    return rects


def touch_center(screen_id, tag):
    """Centre (x, y) of tag's touch area on screen_id; AssertionError when
    tag is not a touch-path leaf of that screen or its area is off screen."""
    rects = touch_rects(screen_id)
    if tag not in rects:
        raise AssertionError(f"tag {tag:#010x} is not on a touch path of screen {screen_id:#04x}")
    x, y, w, h = rects[tag]
    if w <= 0 or h <= 0 or x < 0 or y < 0 or x + w > parity.W or y + h > parity.H:
        raise AssertionError(f"tag {tag:#010x} on screen {screen_id:#04x}: touch area {rects[tag]} off screen")
    return x + w // 2, y + h // 2


def tap_tag(tag):
    return lambda q: q.tap(*touch_center(SCREEN_TUNER, tag))


# Language of a tuner-page run from its first frame: the ink width of the
# control bar's "Station list" label (x 134..252, y 404..428). Measured:
# en_US 101 px, zh_CN 82 px.
TUNER_LANG_BOX = (134, 252, 404, 428)
TUNER_LANG_EN_MIN_WIDTH = 90


def tuner_language(frames):
    """"en_US", "zh_CN" or "unknown" for a tuner run ({step: frame})."""
    f = frames[next(iter(frames))]
    x0, x1, y0, y1 = TUNER_LANG_BOX
    xs = [x for y in range(y0, y1) for x in range(x0, x1)
          if min(f[(y * parity.W + x) * 3:(y * parity.W + x) * 3 + 3]) > parity.LANG_PROBE_INK]
    if not xs:
        return "unknown"
    return "en_US" if max(xs) - min(xs) > TUNER_LANG_EN_MIN_WIDTH else "zh_CN"


# Preset label row (the "Empty" / frequency line) of bank 1, y 290..315.
PRESET_LABEL_ROWS = (290, 315)


def preset_labels_drawn(frame):
    """True when all five preset buttons have label ink (the 0x3f preset
    matrix was drawn)."""
    y0, y1 = PRESET_LABEL_ROWS
    for n in range(1, 6):
        cx, _ = touch_center(SCREEN_TUNER, TAG_PRESET[n])
        if not any(min(frame[(y * parity.W + x) * 3:(y * parity.W + x) * 3 + 3]) > parity.LANG_PROBE_INK
                   for y in range(y0, y1) for x in range(cx - 60, cx + 60)):
            return False
    return True


# STOCK-QUIRK (emulation timing): pwr_agent's VIP startup handshake also
# carries the tuner status, presets (0x3f) and station list, sent twice
# before the hmi's first tuner command. VAMFMProxy stores them in
# VTunerData only if the hmi has already registered its VMF groups
# (VBaseProxy::RegisterVmfGroup 0x0005fdd4): stock (slower to load) never
# does in QEMU, so its boot page has blank preset labels; the faster
# recreated hmi always does and draws "Empty". Both are stock behaviour for
# their timing. The scenario therefore re-sends the VIP tuner state for
# the unchanged station (VIP host command TUNER: status + presets +
# station list, as after a re-tune) before the first compared frame, so both start
# from the same tuner input.
TUNER_RESYNC = "TUNER 9580"


def tuner_resync(q):
    reply = q.vip(TUNER_RESYNC)
    if reply != "OK TUNER":
        raise AssertionError(f"{TUNER_RESYNC}: {reply!r}")


def seek_app_radio(q):
    """Review Focus 2: a seek, then APP (AppNoConn) and RADIO back."""
    q.tap(*touch_center(SCREEN_TUNER, TAG_NEXT))
    time.sleep(1)
    q.press("APP")
    time.sleep(parity.SETTLE_S)
    q.press("RADIO")


def tune_up_down(q):
    """With the tune bar shown (knob_up_3), tune up then tune down:
    OnTunePress + OnTuneClicked idx 3 / idx 2 (ManualSeekUp / Dn)."""
    q.tap(*touch_center(SCREEN_TUNER, TAG_TUNE_UP))
    time.sleep(1)
    q.tap(*touch_center(SCREEN_TUNER, TAG_TUNE_DOWN))


def band_am(q):
    q.tap(*touch_center(SCREEN_TUNER, TAG_BAND))
    time.sleep(1)
    q.tap(*touch_center(SCREEN_TUNER, TAG_PUSHUP_AM))


def presets_drag(q):
    """Carry 5: a drag on the presets bar from preset 5 to preset 1
    (VElasticCtrl / VSwitcherCtrl snap, SigBankIndexChanged -> 0x00120d50
    OnBankIndexChanged)."""
    x0, y0 = touch_center(SCREEN_TUNER, TAG_PRESET[5])
    x1, y1 = touch_center(SCREEN_TUNER, TAG_PRESET[1])
    q.drag(x0, y0, x1, y1, steps=12)


# The first step grabs the boot page as first painted, before
# tuner_resync. Its frames differ by the startup handshake race above
# (stock: blank preset labels), so it is not in the per-step parity gate.
# Review Focus 3 (the boot-time 0x3d / 0x3f drawn at first paint) is
# checked for ours only: preset_labels_drawn on ours' first-paint frame.
FIRST_PAINT_STEP = "first_paint"

SCENARIO_MAIN = [
    (FIRST_PAINT_STEP, None),
    ("boot", tuner_resync),                                 # boot page is 0xf9
    ("radio", lambda q: q.press("RADIO")),                  # ChangeTunerBand -> AM
    ("knob_up_3", lambda q: q.knob(3)),                     # RREUpHandler: bar, then one step
    ("tune_up_down", tune_up_down),                         # OnTuneClicked idx 3, idx 2
    ("seek_up", tap_tag(TAG_NEXT)),                         # OnTuneClicked idx 1
    ("seek_down", tap_tag(TAG_PREV)),                       # OnTuneClicked idx 0
    ("preset_2_recall", tap_tag(TAG_PRESET[2])),            # OnPresetClicked -> PrestCall
    ("preset_4_store_long",                                 # OnPresetLongPress
     lambda q: q.touch(*touch_center(SCREEN_TUNER, TAG_PRESET[4]), hold_s=2.5)),
    ("band_pushup", tap_tag(TAG_BAND)),                     # OnControlBarBandClicked: shows
    ("band_pushup_close", tap_tag(TAG_BAND)),               # ... and hides the push-up
    ("presets_drag", presets_drag),                         # AM1 -> AM2 (34 0e)
    ("seek_then_app_then_radio", seek_app_radio),
]

# The QEMU VIP model sends the band-changed record (0x3e) in the 14-byte
# status form; the real VIP sends [0x3e, 1 = FM | 2 = AM] (vipImage
# 0x000320dc). VControlTask 0x0003098c then reads the frequency's low byte
# as the band and asks for the AM source again. Whether stock's audio
# queue has already committed FM by then is a race (stock either stays on
# AM or shows FM); ours commits at once (VAudioProxy::InsertAudioMode
# DEVIATION) and always stays on AM. With the 2-byte record (injected with
# VIP host command RAW 05 00 3e 01) both hmis show FM and band_am sends
# 3302ff00. So the FM / AM push-up steps run in their own test, skipped
# while the model has the 14-byte form (vip_model_band_changed_ok).
SCENARIO_BAND = SCENARIO_MAIN[:[n for n, _ in SCENARIO_MAIN].index("band_pushup_close")] + [
    ("band_fm", tap_tag(TAG_PUSHUP_FM)),                    # OnPushUpFMClicked
    ("band_am", band_am),                                   # OnPushUpAMClicked
    ("presets_drag", presets_drag),                         # AM1 -> AM2 (34 0e)
]
SCREEN_STATION_LIST = 0xfb
SCREEN_STATION_UPDATE = 0xfc
# The control bar's "Station list" button on 0xf9 (CreateButton 0x40102ddc
# in 0x0012411c) -> OnControlBarStationListClicked 0x00121164 -> PushPage
# 0xfb (ShowPage 251).
TAG_STATION_LIST = 0x40102ddd
# Buttons / rows on 0xfb (0x0016f310):
TAG_LIST_BACK = 0x40102fc0
TAG_LIST_UPDATE = 0x40102fc7
TAG_LIST_ROW1 = 0x40102e1e
TAG_LIST_ROW3 = 0x40102e4c
TAG_LIST_ROW4 = 0x40102e63


def list_drag(q):
    """Drag-scroll on the station list (0xfb) from row 4 up toward row 1."""
    x0, y0 = touch_center(SCREEN_STATION_LIST, TAG_LIST_ROW4)
    x1, y1 = touch_center(SCREEN_STATION_LIST, TAG_LIST_ROW1)
    q.drag(x0, y0, x1, y1, steps=12)


def _parse_station_list_0x40(events):
    """Extract [(freq, ps_hex), ...] from the last chunk-1 0x40 RX packet."""
    stations = []
    for kind, p in events:
        if kind == "RX" and len(p) >= 14 and p[0] == 0x40 and p[13] == 1:
            count = min(p[3], 35)
            parsed = []
            for i in range(count):
                off = 2 + (i + 1) * 12
                if off + 12 > len(p):
                    break
                freq = p[off] | (p[off + 1] << 8)
                ps_raw = p[off + 3:off + 12]
                parsed.append([freq, ps_raw.hex()])
            stations = parsed
    return stations


def list_update(q):
    """Tap Update on 0xfb: opens 0xfc (ShowPage 252), sends 39 00 00, captures
    the 0xfc loading frame, then waits for the VIP's terminating 0x40
    (chunk == 2 at byte 13) so both stock and ours have closed 0xfc before the
    list frame is dumped and the next step runs."""
    since = q.mark()
    ev_mark = len(q.tuner_events())
    q.tap(*touch_center(SCREEN_STATION_LIST, TAG_LIST_UPDATE))
    q.wait_serial(r"VPageManager::ShowPage 252\b", parity.STEP_TIMEOUT_S, since=since)
    time.sleep(0.3)
    side = "ours" if q.hmi else "stock"
    q.screendump(OUT_DIR / f"{side}_list_update_0xfc.ppm")
    deadline = time.monotonic() + 25.0
    while time.monotonic() < deadline:
        evs = q.tuner_events(ev_mark)
        for kind, p in evs:
            if kind == "RX" and len(p) >= 14 and p[0] == 0x40 and p[13] == 2:
                stations = _parse_station_list_0x40(evs)
                (OUT_DIR / f"{side}_list_update_0x40.json").write_text(json.dumps(stations))
                return
        time.sleep(0.2)
    raise AssertionError("VIP did not finish 0x39 station-list update (no 0x40 chunk 2 within 25s)")


# Task 7: the station list (0xfb) and station update (0xfc) pages on FM
# (where the RH850 virtual tuner populates 6 FM stations).
SCENARIO_LIST = [
    (FIRST_PAINT_STEP, None),
    ("boot", tuner_resync),
    ("open_list", tap_tag(TAG_STATION_LIST)),               # 3c 01 (FM list query), ShowPage 251
    ("list_update", list_update),                           # 39 00 (update), ShowPage 252 -> 0x40 -> back to 0xfb
    ("list_knob_down", lambda q: q.knob(2)),                # RREUpHandler: move cursor down on 0xfb
    ("list_drag", list_drag),                               # drag-scroll by touch on 0xfb
    ("list_select_3", lambda q: q.tap(*touch_center(SCREEN_STATION_LIST, TAG_LIST_ROW3))),  # 4c 03
    ("list_back", lambda q: q.tap(*touch_center(SCREEN_STATION_LIST, TAG_LIST_BACK))),      # 3a
]
# Task 8: tuner setup (0xfa) touch tags (VTunerSetupPage 0x00176064).
TAG_SETUP_BACK = 0x0010001d
TAG_SETUP_SCAN = 0x40102df7
TAG_SETUP_SOUND = 0x40102df9
TAG_SETUP_ARROW = 0x40102dfb
TAG_SETUP_DELETE_PRESETS = 0x40102e03
TAG_SETUP_DD_PRESET_LIST = 0x40102e12
TAG_SETUP_DD_STATION_LIST = 0x40102e16


def setup_select_preset_list(q):
    """Tap row 0 ('Preset list') of the open seek-mode dropdown on 0xfa.
    When seek mode starts at Station list (row 1), ShowDropDown(true, 2, true)
    scrolls the 2-row dropdown down by 68 px so row 0 lands at y + 68."""
    x, y = touch_center(SCREEN_SETUP, TAG_SETUP_DD_PRESET_LIST)
    q.tap(x, y + 68)


SCENARIO_SETUP = [
    (FIRST_PAINT_STEP, None),
    ("boot", tuner_resync),
    ("open_setup", tap_tag(TAG_SETUP)),                                             # ShowPage 250 (0xfa)
    ("setup_dropdown", lambda q: q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_ARROW))),
    ("setup_seek_preset", setup_select_preset_list),                                # 48 01 00 + 4e 00 00
    ("setup_scan", lambda q: q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_SCAN))),   # 40 00 00 -> returns to 0xf9
    ("scan_stop", lambda q: q.press("TUNE_OK")),                                    # 40 04 00 on 0xf9
    ("reopen_setup", tap_tag(TAG_SETUP)),                                           # ShowPage 250 (0xfa)
    ("setup_back", lambda q: q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_BACK))),   # RemovePage 0xfa -> 0xf9
    ("reopen_for_sound", tap_tag(TAG_SETUP)),                                       # ShowPage 250 (0xfa)
    ("setup_sound", lambda q: q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_SOUND))), # ShowPage 230 (0xe6, trace-only)
]

# Task 9: preset pages — Store (0xfd), Delete (0xf8), Auto-Store (0xdd).
TAG_STORE_SLOT1 = 0x40102fde
TAG_STORE_BACK = 0x40103001
TAG_DEL_SLOT1 = 0x40102d5f
TAG_DEL_ALL = 0x40102d88
TAG_DEL_BACK = 0x40102d81
TAG_DEL_CONFIRM_DELETE = 0x40102d96
TAG_DEL_CONFIRM_CANCEL = 0x40102d90
TAG_AUTOSTORE_CANCEL = 0x40102585


def _wait_tuner_rx(q, ev_mark, pred, timeout, label):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        evs = q.tuner_events(ev_mark)
        for kind, p in evs:
            if kind == "RX" and pred(p):
                return evs
        time.sleep(0.15)
    raise AssertionError(f"VIP did not send expected RX for {label} within {timeout}s")


def presets_open_store(q):
    """Long-press row 1 on the station list (0xfb) to push Store Preset (0xfd)."""
    since = q.mark()
    q.touch(*touch_center(SCREEN_STATION_LIST, TAG_LIST_ROW1), hold_s=3.0)
    q.wait_serial(r"VPageManager::ShowPage 253\b", parity.STEP_TIMEOUT_S, since=since)


def presets_store_slot1(q):
    """Store the selected station into slot 1 on 0xfd, wait for 0x3f, then return to 0xf9."""
    ev_mark = len(q.tuner_events())
    q.tap(*touch_center(SCREEN_STORE_PRESET, TAG_STORE_SLOT1))
    _wait_tuner_rx(q, ev_mark, lambda p: len(p) >= 1 and p[0] == 0x3f, 10.0, "store_slot1 0x3f")
    time.sleep(0.3)
    q.tap(*touch_center(SCREEN_STATION_LIST, TAG_LIST_BACK))


def presets_open_delete(q):
    """From 0xf9, open Setup (0xfa) -> Delete Presets (0xf8)."""
    since = q.mark()
    q.tap(*touch_center(SCREEN_TUNER, TAG_SETUP))
    q.wait_serial(r"VPageManager::ShowPage 250\b", parity.STEP_TIMEOUT_S, since=since)
    time.sleep(0.3)
    since = q.mark()
    q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_DELETE_PRESETS))
    q.wait_serial(r"VPageManager::ShowPage 248\b", parity.STEP_TIMEOUT_S, since=since)


def presets_confirm_delete(q):
    """Tap Delete on the 0xf8 confirmation popup and wait for the updated 0x3f preset matrix."""
    ev_mark = len(q.tuner_events())
    q.tap(*touch_center(SCREEN_DELETE_PRESET, TAG_DEL_CONFIRM_DELETE))
    _wait_tuner_rx(q, ev_mark, lambda p: len(p) >= 1 and p[0] == 0x3f, 10.0, "delete 0x3f")


def presets_delete_back_to_main(q):
    """Leave Delete Presets (0xf8) and Setup (0xfa) back to Tuner Main (0xf9)."""
    q.tap(*touch_center(SCREEN_DELETE_PRESET, TAG_DEL_BACK))
    time.sleep(0.4)
    q.tap(*touch_center(SCREEN_SETUP, TAG_SETUP_BACK))


def presets_autostore_run(q):
    """Hold RADIO until Auto-Store (0xdd / ShowPage 221) opens, capture the 0xdd
    popup frame, then wait for VIP auto-store completion (0x3d returns to state 1)."""
    since = q.mark()
    ev_mark = len(q.tuner_events())
    q.vip("BTN RADIO 1")
    try:
        q.wait_serial(r"VPageManager::ShowPage 221\b", 20.0, since=since)
    finally:
        q.vip("BTN RADIO 0")
    time.sleep(0.35)
    side = "ours" if q.hmi else "stock"
    q.screendump(OUT_DIR / f"{side}_presets_autostore_0xdd.ppm")
    # Wait for VIP to leave auto-store state (0x0c/0x0d -> 1 in event order).
    deadline = time.monotonic() + 35.0
    while time.monotonic() < deadline:
        saw_autostore = False
        for kind, p in q.tuner_events(ev_mark):
            if kind == "RX" and len(p) >= 14 and p[0] == 0x3d:
                if p[13] in (0x0c, 0x0d):
                    saw_autostore = True
                elif saw_autostore and p[13] == 1:
                    time.sleep(0.5)
                    return
        time.sleep(0.2)
    raise AssertionError("VIP did not finish InitAutoStore (0x3d state 0x0c/0x0d -> 1 within 35s)")


def presets_autostore_cancel(q):
    """Hold RADIO until Auto-Store (0xdd / ShowPage 221) opens, then tap Cancel
    to send OnInitAutoStoreCancelOpera (3f 02 00) and close 0xdd."""
    since = q.mark()
    q.vip("BTN RADIO 1")
    try:
        q.wait_serial(r"VPageManager::ShowPage 221\b", 20.0, since=since)
    finally:
        q.vip("BTN RADIO 0")
    time.sleep(0.35)
    q.tap(*touch_center(SCREEN_AUTOSTORE, TAG_AUTOSTORE_CANCEL))
    time.sleep(0.8)


SCENARIO_PRESETS = [
    (FIRST_PAINT_STEP, None),
    ("boot", tuner_resync),
    ("open_list", tap_tag(TAG_STATION_LIST)),
    ("list_update", list_update),
    ("open_store", presets_open_store),                                                   # 0xfd frame
    ("store_slot1", presets_store_slot1),                                                 # 35 00 + 34 01 -> 0xf9
    ("open_delete", presets_open_delete),                                                 # 0xf8 frame (slot 1 set)
    ("del_confirm_one", lambda q: q.tap(*touch_center(SCREEN_DELETE_PRESET, TAG_DEL_SLOT1))),
    ("del_slot1", presets_confirm_delete),                                                # 4a 00 -> 0x3f
    ("main_slot1_empty", presets_delete_back_to_main),                                    # 0xf9 slot 1 empty
    ("recall_empty_slot1", tap_tag(TAG_PRESET[1])),                                       # Review Focus 5
    ("autostore_run", presets_autostore_run),                                             # 3f 00 -> 0xdd -> 0xf9 (6 presets)
    ("open_delete_all", presets_open_delete),                                             # 0xf8 (6 presets, All enabled)
    ("del_confirm_all", lambda q: q.tap(*touch_center(SCREEN_DELETE_PRESET, TAG_DEL_ALL))),
    ("del_all", presets_confirm_delete),                                                  # 49 00 -> 0x3f
    ("main_all_empty", presets_delete_back_to_main),                                      # 0xf9 all empty
    ("autostore_cancel", presets_autostore_cancel),                                       # 3f 00 -> Cancel 3f 02 -> 0xf9
]
VIP_MODEL_SRC = ROOT / "qemu/hw/misc/rcd330_vip.c"


def vip_model_band_changed_ok():
    """False while the QEMU VIP model builds 0x3e from the status record."""
    return "vip_init_tuner_status_buf(s, 0x3e," not in VIP_MODEL_SRC.read_text()


def boot_queries(cmds):
    """Number of back-to-back BOOT_QUERY triples that open cmds."""
    n = len(BOOT_QUERY)
    k = 0
    while cmds[k * n:(k + 1) * n] == BOOT_QUERY:
        k += 1
    return k


def normalise_pair(stock, ours):
    """(stock, ours) with the one allowed timing difference removed.

    Stock gets pwr_agent's WS_IDLE -> WS_RUNNING cycle before its first RUN
    shows the boot page; the faster recreated hmi can get a RUN first, show
    the page and query once more before the cycle (docs/hmi-internals.md,
    "Wake-state cycle"). So before WS_RUNNING_CMD ours may send at most one
    BOOT_QUERY more than stock; that extra one is dropped and everything else
    must then be equal. Raises AssertionError for any other difference in the
    count."""
    def split(cmds):
        k = cmds.index(WS_RUNNING_CMD) if WS_RUNNING_CMD in cmds else len(cmds)
        return cmds[:k], cmds[k:]
    stock_pre, stock_post = split(stock)
    ours_pre, ours_post = split(ours)
    s, o = boot_queries(stock_pre), boot_queries(ours_pre)
    if not s <= o <= s + 1:
        raise AssertionError(f"BOOT_QUERY before 4f: stock sent {s}, ours {o} (ours may send stock's or one more)")
    if o == s + 1:
        ours_pre = ours_pre[len(BOOT_QUERY):]
    return stock_pre + stock_post, ours_pre + ours_post


def wait_quiet(qemu, timeout=BOOT_TRACE_TIMEOUT_S):
    """Commands so far once no new one came for QUIET_S."""
    deadline = time.monotonic() + timeout
    seen, quiet_since = -1, time.monotonic()
    while True:
        cmds = [p for kind, p in qemu.tuner_events() if kind == "CMD"]
        if len(cmds) != seen:
            seen, quiet_since = len(cmds), time.monotonic()
        if time.monotonic() - quiet_since >= QUIET_S:
            return cmds
        if time.monotonic() > deadline:
            raise AssertionError(f"tuner commands never settled: {[c.hex() for c in cmds]}")
        time.sleep(0.5)


def boot_trace(hmi, steps=()):
    """Boots one hmi with the tuner trace on; returns (commands, serial text,
    {step: commands}). The boot is complete once WS_RUNNING_CMD and the
    BOOT_QUERY after it were sent, every seek-mode query (4e) has its
    m_uSeekModeType reply log, and no new command came for QUIET_S. Then
    each (name, action) step runs and gets the commands until the next
    QUIET_S pause."""
    with Rcd330Qemu(hmi=hmi) as qemu:
        cmds, serial = _boot(qemu)
        per_step = {}
        for name, action in steps:
            mark = len(cmds)
            action(qemu)
            cmds = wait_quiet(qemu)
            per_step[name] = cmds[mark:]
        return cmds, qemu.serial_text(), per_step


def _boot(qemu):
    """Waits for the complete boot trace; returns (commands, serial text)."""
    seek_query = BOOT_QUERY[-1]
    qemu.tuner_trace(True)
    qemu.wait_hmi_ready()
    deadline = time.monotonic() + BOOT_TRACE_TIMEOUT_S
    seen, quiet_since = -1, time.monotonic()
    while True:
        cmds = [p for kind, p in qemu.tuner_events() if kind == "CMD"]
        serial = qemu.serial_text()
        if len(cmds) != seen:
            seen, quiet_since = len(cmds), time.monotonic()
        done = False
        if WS_RUNNING_CMD in cmds:
            k = cmds.index(WS_RUNNING_CMD)
            done = (cmds[k + 1:k + 1 + len(BOOT_QUERY)] == BOOT_QUERY
                    and len(SEEK_MODE_RE.findall(serial)) >= cmds.count(seek_query))
        if done and time.monotonic() - quiet_since >= QUIET_S:
            return cmds, serial
        if time.monotonic() > deadline:
            raise AssertionError(f"boot trace incomplete after {BOOT_TRACE_TIMEOUT_S}s: "
                                 f"{[c.hex() for c in cmds]}, "
                                 f"{len(SEEK_MODE_RE.findall(serial))} seek-mode replies")
        time.sleep(0.5)


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1 to run QEMU tuner tests")
class HmiTunerTest(unittest.TestCase):
    def save(self, name, cmds, serial):
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        (OUT_DIR / f"{name}_serial.txt").write_text(serial)
        (OUT_DIR / f"{name}_tunercmd.txt").write_text("".join(c.hex() + "\n" for c in cmds))

    def test_vmf_trace_boot(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        stock_cmds, stock_serial, _ = boot_trace(None)
        ours_cmds, ours_serial, _ = boot_trace(str(HMI))
        self.save("stock", stock_cmds, stock_serial)
        self.save("ours", ours_cmds, ours_serial)

        self.assertTrue(stock_cmds, "stock sent no tuner command during boot")
        stock_norm, ours_norm = normalise_pair(stock_cmds, ours_cmds)
        self.assertEqual([c.hex() for c in ours_norm], [c.hex() for c in stock_norm],
                         "boot tuner command traces differ (see build/hmi/tuner/)")
        self.assertIn(WS_RUNNING_CMD, stock_cmds)

        stock_modes = SEEK_MODE_RE.findall(stock_serial)
        ours_modes = SEEK_MODE_RE.findall(ours_serial)
        self.assertTrue(stock_modes, "stock logged no m_uSeekModeType")
        self.assertTrue(ours_modes, "ours logged no m_uSeekModeType")
        self.assertEqual(ours_modes[-1], stock_modes[-1])

    def check_scenario(self, scenario, label, mask_fn=None, skip_frame_steps=()):
        """scenario on stock and ours: every step's full frame but
        FIRST_PAINT_STEP's (and any explicitly named trace-only steps in
        skip_frame_steps) scores >= MIN_MATCH (+-4, unmasked unless mask_fn
        returns per-step rects for live VIP input variance), ours' first paint
        has preset labels, and the whole EVT TUNERCMD lists are equal (the boot
        slice normalised as in test_vmf_trace_boot).
        boot_pair re-boots a side that caught the VIP startup handshake
        (test_hmi_parity, "Boot order")."""
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        frames, (stock_trace, ours_trace) = parity.boot_pair(scenario, tuner_language, OUT_DIR)
        for side, trace in (("stock", stock_trace), ("ours", ours_trace)):
            (OUT_DIR / f"{side}_{label}_tunercmd.txt").write_text("".join(f"{n} {c.hex()}\n" for n, c in trace))
        step_masks = mask_fn() if mask_fn is not None else {}
        scores = {}
        for name, _ in scenario:
            stock, ours = frames[name]
            rects = step_masks.get(name, [])
            match, count, diff = parity.compare(stock, ours, parity.build_mask(rects))
            scores[name] = match / count
            parity.write_png(OUT_DIR / f"diff_{label}_{name}.png", parity.W, parity.H, bytes(diff))
        table = "\n".join(f"  {n}: {v:.4%}" + (" (trace-only)" if n in skip_frame_steps else "")
                          for n, v in scores.items())
        print("\n" + table)
        self.assertTrue(preset_labels_drawn(frames[FIRST_PAINT_STEP][1]),
                        "ours' first paint has no preset labels: the boot-time 0x3f was not drawn")
        for name, score in scores.items():
            if name == FIRST_PAINT_STEP or name in skip_frame_steps:
                continue
            self.assertGreaterEqual(score, parity.MIN_MATCH, f"step {name} below MIN_MATCH:\n{table}")
        stock_cmds = [c for _, c in stock_trace]
        ours_cmds = [c for _, c in ours_trace]
        stock_norm, ours_norm = normalise_pair(stock_cmds, ours_cmds)
        self.assertEqual([c.hex() for c in ours_norm], [c.hex() for c in stock_norm],
                         "scenario tuner command traces differ:\n"
                         f"stock {[(n, c.hex()) for n, c in stock_trace]}\n"
                         f"ours  {[(n, c.hex()) for n, c in ours_trace]}")
        return stock_trace, ours_trace

    def test_main_page_frames_and_trace(self):
        self.check_scenario(SCENARIO_MAIN, "main")

    def test_station_list_frames_and_trace(self):
        """The station list (0xfb) and station update (0xfc) pages (SCENARIO_LIST)."""
        def _rds_ps_masks():
            stock_st = json.loads((OUT_DIR / "stock_list_update_0x40.json").read_text())
            ours_st = json.loads((OUT_DIR / "ours_list_update_0x40.json").read_text())
            self.assertEqual([f for f, _ in ours_st], [f for f, _ in stock_st],
                             f"0x40 scanned frequencies differ: stock={stock_st} ours={ours_st}")
            # Live RH850 0x39 scan occasionally decodes different RDS PS bytes
            # for a station between independent QEMU boots (e.g. "SW.8" vs
            # "SWR3"); mask ONLY the left PS text box of rows whose 0x40 input
            # actually differed, leaving frequencies, icons, dividers, focus
            # bar, and matching rows 100% unmasked.
            rects = []
            diff_rows = []
            for i, ((_, s_ps), (_, o_ps)) in enumerate(zip(stock_st[:6], ours_st[:6])):
                if s_ps != o_ps:
                    rects.append((44, 68 + i * 68, 460, 130 + i * 68))
                    diff_rows.append(i)
            if diff_rows:
                print(f"  0x40 live RDS PS differed on rows {diff_rows}; masking only their PS text boxes")
            return {step: rects for step in ("list_update", "list_knob_down", "list_drag", "list_select_3")}

        self.check_scenario(SCENARIO_LIST, "list", mask_fn=_rds_ps_masks)
        # Also verify the 0xfc loading frame captured during list_update,
        # masking only the 60x60 animated VLoadingCtrl spinner at (82..142, 224..284).
        _, _, stock_0xfc = parity.read_ppm(OUT_DIR / "stock_list_update_0xfc.ppm")
        _, _, ours_0xfc = parity.read_ppm(OUT_DIR / "ours_list_update_0xfc.ppm")
        mask = parity.build_mask([(75, 215, 150, 290)])
        match, count, diff = parity.compare(stock_0xfc, ours_0xfc, mask)
        score = match / count
        parity.write_png(OUT_DIR / "diff_list_update_0xfc.png", parity.W, parity.H, bytes(diff))
        print(f"  list_update_0xfc (spinner masked): {score:.4%}")
        self.assertGreaterEqual(score, parity.MIN_MATCH, f"0xfc loading frame below MIN_MATCH: {score:.4%}")

    def test_setup_frames_and_trace(self):
        """The tuner setup page (0xfa, SCENARIO_SETUP).
        Step setup_sound opens Sound Setup (screen 0xe6 / 230), which is
        unimplemented until Phase 3d (TODO(phase3d)); that step compares the
        command trace and ShowPage 230 serial log only."""
        _, ours_trace = self.check_scenario(SCENARIO_SETUP, "setup", skip_frame_steps=("setup_sound",))
        ours_by_step = {}
        for step, cmd in ours_trace:
            ours_by_step.setdefault(step, []).append(cmd.hex())
        self.assertIn("48080000", ours_by_step.get("setup_seek_preset", []),
                      f"expected SetSeekmode PresetList (48 08 00 00) in {ours_by_step}")
        self.assertIn("40000000", ours_by_step.get("setup_scan", []),
                      f"expected Scan start (40 00 00 00) in {ours_by_step}")
        self.assertIn("40040000", ours_by_step.get("scan_stop", []),
                      f"expected Scan stop (40 04 00 00) in {ours_by_step}")
        stock_serial = (OUT_DIR / "stock_serial.txt").read_text()
        ours_serial = (OUT_DIR / "ours_serial.txt").read_text()
        self.assertIn("VPageManager::ShowPage 230", stock_serial)
        self.assertIn("VPageManager::ShowPage 230", ours_serial)
        self.assertEqual(ours_serial.count("Phase-3 page 230 not yet implemented"), 1)

    def test_presets_frames_and_trace(self):
        """Preset pages: Store (0xfd), Delete (0xf8), Auto-Store (0xdd), and empty-slot recall."""
        def _rds_ps_masks():
            stock_st = json.loads((OUT_DIR / "stock_list_update_0x40.json").read_text())
            ours_st = json.loads((OUT_DIR / "ours_list_update_0x40.json").read_text())
            self.assertEqual([f for f, _ in ours_st], [f for f, _ in stock_st],
                             f"0x40 scanned frequencies differ: stock={stock_st} ours={ours_st}")
            list_rects = []
            for i, ((_, s_ps), (_, o_ps)) in enumerate(zip(stock_st[:6], ours_st[:6])):
                if s_ps != o_ps:
                    list_rects.append((44, 68 + i * 68, 460, 130 + i * 68))
            masks = {"list_update": list_rects}
            # If row 0's live RDS PS differed between boots, mask only the 0xfd header title text.
            if stock_st and ours_st and stock_st[0][1] != ours_st[0][1]:
                masks["open_store"] = [(20, 0, 700, 62)]
            return masks

        _, ours_trace = self.check_scenario(SCENARIO_PRESETS, "presets", mask_fn=_rds_ps_masks)
        # Also verify the 0xdd Auto-Store popup frame captured during autostore_run (100% unmasked).
        _, _, stock_0xdd = parity.read_ppm(OUT_DIR / "stock_presets_autostore_0xdd.ppm")
        _, _, ours_0xdd = parity.read_ppm(OUT_DIR / "ours_presets_autostore_0xdd.ppm")
        match, count, diff = parity.compare(stock_0xdd, ours_0xdd, parity.build_mask([]))
        score = match / count
        parity.write_png(OUT_DIR / "diff_presets_autostore_0xdd.png", parity.W, parity.H, bytes(diff))
        print(f"  autostore_run_0xdd: {score:.4%}")
        self.assertGreaterEqual(score, parity.MIN_MATCH, f"0xdd auto-store popup below MIN_MATCH: {score:.4%}")

        ours_by_step = {}
        for step, cmd in ours_trace:
            ours_by_step.setdefault(step, []).append(cmd.hex())
        self.assertIn("3501ff00", ours_by_step.get("store_slot1", []), f"missing PrestSet(0): {ours_by_step}")
        self.assertIn("4a010000", ours_by_step.get("del_slot1", []), f"missing DeletePreset(0): {ours_by_step}")
        self.assertIn("3601ff00", ours_by_step.get("recall_empty_slot1", []),
                      f"missing empty-slot PrestCall(0): {ours_by_step}")
        self.assertIn("49000000", ours_by_step.get("del_all", []), f"missing DeletePresetAll: {ours_by_step}")
        self.assertIn("3f000000", ours_by_step.get("autostore_run", []), f"missing InitAutoStore: {ours_by_step}")
        self.assertIn("3f020000", ours_by_step.get("autostore_cancel", []),
                      f"missing InitAutoStoreCancel: {ours_by_step}")

    def test_band_switch_frames_and_trace(self):
        """The FM / AM push-up steps (SCENARIO_BAND)."""
        if not vip_model_band_changed_ok():
            self.skipTest("the QEMU VIP model sends 0x3e as the 14-byte status record, not "
                          "[0x3e, 1 | 2] (vipImage 0x000320dc); see SCENARIO_BAND")
        self.check_scenario(SCENARIO_BAND, "band")

    def test_radio_and_knob_trace(self):
        """RADIO and the tune knob on screen 0xf9 (IGDT key handler 0x00121884,
        RREUpHandler 0x0011e84c / RREDnHandler 0x0011e974, ChangeTunerBand
        0x0011e5c0) send stock's commands, step by step."""
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        steps = [
            ("radio_to_am", lambda q: q.press("RADIO")),        # 4e 3302ff00 4e
            ("knob_up_3", lambda q: q.knob(3)),                 # bar, then one step +2
            ("knob_down_2", lambda q: q.knob(-2)),              # bar shown: one step -2
            ("radio_hides_bar", lambda q: q.press("RADIO")),    # only hides the tune bar
            ("radio_to_fm", lambda q: q.press("RADIO")),
        ]
        stock_cmds, stock_serial, stock_steps = boot_trace(None, steps)
        ours_cmds, ours_serial, ours_steps = boot_trace(str(HMI), steps)
        self.save("stock_keys", stock_cmds, stock_serial)
        self.save("ours_keys", ours_cmds, ours_serial)
        table = "\n".join(f"  {name}: stock {[c.hex() for c in stock_steps[name]]} "
                          f"ours {[c.hex() for c in ours_steps[name]]}" for name, _ in steps)
        self.assertTrue(stock_steps["radio_to_am"], "stock sent nothing for RADIO:\n" + table)
        for name, _ in steps:
            self.assertEqual([c.hex() for c in ours_steps[name]], [c.hex() for c in stock_steps[name]],
                             f"step {name}: tuner commands differ (see build/hmi/tuner/):\n{table}")


def _label_frame(x0, width):
    """A black frame with one white bar in the "Station list" probe box."""
    frame = bytearray(parity.W * parity.H * 3)
    for y in range(TUNER_LANG_BOX[2] + 5, TUNER_LANG_BOX[2] + 15):
        for x in range(x0, x0 + width):
            frame[(y * parity.W + x) * 3:(y * parity.W + x) * 3 + 3] = b"\xff\xff\xff"
    return bytes(frame)


class TunerLanguageProbeTest(unittest.TestCase):
    """Fast: tuner_language on synthetic frames (no QEMU)."""

    def test_wide_label_is_en_us(self):
        self.assertEqual(tuner_language({"boot": _label_frame(141, 102)}), "en_US")

    def test_narrow_label_is_zh_cn(self):
        self.assertEqual(tuner_language({"boot": _label_frame(152, 83)}), "zh_CN")

    def test_empty_box_is_unknown(self):
        self.assertEqual(tuner_language({"boot": bytes(parity.W * parity.H * 3)}), "unknown")


@unittest.skipUnless(gen_igdt_tables.DEFAULT_HMI.is_file(), "needs extracted-fw/5624_vw/opt/hmi")
class TouchCenterTest(unittest.TestCase):
    """Fast: touch_center from the stock 0xf9 touch paths (no QEMU)."""

    def test_known_centres(self):
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_PREV), (51, 80))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_NEXT), (748, 80))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_TUNE_DOWN), (49, 438))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_TUNE_UP), (750, 438))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_BAND), (66, 438))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_PUSHUP_FM), (155, 305))
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_PUSHUP_AM), (155, 366))
        self.assertEqual([touch_center(SCREEN_TUNER, TAG_PRESET[n]) for n in range(1, 6)],
                         [(100 + 150 * (n - 1), 285) for n in range(1, 6)])

    def test_station_list_centres(self):
        self.assertEqual(touch_center(SCREEN_TUNER, TAG_STATION_LIST), (192, 438))
        self.assertEqual(touch_center(SCREEN_STATION_LIST, TAG_LIST_BACK), (749, 31))

    def test_tag_off_the_touch_paths_fails(self):
        with self.assertRaises(AssertionError):
            touch_center(SCREEN_TUNER, 0x40102dc0)  # the prev control tag, not its touch leaf

    def test_off_screen_area_fails(self):
        with self.assertRaises(AssertionError):
            touch_center(SCREEN_TUNER, 0x40102db4)  # bank 3 preset 1, x 1626

    def test_preset_labels_drawn(self):
        frame = bytearray(parity.W * parity.H * 3)
        self.assertFalse(preset_labels_drawn(bytes(frame)))
        for n in range(1, 6):
            cx = touch_center(SCREEN_TUNER, TAG_PRESET[n])[0]
            for x in range(cx - 20, cx + 20):
                frame[(300 * parity.W + x) * 3:(300 * parity.W + x) * 3 + 3] = b"\xff\xff\xff"
        self.assertTrue(preset_labels_drawn(bytes(frame)))


if __name__ == "__main__":
    unittest.main()
