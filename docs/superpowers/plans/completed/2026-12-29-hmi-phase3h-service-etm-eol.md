> **Status:** Completed on `main` (Tasks 1–9, `204815eb1` -> Task 9 commit).
> **Final counts:** `src/hmi/TRACE.json` `3,608 / 9,580` functions (`66` data addresses), `223 / 255` `ShowPage` screens, `0` remaining `TODO(phase3h)` markers.
> **Offline gates:** `gen_trace.py --check` PASS, ABI gate `14/14`, host CTest `22/22`, `test_hmi_*.py` `122` tests (`52` ok, `70` QEMU-skipped, `0` failures), `test_mqb_car_bap` `4` tests (`2` ok, `2` QEMU-skipped, `0` failures), `git diff --check` clean.
> **Task 9 fixes:** Implemented `VBTProxy::StopSearch()` (`0x000c0ea0`), `VPowerProxy::SetRecoverPage()` (`0x0005b518`), and `VETMMainPage::OnBtnRestoreClicked()` persistence reset + `0x1A`-byte default ETM setting block; fixed 27 Service/ETM pages from hardcoded amber `0xffd88000` to `EtmProjectionThemeColor(region, platform)` (verified `15/15` MQB & `15/15` PQ `etm_main_version_and_audio` frames at `100.000%`); Fix Round 1 implemented `VDisplayTask::OnDiagTouchCheck` (`0x00064cf0` / `0x00065308` / `0x00064d74`, closing MQB `eol_28_exit` / `restored_setup_tap` to `11/11` exact TX), fixed `etm_bt_error_log` to check dark ink (`_count_dark_ink`), and tightened `diag_25_start` to pure red (`100.000%` on MQB). See [Phase 3h coverage and results](../../../hmi-internals.md#phase-3h-service-mode-etm-eol-test-and-diag-display-test-verified-coverage-and-results) for exact post-fix vs. pre-fix disclosure.
> **Verification summary:** See [Phase 3h coverage and results](../../../hmi-internals.md#phase-3h-service-mode-etm-eol-test-and-diag-display-test-verified-coverage-and-results) and [wire notes](../../../ipc-and-vgw.md#phase-3h-serviceswdl-0xbd0xbe-etm--diageol-0xa00xa10x73-wire-notes).

# Phase 3h Service Mode, ETM, EOL Test & Diag Display Test Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Recreate the stock 5624 VW Service Mode / SWDL (`VServiceProxy` + 6 screens), EOL Test & Diag Display Test (`VDiagProxy` + 4 screens), and Engineering Test Mode (`VETMData` + 38 ETM screens) — all 48 remaining diagnostic/engineering screens — with stock VMF behavior, entry triggers, hard-key/touch handling, and PQ/MQB pixel parity.

**Architecture:** Keep the existing VIP/daemon → VMF → proxy → `VDisplayProxy` → `VDisplayTask` → `VPageManager` → IGDT pipeline. Add `VServiceProxy` (`0xBD`/`0xBE` ↔ `opt/sysupdate`), extend `VDiagProxy` (`0xA0`/`0xA1` ↔ `opt/diag` & `opt/diag_eol`), add `VServiceData` and full `VETMData`, and wire the SETUP hard-key long-press entry (`VIPCLNotifyFilter`) and `VSystemSetupSystemInfoPage::OnUpdateBtnClicked` (`0x0014f60c`). Implement and verify the 48 screens across seven cohesive domain slices while keeping Phase 3i (22 App-Connect/CarPlay/AA/CarLife/MirrorLink screens), Phase 3j (2 RVC camera screens), and the 8 remaining miscellaneous screens (`0x26`, `0x5a`, `0x5b`, `0x5c`, `0x62`, `0x6b`, `0xa1`, `0xf4`) cleanly bounded.

**Tech Stack:** ARMv7 C++98, QtCore 4.7.4, IGDT, VMF, Zig 0.17.1 / CMake, CTest host unit tests, Python `unittest`, and dual-QEMU (`-M rcd330` + `-M rh850-f1l`).

**Spec:** [HMI recreation §§5.1–5.9](../../specs/2026-11-24-hmi-recreation-design.md). Start from [completed Phase 3g](2026-12-28-hmi-phase3g-popups.md), verified at `204815eb1` (`3,030 / 9,580` traced functions, `175 / 255` `ShowPage` screens). Read [Phase 3g coverage](../../../hmi-internals.md#phase-3g-popups-and-priority-arbitration-verified-coverage-and-results) and [wire protocol](../../../ipc-and-vgw.md) first.

## Global Constraints

- Work on `main` in the existing checkout. Preserve user changes. Keep `original-fw/`, `extracted-fw/`, `build/`, temporary PSS images, and captures outside Git.
- Target the stock 5624 VW rootfs and scenes on both PQ and MQB profiles (5532 VIP for MQB). Keep Skoda and `de_DE` in Phase 4.
- Keep the stock ABI (ARMv7 softfp, glibc 2.13, `GLIBCXX_3.4.16`, `CXXABI_1.3.5`), `DT_NEEDED` subset, Qt 4.7.4 `libQtCore.so.4` import subset, 800×480 layout, and QtCore thread boundaries. Zero new runtime dependencies.
- Follow the recovered stock source paths and class names from [host_source_files.tsv](../../../r340-analysis/catalogs/host_source_files.tsv), [host_functions_hmi.tsv](../../../r340-analysis/catalogs/host_functions_hmi.tsv), and [docs/decompiled/5624/hmi/](../../../decompiled/5624/hmi/README.md). Do not re-decompile `5624_vw` (Rule #1).
- Tag every recreated function with `// 0x<8-hex VA> <Name>` on the line above. Mark intentional deviations `// DEVIATION:` and reproduced bugs `// STOCK-QUIRK:`. Regenerate `src/hmi/TRACE.json` (`python3 src/hmi/tools/gen_trace.py`) before each code commit.
- Run tests only in the emulator or host CTest. Never flash or modify real vehicle state (and never allow SWDL reboot/update triggers in tests to brick disposable rootfs images). Use disposable PSS images per side.
- Paths below start at `src/hmi/` unless prefixed with `docs/`, `tools/`, or `build/`. Register every new Qt header/source in `src/hmi/CMakeLists.txt` with its owning task.
- Keep all committed doc links repo-relative (no `file://` or machine-specific paths).

## Review Focus

1. **SETUP long-press entry & Ch 50 Engineering Mode gating (`VIPCLNotifyFilter` / `VDiagProxy`):** Holding `SETUP` for 3 s must open Service Mode (`0xe4`), while holding for 10 s must open ETM (`0x39`) **only** when Engineering Mode (UDS Ch 50 / `VDiagProxy` engineering enable flag) is enabled; releasing early or pressing while SafeCode-locked must not leak into Service/ETM. Tested in Task 1 (`test_service_etm_entry_gates`) and Task 2.
2. **Thread safety between `VmfThread`, `VControlTask`, and `VDisplayTask` for `VServiceProxy`, `VDiagProxy`, `VServiceData`, and `VETMData`:** All shared state (`VServiceData`, `VETMData`, `VDiagProxy` test/adaptation buffers, `VServiceProxy` SWDL/version state) must be mutex-guarded and never invoke `VPageManager` or Qt UI mutators directly from `VmfThread` (always queue via `VDisplayTask` / `VDisplayProxy`, releasing proxy locks before external calls). Tested in Task 1 (`test_service_etm_diag_proxies`) and Task 3.
3. **SWDL safety & bounded VMF payload parsing (`VServiceProxy` `0xBD`/`0xBE`):** Malformed or truncated `0xBE` responses from `opt/sysupdate` (empty package list, oversized version strings, progress > 100%, cancel/exit mid-download) must never overflow fixed buffers or leave `VService_SWDLDownloadProgressPage` (`0xe3`) stuck; `SendUpdateExit()` / `SendUpdateStart()` must emit exact stock `0xBD` framing. Tested in Task 1 and Task 2 (`test_swdl_state_and_bounds`).
4. **EOL & Diag Display Test preemption and cleanup (`0x25`, `0x59`, `0x27`, `0x28`):** Receiving a `0xA1` display-test (`0x25` PQ / `0x59` MQB) or EOL test (`0x27`/`0x28`) command must display the exact requested test pattern/grid, respect `m_eolTouchBlock` (`0xA1:0x09`), and cleanly restore the previous page and touch routing on exit without leaving stale full-screen layers or blocked touch input. Tested in Task 3 (`test_eol_and_diag_display_test`).
5. **ETM destructive/write actions vs. read-only monitors & Phase 3i boundaries:** ETM tuner/power/drive-level/sound speller & adjust pages (`0x42`, `0x43`, `0x44`, `0x48`, `0x4a`, `0x4b`) must validate numeric ranges and send exact stock VMF commands without corrupting PSS/VIP state on cancel, and the 4 ETM projection diagnostic pages (`0x29`, `0x32`, `0x33`, `0x3c`) must cleanly tag any unported Phase 3i proxy queries with `TODO(phase3i)` rather than crashing on null singletons. Tested in Tasks 5, 6, and 8.

---

## Screen Inventory and Ownership

From stock `VPageManager::ShowPage` (`0x0002c34c`, `255` total cases):
- **Already implemented (`175` screens):** Phases 0–3g (`204815eb1`).
- **Out of scope — Phase 3i App-Connect / Projection (`22` screens):** `0x01`, `0x02`, `0x1c`, `0x1d`, `0x54..0x57`, `0x6d..0x73`, `0x78`, `0x7b..0x7d`, `0xa3`, `0xcd`, `0xce`.
- **Out of scope — Phase 3j Camera / RVC (`2` screens):** `0xd8`, `0xdf`.
- **Out of scope — Remaining non-3h screens (`8` screens):** `0x26` (`VSystemDisplayOffPage`), `0x5c` (`VSystemOffClockPage`), `0x5a`/`0x5b`/`0xf4` (`VKeypad_*SpellerPage`), `0x62` (`VPhoneEntryPage`), `0x6b` (`vphonesmspage`), `0xa1` (`VCarTireRkaPage`).
- **In scope — Phase 3h (`48` screens + `VServiceProxy` + `VDiagProxy` completion + `VServiceData` + full `VETMData`):**

| Task | Count | IGDT Screens / Constructor VAs | Stock Source Directory / Files |
|---|---:|---|---|
| 1 | Proxies & Data | `VServiceProxy` (`0x20164c..0x201fa4`), `VDiagProxy` (`0x1fe10c`), `VServiceData`, `VETMData`, SETUP long-press | `control_logic/subsystem/{service/vserviceproxy,diag/vdiagproxy}.{h,cpp}`, `display/page/{service/vservice_data,etm/vetmdata}.{h,cpp}`, `control_logic/mode/ipcl/vipclnotifyfilter.cpp`, `display/page/system_setup/vsystemsetup_systeminforpage.cpp` |
| 2 | 6 | `0xe0`/`1e67bc`, `0xe1`/`1e8d18`, `0xe2`/`1e97e8`, `0xe3`/`1eca1c`, `0xe4`/`1ed4a4`, `0xe5`/`1ee5e0` | `display/page/service/{vservice_fmam_monitors_main,vservice_mode_fmam_selectrelease_main,vservice_swdl_allshow,vservice_swdl_download_progress,vservice_swdl_main,vservice_swdl_reboot}.{h,cpp}` |
| 3 | 4 | `0x25`/`205200`, `0x59`/`2a39ec`, `0x27`/`1fa4d0`, `0x28`/`3a51dc` | `display/page/diag/{vdiag_displaytest.{h,cpp},vdiag_mqb_displaytest.cpp}`, `display/page/eol_test/{veol_test,veol_touch_panel_test}.{h,cpp}` |
| 4 | 8 | `0x39`/`1b277c`, `0x4e`/`20844c`, `0x4d`/`209df0`, `0x3e`/`20a9fc`, `0x2a`/`212130`, `0x2b`/`20c368`, `0x2c`/`20d500`, `0x3f`/`20faf0` | `display/page/etm/{vetmmain,vetmversionmain,vetmversionhmi,vetmsoftware,vetmaudiofw,vetmaudiomanage,vetmaudiovolume,vetmsoundsetting}.{h,cpp}` |
| 5 | 7 | `0x3d`/`2072b4`, `0x47`/`2177dc`, `0x48`/`22534c`, `0x49`/`2198e8`, `0x4a`/`21b628`, `0x4b`/`224368`, `0x4c`/`2236b0` | `display/page/etm/{vetmradiomonitor,vetmtunermonitor,vetmtunerspeller,vetmtunersetupmain,vetmtunerspecialsetup,vetmadjustvalue,vetmtunertimerinfo}.{h,cpp}` |
| 6 | 9 | `0x34`/`24663c`, `0x35`/`248554`, `0x36`/`247578`, `0x37`/`229820`, `0x38`/`22b6d8`, `0x46`/`22be94`, `0x42`/`3a1780`, `0x43`/`2429fc`, `0x44`/`2438a0` | `display/page/etm/{vetmhardwaremain,vetmhwmicrophone,vetmhwpartspage,vetmhmilookfeelpage,vetmhmipicviewerpage,vetmtouchscreentest,vetmdrivelevelspeller,vetmpowermanage,vetmpowerspeller}.{h,cpp}` |
| 7 | 10 | `0x40`/`22fd48`, `0x2d`/`235964`, `0x2e`/`233648`, `0x2f`/`231990`, `0x41`/`23d774`, `0x30`/`23e4c0`, `0x31`/`23e64c`, `0x45`/`22da50`, `0x3a`/`24126c`, `0x3b`/`23f878` | `display/page/etm/{vetmswbtmainpage,vetmbtdeviceinfo,vetmbtdevicespage,vetmbterrorlogpage,vetmswcarmainpage,vetmcardiagmainpage,vetmcarmucodepage,vetmswtelmainpage,vetmmediafileinfo,vetmmediamonitor}.{h,cpp}` |
| 8 | 4 | `0x29`/`3a09e8`, `0x32`/`388c30`, `0x33`/`3a3bb4`, `0x3c`/`36ed20` | `display/page/etm/{vetmandroidautomain,vetmcarplay,vetmdevicespreferencestatus,vetmirrorlinkmain}.{h,cpp}` |

---

### Task 1: `VServiceProxy`, `VDiagProxy` Completion, `VServiceData` / `VETMData` & Entry Triggers

**Files:**
- Create: `control_logic/subsystem/service/vserviceproxy.{h,cpp}`
- Create: `display/page/service/vservice_data.{h,cpp}`
- Modify: `control_logic/subsystem/diag/vdiagproxy.{h,cpp}`
- Modify: `display/page/etm/vetmdata.{h,cpp}`
- Modify: `control_logic/mode/ipcl/vipclnotifyfilter.cpp`
- Modify: `display/page/system_setup/vsystemsetup_systeminforpage.cpp`
- Modify: `display/vdisplaytask.{h,cpp}`, `main.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tests/test_filters.cpp`

**Interfaces:**
- Produces in `VServiceProxy`:
  - `static VServiceProxy* Instance();` / `void Init();` / `void Uninit();` (registers VMF RX `0xBE`)
  - `void SendSystemUpdateEntry(uint8_t mode);` (`0x00201744`, VMF `0xBD:0x01`)
  - `void SendSWDownloadMode(uint8_t mode);` / `void SendReleasePackage(uint8_t idx);` / `void SendUpdateStart();` / `void SendUpdateExit();` / `void SendRadioMonitorType(uint8_t type);`
  - `void LaunchScreenShot(uint8_t key);` / `void SendScreenShot();` / `void CopylogtoSDHandler();`
  - `bool get_systeminfo_update_btn_send() const;` / `void enable_systeminfo_update_btn_send();` / `void disable_systeminfo_update_btn_send();`
- Produces in `VDiagProxy`:
  - Complete `RecieveVmfMsg` (`0x001fe10c`) handling for all remaining `0xA1` diagnostic/EOL/display-test/engineering-mode sub-IDs (`0x01`, `0x09`, `0x0a`, `0x0e..0x15`, `0x17`, `0x1a..0x1c`) and queued `VDisplayTask` transitions for `0x25`, `0x59`, `0x27`, `0x28`.
  - Thread-safe getters for Engineering Mode enable (Ch 50), EOL test state, display test color/pattern, and diagnostic part/version info.
- Produces in `VServiceData` & `VETMData`:
  - Full mutex-safe `VServiceData` (SWDL package list, download progress, version/release selection, FM/AM monitor selection) and complete `VETMData` (`Get/SetEtmSettingData`, `Get/SetAdjustValueType`, `Get/SetEtmBtInquiryData`, `Get/SetRadioMonitorType`, `Get/SetRadioMonitorFreq`, `Get/SetEtmHmiPicturePath`, `Get/SetEtmPowerSpellerType`, `Get/SetEtmBtDevicesSelectedIndex`).

- [ ] **Step 1: Write failing host unit tests in `tests/test_proxies.cpp` and `tests/test_filters.cpp`**
  Add:
  - `test_service_etm_diag_proxies`: VMF `0xBD`/`0xBE` framing and bounds checks (truncated payloads, progress > 100%, empty package list), `VDiagProxy` `0xA1` display-test / EOL / Ch 50 engineering-mode decoding, and `VServiceData`/`VETMData` round-trip state.
  - `test_service_etm_entry_gates`: `VIPCLNotifyFilter` SETUP long-press `3 s` → Service Mode (`0xe4`), `10 s` → ETM (`0x39`) when Ch 50 engineering mode is enabled vs. blocked when disabled or SafeCode-locked.

- [ ] **Step 2: Run host tests to verify they fail**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL (missing `VServiceProxy` / `VServiceData` / new `VETMData` & `VDiagProxy` decoders).

- [ ] **Step 3: Implement `VServiceProxy`, `VServiceData`, full `VETMData`, `VDiagProxy` completion, and entry triggers**
  - Port `VServiceProxy` (`0x0020164c..0x00201fa4`), `VServiceData`, and full `VETMData` from `docs/decompiled/5624/hmi/functions/`, keeping portable decoders in `proxy_decoders.{h,cpp}` or header-clean helpers for host tests.
  - Complete `VDiagProxy::RecieveVmfMsg` (`0x001fe10c`) and initialize `VServiceProxy::Instance()->Init()` in `main.cpp` in stock startup order.
  - Wire SETUP long-press in `vipclnotifyfilter.cpp` and `VSystemSetupSystemInfoPage::OnUpdateBtnClicked` (`0x0014f60c` → `VServiceProxy::SendSystemUpdateEntry`).
  - Register new files in `CMakeLists.txt`.

- [ ] **Step 4: Verify host tests, ABI build, and trace check, then commit**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Expected: 100% CTest pass, 14/14 ABI gate pass, `gen_trace.py --check` pass.
  Commit on `main`: `hmi: implement VServiceProxy, VServiceData, VETMData and VDiagProxy completion (Phase 3h Task 1)`.

---

### Task 2: Service Mode & SWDL Screens (6 Screens)

**Files:**
- Create: `display/page/service/vservice_fmam_monitors_main.{h,cpp}` (`0xe0` / `0x1e67bc`)
- Create: `display/page/service/vservice_mode_fmam_selectrelease_main.{h,cpp}` (`0xe1` / `0x1e8d18`)
- Create: `display/page/service/vservice_swdl_allshow.{h,cpp}` (`0xe2` / `0x1e97e8`)
- Create: `display/page/service/vservice_swdl_download_progress.{h,cpp}` (`0xe3` / `0x1eca1c`)
- Create: `display/page/service/vservice_swdl_main.{h,cpp}` (`0xe4` / `0x1ed4a4`)
- Create: `display/page/service/vservice_swdl_reboot.{h,cpp}` (`0xe5` / `0x1ee5e0`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, Create `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VServiceProxy` (`0xBD`/`0xBE`), `VServiceData`, and SETUP 3 s long-press entry.
- Produces: Registered screens `0xe0..0xe5` in `VPageManager::ShowPage`, `VPageManager::VPageManager` (`IgdtKeyHandler`), and `kPhase2PageScreens`; live QEMU harness `tools/tests/test_hmi_service_etm.py` supporting both PQ and MQB profiles.

- [ ] **Step 1: Add failing host test (`test_swdl_state_and_bounds` in `tests/test_proxies.cpp`) and create `tools/tests/test_hmi_service_etm.py`**
  Add `ServiceEtmParity.test_service_mode_and_swdl`: enters Service Mode (`0xe4`) via SETUP 3 s hold (or `0xBE` trigger), navigates to FM/AM monitors (`0xe0`), select-release (`0xe1`), SWDL all-show (`0xe2`), and simulated progress (`0xe3` via injected `0xBE` frames without triggering real reboot), comparing unmasked frames ≥ 99.5% and `0xBD` TX commands against stock.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL on `test_swdl_state_and_bounds`.

- [ ] **Step 3: Port all 6 Service Mode / SWDL pages from `docs/decompiled/5624/hmi/functions/` and register**
  Port constructors, `Start`/`End`/`PushBack`/`PopFront`, list/button slots, `OnReceiveMsg` (`0xBE` updates), and hard-key handlers. Register `0xe0..0xe5` in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_service_mode_and_swdl -v`
  Expected: PASS (unmasked frames ≥ 99.5% and exact `0xBD` VMF commands).

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement Service Mode and SWDL screens (Phase 3h Task 2)`.

---

### Task 3: EOL Test & Diag Display Test Screens (4 Screens)

**Files:**
- Create: `display/page/diag/vdiag_displaytest.{h,cpp}` (`0x25` / `0x205200`)
- Create: `display/page/diag/vdiag_mqb_displaytest.cpp` (`0x59` / `0x2a39ec`, header `vdiag_mqb_displaytest.h` or shared per stock)
- Create: `display/page/eol_test/veol_test.{h,cpp}` (`0x27` / `0x1fa4d0`)
- Create: `display/page/eol_test/veol_touch_panel_test.{h,cpp}` (`0x28` / `0x3a51dc`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `control_logic/subsystem/diag/vdiagproxy.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VDiagProxy` `0xA1` display-test / EOL triggers and `m_eolTouchBlock`.
- Produces: Registered screens `0x25`, `0x59`, `0x27`, `0x28` with exact test-pattern rendering, touch-grid hit testing, `0xA0` responses to `opt/diag_eol`, and clean exit restoration.

- [ ] **Step 1: Add failing host test (`test_eol_diag_display_test_state` in `tests/test_proxies.cpp`) and `ServiceEtmParity.test_eol_and_diag_display_test` in `tools/tests/test_hmi_service_etm.py`**
  Cover `0xA1` display test pattern cycling (`0x25` PQ / `0x59` MQB), EOL test screen (`0x27`), EOL touch panel grid (`0x28`), `m_eolTouchBlock` enforcement, and clean exit back to the prior base page.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 4 Diag Display Test & EOL Test pages and register**
  Port from `docs/decompiled/5624/hmi/functions/` (`0x205200`, `0x2a39ec`, `0x1fa4d0`, `0x3a51dc`), wire `VDiagProxy` `0xA0` response builders, and register `0x25`, `0x59`, `0x27`, `0x28` in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_eol_and_diag_display_test -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement EOL test and diag display test screens (Phase 3h Task 3)`.

---

### Task 4: ETM Root, Version, Software, Audio & Sound Screens (8 Screens)

**Files:**
- Create: `display/page/etm/vetmmain.{h,cpp}` (`0x39` / `0x1b277c`)
- Create: `display/page/etm/vetmversionmain.{h,cpp}` (`0x4e` / `0x20844c`)
- Create: `display/page/etm/vetmversionhmi.{h,cpp}` (`0x4d` / `0x209df0`)
- Create: `display/page/etm/vetmsoftware.{h,cpp}` (`0x3e` / `0x20a9fc`)
- Create: `display/page/etm/vetmaudiofw.{h,cpp}` (`0x2a` / `0x212130`)
- Create: `display/page/etm/vetmaudiomanage.{h,cpp}` (`0x2b` / `0x20c368`)
- Create: `display/page/etm/vetmaudiovolume.{h,cpp}` (`0x2c` / `0x20d500`)
- Create: `display/page/etm/vetmsoundsetting.{h,cpp}` (`0x3f` / `0x20faf0`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VETMData`, `VDiagProxy` Ch 50 engineering-mode gate, and existing `VAudioProxy` / `VPowerProxy` version getters.
- Produces: Registered screens `0x39`, `0x4e`, `0x4d`, `0x3e`, `0x2a`, `0x2b`, `0x2c`, `0x3f` (ETM main menu navigation hub used by Tasks 5–8).

- [ ] **Step 1: Add failing host tests (`test_etm_main_version_audio` in `tests/test_proxies.cpp`) and `ServiceEtmParity.test_etm_main_version_and_audio` in `tools/tests/test_hmi_service_etm.py`**
  Exercise entering `VETMMainPage` (`0x39`), navigating into Version Main (`0x4e`), HMI Version (`0x4d`), Software (`0x3e`), Audio Management (`0x2b`), Audio Volume (`0x2c`), Audio FW (`0x2a`), and Sound Setting (`0x3f`), verifying pixel parity ≥ 99.5% and back-stack return to `0x39`.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 8 ETM root/version/software/audio/sound pages and register**
  Port from `docs/decompiled/5624/hmi/functions/`, wire `VETMMainPage` menu items to screens in Tasks 4–8, and register all 8 screens in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_etm_main_version_and_audio -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement ETM main, version, software, audio & sound screens (Phase 3h Task 4)`.

---

### Task 5: ETM Radio & Tuner Monitors / Special Setup Screens (7 Screens)

**Files:**
- Create: `display/page/etm/vetmradiomonitor.{h,cpp}` (`0x3d` / `0x2072b4`)
- Create: `display/page/etm/vetmtunermonitor.{h,cpp}` (`0x47` / `0x2177dc`)
- Create: `display/page/etm/vetmtunerspeller.{h,cpp}` (`0x48` / `0x22534c`)
- Create: `display/page/etm/vetmtunersetupmain.{h,cpp}` (`0x49` / `0x2198e8`)
- Create: `display/page/etm/vetmtunerspecialsetup.{h,cpp}` (`0x4a` / `0x21b628`)
- Create: `display/page/etm/vetmadjustvalue.{h,cpp}` (`0x4b` / `0x224368`)
- Create: `display/page/etm/vetmtunertimerinfo.{h,cpp}` (`0x4c` / `0x2236b0`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `control_logic/subsystem/amfm/vamfmproxy.{h,cpp}`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VETMData` (`Get/SetRadioMonitorType`, `Get/SetRadioMonitorFreq`, `Get/SetAdjustValueType`, `Get/SetEtmSettingData`), Task 4 `VETMMainPage`, and Phase 3a `VAMFMProxy`.
- Produces: Registered screens `0x3d`, `0x47..0x4c` and any missing `VAMFMProxy` ETM monitor/special-setup VMF command builders.

- [ ] **Step 1: Add failing host tests (`test_etm_tuner_range_and_vmf` in `tests/test_proxies.cpp`) and `ServiceEtmParity.test_etm_tuner_monitors` in `tools/tests/test_hmi_service_etm.py`**
  Test frequency/value range validation in `VETMTunerSpellerPage` (`0x48`) and `VETMAdjustValuerPage` (`0x4b`), cancel-without-write behavior, and live QEMU parity across `0x3d` → `0x47` → `0x49` → `0x4a` → `0x4c`.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 7 ETM radio/tuner pages, wire `VAMFMProxy` ETM commands, and register**
  Port from `docs/decompiled/5624/hmi/functions/`, register `0x3d`, `0x47..0x4c` in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_etm_tuner_monitors -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement ETM radio and tuner monitor/setup screens (Phase 3h Task 5)`.

---

### Task 6: ETM Hardware, HMI Look & Feel, Touch Test & Power Management Screens (9 Screens)

**Files:**
- Create: `display/page/etm/vetmhardwaremain.{h,cpp}` (`0x34` / `0x24663c`)
- Create: `display/page/etm/vetmhwmicrophone.{h,cpp}` (`0x35` / `0x248554`)
- Create: `display/page/etm/vetmhwpartspage.{h,cpp}` (`0x36` / `0x247578`)
- Create: `display/page/etm/vetmhmilookfeelpage.{h,cpp}` (`0x37` / `0x229820`)
- Create: `display/page/etm/vetmhmipicviewerpage.{h,cpp}` (`0x38` / `0x22b6d8`)
- Create: `display/page/etm/vetmtouchscreentest.{h,cpp}` (`0x46` / `0x22be94`)
- Create: `display/page/etm/vetmdrivelevelspeller.{h,cpp}` (`0x42` / `0x3a1780`)
- Create: `display/page/etm/vetmpowermanage.{h,cpp}` (`0x43` / `0x2429fc`)
- Create: `display/page/etm/vetmpowerspeller.{h,cpp}` (`0x44` / `0x2438a0`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `control_logic/subsystem/power/vpowerproxy.{h,cpp}`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VETMData` (`Get/SetEtmHmiPicturePath`, `Get/SetEtmPowerSpellerType`), Task 4 `VETMMainPage`, and `VPowerProxy` / `VDiagProxy`.
- Produces: Registered screens `0x34..0x38`, `0x42..0x44`, `0x46`.

- [ ] **Step 1: Add failing host tests (`test_etm_hw_power_spellers` in `tests/test_proxies.cpp`) and `ServiceEtmParity.test_etm_hardware_and_power` in `tools/tests/test_hmi_service_etm.py`**
  Test power-speller (`0x44`) and drive-level speller (`0x42`) numeric bounds/cancel safety, touch coordinate readout (`0x46`), and live QEMU parity across `0x34`, `0x35`, `0x36`, `0x37`, `0x43`, `0x46`.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 9 ETM hardware/HMI/touch/power pages and register**
  Port from `docs/decompiled/5624/hmi/functions/`, wire `VPowerProxy` ETM power-management getters/setters where needed, and register `0x34..0x38`, `0x42..0x44`, `0x46` in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_etm_hardware_and_power -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement ETM hardware, HMI look-feel, touch test & power screens (Phase 3h Task 6)`.

---

### Task 7: ETM Bluetooth, Car/Diag, Telephone & Media Screens (10 Screens)

**Files:**
- Create: `display/page/etm/vetmswbtmainpage.{h,cpp}` (`0x40` / `0x22fd48`)
- Create: `display/page/etm/vetmbtdeviceinfo.{h,cpp}` (`0x2d` / `0x235964`)
- Create: `display/page/etm/vetmbtdevicespage.{h,cpp}` (`0x2e` / `0x233648`)
- Create: `display/page/etm/vetmbterrorlogpage.{h,cpp}` (`0x2f` / `0x231990`)
- Create: `display/page/etm/vetmswcarmainpage.{h,cpp}` (`0x41` / `0x23d774`)
- Create: `display/page/etm/vetmcardiagmainpage.{h,cpp}` (`0x30` / `0x23e4c0`)
- Create: `display/page/etm/vetmcarmucodepage.{h,cpp}` (`0x31` / `0x23e64c`)
- Create: `display/page/etm/vetmswtelmainpage.{h,cpp}` (`0x45` / `0x22da50`)
- Create: `display/page/etm/vetmmediafileinfo.{h,cpp}` (`0x3a` / `0x24126c`)
- Create: `display/page/etm/vetmmediamonitor.{h,cpp}` (`0x3b` / `0x23f878`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `control_logic/subsystem/{bt/vbtproxy,bap/vbapproxy,media/vmediaproxy}.{h,cpp}`, `CMakeLists.txt`
- Test: `tests/test_bt_state.cpp`, `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 1 `VETMData` (`Get/SetEtmBtInquiryData`, `Get/SetEtmBtDevicesSelectedIndex`), Task 4 `VETMMainPage`, and existing `VBTProxy` / `VBAPProxy` / `VMediaProxy`.
- Produces: Registered screens `0x2d..0x31`, `0x3a`, `0x3b`, `0x40`, `0x41`, `0x45`.

- [ ] **Step 1: Add failing host tests (`test_etm_bt_car_media_data` in `tests/test_bt_state.cpp` / `tests/test_proxies.cpp`) and `ServiceEtmParity.test_etm_bt_car_and_media` in `tools/tests/test_hmi_service_etm.py`**
  Cover BT inquiry/device info/error log formatting (`0x2d..0x2f`, `0x40`), Car diag/MU code (`0x30`, `0x31`, `0x41`), Tel (`0x45`), and Media monitor/file info (`0x3a`, `0x3b`).

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 10 ETM BT/Car/Tel/Media pages and register**
  Port from `docs/decompiled/5624/hmi/functions/`, wire any needed ETM getters on `VBTProxy`/`VBAPProxy`/`VMediaProxy`, and register all 10 screens in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_etm_bt_car_and_media -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement ETM BT, Car, Telephone & Media screens (Phase 3h Task 7)`.

---

### Task 8: ETM App-Connect / Projection Diagnostics Screens (4 Screens)

**Files:**
- Create: `display/page/etm/vetmandroidautomain.{h,cpp}` (`0x29` / `0x3a09e8`)
- Create: `display/page/etm/vetmcarplay.{h,cpp}` (`0x32` / `0x388c30`)
- Create: `display/page/etm/vetmdevicespreferencestatus.{h,cpp}` (`0x33` / `0x3a3bb4`)
- Create: `display/page/etm/vetmirrorlinkmain.{h,cpp}` (`0x3c` / `0x36ed20`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/proxy_decoders.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_service_etm.py`

**Interfaces:**
- Consumes: Task 4 `VETMMainPage` and existing `VAppConnectProxy` (any unported CarPlay/AA/MirrorLink live-session getters tagged `// TODO(phase3i):` with safe null/default fallbacks).
- Produces: Registered screens `0x29`, `0x32`, `0x33`, `0x3c` (completing all 38 ETM screens and all 48 Phase 3h screens).

- [ ] **Step 1: Add failing host test (`test_etm_projection_diag_screens` in `tests/test_proxies.cpp`) and `ServiceEtmParity.test_etm_projection_diagnostics` in `tools/tests/test_hmi_service_etm.py`**
  Verify all 4 ETM projection diagnostic screens open cleanly from `VETMMainPage` (`0x39`) without crashing when no projection device is attached, match stock layout ≥ 99.5%, and return cleanly to `0x39`.

- [ ] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [ ] **Step 3: Port all 4 ETM projection diagnostic pages and register**
  Port from `docs/decompiled/5624/hmi/functions/` (`0x3a09e8`, `0x388c30`, `0x3a3bb4`, `0x36ed20`), tag any unported Phase 3i proxy hooks with `// TODO(phase3i):`, and register `0x29`, `0x32`, `0x33`, `0x3c` in `pagemanager.cpp`, `proxy_decoders.cpp`, and `CMakeLists.txt`.

- [ ] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh`
  Run: `PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm.ServiceEtmParity.test_etm_projection_diagnostics -v`
  Expected: PASS.

- [ ] **Step 5: Commit**
  Commit on `main`: `hmi: implement ETM Android Auto, CarPlay, MirrorLink & preference screens (Phase 3h Task 8)`.

---

### Task 9: Full Verification, Audit, Documentation & Plan Archival

**Files:**
- Modify: `README.md`, `AGENTS.md`, `src/hmi/README.md`, `src/hmi/TRACE.json`, `docs/hmi-internals.md`, `docs/ipc-and-vgw.md`
- Move: `docs/superpowers/plans/2026-12-29-hmi-phase3h-service-etm-eol.md` → `docs/superpowers/plans/completed/2026-12-29-hmi-phase3h-service-etm-eol.md`

- [ ] **Step 1: Audit all `TODO(phase3h)` markers**
  Run: `grep -rn "TODO(phase3h)" src/hmi/`
  Expected: zero matches (every Phase 3h TODO resolved; any Phase 3i-only item such as `VCarPlayProxy` `0x0032d164` in `vpopupmanager.cpp:79` explicitly re-tagged `TODO(phase3i)`).

- [ ] **Step 2: Run all offline gates**
  ```sh
  unset RCD330_QEMU_TESTS
  python3 src/hmi/tools/gen_trace.py
  python3 src/hmi/tools/gen_trace.py --check
  PATH="$PWD/build/host_tools/bin:$PATH" ./tools/build_hmi.sh
  ./tools/build_hmi.sh --host-tests
  python3 -m unittest discover -s tools/tests -p 'test_hmi_*.py' -v
  python3 -m unittest tools.tests.test_mqb_car_bap -v
  git diff --check
  ```
  Expected: 0 failures; all ABI/trace/host/Python tests pass.

- [ ] **Step 3: Run live QEMU Service/ETM/EOL parity suite on PQ and MQB**
  ```sh
  PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_service_etm -v
  PATH="$PWD/build/host_tools/bin:$PATH" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_service_etm -v
  ```
  Require ≥ 99.5% matching pixels on every stable unmasked frame and exact ordered VMF commands (`0xBD`, `0xA0`). Document any fixture limits or skips explicitly.

- [ ] **Step 4: Update documentation, verify all relative links, archive plan, and commit on `main`**
  Update `README.md`, `AGENTS.md`, `src/hmi/README.md`, `docs/hmi-internals.md`, and `docs/ipc-and-vgw.md` with the Phase 3h Service/ETM/EOL coverage matrix, updated `TRACE.json` count, and measured PQ/MQB results. Confirm zero broken relative links and zero `file://` links. Move this plan to `docs/superpowers/plans/completed/2026-12-29-hmi-phase3h-service-etm-eol.md` with completion summary and commit on `main`.
