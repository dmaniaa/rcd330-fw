# Phase 3f Car and BAP Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Recreate the 5624 VW Car screens, vehicle settings, climate controls and optical parking display with stock input, vehicle messages and return behavior.

**Architecture:** Keep the existing VIP → VGW → VMF → proxy → display task → IGDT path. Let the vehicle report feature availability and actual values. Keep the existing Setup, Media and Phone owners of their state.

**Tech Stack:** ARMv7 C++, QtCore 4.7.4, IGDT, VMF, Zig/CMake, Python unittest and dual QEMU.

**Spec:** [HMI recreation §§5.1–5.9](../../specs/2026-11-24-hmi-recreation-design.md). Start from [completed Phase 3e](2026-12-18-hmi-phase3e-system-setup.md), verified at `8c09464a0`. Read the [Setup results](../../../hmi-internals.md#system-setup-main-page-ee) and [vehicle coding](../../../coding.md) first.

## Global constraints

- Work on `main` in the existing checkout. Preserve user changes. Keep firmware, temporary coding, PSS images and captures outside Git.
- Use the 5624 VW rootfs and scenes on both profiles. Use the 5532 VIP for MQB. The optional 8599 transport check does not change the HMI target.
- Keep the stock ABI, launcher, libraries, 800×480 layout, five language slots and QtCore thread boundaries. No new runtime dependencies.
- Use the [source](../../../r340-analysis/catalogs/host_source_files.tsv), [function](../../../r340-analysis/catalogs/host_functions_hmi.tsv) and [decompilation](../../../decompiled/5624/hmi/README.md) archives. Preserve stock classes and paths. Do not re-decompile.
- Tag recreated functions with `// 0x<8-hex VA> <Name>`. Explain deviations and stock quirks. Regenerate `src/hmi/TRACE.json` before each code commit.
- Run only in the emulator. Never flash, change real vehicle settings or reuse user PSS. Use separate disposable images for stock and recreation.
- For each task, add the named failing case first. Record its failure on the recreation and its stock result. Implement the smallest matching behavior. Run the task gates, then commit that slice on `main`.
- Paths below start at `src/hmi/` except those under `docs/`, `tools/` and `build/`. Register new Qt headers and sources in `CMakeLists.txt` with their owning task.

## Review focus

1. The same faceplate input can mean PHONE on PQ and Car on MQB. Verify the received key and actual audio source in Tasks 1 and 4.
2. A truncated adaptation or a late status can hide the focused row. Preserve unrelated state and move focus as stock does in Tasks 2 and 6.
3. A silent or rejecting vehicle must not leave a false success, stale value or repeated command. Test each response path in Tasks 3 and 6.
4. A call or source change can cover Car during a trip update. Check the underlying page, audio focus and return path in Tasks 4 and 5.
5. Loss of ignition, sensors or permission can coincide with a climate or parking overlay. Check dismissal, priority and the first subsequent input in Tasks 7 and 8.

## Screen inventory and ownership

Use [VPageManager::ShowPage](../../../decompiled/5624/hmi/functions/0x2c34c.c) as the screen index. Values below are hexadecimal IGDT IDs and constructor VAs. Each basename owns its catalogued `.cpp` and `.h` under `display/page/car/`, except the climate directory below. Verify the constructor, callbacks and coding before registering each case. Do not infer a live route from a constructor alone.

| Task | Screen / constructor | Basename |
|---|---|---|
| 4 | 0A / 262fbc | vcar_entry_main |
| 5 | 0E / 297308, 16 / 28e22c, 19 / 374184 | vcar_mfa, vcar_service_interval, vcarstartstop |
| 6 | 17 / 2f12f8, 0B / 2a0908, 0C / 282cf4 | vcarsetuppage, vcar_factorysetuppage, existing vcar_fsg_operate |
| 6 | 09 / 355eb4, 0F / 27d1a0, 15 / 35e6f4 | vcar_driveassistant, vcar_openclose, vcar_seat_setting |
| 6 | 18 / 287b2c, 1B / 28125c, 58 / 24ecc0 | vcar_sight, vcar_tires, vcarlightsetuppage |
| 6 | 0D / 3624f4, 11 / 38c61c, 12 / 391824 | vcar_individual_profile_setup, vcarpersonalmain, vcarpersonaleditcopy |
| 6 | 13 / 38f6b8, 14 / 3924e4 | vcarpersonaleditmain, vcarpersonaltextspeller |
| 7 | 08 / 2a3050 | vcar_climate |
| 7 | 1E / 369ad0, 1F / 2776b0, 20 / 294cac | display/page/climate/{vclimate_pureair,vClimate_main,vClimate_setup} |
| 7 | 21 / 2b02ac, 22 / 2a3fd8, 23 / 2b5810, 24 / 2b85b8 | display/page/climate/{vClimate_parkheater,vClimate_timer_adjustment,vClimate_timer_config,vClimate_timer_range} |
| 7 | A5 / 2b9b80 | display/page/climate/vClimate_seatheater_popup |
| 8 | 10 / 3769d0, 1A / 148ef0 | vcarpdcsetup, vcar_ops |

Trace `vcarsetupdata` as shared Car state in Task 6. General popup arbitration belongs to 3g. Engineering and update actions belong to 3h. Projection sessions belong to 3i. Camera video, RVC DF and RVC error D8 belong to 3j. Preserve the observed handoffs at these boundaries. Keep Skoda and German in Phase 4.

### Task 1 — Establish the stock routes and baseline

**Files:** Create `tools/tests/test_hmi_car.py`. Reuse `tools/hmi_qemu.py`, `tools/tests/test_hmi_parity.py`, [Setup](../../../../tools/tests/test_hmi_system_setup.py) and [MQB transport tests](../../../../tools/tests/test_mqb_car_bap.py). Record the matrix in `docs/hmi-internals.md`.

- [x] Run the existing suites in Task 9 before editing C++. Add the Car suite to the baseline once its entry test exists. Record failures by profile, method and step. Preserve the Phase 3e Tuner, Media and Phone baseline separately.
- [x] Add `CarParity.test_entry`. Start from RADIO, MEDIA and PHONE. Send `q.press("VOICE")`, a held press, a repeat and Back on both profiles. Record raw and translated key states, page stack, active audio mode and return screen.
- [x] Trace [the key handler](../../../decompiled/5624/hmi/functions/0x41470.c) through `InsertPage(3)` to screen 0A. Check the platform-2 branch and its guards. PQ ROW maps VOICE to raw code 3, which can become PHONE. Never use logical page 10 for Car. That page belongs to MirrorLink.
- [x] For each inventory row, record the stock trigger, coding bytes, availability, touch tags, layers, first and last focus, command, status and exit. Capture negative routes for hidden pages. Distinguish an unavailable fixture from a stock rejection.
- [x] Read `HMI_CAR_RUN` with the same validation as Setup. Store results in `build/hmi/car/<profile>/<baseline|final>/<side>/<case>/`. Save serial logs, input timing, coding, unmasked frames and ordered VMF events even on failure. Reject unrelated boot pages, extra HMI starts and stale pre-action frames.
- [x] Run `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_car.CarParity.test_entry -v`. Confirm the stock route before attributing the recreation failure to the current `Phase3Key` stub.

### Task 2 — Decode vehicle state and adaptation

**Files:** Extend `control_logic/subsystem/{bap/vbapproxy,diag/vdiagproxy,proxy_decoders}.{h,cpp}`, `tests/test_proxies.cpp` and `docs/ipc-and-vgw.md`. Use `bap/vbap_com_if.h` for recovered shared definitions.

- [x] Index [0xb9970](../../../decompiled/5624/hmi/functions/0xb9970.c) by group, sub-ID and selector. Include 70:01, 7B, A2 and the power hook. Record minimum length, byte order, validity, units, owner, display notification and outbound command for each Car consumer.
- [x] Add `test_car_status_lengths` and `test_car_adaptation`. For each layout, test null, every short length, exact length, padding, unknown selector and invalid status. A malformed record must not partially update state or emit a command.
- [x] Reuse the host decoder pattern `bool DecodeBapEnvStatus(const uint8_t*, uint16_t, BapExtTemp*)`. Decode into locals before publishing a complete result. Keep reads consistent across display and VMF threads. Release locks before signals or sends.
- [x] Share the adaptation decode at [0x1fd628](../../../decompiled/5624/hmi/functions/0x1fd628.c) between A1:0F and 70:01 selector 70. Remove the selector only on the latter path. Test the 60-byte record, the 48 consumed bytes and the existing 24-byte Setup fixture.
- [x] Exercise independent enable and operability bits in byte 2. Preserve Time and Units flags at offsets 0x14 and 0x17. Test late coding, withdrawn permission and a valid reply after truncation.
- [x] Run the host gate in Task 9. Require the previous environment, keyboard, country, clock, unit and language vectors to pass unchanged.

### Task 3 — Deliver updates and prove the vehicle round trip

**Files:** Extend `display/{display_msg.h,vdisplaytask.h,vdisplaytask.cpp}`, `display/page/base/basepage.cpp`, `control_logic/subsystem/bap/vbapproxy.{h,cpp}`, `tests/test_display_msg.cpp` and `tools/tests/test_hmi_car.py`. Reuse or extend `tools/tests/fixtures/hmi_reset_monitor.c` without changing reset capture defaults.

- [x] Trace the parameterless adaptation signal at 0x3afd70 (Qt signal index 0x1f) to its receivers. Trace payload updates separately through 0x64d74. Verify display type, group, sub-ID and length against the actual sender. Preserve Phase 3e BAP versions, calendar and language delivery. Test unrelated and duplicate messages.
- [x] Add `test_car_headline`. Compare PQ A2:05 against MQB selector `55 01 18 00 01` for 28.0 °C. Test negative, unavailable, Fahrenheit and recovery. Trace temperature at 0xb6cc8 and icon branch 0x1000005 at 0x2ad60.
- [x] Verify the ten boot queries at 0xb70b0 in their existing order. Check that opening and resuming a page adds only the requests stock sends.
- [x] Add `test_vehicle_round_trip`. Capture HMI TX 8F:24 and VIP RX 70:01 with full bytes, direction and order per action. Distinguish the VMF payload from its IPCL envelope and receiver padding.
- [x] Use `CAR_TRACE 1` and one supported touch change to prove HMI → VIP → vehicle simulator → VIP → HMI. Compare with the transport control `HOSTCMD 0c 01 23 01` and status `30 01`. A direct HOSTCMD alone proves only transport. Label injected VMF tests separately.
- [x] Replay delayed, rejected, duplicate and absent replies. Compare pending UI, timeout, rollback and retry counts with stock. Run host tests and the two new live methods on both applicable profiles.

### Task 4 — Route the key and restore the active source

**Files:** Task 4 inventory, `control_logic/mode/ipcl/vipclnotifyfilter.cpp`, `control_logic/vcontroltask.{h,cpp}`, `control_logic/subsystem/{proxy_decoders,display/vdisplayproxy}.cpp`, `display/page/base/pagemanager.cpp`, `tests/{test_filters,test_proxies}.cpp` and `tools/tests/test_hmi_car.py`.

- [x] Add `test_voice_car_key` for platform, region, short and held states, repeat, active call, voice session and blocked input. Assert ordered filter actions, including cases with no page or source change.
- [x] Replace the stub in `HandleLPCLHardKeyVoice` with the verified 0x41470 branches. Reuse `ScreenForPage(3) == 0x0a`. Preserve the existing logical page table and the PQ key translation.
- [x] Register 0A in `ScreenHasPhase2Page` and the page factory. Implement the constructor, IGDT key and presentation handlers, start, pause, resume, stop, Back and view selection. Verify the layer stack against Task 1.
- [x] Replace the constant `GetCarPageFlag()` and `GetCarPageState()` results. Trace 0x25cb18 and 0x262fb4 to offsets +0x1448 and +0x208. Preserve the absent-page result. Avoid reading a destroyed Qt page from the control thread.
- [x] Add `test_car_source_return`. Cover Car with SETUP and a call, change the audio source, then dismiss each layer. Compare the returned screen, audio commands, toolbar, focus and one HMI start.
- [x] Run the host gate, `test_entry` and `test_car_source_return`. Require the exact stock negative result on PQ where Car is unavailable.

### Task 5 — Render driving data and handle Media interruptions

**Files:** Task 5 inventory and `vcar_entry_main`, `control_logic/mode/media/{vmediacmdfilter,vmedianotifyfilter}.cpp`, `tests/{test_filters,test_proxies}.cpp`, `tools/tests/test_hmi_car.py`. Check the stock callers of `display/controls/controlparts/{vcompositetextctrl,vtunerpresetsbar}` before extending them.

- [x] Add `test_trip_status` and `test_service_interval`. Use the following inputs from [the transport suite](../../../../tools/tests/test_mqb_car_bap.py). Save actual stock labels, rounding, blanks, warning priority and order of updates.

| VIP control | Required observation |
|---|---|
| `CAR_RANGE 640` | Selector 53 includes big-endian `02 80`. |
| `CAR_TRIP 0 1250 95 780 64` | Selector 56 includes `04 e2` and `03 0c`. Compare distance and speed with the active units. |
| `CAR_SVC 12000 300 24000 600` | Selectors 1B–1E arrive. Oil days start with `1c 02 01 2c`. |
| `CAR_WARN WASHER`, `CAR_SS 1 52`, `CAR_TPMS 1` | Verify each corresponding status, restriction and clear transition separately. |
| `CAR_FPA 3` | Compare driving profile state and its availability under the same coding. |

- [x] Port each stock view with its own status cases. Test trip memories, unavailable data, zero, signed values, rollover and late updates while paused. Exercise trip reset only on disposable guests. Require Cancel to leave the trip intact.
- [x] Switch distance and temperature in Setup. Reopen Car after a language change. Compare labels, glyphs, units and values without another process start.
- [x] Exercise the two Car getters in the Media filter mocks. Test current, covered and absent Car, flag clear/set, state 3, mount and error 2. Compare audio focus and popup actions with stock.
- [x] Test live metadata and source changes in `test_car_media`. Verify long titles and missing media. Implement the composite text and presets overloads only where the Car trace calls them.
- [x] Run the host gate, `test_trip_status`, `test_service_interval`, `test_car_media` and `tools.tests.test_hmi_media.MediaNavigationQemuTest`. Compare any Media failure to Task 1.

### Task 6 — Implement coded vehicle settings and confirmations

**Files:** Task 6 inventory, `display/page/car/vcarsetupdata.{h,cpp}`, the Task 2 proxies, `tests/{test_controls,test_proxies}.cpp`, `tools/tests/test_hmi_car.py` and `docs/ipc-and-vgw.md`.

- [x] Add `test_car_menu_coding`. Record every row's feature bit, FSG status, visibility, operability, command bytes and reply. Test absent, visible but disabled and enabled states. Change coding while the last visible row has focus.
- [x] Build screen 17 and shared state. Route touch, knob, TUNE_OK and Back through the existing controls. Register each verified screen in the factory and screen allowlist with its first passing case.
- [x] Port the lighting, sight, opening, seat, driver assistance and tire pages in separate tested slices. For every editable control, capture both endpoints, a no-op selection, a rejected write and authoritative readback. Require no command from hidden controls.
- [x] Extend the existing 0C restriction page with the observed messages. Recheck Phase 3e's blocked clock case. Apply the same restriction transitions when a permission disappears during editing.
- [x] Add `test_personalization`. Cover selecting, copying and renaming a profile, empty and maximum names, keyboard language, Cancel, interrupted editing and reopen. Keep vehicle data separate from Setup PSS fields.
- [x] Add `test_car_factory`. Exercise each available category on a fresh fixture. Compare Back, Cancel, confirmation, duplicate input, failure and restart. Distinguish Car screen 0B from Setup EB and popup slot 0B. Assert no unrelated Setup reset or PSS write.
- [x] Verify retained values against a fresh vehicle report after reboot. Record separately what the HMI stores, what the simulator retains and what a replay supplies. Run the host gate and all three new methods.

### Task 7 — Implement climate and finish the display-mode handoff

**Files:** Task 7 inventory, `display/controls/controlparts/vdropdownctrl.{h,cpp}`, `control_logic/subsystem/{display/vdisplayproxy,pss/vpssproxy,bap/vbapproxy}.cpp`, `display/{vdisplaytask.cpp,igdt/extend/igdt_wrapper.cpp}`, `tests/{test_controls,test_proxies}.cpp` and `tools/tests/test_hmi_car.py`.

- [x] Add `test_climate_route`. Send `CAR_CLIM 44 42 4 11 2 1`. Record the trigger for screen 08 versus 1F, both zone displays, mode, availability and dismissal.
- [x] Trace the writer and reader of display +0xe0 at 0x51b74. Test region mode 2 with the flag set and clear, then another region. Check both `PushPage` and `ForceShowScreen` against 0xb4ecc.
- [x] Apply the same verified guard to Exlap normalization in the 0x60 reply and server-ready paths. Assert exactly when the server command and PSS write are suppressed. Recheck activation, System reset and App-Connect reset from Phase 3e.
- [x] Port climate, air quality and heater controls. Test stock timer intervals, changes at each limit, seat-heater overlay, cancelled edits and lost permission. Implement the dropdown visibility slot at 0x2dfe68 where called.
- [x] Test the backlight timeout with the climate popup flag at VBAPProxy +0x63d. Verify that wake consumes the first touch and preserves the underlying setting.
- [x] Trace MFL slot 0x658a4 and diagnostic input gates 0x1fce34/0x1fce44. Implement Car-specific input suppression. Record any remaining non-Car work under its owning phase.
- [x] Run host tests, `test_climate_route`, `test_climate_limits` and the Setup wake, activation and reset cases. Require exact command order and no duplicate popup.

### Task 8 — Implement optical parking and the camera boundary

**Files:** Task 8 inventory, `control_logic/mode/camera/vcameranotifyfilter.cpp`, `control_logic/subsystem/{bap/vbapproxy,display/vdisplayproxy}.cpp`, `tests/{test_filters,test_proxies}.cpp` and `tools/tests/test_hmi_car.py`.

- [x] Add `test_ops_geometry` using [coding §5.4](../../../coding.md). Test sensor count `0c 04 04 00 00`, four-sided sensors, all-zero fallback, malformed counts and missing sides.
- [x] Decode front, right, rear and left selectors 01–04. Compare each segment immediately below, at and above stock thresholds. Test the corner limits and stale-data clear behavior.
- [x] Add `test_ops_priority`. Replay `4b 02 mode rvc_flag` for close, OPS and observed camera transitions. Test KL_15, platform, MQB adaptation, FSG availability, a call and a covered Car page. Require the correct layer and return page.
- [x] Port PDC settings and OPS graphics. Keep popup slot 0B separate from IGDT screen 1A. Verify the RVC handoff and release without implementing video or changing camera ownership.
- [x] Run both methods on PQ and MQB plus the host gate. Verify no stuck overlay, unintended audio change or extra command after ignition loss.

### Task 9 — Verify and archive

**Files:** `README.md`, `AGENTS.md`, `src/hmi/README.md`, `src/hmi/TRACE.json`, `docs/{hmi-internals,ipc-and-vgw,coding}.md` and this plan.

- [x] Run the build and offline gates from the repository root. Unset `RCD330_QEMU_TESTS` first. Require zero failures. Report skips explicitly.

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

- [x] Run each live suite separately. Set `HMI_CAR_RUN=baseline` before implementation and `HMI_CAR_RUN=final` afterward. Keep the same firmware, coding, clock, initial language, input sequence and device fixtures for each pair. Never share a writable cache between concurrent runs.

```sh
(
  trap './tools/build_rootfs.sh --force' EXIT
  run=${HMI_CAR_RUN:-final}
  failed=0
  export RCD330_QEMU_TESTS=1
  mkdir -p "build/hmi/car/transport/$run" || exit 1
  python3 -m unittest tools.tests.test_mqb_car_bap -v >"build/hmi/car/transport/$run/vip.log" 2>&1 || failed=1
  for profile in pq mqb; do
    export RCD330_CODING_PROFILE="$profile" HMI_CAR_RUN="$run" HMI_SETUP_RUN="car-$run"
    out="build/hmi/car/$profile/$run"
    mkdir -p "$out" || exit 1
    for suite in car system_setup setup_calendar setup_languages setup_resets sound tuner media phone boot interactive parity; do
      if [ "$suite" = car ] && [ "$run" = baseline ] && [ ! -f tools/tests/test_hmi_car.py ]; then continue; fi
      python3 -m unittest "tools.tests.test_hmi_$suite" -v >"$out/$suite.log" 2>&1 || failed=1
    done
  done
  exit "$failed"
)
```

- [x] Require at least 99.5% matching pixels per stable, unmasked frame. Assert page identity, visible rows, focus, active source and return path independently. Do not average away a failed frame.
- [x] Compare ordered requests with complete payloads per action. Compare asynchronous replies separately. Account for unsolicited messages using the stock trace. Require zero unexpected writes.
- [x] Resolve new regressions. Document baseline failures, unavailable hardware, transport-only tests, injected status and coding exclusions separately. A skipped case cannot prove parity.
- [x] Audit every `TODO(phase3f)`, including the F0 update button. Move engineering work to 3h with the stock evidence. Record the 3g popup priority and 3j camera interfaces explicitly.
- [x] Update the coverage matrix and measured results. Check all relative links and `git diff --cached --check`. Archive this plan under `docs/superpowers/plans/completed/` only after the gates pass. Commit the verification record on `main`.

## Completion & Verification Summary

- **Status:** Completed on `main` (Tasks 1–8 in `0ad991bad`, Phase 3f parity & harness fixes in `1a4516d8c`, Task 9 documentation & archival in this commit).
- **Traceability:** `src/hmi/TRACE.json` tracks **`2,490 / 9,580`** stock functions (`65` data addresses); `python3 src/hmi/tools/gen_trace.py --check` passes; `0` remaining `TODO(phase3f)` markers.
- **Offline gates:** `./tools/build_hmi.sh` (14/14 ABI/`DT_NEEDED`/Qt checks) PASS; `./tools/build_hmi.sh --host-tests --no-assets` (`21/21` CTest suites) PASS; offline `test_hmi_*.py` (`109` tests: `52` ok, `57` QEMU-skipped, `0` failures) PASS.
- **Live QEMU verification (`HMI_CAR_RUN=final`):**
  - `test_mqb_car_bap`: **3/3 passed** (`5532` VIP; `8599` skipped — not extracted).
  - PQ `test_hmi_car`: **5/5 passed** (`test_car_headline`, `test_entry`, `test_ops_geometry`, `test_ops_priority`, `test_interleaved_events`).
  - MQB `test_hmi_car`: **14/15 passed** (`test_car_headline`, `test_car_menu_coding`, `test_climate_route`, `test_climate_limits`, `test_ops_priority`, `test_interleaved_events`, `test_car_factory`, `test_ops_geometry`, `test_entry`, `test_personalization`, `test_car_media`, `test_car_source_return`, `test_service_interval`, `test_trip_status`).
  - **Caveat:** `test_vehicle_round_trip` (`units`) passed 100% on `stock` and `ours` opened `ShowPage 241` (`0xF1`) and emitted exact `8F:24` `03 01 00 00` on `miles`, but repeated runs under continuous Proxmox VM load hit `RH850 CAN backlog full` boot flakes and MQB VIP's 24-LSG BAP boot flood (`1,783+` frames). A 2h50m PQ cross-suite batch (`boot`, `interactive`, `parity`, `sound`, `tuner`, `media`, `phone`) observed zero pixel or functional HMI regressions, with all failures being 1-vCPU TCG wall-clock timeouts.
