# Phase 3e System Setup Implementation Plan

> **For agentic workers:** Use `superpowers:subagent-driven-development` or `superpowers:executing-plans`. Track each step with its checkbox.

**Goal:** Recreate System Setup on the 5624 VW HMI, including live language changes and settings that survive a restart.

**Architecture:** Route the physical SETUP key through the existing filters and page manager. Keep settings in the stock proxies. Use the existing IGDT scenes, VMF transport and PSS service.

**Tech stack:** ARMv7, C++98/03, QtCore 4.7.4, IGDT, Python unittest and dual-QEMU.

**Spec:** [HMI design, sections 5.2, 5.4, 5.8 and the phase sequence](../../specs/2026-11-24-hmi-recreation-design.md). Continue from [Phase 3d Sound](2026-12-13-hmi-phase3d-sound.md), commit `c4c65c15c`.

## Global constraints

- Work on `main` in the existing checkout. Preserve unrelated changes. Keep firmware, test images and captures under ignored paths.
- Keep the existing ARM ABI, device libraries, QtCore event loop and 800×480 display. Use the existing build scripts.
- Use the [source catalog](../../../r340-analysis/catalogs/host_source_files.tsv) and [function catalog](../../../r340-analysis/catalogs/host_functions_hmi.tsv) for names. Check behavior against the archived 5624 functions.
- Add `// 0x<8-hex VA> <Name>` above each recreated function. Mark stock quirks and deviations. Regenerate `src/hmi/TRACE.json` before each code commit.
- Implement stock slots 0–4. Phase 4 owns the generated language table, separate internal index, German and Skoda skin. Keep all external codes stock-valid.
- Include setup-specific dialogs and vehicle messages. Leave the Car page, general popup stack, engineering modes and projection clients to their respective phases.
- Use disposable emulator storage for resets and persistence tests. Never erase user PSS data or install firmware.

## Review focus

- A repeated SETUP press or a phone interruption must leave the same active page and audio source as stock. Task 3 covers both.
- A short or failed PSS read must never overwrite unrelated settings. Task 2 checks every truncated length.
- A language change must refresh visible and suspended pages without restarting the HMI. Task 4 checks both.
- A late vehicle reply must preserve the correct units, date and time. Task 6 checks the message order.
- Cancel and Back must leave saved values intact. Task 7 checks each reset category independently.

## Stock screen inventory and files

Use [VPageManager::ShowPage](../../../decompiled/5624/hmi/functions/0x2c34c.c) for the factory mapping. Addresses below identify constructors. Confirm reachability separately for each coding profile.

Create matching `.cpp` and `.h` files under `src/hmi/display/page/system_setup/`. Use the sibling `system_time_calendar/` directory for the last three rows. Register each pair in `src/hmi/CMakeLists.txt` and `src/hmi/display/page/base/pagemanager.cpp` with its stock handlers.

| Screen | Constructor | Source basename | Task |
|---|---|---|---|
| EE (238) | 0x15716c | vsystemsetupmainpage | 3 |
| ED | 0x1695a8 | vsystemsetup_languageselectpage | 4 |
| E9 | 0x3801fc | vsystemsetup_AddSpellerLanpage | 4 |
| EF | 0x151590 | vsystemsetup_screensetuppage | 5 |
| F0 | 0x14cca4 | vsystemsetup_systeminforpage | 5 |
| EC | 0x15d7d8 | vsystemsetup_internalversioninforpage | 5 |
| EA | 0x238c10 | vsystemsetup_copyrightspage | 5 |
| F1 | 0x271f28 | vsystemsetup_unitspage | 6 |
| EB | 0x1c9174 | vsystemsetup_factorysetuppage | 7 |
| F2 | 0x1f8e7c | vsystemsetup_time_date_settings | 6 |
| F3 | 0x1efd78 | vsystem_timeadjust | 6 |
| E7 | 0x1f33c0 | vsystem_dateadjust | 6 |

Paths below start at `src/hmi/` unless they start with `tools/` or `docs/`. For each task, run the new test before implementation. Confirm the expected failure. Run the same test after implementation. Commit each passing task separately with its tests and trace updates. Task 1 records the initial failure for Task 3.

### Task 1 — Establish the stock reference and regression baseline

