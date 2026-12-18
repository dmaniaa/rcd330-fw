# Phase 3d implementation plan — Sound

Use the retail `opt/audio_proc` daemon with the 5624 VW HMI. Integrate the `opt/bt` ringtone preview. Phase 3c already ported `VPhoneSetupInternalRingTonePage` `0x65` with its stock IGDT scene graph. Use the existing dual-QEMU RH850/SoC setup. Start from the [HMI design](../../specs/2026-11-24-hmi-recreation-design.md) and the [Phase 3c Phone and Bluetooth handoffs](2026-12-09-hmi-phase3c-phone-bt.md). Keep the C++98/QtCore ABI, stock VMF byte vectors, and function origin tags. Use the existing decompilation archive (`docs/decompiled/5624/hmi/functions/`).

### Task 1 — Stock traces, screen inventory, and control audit

- [x] Follow `Tuner Setup (0xfa) -> Sound`, `Media Setup (0x53) -> Sound`, and volume knob / mute / VIP `0x3f` updates through stock `VPageManager::ShowPage` (`0x2c34c`). Record every reachable control, dropdown, slider, popup, key handler, and coding/region guard (including PQ vs. MQB accent colors, speaker/fader availability, and region-specific normal volume popup layout).
- [x] Capture stock PQ and MQB serial traces (`VAudioProxy`, `0x3c`/`0x3d`/`0x3e`/`0x3f` VMF traffic) and reference screenshots across all Sound screens and volume popup states.

#### Stock evidence for handoff

| Screen | IGDT layer | Constructor | Key handler | Stock source basename |
|---|---:|---|---|---|
| `0xe6` (230) Sound Setup Main | 4 | `0x1b4ea0` | `0x1b4520` | `vsoundsetupmain.cpp` |
| `0xfe` (254) Volume Setup | 5 | `0x1b958c` | `0x1b6ad8` | `vsoundvolumesetup.cpp` |
| `0xf6` (246) Balance / Fader | 5 | `0x1bffd8` | `0x1bffd0` *(8-byte stub; no export)* | `vtonesetupfaderbalance.cpp` |
| `0xf7` (247) Treble / Mid / Bass | 5 | `0x1be810` | `0x1be808` *(8-byte stub; no export)* | `vtonesetuptmb.cpp` |
| `0xde` (222) Normal Volume Popup | 24 | `0x14c0ac` | `0x14b9ec` *(8-byte stub; no export)* | `vsoundnormalvolumepopuppage.cpp` |

- Shared Sound state helper: `VSoundSetupData` (`display/page/sound/vsoundsetupdata.{h,cpp}`, `0x249a50` / `0x249ab8`) tracks cursor-show and transition-source (`SetSoundEntry`) flags across Sound pages.
- All five Sound screens use stock IGDT scene-graph layouts and target full 800×480 pixel parity (`>= 99.5%` within `+-4`/channel) against stock `opt/hmi` under both PQ (red accent) and MQB (blue accent) coding.
- Three stock controls used by `0xfe` (`VSoundVolumeSetup`) and `0xf7` (`VToneSetupTMB`) are not yet ported in `src/hmi/display/controls/controlparts/` and must be recreated before those pages:
  - `VExpandButtonCtrl` (`0x2f4090`, `display/controls/controlparts/vexpandbuttonctrl.{h,cpp}`)
  - `VIgdtExpandSliderCtrl` (`0x2e7e18`, `display/controls/controlparts/vigdtexpandsliderctrl.{h,cpp}`)
  - `VIgdtListExpandSliderCtrl` (`0x2e8ba8`, `display/controls/controlparts/vigdtlistexpandsliderctrl.{h,cpp}`)
- `VToneSetupTMB` (`0xf7`) is gated behind `Preset GEQ == Custom (5)` on `VSoundSetupMain` (`0xe6`), and `OnRestBtnClicked` (`0x1bfa64`) resets Bass/Middle/Treble to `9` (`0` dB in the `0..18` wire range).
- `VSoundNormalVolumePopupPage` (`0xde`, `VDisplayProxy` popup slots `0x88` / `0x89`) adjusts its progress bar (`m_valueback`/`m_valuefront`) and text (`m_volumetext`) geometry by `VAppConnectProxy::GetRegionMode()` (`0` vs. non-zero) and registers `hmi_popup_volume_event_handler` / `focus_handler` / `present_handler` (`0x14b940`).
- [ShowPage switch](../../../decompiled/5624/hmi/functions/0x2c34c.c) · [Sound Setup Main ctor](../../../decompiled/5624/hmi/functions/0x1b4ea0.c) · [Volume Setup ctor](../../../decompiled/5624/hmi/functions/0x1b958c.c) · [Balance/Fader ctor](../../../decompiled/5624/hmi/functions/0x1bffd8.c) · [TMB ctor](../../../decompiled/5624/hmi/functions/0x1be810.c) · [Normal Volume Popup ctor](../../../decompiled/5624/hmi/functions/0x14c0ac.c)

