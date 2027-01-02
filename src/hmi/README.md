# src/hmi: recreated `opt/hmi` (firmware 5624)

C++ source that recreates the stock RCD 330 head-unit UI process `opt/hmi`
(VW firmware 5624, `sha256 44ccad42...a6f2`), function by function, from the
decompilation in `docs/decompiled/5624/hmi/`. It is built for the device
(ARMv7 softfp, glibc 2.13, GCC 4.6 libstdc++, Qt 4.7.4 `libQtCore` only) and
runs under the QEMU `-M rcd330` emulator in place of the stock binary.

## Build, run, test

```sh
# Cross-build build/hmi/hmi with zig and run the ABI gate (needs zig 0.17.1
# exactly -- pinned in cmake/zig-armv7-toolchain.cmake because the glibc 2.13
# header workarounds depend on zig's bundled headers -- plus cmake, ninja,
# curl; first run downloads pinned third-party headers). The binary is gated
# as build/hmi/hmi.new and only moved to build/hmi/hmi when the gate passes.
# Also (re)creates src/hmi/compile_commands.json (gitignored) for editors.
tools/build_hmi.sh [--force]

# Host unit tests (host compiler, no zig). Includes the _ovg.bin sweep over the
# stock gresfiles, so it needs a prior full build (build/hmi/gen/) and
# extracted-fw/5624_vw/opt/gresfiles (override with HMI_GRESFILES); it fails
# if either is missing. --no-assets skips the sweep and needs no firmware.
tools/build_hmi.sh --host-tests [--no-assets]

# Python gates: ABI/DT_NEEDED/Qt-import checks, tables, trace index.
python3 -m unittest discover -s tools/tests -p "test_hmi_*.py" -v

# Slow QEMU tests (several minutes): boot, mask-free pixel parity against
# stock, interactive suite (hardkeys, QMP touch, tune knob), and full tuner
# area parity (all 7 tuner screens + exact VIP command trace).
RCD330_QEMU_TESTS=1 python3 -m unittest discover -s tools/tests -p "test_hmi_*.py" -v

# Run the tuner parity suite under MQB coding (platform 2, blue accent):
RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_tuner -v

# Run Phone navigation, Bluetooth daemon checks and Media parity on PQ and MQB.
RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_phone tools.tests.test_hmi_media -v
RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_phone tools.tests.test_hmi_media -v

# Run the recreated hmi in the emulator. --qmp adds a QMP socket, which
# tools/hmi_qemu.py uses for touch input (input-send-event -> atmel_mxt).
tools/run_rcd330.sh --hmi build/hmi/hmi [--headless] [--monitor <sock>] [--qmp <sock>]

# Regenerate the stock-VA -> source index after adding or moving origin tags.
python3 src/hmi/tools/gen_trace.py
```

Needs the staged firmware: `tools/build_rootfs.sh <5624 firmware .tar>` and
`extracted-fw/5624_vw/opt/hmi`. `tools/build_hmi.sh` stops with the missing
path and the command that produces it. Generated tables go to `build/hmi/gen/`
and are never committed.

The MQB coding tests pair the 5624 host with
`extracted-fw/5532_280b/vipImage.bin`. The RH850 firmware reports the
platform to the host during boot. A different compatible MQB image can be
selected with `RCD330_VIP_IMAGE`.

## Layout

Source paths and class names follow the recovered stock paths
(`main.cpp`, `display/igdt/extend/igdt_wrapper.cpp`, ...). A file whose stock
name is unknown starts with `// File name is ours; stock name unknown.`