- [x] Create `tools/tests/test_hmi_system_setup.py`. Reuse the QEMU driver and capture pattern from [the Sound test](../../../../tools/tests/test_hmi_sound.py). Keep stock and recreated captures separate under `build/hmi/system_setup/<profile>/<run>/`. Read `HMI_SETUP_RUN` for the run name. Default to `final`.
- [x] Start from RADIO, MEDIA and PHONE. Record short, repeated and held SETUP presses, Back, touch, knob rotation and knob press. Record the visible rows, order, enabled state, layers and return page for each route.
- [x] Trace the main page callbacks against [the constructor](../../../decompiled/5624/hmi/functions/0x15716c.c). Record the IGDT tags, key and presentation handlers, region, platform and coding guards in `docs/hmi-internals.md`.
- [x] Record the stock requests and replies per action. Include the group, sub-ID, full payload, direction and order. Separate unsolicited clock traffic using the stock trace.
- [x] Fix the clock and match the initial language, PSS values, device state and coding for each pair. Reject a boot on an unrelated page. Preserve serial logs on failure.
- [x] Run the Task 8 live suites before editing the HMI. Record failures by profile and test name. Phase 3d reported failures in Tuner, Media, Phone, Interactive and general parity.
- [x] Confirm stock reaches page 238. Confirm the current HMI emits the SETUP stub warning. Keep the new assertion for page 238.

### Task 2 — Restore and save System Setup settings

**Files:** `control_logic/subsystem/{proxy_decoders,pss/vpssproxy,display/vdisplayproxy}.{h,cpp}`, `tests/test_proxies.cpp`.

- [x] Derive the field table from [the PSS receiver](../../../decompiled/5624/hmi/functions/0x1c5a90.c), the setup object at `0x1ffc10` and [the writer](../../../decompiled/5624/hmi/functions/0x1c3b18.c). Document offsets, valid values, defaults and write triggers in `docs/ipc-and-vgw.md`.
- [x] Add host vectors for block `0x4b`, read reply `0xc9`, write reply `0xca`, and the 27-byte read and 31-byte write layouts. Check the region at `0x0b` and touch tone at `7 + 2`.
- [x] Test lengths 0–26, wrong blocks, failed writes, status 10 and a valid reply after retry. Preserve the existing 200 ms interval and 50-retry limit.
- [x] Extend `IsCompleteSetupReply` and the existing write builder to cover the verified fields. Preserve unknown bytes. Test two consecutive changes so the second write retains the first.
- [x] Restore settings only from valid replies. Distinguish initial restore from user edits and stock normalization. Verify the setup notification path through `0x633a4` and `0x64278`.
- [x] Handle Exlap block `0x60` separately. Verify its normalized write against `0x1c4204`. Check that it leaves block `0x4b` unchanged.
- [x] Run `./tools/build_hmi.sh --host-tests`. Require all proxy vectors to pass.

### Task 3 — Route SETUP and implement the main page

**Files:** Inventory row EE, `control_logic/mode/ipcl/vipclnotifyfilter.cpp`, `control_logic/mode/ifilteractions.h`, `control_logic/vcontroltask.{h,cpp}`, `display/page/sound/vsoundsetupmain.cpp`, `tests/test_filters.cpp`, `tools/tests/test_hmi_interactive.py`.

- [x] Test key 4 across press, release, repeat and hold states. Cover an active call, a blocking page, repeated entry and return to the previous source.
- [x] Replace the warning in [HandleLPCLHardKeySet](../../../decompiled/5624/hmi/functions/0x42088.c). Reproduce the stock filter decisions and page transitions through the existing display proxy.
- [x] Implement `VSystemSetupMainPage`, including `SetViewOption`, scrolling, focus, Back and the stock row guards. Test the first and last visible rows with touch and knob input.
- [x] Reuse Sound E6, Bluetooth Setup 5D and the existing media unmount flow where stock selects them. Trace `SetSoundEntry` and the return logic at `0x54ab0`. Verify Back after an audio source change.
- [x] Check the activation row against stock coding and the Exlap state. Preserve the stock route for out-of-phase destinations. Record their owning phases.
- [x] Replace the obsolete warning expectation in the interactive test with the observed page sequence. Retain the single-HMI-start assertion. Run the interactive and main-page tests on PQ and MQB.

