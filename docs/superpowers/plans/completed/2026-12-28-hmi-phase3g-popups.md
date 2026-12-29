# Phase 3g Popups and Priority Arbitration Implementation Plan

> **Status: COMPLETED (2026-12-29)** — All 8 tasks completed on `main` (`3,030 / 9,580` stock functions traced in `src/hmi/TRACE.json`, `65` data addresses, zero `TODO(phase3g)` markers). Offline gates pass (`gen_trace.py --check`, `14/14` ABI gate, `22/22` CTest host suites including `_ovg.bin` sweep, `115` Python `test_hmi_*.py` tests, `4` `test_mqb_car_bap` tests). Live QEMU PQ/MQB popup parity results and fixture caveats are documented in [docs/hmi-internals.md](../../../hmi-internals.md#phase-3g-popups-and-priority-arbitration-verified-coverage-and-results).

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Recreate the stock 5624 VW 10-slot popup priority arbitration engine (`VDisplayProxy` + `pop_page_table`) and all 75 remaining non-projection, non-camera popup screens across System/Power/Thermal, SafeCode, Car/FPA/TPMS/Climate/Personalization, Bluetooth (`vpopupmanager`), and Phone/Voice Dial with stock timing, stacking, key-blocking, and VMF behavior.

**Architecture:** Keep the existing VIP/daemon → VMF → proxy → `VDisplayProxy` → `VDisplayTask` → `VPageManager` → IGDT pipeline. Extract the full 180-entry (`0x00..0xb3`) popup metadata table (`VA 0x00967a68`) and 10-entry priority stack (`0x00053454` / `0x00053b98` / `0x00050ffc`) into portable, host-tested C++ logic consumed by `VDisplayProxy`, then register and verify the 75 popup screens in six cohesive domain slices while keeping Phase 3i (12 projection popups) and Phase 3j (2 RVC camera popups) cleanly bounded.

**Tech Stack:** ARMv7 C++98, QtCore 4.7.4, IGDT, VMF, Zig 0.17.1 / CMake, CTest host unit tests, Python `unittest`, and dual-QEMU (`-M rcd330` + `-M rh850-f1l`).

**Spec:** [HMI recreation §§5.1–5.9](../../specs/2026-11-24-hmi-recreation-design.md). Start from [completed Phase 3f](2026-12-20-hmi-phase3f-car-bap.md), verified at `cfe5dd916` (`2,490 / 9,580` traced functions). Read [Phase 3f coverage](../../../hmi-internals.md#phase-3f-car-and-bap-verified-coverage-and-results) and [wire protocol](../../../ipc-and-vgw.md) first.

## Global Constraints

- Work on `main` in the existing checkout. Preserve user changes. Keep `original-fw/`, `extracted-fw/`, `build/`, temporary PSS images, and captures outside Git.
- Target the stock 5624 VW rootfs and scenes on both PQ and MQB profiles (5532 VIP for MQB). Keep Skoda and `de_DE` in Phase 4.
- Keep the stock ABI (ARMv7 softfp, glibc 2.13, `GLIBCXX_3.4.16`, `CXXABI_1.3.5`), `DT_NEEDED` subset, Qt 4.7.4 `libQtCore.so.4` import subset, 800×480 layout, and QtCore thread boundaries. Zero new runtime dependencies.
- Follow the recovered stock source paths and class names from [host_source_files.tsv](../../../r340-analysis/catalogs/host_source_files.tsv), [host_functions_hmi.tsv](../../../r340-analysis/catalogs/host_functions_hmi.tsv), and [docs/decompiled/5624/hmi/](../../../decompiled/5624/hmi/README.md). Do not re-decompile `5624_vw` (Rule #1).
- Tag every recreated function with `// 0x<8-hex VA> <Name>` on the line above. Mark intentional deviations `// DEVIATION:` and reproduced bugs `// STOCK-QUIRK:`. Regenerate `src/hmi/TRACE.json` (`python3 src/hmi/tools/gen_trace.py`) before each code commit.
- Run tests only in the emulator or host CTest. Never flash or modify real vehicle state. Use disposable PSS images per side.
- Paths below start at `src/hmi/` unless prefixed with `docs/`, `tools/`, or `build/`. Register every new Qt header/source in `src/hmi/CMakeLists.txt` with its owning task.
- Keep all committed doc links repo-relative (no `file://` or machine-specific paths).

## Review Focus

1. **Equal-priority and higher-priority preemption with `dismiss_on_higher` (`+0x08`):** A higher-priority popup (e.g. battery shutdown `0x64` prio `20`, OPS `0x0b` prio `29`, FPA `0x0a` prio `29`) arriving over a lower-priority popup (prio `100`) must either hide the lower popup in stack state `4` (restoring it on close via `0x00051828` / `0x00052a04`) or dismiss it immediately when `+0x08 != 0`, and never leak a stuck slot or leave a dangling `m_pop_state == kPopShown` entry. Tested in Task 1 (`test_popup_stack_arbitration`).
2. **Minimum hold (`+0x10`) vs. early `ClosePage` and `auto_ms` (`+0x0c`):** Closing a popup during its `hold_ms + 1000` window must defer dismissal (`pending = 1`) until the hold expires, whereas equal/higher-priority replacement (`0x00053454`) zeroes `hold_ms` before calling `ClosePage`. Popup `0x6d` (display over-temp) must also call `VPowerProxy` `0x00056a00` (backlight off) on auto-close. Tested in Task 1 (`test_popup_timers_and_hold`) and Task 2.
3. **Standby / HMI-not-ready wake (`+0x09`) and re-dimming (`0x000512d0`):** When the unit is in standby/off (`VPowerProxy` not running), non-wake popups (`+0x09 == 0`) must be rejected by `CheckPopupToShow` (`0x00050ffc`), while wake popups (`0x64`, `0x66`, `0x69`, `0x6a`, `0x6b`, `0x6c`, `0x6d`, `0x0a`, `0x0b`, `0x0e`, `0x2a`, `0xa2`, `0xa3`, `0xb1`) wake the screen and re-dim via `0x00056a00` when the last wake popup closes. Tested in Task 1 (`test_popup_standby_wake_and_redim`).
4. **SafeCode lock-state (`+0xe0 == 1`, region mode 2) allowlist:** While SafeCode-locked, only popup IDs `0x6f`, `0x70`, `0x71`, and `0xa8` may open (`0x00053d94` / `0x00050ffc`); all other popups (including BT/Car/Media popups) must be dropped without mutating the 10-entry stack. Tested in Task 1 and Task 3 (`test_safecode_lock_gate`).
5. **Hard-key blocking (`+0x19`) and popup-consumed MEDIA/hardkey handoff:** Popups with `kBlocksKeys[pop_id] == 1` must block hard-key pass-through (`0x00051728` / `0x000518b0`), and `VIPCLNotifyFilter` / `VTunerStationUpdate` must honor the popup-consumed flag (`0x00050b88` / `0x002018e4`) so dismissing a popup with a hard key never double-triggers the underlying page. Tested in Task 1 (`test_popup_key_blocking_and_consume`).

---

## Screen Inventory and Ownership

From stock `0x003f3950` (`pop_id -> scr_id`, 180 slots `0x00..0xb3`) and `VPageManager::ShowPage` (`0x0002c34c`):
- **Already implemented (25 screens):** `0x0c`, `0x0d`, `0x1a`, `0x51`, `0x77`, `0x7a`, `0x7f`, `0x8d`, `0x8e`, `0x8f`, `0x92`, `0xa5`, `0xac`, `0xaf`, `0xb0`, `0xb1`, `0xb2`, `0xb3`, `0xb5`, `0xb9`, `0xbd`, `0xc9`, `0xca`, `0xdd`, `0xde`.
- **Out of scope — Phase 3i Projection (12 screens, slots kept in table):** `0x6e` (`0x9b`), `0x6f` (`0xb3`), `0x70` (`0x99`), `0x71` (`0x9d`), `0x72` (`0x9a`/`0x9e`), `0x73` (`0x9f`), `0x78` (`0xab`), `0x7b` (`0x7d`), `0x7d` (`0x9c`), `0xa3` (`0xb0`), `0xcd` (`0x7e..0x87`,`0x98`), `0xce` (`0xa0`).
- **Out of scope — Phase 3j Camera/RVC (2 screens, slots kept in table):** `0xd8` (`0x11`), `0xdf` (`0x0e`).
- **In scope — Phase 3g (75 screens + `vpopupmanager` + popup arbitration engine):**

| Task | Count | IGDT Screens / Constructor VAs | Stock Source Directory / Files |
|---|---:|---|---|
| 1 | Engine | `0x00050ffc`, `0x00053454`, `0x00053d94`, `0x00053b98`, `0x000537fc`, `0x00054c50`, `0x00050ce0`, `0x00051828`, `0x00052a04`, `0x000512d0` | `control_logic/subsystem/display/{pop_page_table,vdisplayproxy}.{h,cpp}`, `control_logic/mode/{display/vdisplaycmdfilter,ipcl/vipclnotifyfilter}.cpp`, `display/page/{base/pagemanager,base/basepage,tuner/vtunerstationupdate}.cpp` |
| 2 | 9 | `0x7e`/`1649a8`, `0x93`/`161de4`, `0x94`/`163d78`, `0x95`/`163220`, `0x96`/`165f70`, `0x97`/`165800`, `0x98`/`162884`, `0xbe`/`16117c`, `0xbf`/`162434` | `display/page/system_setup/vsystempopup_{alert,confirm}_system_*.{h,cpp}` + `VPowerProxy`/`VBAPProxy` BEM/thermal triggers |
| 3 | 4 | `0xe8`/`37d390`, `0xd9`/`37af8c`, `0xda`/`37b8a8`, `0xdb`/`37c46c` | `display/page/system_setup/vsystemsafecodeinputpage.{h,cpp}`, `display/page/popup/vsafecode*.{h,cpp}` |
| 4 | 11 | `0x9f`/`2999c4`, `0xb4`/`3ab3f0`, `0xc4`/`3a5be4`, `0xa0`/`283ba8`, `0xa2`/`2857fc`, `0xa4`/`387150`, `0xa6`/`387ce4`, `0x74`/`3a74ac`, `0xb6`/`3abdf8`, `0xd5`/`392cf8`, `0xd6`/`3a6a50` | `display/page/popup/{vcar_fpa,vcarfpasettingsreset,vinfofpaavailable,vcartirecalcresult,vcartiretpmsconfirm,vclimatefunctionfailure,vclimatesetupnotavailable,vcarsetuppersonaloperationpop,vcarconfirmpersonalsafetypop,vprogresspersonalwaitpop,vprogresspersonalkeyassignwaitpop}.{h,cpp}` |
| 5 | 18 + mgr | `0x75`/`12a7fc`, `0x76`/`128cdc`, `0x79`/`129a30`, `0xa7`/`1271ac`, `0xa8`/`127fa0`, `0xa9`/`1ae2d8`, `0xaa`/`193494`, `0xab`/`1927c8`, `0xad`/`18f7f4`, `0xae`/`18ec18`, `0xbc`/`1a96b4`, `0xcf`/`1a4238`, `0xd0`/`180f90`, `0xd1`/`1a5a74`, `0xd2`/`17fb3c`, `0xd3`/`17e434`, `0xd4`/`19e004`, `0xd7`/`17ce6c` | `display/page/base/vpopupmanager.{h,cpp}`, `display/page/popup/{vbt*,vdel*,vconfirm*,vprogress*}.{h,cpp}` |
| 6 | 19 | `0x80`/`256ba8`, `0x81`/`19cca0`, `0x82`/`1a09c8`, `0x83`/`19fcc4`, `0x84`/`1a1f7c`, `0x85`/`1a1358`, `0x86`/`19ef7c`, `0x87`/`1a2cb0`, `0x88`/`19c040`, `0x89`/`1ad644`, `0x8a`/`1a8604`, `0x8b`/`1a6c08`, `0x8c`/`1a7aac`, `0x99`/`19531c`, `0x9a`/`194a7c`, `0x9b`/`190e78`, `0x9c`/`19032c`, `0x9d`/`18d768`, `0x9e`/`18c9d0` | `display/page/popup/{valert*,vbt*}.{h,cpp}` |
| 7 | 14 | `0x90`/`188ce0`, `0x91`/`12b3f4`, `0xb7`/`18615c`, `0xb8`/`187540`, `0xba`/`182ee8`, `0xbb`/`183bac`, `0xc0`/`1ab8b0`, `0xc1`/`1ac1a0`, `0xc2`/`1acb04`, `0xc3`/`1aaed8`, `0xc5`/`18b2bc`, `0xdc`/`17be88`, `0xc6`/`395844`, `0xc7`/`23a54c` | `display/page/popup/{vphone*,valertingphonenolinepop,vinfo*,vtempdonotforgetphonepop,vvoicedial*}.{h,cpp}` |

---

### Task 1: Popup Priority Arbitration Engine, Metadata Table & Hard-Key Integration

**Files:**
- Modify: `control_logic/subsystem/display/pop_page_table.{h,cpp}`
- Modify: `control_logic/subsystem/display/vdisplayproxy.{h,cpp}`
- Modify: `control_logic/mode/display/vdisplaycmdfilter.cpp`
- Modify: `control_logic/mode/ipcl/vipclnotifyfilter.cpp`
- Modify: `display/page/base/pagemanager.{h,cpp}`
- Modify: `display/page/base/basepage.cpp`
- Modify: `display/page/tuner/vtunerstationupdate.cpp`
- Test: `tests/test_proxies.cpp`, `tests/test_filters.cpp`

**Interfaces:**
- Produces in `pop_page_table.h`:
  - `uint8_t PopPagePriority(uint32_t pop_id);` (byte `+0x04` of `0x00967a68`)
  - `bool PopPageAllowNotReady(uint32_t pop_id);` (byte `+0x05`)
  - `bool PopPageDismissOnHigher(uint32_t pop_id);` (byte `+0x08`)
  - `bool PopPageWakeOnStandby(uint32_t pop_id);` (byte `+0x09`)
  - `struct PopStackEntry { int32_t pop_id; int32_t state; };` (`state`: `0` free, `1` shown, `2`/`3` pending, `4` hidden under higher-priority popup)
  - `struct PopStack { PopStackEntry slots[10]; int32_t counts[4]; };`
  - Portable arbitration helpers `PopStackArbitrateShow(...)`, `PopStackClose(...)`, `PopStackTop(...)`, `PopStackHasActiveWake(...)` matching `0x00053454`, `0x00053b98`, `0x00050ce0`, `0x00051828`, `0x000512d0`.
- Produces in `VDisplayProxy`:
  - `bool CheckPopupToShow(uint8_t pop_id, uint32_t* allow_out);` (`0x00050ffc`)
  - `void ClosePopImmediate(uint8_t pop_id);` (`0x000537fc`)
  - `bool GetPopupConsumedKey() const;` / `void SetPopupConsumedKey(bool);` (`0x00050b88` / `+0x4e`)
- Produces in `VPageManager`:
  - `void RemoveHighestPriorityPage();` (connected to `VControlTask::SigRemoveHighestPage`).

- [x] **Step 1: Write failing host unit tests in `tests/test_proxies.cpp` and `tests/test_filters.cpp`**
  Add:
  - `test_popup_stack_arbitration`: higher-priority popup (`0x64` prio `20`) hides lower-priority popup (`0x5f` prio `100`, `dismiss=1` → dismissed; `0x78` prio `99`, `dismiss=0` → state `4` hidden and restored when `0x64` closes); equal-priority replacement zeroes `hold_ms` when `dismiss=1` and hides when `dismiss=0`; seat-heater `0x8d` special case over prio `100` (`0x00053454`); 10-slot capacity saturation.
  - `test_popup_timers_and_hold`: `ClosePage` during `hold_ms` sets `pending=1` and defers close until tick reaches `0`; `auto_ms` expiry closes immediately; popup `0x6d` signals backlight-off action (`0x00056a00`).
  - `test_popup_standby_wake_and_redim`: `CheckPopupToShow` rejects non-wake popups when HMI not ready / standby, allows wake popups (`+0x09 != 0`) and region-2 SafeCode (`0xa8`, `0x70`), and `PopStackHasActiveWake` returns false once the last wake popup closes.
  - `test_popup_key_blocking_and_consume`: `PopPageBlocksKeys` blocks hard keys in `PopupKeyPasses`; `VIPCLNotifyFilter` and `VTunerStationUpdate` honor popup-consumed flag (`0x00050b88` / `0x002018e4`); `VDisplayCmdFilter` handles `para[0] == 0x10` (close popup `0x43`) and `0x0e`.

- [x] **Step 2: Run host tests to verify they fail**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL (missing new `pop_page_table` / `VDisplayProxy` symbols).

- [x] **Step 3: Extract full `0x00967a68` columns and implement portable 10-entry stack in `pop_page_table.{h,cpp}`**
  Generate the exact `kPriority`, `kAllowNotReady`, `kDismissOnHigher`, and `kWakeOnStandby` tables from `extracted-fw/5624_vw/opt/hmi` VA `0x00967a68` (stride `0x2c`, 180 entries). Implement `PopStackArbitrateShow`, `PopStackClose`, `PopStackTop`, `PopStackHasActiveWake` matching `0x00053454`, `0x00051828`, `0x000512d0`, and `0x00050ce0`.

- [x] **Step 4: Wire `VDisplayProxy`, `VDisplayCmdFilter`, `VIPCLNotifyFilter`, `VPageManager`, `VBasePage`, and `VTunerStationUpdate`**
  - Replace the linear scan in `VDisplayProxy::GetTopPopPage` (`0x00050ce0`), wire `CheckPopupToShow` (`0x00050ffc`), `ShowPopPage` (`0x00053d94`), `ClosePage` (`0x00053b98`), `ClosePopImmediate` (`0x000537fc`), and `PopupTimeOutTick` (`0x00054c50` including popup `0x6d` -> `VPowerProxy` `0x00056a00` and standby re-dim).
  - Resolve all remaining `TODO(phase3g)` sites in `vdisplaycmdfilter.cpp`, `vipclnotifyfilter.cpp`, `vtunerstationupdate.cpp`, `pagemanager.cpp`, and `basepage.cpp` (`0x002b9184`, `0x002bb8dc`).

- [x] **Step 5: Verify host tests, ABI build, and trace check, then commit**
  Run: `python3 src/hmi/tools/gen_trace.py && python3 src/hmi/tools/gen_trace.py --check && ./tools/build_hmi.sh --host-tests --no-assets && ./tools/build_hmi.sh`
  Expected: 100% CTest pass, 14/14 ABI gate pass, `gen_trace.py --check` pass.
  Commit on `main`: `hmi: implement 10-slot popup priority stack and arbitration engine (Phase 3g Task 1)`.

---

### Task 2: System, Thermal, Battery, OPS/Climate Error & Speller Disclaimer Popups (9 Screens)

**Files:**
- Create: `display/page/system_setup/vsystempopup_alert_system_battery_low_shutdownpage.{h,cpp}` (`0x93` / `0x161de4`)
- Create: `display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.{h,cpp}` (`0xbe` / `0x16117c`)
- Create: `display/page/system_setup/vsystempopup_alert_system_temperature_warning.{h,cpp}` (`0x98` / `0x162884`)
- Create: `display/page/system_setup/vsystempopup_alert_system_temperature_warning_display.{h,cpp}` (`0x7e` / `0x1649a8`)
- Create: `display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.{h,cpp}` (`0xbf` / `0x162434`)
- Create: `display/page/system_setup/vsystempopup_alert_system_climate_error.{h,cpp}` (`0x94` / `0x163d78`)
- Create: `display/page/system_setup/vsystempopup_alert_system_ops_errorpage.{h,cpp}` (`0x95` / `0x163220`)
- Create: `display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.{h,cpp}` (`0x96` / `0x165f70`)
- Create: `display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.{h,cpp}` (`0x97` / `0x165800`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/{power/vpowerproxy,bap/vbapproxy}.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, Create `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 `VDisplayProxy::ShowPopPage` / `ClosePage` / `CheckPopupToShow` / standby wake & re-dim.
- Produces: Registered screen cases `0x7e`, `0x93..0x98`, `0xbe`, `0xbf` in `VPageManager::ShowPage` and `ScreenHasPhase2Page`; `tools/tests/test_hmi_popups.py` harness (`HMI_POPUP_RUN`, PQ & MQB support).

- [x] **Step 1: Add failing host tests and live QEMU harness `tools/tests/test_hmi_popups.py`**
  - In `tests/test_proxies.cpp`: add `test_system_popup_triggers` covering BEM battery low/shutdown (`VBAPProxy` `0x7b` / `VPowerProxy`), thermal warning (`0x69`/`0x6a`/`0x6d`), OPS error (`0x66`), and Climate error (`0x65`).
  - Create `tools/tests/test_hmi_popups.py` with `PopupParity.test_system_thermal_battery_and_priority` (triggers high-priority battery/thermal/OPS-error popups over an active lower-priority popup via VMF/VIP and compares unmasked frames ≥ 99.5% and dismissal/restoration against stock).

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL on `test_system_popup_triggers`.

- [x] **Step 3: Port the 9 system popup pages from `docs/decompiled/5624/hmi/functions/` and wire triggers**
  Port each constructor, `Start`, `End`, `PushBack`, `PopFront`, IGDT event/presentation/focus handlers, OK/dismiss button slots, and language updates. Wire BEM battery warnings in `VBAPProxy` (`vbapproxy.cpp:1330`) and thermal/power popup triggers in `VPowerProxy`. Register all 9 screens in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and live QEMU parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_system_thermal_battery_and_priority -v`
  Expected: All host tests pass; live QEMU frames ≥ 99.5% unmasked parity and exact stack restoration.

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement system thermal, battery, OPS/climate error & speller popups (Phase 3g Task 2)`.

---

### Task 3: SafeCode Anti-Theft Input & Status Popups (4 Screens)

**Files:**
- Create: `display/page/system_setup/vsystemsafecodeinputpage.{h,cpp}` (`0xe8` / `0x37d390`)
- Create: `display/page/popup/vsafecodeincorrectpopuppage.{h,cpp}` (`0xd9` / `0x37af8c`)
- Create: `display/page/popup/vsafecodelockedpopuppage.{h,cpp}` (`0xda` / `0x37b8a8`)
- Create: `display/page/popup/vsafecodeunlockassemblylinepopuppage.{h,cpp}` (`0xdb` / `0x37c46c`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/power/vpowerproxy.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 `VDisplayProxy::m_safecode_lock_state` (`+0xe0`) gate and `CheckPopupToShow` region-2 allowlist (`0x6f`, `0x70`, `0x71`, `0xa8`).
- Produces: Registered screens `0xe8`, `0xd9`, `0xda`, `0xdb`; PIN entry keypad and VMF SafeCode submission/reply handling.

- [x] **Step 1: Add failing tests (`test_safecode_lock_gate` in `tests/test_proxies.cpp` and `PopupParity.test_safecode_flow` in `tools/tests/test_hmi_popups.py`)**
  Verify: while `m_safecode_lock_state == 1` in region mode 2, non-SafeCode popups are blocked, SafeCode input `0xe8` (`0xa8`), incorrect `0xd9` (`0x71`), locked `0xda` (`0x70`), and assembly-line unlock `0xdb` (`0x6f`) open and transition with exact VMF commands.

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [x] **Step 3: Port `VSystemSafeCodeInputPage` (`0x37d390`) and the 3 SafeCode popups (`0x37af8c`, `0x37b8a8`, `0x37c46c`)**
  Implement digit entry, backspace, OK submission, attempt counter, locked state, and assembly-line unlock. Register screens `0xe8`, `0xd9`, `0xda`, `0xdb` in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and `test_safecode_flow`**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_safecode_flow -v`
  Expected: PASS.

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement SafeCode input and status popups (Phase 3g Task 3)`.

---

### Task 4: Car, FPA, Tire/TPMS, Climate & Personalization Popups (11 Screens)

**Files:**
- Create: `display/page/popup/vcar_fpa.{h,cpp}` (`0x9f` / `0x2999c4`)
- Create: `display/page/popup/vcarfpasettingsreset.{h,cpp}` (`0xb4` / `0x3ab3f0`)
- Create: `display/page/popup/vinfofpaavailable.{h,cpp}` (`0xc4` / `0x3a5be4`)
- Create: `display/page/popup/vcartirecalcresult.{h,cpp}` (`0xa0` / `0x283ba8`)
- Create: `display/page/popup/vcartiretpmsconfirm.{h,cpp}` (`0xa2` / `0x2857fc`)
- Create: `display/page/popup/vclimatefunctionfailure.{h,cpp}` (`0xa4` / `0x387150`)
- Create: `display/page/popup/vclimatesetupnotavailable.{h,cpp}` (`0xa6` / `0x387ce4`)
- Create: `display/page/popup/vcarsetuppersonaloperationpop.{h,cpp}` (`0x74` / `0x3a74ac`)
- Create: `display/page/popup/vcarconfirmpersonalsafetypop.{h,cpp}` (`0xb6` / `0x3abdf8`)
- Create: `display/page/popup/vprogresspersonalwaitpop.{h,cpp}` (`0xd5` / `0x392cf8`)
- Create: `display/page/popup/vprogresspersonalkeyassignwaitpop.{h,cpp}` (`0xd6` / `0x3a6a50`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/bap/vbapproxy.cpp`, `CMakeLists.txt`
- Test: `tests/test_proxies.cpp`, `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 popup stack (including OPS `0x0b` closing FPA `0x0a` via `VBAPProxy::CloseFpaPopup`) and Phase 3f `VBAPProxy` / `VCarSetupData`.
- Produces: Registered screens `0x74`, `0x9f`, `0xa0`, `0xa2`, `0xa4`, `0xa6`, `0xb4`, `0xb6`, `0xc4`, `0xd5`, `0xd6`.

- [x] **Step 1: Add failing tests (`test_car_fpa_tpms_popups` in `tests/test_proxies.cpp` and `PopupParity.test_mqb_fpa_and_tpms_popups` in `tools/tests/test_hmi_popups.py`)**
  Exercise MQB `CAR_FPA 3` driving-profile popup `0x9f` (`0x0a`), OPS preempting FPA, TPMS confirm `0xa2` (`0x0f`) + calc result `0xa0` (`0x94`), climate failure/unavailable `0xa4`/`0xa6`, and personalization wait/safety/operation popups.

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [x] **Step 3: Port all 11 Car/FPA/TPMS/Climate/Personalization popup pages**
  Port each screen from `docs/decompiled/5624/hmi/functions/`, wire `VBAPProxy` triggers/dismissals, and register all 11 screens in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and MQB live parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_mqb_fpa_and_tpms_popups -v`
  Expected: PASS (unmasked frames ≥ 99.5% and exact `8F:24` commands).

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement Car, FPA, TPMS, Climate & Personalization popups (Phase 3g Task 4)`.

---

### Task 5: `vpopupmanager` and Bluetooth Confirmation / Progress Popups (18 Screens)

**Files:**
- Create: `display/page/base/vpopupmanager.{h,cpp}` (`Instance`, `setBluetoothPopType`, `startBTConnect`, `startBTEnableEngine`, `startBTToggleEngine`, `startBTBondingCarIsDrivingNotOKay`)
- Create (11 confirmation/request popups in `display/page/popup/`):
  `vbtbondingssppop` (`0x75`), `vbtextreqpop` (`0x76`), `vbtbondingsuccesspop` (`0x79`), `vdelpairingdevicepop` (`0xa7`), `vdelallpairingdevicespop` (`0xa8`), `vconfirmcontactfailurepop` (`0xa9`), `vbtdisablea2dppop` (`0xaa`), `vbtdisableenginepop` (`0xab`), `vbthelppop` (`0xad`), `vbtintreqoverwritepop` (`0xae`), `vconfirmprofiledisconnpop` (`0xbc`)
- Create (7 progress spinner popups in `display/page/popup/`):
  `vprogresspkreqpop` (`0xcf`), `vprogressbtbondingpkverifypop` (`0xd0`), `vprogresssspenterpop` (`0xd1`), `vprogressbtestbondpop` (`0xd2`), `vprogressbtestconnpop` (`0xd3`), `vprogressbtservreqpop` (`0xd4`), `vprogresswaitingpop` (`0xd7`)
- Modify: `display/page/base/pagemanager.cpp`, `display/page/phone_setup/*` (wire `vpopupmanager` callers where stubbed in Phase 3c), `CMakeLists.txt`
- Test: `tests/test_bt_state.cpp`, `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 popup stack, `VPopupLoading` control (`display/controls/controlparts/vpopuploading.{h,cpp}`), and Phase 3c `VBTProxy` command builders.
- Produces: `vpopupmanager` singleton and 18 registered BT confirmation/progress screens (`0x75`, `0x76`, `0x79`, `0xa7..0xae`, `0xbc`, `0xcf..0xd4`, `0xd7`).

- [x] **Step 1: Add failing host tests (`test_bt_popup_manager` in `tests/test_bt_state.cpp`) and live test (`PopupParity.test_bt_confirm_and_progress_popups` in `tools/tests/test_hmi_popups.py`)**
  Test `vpopupmanager` decision branches (`startBTConnect`, `startBTEnableEngine`, `startBTToggleEngine`, `startBTBondingCarIsDrivingNotOKay`), SSP passkey confirmation/rejection (`0x75`), delete-paired-device confirmation (`0xa7`/`0xa8`), and progress spinner open/auto-dismiss (`0xd2`/`0xd3`).

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [x] **Step 3: Port `vpopupmanager` and the 18 BT confirmation/progress popups**
  Port each screen from `docs/decompiled/5624/hmi/functions/`, wire `VBTProxy` confirm/cancel commands, and register all 18 screens in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and live BT popup parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_bt_confirm_and_progress_popups -v`
  Expected: PASS.

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement vpopupmanager and BT confirmation/progress popups (Phase 3g Task 5)`.

---

### Task 6: Bluetooth Alert & Error Popups (19 Screens)

**Files:**
- Create (19 alert/error popups in `display/page/popup/`):
  `valerta2dpnotenabledpop` (`0x80`), `valertbtbondingcardrivepop` (`0x81`), `valertbondinggeneralerrorpop` (`0x82`), `valertpairgeneralerrorpop` (`0x83`), `valertpairpkerrpop` (`0x84`), `valertpairtimeoutpop` (`0x85`), `valertbondingserviceerrorpop` (`0x86`), `valertconngeneralerrpop` (`0x87`), `valertbtconnectuserabortpop` (`0x88`), `valertdenyrolechangepop` (`0x89`), `valertpairdelallfailedpop` (`0x8a`), `valertpairingdeletingfailedpop` (`0x8b`), `valertprofiledisconnpo` (`0x8c`), `vbtbondinguserabort` (`0x99`), `vbtconnuserabortpop` (`0x9a`), `vbtenginenotdisabledpop` (`0x9b`), `vbtenginenotenabledpop` (`0x9c`), `vbtprofilenotavailablepop` (`0x9d`), `vbtscontacterrorpop` (`0x9e`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/bt/vbtproxy.cpp`, `CMakeLists.txt`
- Test: `tests/test_bt_state.cpp`, `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 popup stack and Task 5 `vpopupmanager` + `VBTProxy` error notifications.
- Produces: 19 registered BT alert/error screens (`0x80..0x8c`, `0x99..0x9e`).

- [x] **Step 1: Add failing host tests (`test_bt_alert_popups` in `tests/test_bt_state.cpp`) and live test (`PopupParity.test_bt_alert_popups` in `tools/tests/test_hmi_popups.py`)**
  Verify every BT error/abort/role-change/driving-inhibit notification maps to its exact stock popup ID, priority (`90` vs `100`), device-name placeholder text, and OK dismissal.

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [x] **Step 3: Port all 19 BT alert/error popup pages**
  Port each screen from `docs/decompiled/5624/hmi/functions/`, wire `VBTProxy` triggers, and register all 19 screens in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and live BT alert test**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_bt_alert_popups -v`
  Expected: PASS.

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement Bluetooth alert and error popups (Phase 3g Task 6)`.

---

### Task 7: Phone, Info & Voice Dial Popups (14 Screens)

**Files:**
- Create (14 popups in `display/page/popup/`):
  `vphonedialfailedpop` (`0x90`), `valertingphonenolinepop` (`0x91`), `vphonefavoritedelpop` (`0xb7`), `vphonefavoritedelallpop` (`0xb8`), `vphoneprofiledelpop` (`0xba`), `vphoneprofiledelallpop` (`0xbb`), `vinfobatterywarningpop` (`0xc0`), `vinfocontactavailablepop` (`0xc1`), `vinfocontactincompletepop` (`0xc2`), `vinfoservconnlostpop` (`0xc3`), `vinfophoneuserconnectpop` (`0xc5`), `vtempdonotforgetphonepop` (`0xdc`), `vvoicedialerror` (`0xc6`), `vvoicedialnotsupported` (`0xc7`)
- Modify: `display/page/base/pagemanager.cpp`, `control_logic/subsystem/bt/vbtproxy.cpp`, `display/page/phone/*`, `CMakeLists.txt`
- Test: `tests/test_bt_state.cpp`, `tools/tests/test_hmi_popups.py`

**Interfaces:**
- Consumes: Task 1 popup stack (including `0x2a` / `0xdc` prio `90` wake `1` `auto_ms=10000` "Do not forget your phone" on ignition-off) and Phase 3c Phone/BT pages.
- Produces: 14 registered Phone/Info/Voice Dial popup screens (`0x90`, `0x91`, `0xb7`, `0xb8`, `0xba`, `0xbb`, `0xc0..0xc3`, `0xc5..0xc7`, `0xdc`).

- [x] **Step 1: Add failing host tests (`test_phone_info_voice_popups` in `tests/test_bt_state.cpp`) and live test (`PopupParity.test_phone_and_voice_popups` in `tools/tests/test_hmi_popups.py`)**
  Cover favorite/profile delete confirmations (`0xb7`/`0xb8`/`0xba`/`0xbb`), dial failed / no line (`0x90`/`0x91`), phone battery/contact/service info popups (`0xc0..0xc3`, `0xc5`), "Do not forget your phone" (`0xdc` on ignition-off), and voice dial error/not-supported (`0xc6`/`0xc7`).

- [x] **Step 2: Run host test to verify it fails**
  Run: `./tools/build_hmi.sh --host-tests --no-assets`
  Expected: FAIL.

- [x] **Step 3: Port all 14 Phone/Info/Voice Dial popup pages**
  Port each screen from `docs/decompiled/5624/hmi/functions/`, wire `VBTProxy` / Phone page callers, and register all 14 screens in `pagemanager.cpp` and `CMakeLists.txt`.

- [x] **Step 4: Run host tests, ABI build, and live Phone/Voice popup parity test**
  Run: `python3 src/hmi/tools/gen_trace.py && ./tools/build_hmi.sh && ./tools/build_hmi.sh --host-tests --no-assets`
  Run: `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_popups.PopupParity.test_phone_and_voice_popups -v`
  Expected: PASS.

- [x] **Step 5: Commit**
  Commit on `main`: `hmi: implement Phone, Info and Voice Dial popups (Phase 3g Task 7)`.

---

### Task 8: Full Verification, Audit, Documentation & Plan Archival

**Files:**
- Modify: `README.md`, `AGENTS.md`, `src/hmi/README.md`, `src/hmi/TRACE.json`, `docs/hmi-internals.md`, `docs/ipc-and-vgw.md`
- Move: `docs/superpowers/plans/2026-12-28-hmi-phase3g-popups.md` → `docs/superpowers/plans/completed/2026-12-28-hmi-phase3g-popups.md`

- [x] **Step 1: Audit all `TODO(phase3g)` markers**
  Run: `grep -rn "TODO(phase3g)" src/hmi/`
  Expected: zero matches (every Phase 3g TODO resolved; any Phase 3h/3i/3j boundary explicitly tagged with its owning phase).

- [x] **Step 2: Run all offline gates**
  ```sh
  unset RCD330_QEMU_TESTS
  python3 src/hmi/tools/gen_trace.py
  python3 src/hmi/tools/gen_trace.py --check
  ./tools/build_hmi.sh
  ./tools/build_hmi.sh --host-tests
  python3 -m unittest discover -s tools/tests -p 'test_hmi_*.py' -v
  python3 -m unittest tools.tests.test_mqb_car_bap -v
  git diff --check
  ```
  Expected: 0 failures; all ABI/trace/host/Python tests pass.

- [x] **Step 3: Run live QEMU popup parity suite on PQ and MQB (and spot-check Phone/Car/System Setup regressions)**
  ```sh
  RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=pq python3 -m unittest tools.tests.test_hmi_popups -v
  RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_popups -v
  ```
  Require ≥ 99.5% matching pixels on every stable unmasked frame and exact ordered VMF commands. Document any fixture limits or skips explicitly.

- [x] **Step 4: Update documentation, verify all relative links, archive plan, and commit on `main`**
  Update `README.md`, `AGENTS.md`, `src/hmi/README.md`, `docs/hmi-internals.md`, and `docs/ipc-and-vgw.md` with the Phase 3g popup coverage matrix, updated `TRACE.json` count, and measured PQ/MQB results. Confirm zero broken relative links and zero `file://` links. Move this plan to `docs/superpowers/plans/completed/2026-12-28-hmi-phase3g-popups.md` with completion summary and commit on `main`.