| Path | Contents |
|---|---|
| `main.cpp` | `main` (0x10e58): stock startup order, then `QCoreApplication::exec()` |
| `control_logic/` | `VControlTask` (control thread), notify filters (`mode/`), key / knob drivers (`input/`) |
| `control_logic/subsystem/` | the `VBaseProxy` subsystem proxies (power, audio, display, AM/FM, media, BAP, PSS, App-Connect, diag, ...) and their portable decoders |
| `display/` | `VDisplayTask` (display thread), `DISPLAY_MSG` routing, pages (`page/media/`, `page/tuner/`, `page/phone/`, `page/phone_setup/`, `page/keypad/`, `page/popup/`, `page/sound/`, `page/system_setup/`, `page/system_time_calendar/`, `page/car/`, `page/climate/`, `page/appconnect/`, `page/service/`, `page/diag/`, `page/eol_test/`, `page/etm/`, `page/base/`), controls (`controls/`, `base/controlcreator`), touch (`multitouch/`) |
| `display/cache/` | `VMediaBrowseCache` paged media directory records |
| `display/igdt/` | IGDT: tables, runtime state, string lookup, `_ovg.bin` decode, GLES2 renderer, scene walk, FreeType text, touch hit-test, `igdtTask` render thread |
| `service/` | libOSAL logging, libvmf_client (`VmfThread`, `VBaseProxy`), tslib, `VBaseTask` |
| `tools/` | `gen_igdt_tables.py`, `gen_strings.py` (tables from the stock binary), `gen_trace.py`, host Qt 4.7.4 `moc` build (`moc/`) |
| `tests/` | host C++ unit tests (`ctest`) |
| `TRACE.json` | generated index of recreated stock functions |

## Conventions

- **Origin tag** on the line above every recreated function:
  `// 0x<8 hex VA> <Name>` (5624 VA, lowercase hex). `gen_trace.py` only
  matches this form at the start of a line. Helpers that merely derive from a
  stock function say "helper derived from 0x..." and carry no tag.
- `// DEVIATION: <why>` where we intentionally differ from stock.
- `// STOCK-QUIRK: <what>` where a stock bug is reproduced on purpose.
- `// TODO(phase3): <what>` for behaviour deferred to the next phase (the
  other pages, popups, phone/BT, projection, camera).
- Each file ends with a newline. Qt is imported only through symbols stock
  `opt/hmi` also imports (the device runs Qt Embedded 4.7.4; the sysroot
  `libQtCore` is a stand-in), and `DT_NEEDED` must stay a subset of stock's.
  Both are enforced by `tools/tests/test_hmi_build.py`, as is the glibc 2.13 /
  `GLIBCXX_3.4.16` / `CXXABI_1.3.5` symbol-version ceiling.

## Traceability index (`TRACE.json`)

`gen_trace.py` scans `src/hmi/**/*.{cpp,h}` for origin tags and writes
`TRACE.json`:

```
"0x0005ff4c": {"name": ..., "file": ..., "line": ...}   one entry per function
"_data":      {...}                                      tags on data addresses
"_coverage":  {"recreated": N, "total": 9580}
```

Every tagged VA must be a decompiled function
(`docs/decompiled/5624/hmi/functions/0x<va>.c`) or lie in a non-code section
(`.rodata`, `.data`, `.bss`, ...) of `hmi_symbols_5624.json`; tags on data
addresses (tables, globals, shader strings) go under `_data` and do not count
toward coverage. An address inside a function body or a typo fails the check.
`gen_trace.py --check` (run by `test_hmi_build.py::TestHmiTrace`) fails when the
index is stale.

## Architecture (phase 2)

Threads, as in stock:

- **main**: `VControlTask::Init` creates every proxy singleton on the main
  thread, so their `QObject`s live there. `main` then starts the tasks, the
  drivers and `VmfThread` in stock order, and runs `exec()`.
- **VmfThread**: blocks in `nw_vmf_receive` and calls each registered
  proxy's `RecieveVmfMsg` with the listener mutex held. Proxies only update
  their own state there and hand work to the tasks as queued signals.
- **VControlTask**: the filter chain (`VIPCLNotifyFilter`,
  `VPowerNotifyFilter`, ...) for keys and power/audio notifications;
  receives everything through queued signals.
- **VDisplayTask**: every page lives on this thread. `VDisplayProxy` page
  requests (`IDisplaySink`), raw touches from `VMultiTouch` and IGDT touch
  hits from the render thread arrive as queued signals; a 20 ms timer drives
  the status line.
- **igdtTask** (render thread, stock `0x00062e60`): redraws on a timer.
  All IGDT state is behind one recursive mutex (`0x00a0fa40`), so touch
  callbacks may call the setters.
- **VKeyDriver / VKnobDriver / VMultiTouch**: blocking readers of
  `/dev/event0`, `/dev/tuner_knob` and tslib.