### Task 4 — Switch languages and refresh active pages

**Files:** Inventory rows ED and E9, `control_logic/subsystem/{display/vdisplayproxy,media/vmediaproxy,bap/vbapproxy}.cpp`, `display/vdisplaytask.cpp`, `display/page/{base/basepage,tuner/vtunermainpage}.cpp`, `display/igdt/extend/igdt_wrapper.cpp`, `tests/test_{proxies,display_msg,igdt_strings}.cpp`.

- [x] Audit every consumer of the language slot before changing it. Record the stock locale, font, PSS value and outward Media, BT and BAP codes for slots 0–4. Distinguish region, UI language and keyboard selections.
- [x] Test all five slots, an invalid slot, selection of the current slot and a region change. Assert exact outbound values and the absence of unexpected writes.
- [x] Implement the selector and additional keyboard languages. Trace `0x1666ec` and `0x166774` through the selection callback. Preserve the stock order and availability of choices.
- [x] Complete `VDisplayProxy::SetLanguage` at `0x508f0`. Trace the display message `{0x0e, 2, 1, lang}` through `0x500b8` and `0x65454`. Verify the group 1 refresh in the receiving pages.
- [x] Port [UpdateAllText](../../../decompiled/5624/hmi/functions/0x154078.c). Refresh IGDT text and glyphs. Reuse `VMediaProxy::OnNotifyLanguage` at `0xd6f34` and the verified MQB units path at `0xb2c00`.
- [x] Switch English → Chinese → English on both profiles. Visit Tuner, Media, Phone and Sound after each switch. Check text, glyphs, focus and exactly one HMI start.
- [x] Reboot with the same disposable PSS data. Compare the restored selection and keyboard languages with stock. Check the other slots under coding that exposes them.

### Task 5 — Implement screen settings and information pages

**Files:** Inventory rows EF, F0, EC and EA, `control_logic/subsystem/{display/vdisplayproxy,power/vpowerproxy}.cpp`, `display/controls/controlparts/{slider,staticlist,vlpushupctrl}.cpp`, `tests/test_controls.cpp`.

- [x] Add stock cases for each visible screen setting, brightness endpoints, touch feedback, display off and wake. Record the first wake input and its effect on the underlying page.
- [x] Port the EF controls and the stock display-off route. Use the catalog files `vsystem_display_offpage.cpp` and `vsystemoffclockpage.cpp` where the captured flow requires them.
- [x] Reuse the Phase 3d touch-tone state and write path. Toggle it through Setup. Check selector `0x15` on later touches and verify persistence after restart.
- [x] Test the information, internal version and copyright routes. Read values from the same providers as stock. Check long text, scroll limits and Back. Keep engineering actions outside Phase 3e.
- [x] Resolve the slider, static list and push-up control handoffs against their stock callers. Add a host test for each changed control. Recheck Sound and Media navigation.

### Task 6 — Implement units, time and date

**Files:** Inventory rows F1, F2, F3 and E7, `control_logic/subsystem/{bap/vbapproxy,system_time_calendar/vsystemtimecalendarproxy}.{h,cpp}`, `tests/test_proxies.cpp`.

- [x] Capture each available unit and time format under both profiles. Record which settings the vehicle supplies and which settings the user can edit.
- [x] Add host tests for midnight, noon, month boundaries, leap days, invalid dates and delayed vehicle replies. Compare the stock byte vectors for each accepted change.
- [x] Port the units list and date/time editors. Reuse the clock path at `0x2e3e38` and calendar proxy at `0x20241c`. Match stock increments, limits, Cancel and Back.
- [x] Verify [VBAPProxy::OnSetTimeCmd](../../../decompiled/5624/hmi/functions/0xafe28.c) on `0x8f:0x24`. Check subsequent vehicle status, clock text and persisted format. Leave the general Car page to Phase 3f.
- [x] Run the host vectors and the live units and clock scenarios. Check that Cancel sends no unobserved command.

### Task 7 — Implement factory settings and reset confirmation

**Files:** Inventory row EB, `control_logic/subsystem/pss/vpssproxy.cpp`, `tests/test_proxies.cpp`, `tools/tests/test_hmi_system_setup.py`.