### Task 2 — Complete `VAudioProxy`, audio filters, priority queue, and VMF contracts

- [x] Port the remaining `VAudioProxy` (`0x46700..0x4b500`) state, getters/setters, and TX senders in group `0x3e` (`0x00` primary vol, `0x02` max-on vol, `0x03` APS attenuation, `0x04` HMI mute, `0x06` AVC/GALA, `0x07` AUX level, `0x08` BT audio level, `0x09` iPod level, `0x0a` geometry/sound position, `0x0b` balance, `0x0c` fader, `0x0d` preset GEQ, `0x0e` bass, `0x0f` middle, `0x10` treble, `0x11` loudness, `0x12` mic gain, `0x15` system tone, `0x16` factory reset, `0x17` get mute status, `0x19` get all audio settings, `0x1c` volume announcement) plus group `0x3c` (`0xc2` connect, `0xc3`/`0xc4` remove).
- [x] Complete `VAudioProxy::RecieveVmfMsg` (`0x49f24`) for all `0x3f` status selectors (`0x00`, `0x02`, `0x03`, `0x04`, `0x06`–`0x09`, `0x0b`–`0x13`, `0x15`, `0x19`), `0x3d` connection state/results, status-line mute icon notification (`0x502b0`), volume-0 media pause/resume (inside `0x49f24` at label `LAB_0004a798`), `+0x45` pause-mute flag (`0x46e94`), `+0x49` flag (`0x472dc`), and `VDisplayTask::PostAudioSubsystemMsg` forwarding (`kDisplayMsgAudio = 6`, already defined in `display_msg.h`; Qt signal emitter `0x3af898`).
- [x] Complete `VAudioCmdFilter` (`control_logic/mode/audio/vaudiocmdfilter.{h,cpp}`) and `VAudioNotifyFilter` (`vaudionotifyfilter.{h,cpp}`) for tuner-band refresh (`0xaf394`), AUX (`0x0c`), No-Media (`0x11`), and phone/audio source transitions, and wire stock `ShowPopPage(0x88)` triggers across `VControlTask` (`0x32ab8`, `0x34630`), `VPowerProxy` (`0x576b0`, `0x5bab4`), and `VBTProxy` (`0xca6b8`).
- [x] Port the stock audio priority queue (`0x368ac`, `0x36c10`), 17 channel registrations (`0x467c4`), secondary audio channel (`0x47128`), `RemoveAudioMode` (`0x484f0`), `Reflash` (`0x48428`), `0x46fc8` prev-media reset, and `0x4b0c8` / `+0x05` source recovery. Add portable host-tested decoders, queue state transitions, and TX vector tests under `src/hmi/tests/`.

- Stock `VAudioProxy::Init` (`0x46b80`) registers 17 primary channels into queue `+0x0c` and 2 slots into secondary queue `+0x10` (`0x368ac` / `0x36c10`). `RecieveVmfMsg` forwards handled messages to `VControlTask` (`0x308d8`) and posts a type `6` (`kDisplayMsgAudio`) `DISPLAY_MSG` (`[grp, sub, payload...]`) to `VDisplayTask` (`0x3af898`).
- [Stock VAudioProxy receiver](../../../decompiled/5624/hmi/functions/0x49f24.c) · [Queue ctor](../../../decompiled/5624/hmi/functions/0x368ac.c) · [Queue clear](../../../decompiled/5624/hmi/functions/0x36c10.c) · [Secondary channel](../../../decompiled/5624/hmi/functions/0x47128.c) · [InsertAudioMode](../../../decompiled/5624/hmi/functions/0x4875c.c) · [RemoveAudioMode](../../../decompiled/5624/hmi/functions/0x484f0.c)

### Task 3 — Port Sound controls and screens (`0xe6`, `0xfe`, `0xf6`, `0xf7`, `0xde`)