Hard keys are handled in two passes, as in stock. The driver key goes
through the filters, which update the `VHMIKey` state. The resulting key
event (press 3, short release 4, ...) goes to `VDisplayTask` and
`hmi_wrapper_igdt_post_button_event`. That function first offers it to the
IGDT screen key handlers, walking the layers from the top
(`display/igdt/igdt_keyfocus.cpp`, stock `0x0031c1d0`). The screen that
takes the key keeps its focus until the key is released. The tuner page's
handler (`0x00121884`) takes the knob and changes the band on RADIO. A key
no screen took is re-posted to the filters for the per-key handlers
(`HandleLPCLHardKeyApp`, ...), and then the held key is released
(`0x000632bc` -> `0x00061244`). The handlers run without the IGDT mutex,
because they may take the page mutex.

Stock quirks and deviations are marked `STOCK-QUIRK:` / `DEVIATION:` where
they occur. [docs/hmi-internals.md](../../docs/hmi-internals.md) section 7
lists the ones that affect behaviour.

## Status

Phases 0–2 and Phases 3a–3h (Tuner, Media, Phone & Bluetooth, Sound, System Setup, Car & BAP, Popups & Priority Arbitration, Service Mode / ETM / EOL / Diag Display Test) are complete (`3,608 / 9,580` stock functions traced in `TRACE.json`, `223 / 255` `ShowPage` screens).

- **Phase 0-1:** zig toolchain, ABI gate, IGDT tables, strings, `_ovg.bin`,
  the GLES2 / FreeType renderer.
- **Phase 2:**
  - host `moc` emitting revision 62
  - `VBaseTask`, `VmfThread` / `VBaseProxy`, the subsystem proxies, the
    notify filters
  - key, knob and touch drivers; IGDT runtime and touch
  - controls and `ControlCreator`
  - `VPageManager`, `VDisplayTask`, and the boot pages: tuner shell `0xf9`,
    AppNoConn `0x04`, AppConnectInfo `0x03`
- **Phase 3a (Tuner / AM-FM):**
  - full `VAMFMProxy` (`amfm_cmd` TX table + `0x6f` RX decoders), `VAMFMNotifyFilter`, `VAMFMCmdFilter`, `VTunerData`, `VETMData`, and `DISPLAY_MSG` routing (`VDisplayTask::PostSubsystemMsg` -> `VPageManager::DispatchMsg`)
  - tuner controls (`VTunerPresetsBar`, `VStationListBtnCtrl`, `DynamicList`, `StaticList`, `ScrollbarControl`, `Slider`, `VLoadingCtrl`, `VDropdownCtrl`, `VSelectButtonCtrl`, `VCompositeTextCtrl`, `VSwitcherCtrl`, `VlpushupCtrl`, `VCursorLogic`)
  - all 7 tuner screens: Main (`0xf9`), Setup (`0xfa`), Station List (`0xfb`), Station Update (`0xfc`), Store Preset (`0xfd`), Delete Preset (`0xf8`), Auto-Store (`0xdd` / popup `0x78`), with IGDT key handlers and exact `EVT TUNERCMD` command trace parity under both PQ (red accent) and MQB (blue accent) coding profiles