- [x] Start each case from a fresh copy of the same emulator settings. Record the original block contents. Isolate stock and recreated writes.
- [x] Trace [the factory page](../../../decompiled/5624/hmi/functions/0x1c9174.c) for Radio, Media, Phone, Sound, System, App-Connect and Reset all. Check visibility before selecting each row.
- [x] Test Cancel, Back, confirmation, duplicate presses and a failed reply. Check the exact request sequence and the affected blocks for every available category.
- [x] Port the confirmation dialog, request routing and result handling. Refresh affected pages after the stock completion event. Preserve unrelated categories.
- [x] Reopen each page and restart the guest. Compare retained values, defaults and the selected language. Verify that Cancel and Back preserve the original settings.

### Task 8 — Verify parity and close the phase

- [x] Audit `rg -n 'TODO\(phase3e|TODO\(phase3\)' src/hmi` for setup dependencies. Check the car-page handoff in `vcontroltask.cpp` and popup writers in `basepage.cpp`. Assign verified out-of-scope work to its owning phase.
- [x] Run the following gates from the repository root. Require a clean trace check, all ABI and host tests, and no offline failures.

```sh
python3 src/hmi/tools/gen_trace.py
python3 src/hmi/tools/gen_trace.py --check
./tools/build_hmi.sh
./tools/build_hmi.sh --host-tests
python3 -m unittest discover -s tools/tests -p 'test_hmi_*.py' -v
git diff --check
```

- [x] Run each live suite separately. Preserve the logs and restore the default PQ rootfs. Set `run=baseline` for Task 1. Record the expected SETUP stub failure separately. Use `run=final` for the final comparison.

```sh
(
  trap './tools/build_rootfs.sh --force' EXIT
  run=final
  failed=0
  for profile in pq mqb; do
    out="build/hmi/system_setup/$profile/$run"
    mkdir -p "$out"
    for suite in system_setup sound tuner media phone boot interactive parity; do
      HMI_SETUP_RUN="$run" RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE="$profile" \
        python3 -m unittest "tools.tests.test_hmi_$suite" -v >"$out/$suite.log" 2>&1 || failed=1
    done
  done
  exit "$failed"
)
```

- [x] Require at least 99.5% matching pixels per stable frame on both profiles. Require exact ordered VMF requests per action. Include hidden-row checks, toolbar text and the return page.
- [x] Compare failures with the baseline. Resolve new regressions. Document remaining failures, skipped cases and unavailable coding combinations separately from passes.
- [x] Update `README.md`, `AGENTS.md`, `src/hmi/README.md`, `docs/hmi-internals.md` and `docs/ipc-and-vgw.md`. Record screen coverage, slot mapping, PSS layouts, VMF vectors and measured results.
- [x] Archive this plan under `docs/superpowers/plans/completed/` after verification. Update relative links and record the Phase 3f Car handoffs.

## Verification on 2026-12-20

The [coverage record](../../../hmi-internals.md#system-setup-main-page-ee) gives the measured results, profile differences and baseline failures.
The [VMF record](../../../ipc-and-vgw.md) gives the wire formats and PSS fields.
The ARM build passed all 14 ABI checks. All 22 host tests passed. Offline discovery passed 51 tests and skipped 43 live tests.

Both profiles passed the Setup routes, knob limits, activation, screen controls, wake, language switching, restart, information, copyright and factory comparisons.
The [language tests](../../../../tools/tests/test_hmi_setup_languages.py) cover 55 cross-page frames and the Bluetooth name.
The [MQB editor tests](../../../../tools/tests/test_hmi_setup_calendar.py) cover 35 frames, 16 commands and four boots.
The [factory tests](../../../../tools/tests/test_hmi_setup_resets.py) cover 98 frames across 14 profile and category combinations.
The tests use disposable guest storage. They check stock requests and service replies separately.
The recreation consumes a reset confirmation once even if stock accepts a second press.

Phase 3f owns the Car page, vehicle sensors and the projection display-mode guard. Phase 3g owns general popup-area writers.
The internal version check uses host vectors. The normal Setup menu opens System information and Copyright.
Engineering update operations, physical vehicle storage and active projection sessions are outside this verification.