- [x] Port `VExpandButtonCtrl` (`0x2f4090`), `VIgdtExpandSliderCtrl` (`0x2e7e18`), and `VIgdtListExpandSliderCtrl` (`0x2e8ba8`) under `src/hmi/display/controls/controlparts/` and wire any required `ControlCreator` helpers.
- [x] Port `VSoundSetupData` (`vsoundsetupdata.{h,cpp}`), `VSoundSetupMain` (`vsoundsetupmain.{h,cpp}`), `VSoundVolumeSetup` (`vsoundvolumesetup.{h,cpp}`), `VToneSetupFaderBalance` (`vtonesetupfaderbalance.{h,cpp}`), `VToneSetupTMB` (`vtonesetuptmb.{h,cpp}`), and `VSoundNormalVolumePopupPage` (`vsoundnormalvolumepopuppage.{h,cpp}`) under `src/hmi/display/page/sound/`.
- [x] Register all five page factories in `VPageManager` (`pagemanager.cpp`), wire their IGDT key/focus/present handlers (including `0xfe` / `0x1b6ad8` knob-count integration with `VKnobDriver`, and `// Stock 0x... (no decompile export)` comments on the 8-byte stub key handlers `0x1bffd0`, `0x1be808`, `0x14b9ec`), and check rotary-knob focus, touch sliders, 2D balance/fader crosshair dragging and centre pause, EQ preset dropdown, TMB reset, and volume popup auto-dismissal.
- [x] Check PQ (red) and MQB (blue) accent styling (`0x61758` color overrides) matches stock `opt/hmi` pixel-for-pixel across every screen.

### Task 4 — Close `TODO(phase3d)` handoffs across Tuner, Media, Display, Audio, and Control

- [x] Audit every `TODO(phase3d)` comment in `src/hmi/` (`vaudioproxy.{h,cpp}`, `vaudiocmdfilter.{h,cpp}`, `vmediaproxy.cpp`, `media_proxy_state.cpp`, `vdisplayproxy.cpp`, `vdisplaycmdfilter.cpp`, `pop_page_table.cpp`, `proxy_decoders.h`, `vcontroltask.cpp`, `vipclnotifyfilter.cpp`, `vtunersetup.cpp`, `vmedia_setup.cpp`). Close all audio-queue, secondary-channel, `+0x45`/`+0x49`, status-line mute icon, and Sound entry (`VSoundSetupData::SetSoundEntry`) items against stock call sites; re-tag any strictly out-of-scope items (e.g., BAP climate popup `0x1f` -> `phase3f`, MirrorLink/CarPlay focus -> `phase3i`, generic popup priority stack -> `phase3g`) with explicit phase tags.
- [x] Promote `setup_sound` in `tools/tests/test_hmi_tuner.py` from `skip_frame_steps=("setup_sound",)` to full pixel parity now that `0xe6` renders (and remove its `"Phase-3 page 230 not yet implemented"` assertion); update the deferred Sound note in `tools/tests/test_hmi_media.py`.

### Task 5 — Live Sound parity, regression, documentation, and close-out

- [x] Add `tools/tests/test_hmi_sound.py` exercising `0xe6`, `0xfe`, `0xf6`, `0xf7`, and `0xde` (entering from Tuner Setup & Media Setup, EQ presets, TMB sliders & reset, Balance/Fader crosshair & centre/arrows, Volume Setup rows, volume knob/VIP `0x3f` popup, and Back navigation) with pixel parity (`>= 99.5%`) and exact VMF `0x3e`/`0x3c` trace verification under both PQ and MQB coding.
- [x] Regenerate and check `src/hmi/TRACE.json`. Run the cross-build ABI gate (`./tools/build_hmi.sh`), host tests with assets (`./tools/build_hmi.sh --host-tests`), and offline Python discovery. Run `test_hmi_sound`, `test_hmi_tuner`, `test_hmi_media`, `test_hmi_phone`, `test_hmi_boot`, `test_hmi_interactive`, and `test_hmi_parity` sequentially under PQ and MQB coding, and restore the default PQ rootfs (`./tools/build_rootfs.sh --force`).
- [x] Document the verified `0x3c`/`0x3d`/`0x3e`/`0x3f` Sound protocol, priority queue notes, screen coverage, and parity results in `docs/ipc-and-vgw.md`, `docs/hmi-internals.md`, `src/hmi/README.md`, `README.md`, and `AGENTS.md`. Archive this plan under `docs/superpowers/plans/completed/`.


### Verification on 2026-12-18

All 37 unmasked frames per profile passed the 99.5% threshold against saved stock captures. Minimum matches were 99.941% for PQ and 99.672% for MQB. Both profiles matched the stock audio commands in order and payload. The test holds the crosshair at the centre for 1.2 seconds before the first move. This lets the 150 ms centre pause expire.

ABI checks passed 14/14, host tests with assets passed 21/21, and offline Python discovery passed 49 tests with 26 live tests skipped. TRACE validation passed.

The dual-QEMU regression tests on 2026-12-15 gave mixed results. Boot passed on both profiles. Interactive passed on PQ and Phone passed on MQB. The opposite profiles timed out waiting for pages. Tuner, Media and general parity had failures or errors on both profiles, including a wake-state command difference, station-list timeouts, stock USB playback failures and guest startup errors. These remain unresolved.