- **Phase 3b (Media)** covers the overview, browser, setup, BT audio picker and ten popup screens. The [Media Area](../../docs/hmi-internals.md#media-area-phase-3b) lists each screen and its coverage. Live tests use FAT32 fixtures and the retail media daemon.
- **Phase 3c (Phone and Bluetooth)** adds `VBTProxy` decoders and command builders, 11 stock IGDT Phone/BT/Keypad controls (`VCallInterActiveCtrl`, `VCallStackListButtonCtrl`, `VEditFavoriteButtonCtrl`, `VIgdtEditFieldCtrl`, `VKeyPadCtrl`, `VPairedDeviceButtonCtrl`, `VPhoneContactListButtonCtrl`, `VPhoneContactListCtrl`, `VSearchResultButtonCtrl`, `VWidthVariableButtonCtrl`, `VWithAssociateCtrl`), all 28 Phone/BT/Keypad/Popup screens on their stock IGDT scene graphs, HFP and emergency-call routes, Bluetooth discovery and profile selection, and A2DP/AVRCP support for the Media picker, overview and browser. The [HMI internals](../../docs/hmi-internals.md#phone-and-bluetooth-phase-3c) list screen coverage and fixture limits. The [wire guide](../../docs/ipc-and-vgw.md#7-phone-and-bluetooth-protocol-between-optbt-and-vbtproxy) records the RX and TX fields.
- **QEMU pixel parity** (full 800x480 frame compared against stock `opt/hmi`; at least 99.5 % of pixels must be within +-4 per channel):

  | Screen | PQ Parity | MQB Parity | Notes |
  |---|---|---|---|
  | AppNoConn (`0x04`) | 99.88 % | — | Unmasked; remainder is status line (Phase 3 BAP ext temp vs mute icon) |
  | AppConnectInfo (`0x03`) | 100.00 % | — | Unmasked |
  | Tuner Main (`0xf9`) | 99.88 % | 99.83–99.88 % | Unmasked; boot, FM/AM switch, seek, tune knob, presets, recall |
  | Tuner Setup (`0xfa`) | 100.00 % | 100.00 % | Unmasked; seek-mode dropdown, scan toggle, Back |
  | Station List (`0xfb`) | 100.00 % | 100.00 % | Knob focus, drag-scroll, select, update (live RDS PS row masked only when independent boots differ) |
  | Station Update (`0xfc`) | 100.00 % | 100.00 % | Animated spinner masked |
  | Store Preset (`0xfd`) | 100.00 % | 100.00 % | Unmasked; formatted header + preset bar |
  | Delete Preset (`0xf8`) | 100.00 % | 100.00 % | Unmasked; single/all confirmation overlays |
  | Auto-Store (`0xdd`) | 99.91 % | 99.91 % | Unmasked; RADIO ultra-long press, full run + cancel |
  | Media Overview (`0x52`) | 99.97–100.00 % | 100.00 % | Playing time and progress masked where the transport is running |
  | Media Browser (`0x4f`) | 100.00 % | 100.00 % | Browser frames only |
  | Media Setup (`0x53`) | 100.00 % | 100.00 % | Subfolder scope and safe removal |
  | BT Audio Device Selection (`0x50`) | 100.00 % | 100.00 % | Empty paired-device list |
  | No Playable Files (`0xca`) | 100.00 % | 100.00 % | Empty SD fixture |
  | Phone Main (`0x63`) | 100.00 % | 99.67 % | Unmasked; disconnected, connected, incoming, and active call states (MQB remainder is Phase 3f BAP status line; body 100.00 %) |
  | Phone Setup (`0x66`) | 100.00 % | 100.00 % | Unmasked |
  | Bluetooth Setup (`0x5d`) | 100.00 % | 100.00 % | Unmasked |
  | BT Name Speller (`0xf5`) | 100.00 % | 100.00 % | Unmasked |
  | Paired Devices (`0x67`) | 100.00 % | 100.00 % | Unmasked |
  | Phone Dialpad (`0x06`) | 99.99 % | 99.99 % | Unmasked |

  The MQB Media tests mask the BAP driving-profile and temperature fields
  on the status line. The first SD pause checks that each HMI sends the
  pause command and settles on a stable frame. It masks the time and
  progress fields, which depend on when each daemon receives the pause.
  The browse pages and final pause retain their static-frame checks.

  STOCK-QUIRK: the language is picked by a boot-time race. If diag's
  App-Connect coding is decoded before the PSS setup-block (0x4b) read
  fails, the region follows the coding and the language is en_US;
  otherwise it stays zh_CN. Ours ports that decision (`VPSSProxy` 0x4b
  reply, `VDisplayProxy::SetRegion`) and inherits the race. Ours starts
  earlier than stock, so it re-sends the read while pss answers "not ready"
  (status 10; DEVIATION, at most 50 x 200 ms). Nothing logs
  the outcome, so the parity test reads both languages from the pixels
  (ink width of the second welcome line on AppNoConn). It re-boots stock
  up to 3 times until stock matches ours, and skips with the race named
  if it never does. See [hmi-internals.md](../../docs/hmi-internals.md)
  §7, "Language".
- `tools/tests/test_hmi_interactive.py` covers:
  - boot, APP, touch Info, touch Back, RADIO
  - the tune knob
  - MEDIA and PHONE open their respective views. SETUP opens System Setup (EE).
  - one hmi start (no `pwr_agent` restart)

Phase 3d adds [Sound Setup, Volume Setup, Balance–Fader, Bass–Mid–Treble and the volume popup](display/page/sound/). The [live test](../../tools/tests/test_hmi_sound.py) compares unmasked frames and audio VMF commands. Run with `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_sound` and repeat with `mqb`. All 37 unmasked frames per profile passed the 99.5% threshold against saved stock captures. Minimum matches were 99.941% for PQ and 99.672% for MQB. Both profiles matched the stock audio commands in order and payload.

[Phase 3e](../../docs/superpowers/plans/completed/2026-12-18-hmi-phase3e-system-setup.md) adds [System Setup](display/page/system_setup/) and [time and date](display/page/system_time_calendar/).
Run `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_system_setup`.
Repeat with `mqb`. The [coverage notes](../../docs/hmi-internals.md#system-setup-main-page-ee) describe the comparison results and the disposable PSS images.
Run the additional suites with the same environment and the module names
`tools.tests.test_hmi_setup_languages`, `tools.tests.test_hmi_setup_calendar` and `tools.tests.test_hmi_setup_resets`.
The calendar and units editors require MQB coding.

[Phase 3f](../../docs/superpowers/plans/completed/2026-12-20-hmi-phase3f-car-bap.md) adds all 29 [Car](display/page/car/) and [Climate](display/page/climate/) screens (Car entry/driving data/vehicle status, MFA, Service Interval, Start-Stop, coded Vehicle Settings, Personalization, Car Factory Settings, Climate/AirCare/Park Heater/Timers/Seat Heater popup, PDC Setup, and Optical Parking `OPS`), plus `VBAPProxy`/`VDiagProxy` adaptation/FSG decoding and `VPowerProxy` `0x0b:0x03` queries.
Run `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_car -v` and repeat with `mqb` (plus `tools.tests.test_mqb_car_bap` for VIP transport). Verified live results: `5/5` PQ Car tests, `14/15` MQB Car tests, and `3/3` `test_mqb_car_bap` tests passed (see [Phase 3f verification notes](../../docs/hmi-internals.md#phase-3f-car-and-bap-verified-coverage-and-results) for the `test_vehicle_round_trip` VM-load timeout caveat).

[Phase 3g](../../docs/superpowers/plans/completed/2026-12-28-hmi-phase3g-popups.md) adds the 10-slot popup priority arbitration engine (`control_logic/subsystem/display/pop_page_table.{h,cpp}` + `vdisplayproxy.{h,cpp}`), `vpopupmanager` (`display/page/base/vpopupmanager.{h,cpp}`), and all 75 remaining non-projection, non-camera popup screens across System/Power/Thermal (`display/page/system_setup/`), SafeCode (`display/page/system_setup/` & `display/page/popup/`), Car/FPA/TPMS/Climate/Personalization, Bluetooth, and Phone/Info/Voice Dial (`display/page/popup/`).
Run `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_popups -v` and repeat with `mqb` (see [Phase 3g verification notes](../../docs/hmi-internals.md#phase-3g-popups-and-priority-arbitration-verified-coverage-and-results) for exact PQ/MQB pixel parity and fixture caveats).

[Phase 3h](../../docs/superpowers/plans/completed/2026-12-29-hmi-phase3h-service-etm-eol.md) adds `VServiceProxy` (`control_logic/subsystem/service/`), `VDiagProxy` completion (`control_logic/subsystem/diag/`), `VServiceData` (`display/page/service/`), full `VETMData` (`display/page/etm/`), SETUP long-press entry (`3 s` Service / `10 s` ETM gated by Ch 50), and all 48 Service/SWDL/EOL/Diag/ETM screens across `display/page/{service,diag,eol_test,etm}/` with dynamic PQ amber (`0xffd88000`) / MQB blue (`0xff1e5aff`) / non-region-2 yellow (`0xffe6be00`) theming.
Run `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm -v` and repeat with `mqb` (see [Phase 3h verification notes](../../docs/hmi-internals.md#phase-3h-service-mode-etm-eol-test-and-diag-display-test-verified-coverage-and-results) for exact measured PQ/MQB pixel parity, TX parity, and fixture/timing caveats).

Projection (3i) and camera/RVC (3j) follow before the Skoda overlay and device hardening.
[Phase 3d Sound plan](../../docs/superpowers/plans/completed/2026-12-13-hmi-phase3d-sound.md)
