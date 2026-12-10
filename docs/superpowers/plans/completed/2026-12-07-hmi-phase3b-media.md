# HMI Recreation — Phase 3b (Media: USB / SD / AUX / BT Audio) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the complete stock Media area of `opt/hmi` 5624 work in the recreated HMI: full `VMediaProxy`, `VMediaNotifyFilter`, `VMediaCmdFilter`, `VIPCLNotifyFilter::HandleLPCLHardKeyMedia`, `VMediaBrowseCache`, IGDT text metrics & progress-bar clip width, media list/loading controls, all four core media pages (`0x52` Media Main Overview, `0x4f` Media Browser, `0x53` Media Setup, `0x50` BT Audio Device Selection), and all ten media popups (`0x00`, `0x51`, `0x77`, `0x7f`, `0xb5`, `0xc8`, `0xc9`, `0xca`, `0xcb`, `0xcc`). Every page must match stock pixel for pixel in QEMU driven by real `opt/media` with synthetic FAT32 SD/USB images and VIP AUX toggle, and emit the same VMF command sequence.

**Architecture:** Structural port from spec §4 (approach A), continuing from Phase 3a (Tuner). All VMF wire framing (`media_cmd`), `0x2a` RX decoding (`vmedia_com_def` / `proxy_decoders`), `m_ballacheIndex` playtime suppression, time/tag formatting (`media_format`), and the paged browse cache (`VMediaBrowseCache`) live in portable C++98 units tested under host `ctest`. The Qt-side proxy, filter nodes, controls, and IGDT pages stay thin glue over them. Live QEMU parity (`tools/tests/test_hmi_media.py`) drives both stock and recreated HMIs against the unmodified `opt/media` daemon using deterministic pure-Python FAT32 disk images passed via `Rcd330Qemu(sd_img=..., usb_img=...)` plus VIP `AUX 1`/`0` control commands. Note: decompilation confirms `vmedia_main_overview.cpp` does **not** use `CxImage` (`igdt_imageprocess.cpp` is only called by MirrorLink `0xe7154` and ETM `0x22a784`), so Phase 3b adds no new shared library (`DT_NEEDED` unchanged).

**Tech Stack:** C++98 (`-std=gnu++98`, GCC 4.6 libstdc++ headers) through `zig` 0.17.1 for `armv7a-linux-gnueabi`, CMake + Ninja, host Qt 4.7.4 `moc`, Qt Embedded 4.7.4 `libQtCore.so.4`, `libvmf_client.so`, Python 3 `unittest`, dual-QEMU (`-M rcd330` + RH850 `vipImage.bin`, `--sd` / `--usb` raw FAT32 drives, VIP TCP control + QMP).

**Spec:** `docs/superpowers/specs/2026-11-24-hmi-recreation-design.md` (§5.6, §5.8, §5.9 phase 3)

**Prerequisites:**
- **Required (complete):** Phase 3a Tuner (`docs/superpowers/plans/completed/2026-11-26-hmi-phase3a-tuner.md`) — provides `DISPLAY_MSG` routing (`VDisplayTask::PostSubsystemMsg` -> `VPageManager::DispatchMsg`), `DynamicList`, `StaticList`, `ScrollbarControl`, `Slider`, `VLoadingCtrl`, `VDropdownCtrl`, `VSelectButtonCtrl`, `VlpushupCtrl`, `VCursorLogic`, `VDisplayProxy::ShowPopPage`/`ClosePopPage`/`GetTopPopPage`, and `tools/hmi_qemu.py` (`sd_img`, `usb_img`, `RCD330_CODING_PROFILE`).
- **Required (complete):** Emulator Plan 3 (`--sd`, `--usb` on `usb-bus.0` EHCI OTG, verified in `tools/tests/test_emu_plan3_peripherals.py`).

## Phase 3 Roadmap (scope check)

| Plan | Area | Proxy / main sources |
|---|---|---|
| 3a (done) | Tuner (AM/FM) | `VAMFMProxy`, `display/page/tuner/*` |
| **3b (this plan)** | **Media (USB/SD/AUX/BT audio)** | **`VMediaProxy`, `display/cache/vmediabrowsecache`, `display/page/media/*`, media popups** |
| 3c | Phone / BT | `VBTProxy`, `display/page/phone*/*` |
| 3d | Sound | `VAudioProxy` (rest), `display/page/sound/*` (incl. `0xfe` `VSoundVolumeSetup`) |
| 3e | System setup (incl. language, clock) | `VSystemTimeCalendarProxy`, `display/page/system_setup/*`, `system_time_calendar/*` |
| 3f | Car (BAP) | `VBAPProxy` (rest), `display/page/car/*` |
| 3g | Popups (remaining) | `display/page/popup/*` |
| 3h | Service / ETM / EOL | `VServiceProxy`, `VDiagProxy`, `display/page/{service,etm,eol_test}/*` |
| 3i | App-Connect / CarPlay / AA / CarLife / MirrorLink | five proxies, `display/page/{appconnect,carplay,carlife,mirrorlink}/*`, `mlc_cb_ctrl/*` |
| 3j | Camera | `camera_detect/vcameratask.cpp`, RVC screen `0xdf` |

Cross-area handoffs in Media stay routed through `VPageManager::ShowPage` / `VDisplayProxy::ShowPopPage` (logging once and returning cleanly until their target phase lands):
- `VMediaSetup` (`0x53`) -> Sound (`0xe6`, `TODO(phase3d)`).
- `VMediaBtSetupDeviceSelection` (`0x50`) & `VMediaSetup` Bluetooth row -> `VBTProxy` paired-device getters/actions (`TODO(phase3c)`) and BT popups `0x42`/`0x46`/`0x4d`/`0x51`/`0x8e`/`0xa1` (`TODO(phase3c)`).
- `VMediaProxy` / `VMediaMainOverview` / `VMediaBrwPage` active-call overlay `pop 0xa4` -> `scr 0x7a` (`vPhoneCallExt`, `TODO(phase3c)`).

## Global Constraints

- Target: `armv7a-linux-gnueabi`, `-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp`, glibc **2.13**, `zig` **0.17.1** (pinned in `src/hmi/cmake/zig-armv7-toolchain.cmake`).
- Symbol ceilings in `build/hmi/hmi`: `GLIBC_2.13`, `GLIBCXX_3.4.16`, `CXXABI_1.3.5`. `DT_NEEDED` ⊆ stock `opt/hmi`. Import only Qt symbols that stock imports (`tools/tests/test_hmi_build.py`).
- No new runtime dependency (spec anti-goal). Phase 3b adds no `.so`.
- Source paths and class names follow the recovered stock paths (`docs/r340-analysis/catalogs/host_source_files.tsv` and `docs/decompiled/5624/hmi/hmi_symbols_5624.json`). A file whose stock name is unknown starts with `// File name is ours; stock name unknown.`
- Put an origin tag `// 0x<8-hex VA> <Class>::<Name>` on the line above every recreated function (verified against `docs/decompiled/5624/hmi/functions/0x<va>.c`; thunks without a separate export use `// Stock 0x<8-hex VA> (no decompile export).`). Use `// DEVIATION:`, `// STOCK-QUIRK:`, and `// TODO(phase3<x>):` where applicable. Remove a `TODO(phase3b)` marker when its work is done.
- After tags change, run `python3 src/hmi/tools/gen_trace.py`. `gen_trace.py --check` must pass.
- **VMF safety (spec anti-goal):** the HMI sends only media commands matching a stock `VMediaProxy::On*` wire vector byte for byte (Task 1 table). PSS writes are allowed only where byte-identical to a stock VPSSProxy write at the same trigger (user ruling 2026-12-09).
- Stock PSS write sent: `VMediaSetup::OnBtnSubfoldersClicked` (`0x000a6a4c`) writes PSS block `0x4f` through `VPSSProxy::OnSendPSSWriteMediaSubfolderincRequest` (`0x001c4048`, `8c 01 00 08 72 4f 00 00 00 00 01 v`) after the AUTO_MODE_SCOPE command, as stock does.
- Threading rules from `docs/hmi-internals.md` "Threads and locks" apply: `VMediaProxy::RecieveVmfMsg` runs on `VmfThread` with the non-recursive listener mutex held — it **never** takes `VPageManager`'s page mutex and **never** blocks.
- Never commit `extracted-fw/`, `original-fw/`, `build/`. Every file ends with a newline. Commit after each task, and never use `--no-verify`.

## Review Focus

1. **Short/oversized group `0x2a` browse & tag messages + lock-free browse device check.** Stock `0x000d9360` checks `len < 0x29` for `MSG_MEDIA_APP_BROWSE_ENTRY_INFO_RET` (`0x12`) and then unconditionally `memcpy`s `0xd20` (`3360`) bytes from `pData + 0x29` — an over-read on every partial page (< 20 entries). Ours copies `min(len - 0x29, 0xd20)` and zero-pads the rest (`// DEVIATION:`). Likewise `0x0f` (tag info) and `0x10` (filename/foldername) must verify `header + sum(field_lens) <= len` and cap each field to `<= 256` bytes. Stock `0x000d9360` also inspects `VPageManager::FindPage(0x4f)->m_device` on `VmfThread`; ours reads an atomic `g_browse_device` written by `VMediaBrwPage` on `VDisplayTask` so `VmfThread` never takes the page mutex (`// DEVIATION:`). Pinned by `test_proxies.cpp::test_media_decoders_short_input` (Task 2).
2. **`m_ballacheIndex` stale-`PLAYTIME_RET` suppression.** Stock `VMediaProxy` (`+0x109d`) increments/sets `m_ballacheIndex` on `OnPlayOpera` (`0xd5b3c`), `OnNextOpera` (`0xd612c`), `OnPreviousOpera` (`0xd627c`), `OnDirectSeekOpera` (`0xd679c`), and `OnBrowseIn` (`0xd6a20`). In `0x000d9360` case `0x0b`, while `m_ballacheIndex != 0`, any `PLAYTIME_RET` with non-zero elapsed time (`pData[4]|pData[5]|pData[6]`) and `pData[9] != m_ballacheIndex` is dropped; when `pData[9] == m_ballacheIndex`, `m_ballacheIndex` clears to `0`. Missing this causes progress-bar snapback after seek/skip. Pinned by `test_proxies.cpp::test_media_playtime_ballache_filter` (Task 2) and `SCENARIO_MEDIA_MAIN` seek/next steps (Task 6).
3. **`VPageManager::ShowPage(0x52)` audio-channel recreate guard.** Stock `0x0002c34c` lines 851–970 inspect `page->m_channel` (`+0x88`) against `VAudioProxy::GetActualAudioChannel()` (`0x0004aec8`) whenever screen `0x52` is already shown. When switching between USB (`5`), SD (`7`), AUX (`4`), BT Audio (`8`), and No-Media (`0x10`), `ShowPage(0x52)` destroys and recreates `VMediaMainOverview` (`RemovePage(0x52)` + `new VMediaMainOverview`) instead of no-oping. Pinned by `SCENARIO_MEDIA_MAIN` SD -> USB -> AUX -> SD source switching (Task 6).
4. **Mount / loading popup (`0x5f` -> `0xc9`), active-medium unmount, and `No Audio Files` (`0x6e` -> `0xca`) lifecycle.** `VMediaNotifyFilter::HandleMediaMount` (`0x0004432c`) opens popup `0x5f` (`0xc9`) on mount (`p[3] == 1`) unless the source is already active or suppressed by CarPlay/App-Connect, and `HandleMediaDevice` (`0x00044854`) closes `0x5f` when the device becomes ready, fails, or is removed. Unmounting/removing the currently playing source calls `VMediaProxy::SwitchToNoMediaMode` (`0x000d832c`) or transitions cleanly to another mounted medium. Pinned by `test_filters.cpp::test_media_mount_and_remove_lifecycle` (Task 4) and `SCENARIO_MEDIA_SETUP` / `SCENARIO_MEDIA_POPUPS` (Tasks 8–9).
5. **IGDT text metrics (`0x00061984` -> `0x00322304`), progress-bar clip width (`0x00061a8c` -> `0x003231c8`), and non-ASCII ID3/filename decoding.** Phase 3a left `TODO(phase3b, text metrics)` on `IgdtTextItem::ShowGlow`; Phase 3b implements `IGDT_MeasureText` (`0x00322304`) over `igdt_text.cpp` (`0x00329ea0`), `hmi_wrapper_igdt_set_group_width` (`0x00061a8c`) for the `0x52` progress bar foreground, and `QTextCodec::codecForName` UTF-8 / UTF-16 / GB18030 tag decoding (`0x000665e8` / `0x00071fec`). Pinned by `test_igdt_text.cpp::test_measure_text_metrics` (Task 5) and `test_media_cache.cpp::test_decode_id3_tags` (Task 2) + live non-ASCII ID3 track parity in `test_hmi_media.py` (Task 6).

---

## File Structure

```
tools/tests/media_fixture.py                               # NEW: pure-Python deterministic FAT32 SD/USB image builder (MP3 + ID3v2 + subfolders + empty image)
tools/tests/test_hmi_media.py                              # NEW (QEMU): stock-vs-ours parity for 0x52, 0x4f, 0x53, 0x50, and media popups
docs/ipc-and-vgw.md, docs/hmi-internals.md, src/hmi/README.md  # + §6 opt/media VMF protocol, Phase 3b Media area section

src/hmi/control_logic/subsystem/media/
  vmedia_com_def.h                                         # NEW portable (stock path): media enums, browse path/entry wire structs (0xa8 / 0x28+0xd20)
  media_cmd.{h,cpp}                                        # NEW portable (name ours): VMF TX builders for groups 0x28, 0x29, 0x71
  vmediaproxy.{h,cpp}                                      # full port 0x000d59d0..0x000dc084
src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}     # + DecodeMediaMsg (0x2a items), ballache playtime filter, kPhase2PageScreens expansion
src/hmi/control_logic/subsystem/audio/vaudioproxy.{h,cpp}  # + GetActualAudioChannel (0x0004aec8), IsCurrentMediaSource (0x0004ae04), media source bookkeeping
src/hmi/control_logic/subsystem/bt/vbtproxy.{h,cpp}        # + minimal Phase 3b BT audio getters/stubs (TODO(phase3c))
src/hmi/control_logic/subsystem/display/vdisplayproxy.{h,cpp}  # + popup table (0x003f3950 / 0x00967a70) for media popups + timeout timers
src/hmi/control_logic/mode/media/
  vmedianotifyfilter.{h,cpp}                               # full port 0x0004432c, 0x000445f8, 0x00044854, 0x0004535c (vtable slot, no .c export)
  vmediacmdfilter.{h,cpp}                                  # NEW 0x000acaf8, 0x000ac75c (vtable slot, no .c export)
src/hmi/control_logic/mode/ipcl/vipclnotifyfilter.cpp      # + HandleLPCLHardKeyMedia (0x00043c1c)
src/hmi/control_logic/mode/display/vdisplaycmdfilter.cpp   # + media display commands
src/hmi/control_logic/mode/ifilteractions.h                # + media filter actions
src/hmi/control_logic/vcontroltask.{h,cpp}                 # + MediasubsystemNotifyMsg/Slot, VMediaCmdFilter chain link, SwitchMediaSource (0x000337cc)
src/hmi/display/igdt/igdt_runtime.{h,cpp}                  # + IGDT_MeasureText (0x00322304 / 0x00321100), IGDT_SetGroupWidth (0x003231c8 / 0x003211e0)
src/hmi/display/igdt/extend/igdt_wrapper.{h,cpp}           # + 0x00061984, 0x00061a8c, 0x00061b9c, 0x00062004
src/hmi/display/cache/vmediabrowsecache.{h,cpp}            # NEW portable (stock path): 0x002c1930..0x002c2f54
src/hmi/display/controls/controlparts/
  igdttextitem.{h,cpp}                                     # resolve TODO(phase3b, text metrics) via 0x00061984
  vmediabrwlistbtnctrl.{h,cpp}                             # NEW 0x00301ff4..0x003026cc
  vpopuploading.{h,cpp}                                    # NEW 0x00337110..0x0033755c
  slider.{h,cpp}                                           # + SetLocked (0x002e10a4)
src/hmi/display/base/controlcreator.{h,cpp}                # + 0x002d7860, 0x002d879c
src/hmi/display/controls/controlparts/scrollbarcontrol.{h,cpp} # + Scrollbar::CreateDefault() (0x002e29fc, browse scrollbar factory)
src/hmi/display/page/base/pagemanager.cpp                  # + ShowPage(0x52) channel recreate guard, all 14 media screens & IGDT key handlers
src/hmi/display/page/media/
  media_format.{h,cpp}                                     # NEW portable (name ours): MM:SS/H:MM:SS, progress bar width, ID3/UTF-16 decoding
  vmedia_main_overview.{h,cpp}                             # NEW 0x52 (0x00066498..0x00074a94, kh 0x0006992c)
  vmediabrwpage.{h,cpp}                                    # NEW 0x4f (0x0010c200..0x0011d808, kh 0x0010fdb0)
  vmedia_setup.{h,cpp}                                     # NEW 0x53 (0x000a65ac..0x000a7c00, kh 0x000a65ac)
  vmedia_bt_setup_device_selection.{h,cpp}                 # NEW 0x50 (0x000770fc..0x00078a80, kh 0x000770fc)
  vmedia_btactivecall_pop.{h,cpp}                          # NEW 0x7f (0x00249c1c..0x00249e38, kh 0x00249c1c)
  vpopup_com.{h,cpp}                                       # NEW 0x00 (0x00140358..0x00141a08, kh 0x00140358)
src/hmi/display/page/popup/
  vconfirmmediarcperrornofiles.{h,cpp}                     # NEW 0x77 (0x002be87c..0x002bebf4, kh 0x002be87c)
  vconfirmmixrepeatsubfolder.{h,cpp}                       # NEW 0xb5 (0x002bcce0..0x002bcf20, kh 0x002bcce0)
src/hmi/display/page/system_setup/
  vsystemmedia_error_popuppage.{h,cpp}                     # NEW 0x51 (0x0020540c..0x0020635c, kh 0x0020540c) + CD/SD/USB subclasses 0xc8/0xcb/0xcc
  vsystemmedialoadingpopuppage.{h,cpp}                     # NEW 0xc9 (0x0015ee2c..0x0015efc8, kh 0x0015ee2c)
  vsystemmedianoaudiofilespopuppage.{h,cpp}                # NEW 0xca (0x0015f920..0x0016056c, kh 0x0015f920)
src/hmi/tests/{test_media_cmd,test_media_cache}.cpp, test_proxies.cpp, test_filters.cpp, test_controls.cpp, test_igdt_text.cpp, CMakeLists.txt
```

---

### Task 1: Portable Media Command Table (`media_cmd`)

**Files:**
- Create: `src/hmi/control_logic/subsystem/media/media_cmd.h`, `src/hmi/control_logic/subsystem/media/media_cmd.cpp`, `src/hmi/tests/test_media_cmd.cpp`
- Modify: `src/hmi/tests/CMakeLists.txt`, `src/hmi/CMakeLists.txt`

**Interfaces:**
- `struct MediaVmfMsg { uint8_t bytes[16]; uint16_t len; };` (same internal 4-byte `[grp, sub, len_hi, len_lo]` + payload format accepted by `VBaseProxy::SendVmfMsg`, matching `AmfmVmfMsg` in `amfm_cmd.h`).
- One pure builder per stock `VMediaProxy` TX function, verified byte-for-byte against `docs/decompiled/5624/hmi/functions/0xd*.c`:
  - `BuildMediaPlay(uint8_t ballache, uint8_t dev, uint8_t flag)` (`0x000d5b3c`: `29 00 00 04 03 <ballache> <dev> <flag>`)
  - `BuildMediaPause(uint8_t ballache, uint8_t dev)` (`0x000d5cf0`: `29 00 00 03 04 <ballache> <dev>`)
  - `BuildMediaFf(uint8_t dev, uint8_t action)` / `BuildMediaRw(uint8_t dev, uint8_t action)` (`0x000d63cc`..`0x000d6558`: `29 00 ... 05/06 ...`)
  - `BuildMediaNext(uint8_t ballache)` (`0x000d612c`: `29 00 00 03 08 <ballache> 00`)
  - `BuildMediaPrev(uint8_t ballache)` (`0x000d627c`: `29 00 00 03 07 <ballache> 00`)
  - `BuildMediaShuffle(uint8_t mode, uint8_t ballache)` (`0x000d7750`: `29 00 00 03 0c <mode> <ballache>`)
  - `BuildMediaRepeat(uint8_t mode, uint8_t ballache)` (`0x000d78b4`: `29 00 00 03 0d <mode> <ballache>`)
  - `BuildMediaBrowsePlay(uint8_t dev, uint8_t ballache)` (`0x000d6cd4`: `29 00 00 03 0e <dev> <ballache>`)
  - `BuildMediaBrowseShuffle(uint8_t p2, uint8_t p3, uint8_t p4, uint8_t ballache)` (`0x000d6d9c`: `29 00 00 05 0f <p2> <p3> <p4> <ballache>`)
  - `BuildMediaBrowseRepeat(uint8_t p2, uint8_t p3, uint8_t p4, uint8_t ballache)` (`0x000d6e68`: `29 00 00 05 10 <p2> <p3> <p4> <ballache>`)
  - `BuildMediaBrowseStart(uint8_t dev, uint8_t p3, uint8_t p4)` (`0x000d6984`: `29 00 00 04 11 <dev> <p3> <p4>`)
  - `BuildMediaBrowseIn(uint8_t dev, uint16_t index, uint8_t entry_type, uint8_t ballache, uint8_t p6)` (`0x000d6a20`: `29 00 00 07 12 ...`)
  - `BuildMediaBrowseUpdate(uint8_t dev, uint16_t start, uint8_t count)` (`0x000d6b94`: `29 00 00 05 13 <dev> <start_hi> <start_lo> <count>`)
  - `BuildMediaBrowseBack(uint8_t dev, uint8_t p3, uint8_t p4)` (`0x000d6c38`: `29 00 00 04 16 <dev> <p3> <p4>`)
  - `BuildMediaUnmount(uint8_t dev)` (`0x000d66d4`: `29 00 00 03 19 <dev> 00`)
  - `BuildMediaDirectSeek(uint8_t dev, uint16_t sec, uint8_t ballache)` (`0x000d679c`: `29 00 ... 1a ...`)
  - `BuildMediaAutoModeScope(bool with_subfolder)` (`0x000d5a98`: `29 00 00 02 20 <0|1>`)
  - `BuildMediaNotifyLanguage(uint8_t lang)` (`0x000d6f34`: `29 00 00 02 23 <lang>`)
  - `BuildMediaUsbReset()` (`0x000d5e04`: `29 00 00 04 2a 00 00 00`)
  - `BuildMediaGetMsg(uint8_t item)` (`0x000d6fe0`: `28 00 00 04 17 2a 01 <item>`)
  - `BuildMediaPlayModeNotify(uint8_t mode)` (`0x000d75c0`: `71 01 00 01 <mode>`)
  - `BuildMediaAppConnNotify(uint8_t status)` (`0x000d7cc0`: `71 0d 00 01 <status>`)

- [x] **Step 1:** Verify exact byte layouts for `0x000d63cc`..`0x000d6558` (FF/RW), `0x000d679c` (DirectSeek), `0x000d68b4` (DirectTrackPlay), and `0x000d6a20` (BrowseIn) in `docs/decompiled/5624/hmi/functions/`.
- [x] **Step 2:** Write `src/hmi/tests/test_media_cmd.cpp` asserting exact wire bytes for every builder plus bounds validation (invalid device IDs, browse count clamped to 20, direct-seek bounds), and register `test_media_cmd` in `src/hmi/tests/CMakeLists.txt`.
- [x] **Step 3:** Run `./tools/build_hmi.sh --host-tests --no-assets` and confirm `test_media_cmd` fails to build/pass before implementation.
- [x] **Step 4:** Implement `src/hmi/control_logic/subsystem/media/media_cmd.{h,cpp}` (`// File name is ours; stock name unknown.`) and add `media_cmd.cpp` to `src/hmi/CMakeLists.txt`.
- [x] **Step 5:** Run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`, verifying all host tests and the 14/14 ABI gate pass.
- [x] **Step 6:** Commit: `git add src/hmi/control_logic/subsystem/media/media_cmd.{h,cpp} src/hmi/tests/test_media_cmd.cpp src/hmi/tests/CMakeLists.txt src/hmi/CMakeLists.txt && git commit -m "hmi: portable media VMF command table (media_cmd)"`.

---

### Task 2: Media RX Decoders (`vmedia_com_def`), Tag/Time Formatting & `VMediaBrowseCache`

**Files:**
- Create: `src/hmi/control_logic/subsystem/media/vmedia_com_def.h`, `src/hmi/display/cache/vmediabrowsecache.{h,cpp}`, `src/hmi/display/page/media/media_format.{h,cpp}`, `src/hmi/tests/test_media_cache.cpp`
- Modify: `src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}`, `src/hmi/tests/test_proxies.cpp`, `src/hmi/tests/CMakeLists.txt`, `src/hmi/CMakeLists.txt`

**Interfaces:**
- `vmedia_com_def.h` (stock path):
  - Device bitmask constants (`kMediaDevCd`, `kMediaDevSd`, `kMediaDevUsb`, `kMediaDevIpod`, `kMediaDevAux`, `kMediaDevBt`), audio-channel enum (`3=CD, 4=AUX, 5=USB, 6=iPod, 7=SD, 8=BT, 0x10=NoMedia`; mask bits `0x02=USB, 0x04=SD, 0x08=iPod`), playmode/automode/error-type enums matching `0x000d9360`.
  - `MediaBrowsePathInfo` (`0xa8` wire layout: `current_list_level`, `device_type`, folder path strings, flags).
  - `MediaBrowseEntry` (`0xa8` wire layout: entry type folder/file/playlist/back, encoding byte, name bytes, index) and `MediaBrowseListInfo` (`0x28` header + up to `20` entries, `total_entry_num`, `start_index`, `entry_count`).
  - `MediaPlayTime`, `MediaTagInfo` (title/album/artist/genre + lengths capped at 256), `MediaNameInfo` (filename/foldername + lengths capped at 256).
- `proxy_decoders.{h,cpp}`:
  - `DecodeMediaMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len, MediaDecodedEvent* out)` covering every `0x2a` item (`0x00..0x08`, `0x0b`, `0x0d..0x12`, `0x15..0x1b`, `0x1f`, `0x23`, `0x30`, `0x35`), enforcing Review Focus 1 bounds (`min(len - 0x29, 0xd20)` with zero-fill on `0x12`, length sum checks on `0x0f`/`0x10`).
  - `ShouldAcceptMediaPlayTime(uint8_t* ballache_index, const MediaPlayTime& pt)` implementing the exact Review Focus 2 `m_ballacheIndex` rule from `0x000d9360` lines 223–242.
- `display/cache/vmediabrowsecache.{h,cpp}` (`0x002c1930..0x002c2f54`):
  - `VMediaBrowseCache`: paged vector of `0xac`-byte cached slots (`valid` flag + `MediaBrowseEntry`), window fetch calculation, `Clear()`, `SetTotalCount()`, `StorePage(start, count, entries)`, `GetEntry(index)`, `NeedsFetch(visible_first, visible_count, &req_start, &req_count)`.
- `display/page/media/media_format.{h,cpp}` (`// File name is ours; stock name unknown.`):
  - `FormatMediaTime(uint32_t seconds, bool has_hours, char* out, size_t out_sz)` (`--:--`, `MM:SS`, `H:MM:SS` matching `0x0006a214` / `0x0006f1b8`).
  - `ComputeMediaProgressWidth(uint32_t elapsed_sec, uint32_t total_sec, uint16_t bar_max_w)` matching `0x0006f27c` / `0x0006f408` / `0x0006f60c`.
  - `DecodeMediaTextBytes(const uint8_t* raw, size_t len, uint8_t encoding_hint, uint32_t* out_wstr, size_t max_wchars)` handling UTF-8, UTF-16LE/BE (with/without BOM), and Latin-1/ASCII fallback (matching `0x000665e8` / `0x00071fec`).

- [x] **Step 1:** Verify exact field offsets inside `MediaBrowsePathInfo` (`0xa8` bytes) and `MediaBrowseEntry` (`0xa8` bytes) by inspecting `0x0010c39c..0x001133fc` (`vmediabrwpage.cpp`) and `0x002c1930..0x002c2f54` (`vmediabrowsecache.cpp`). Header offsets confirmed from `0x0010dfac`: level `+0`, total count `+2`, text length `+0x14`, bytes `+0x15`; item kind/encoding from `0x00116568` are at `+0`/`+8`, with item text at `+0x14`.
- [x] **Step 2:** Write `src/hmi/tests/test_media_cache.cpp` (covering `VMediaBrowseCache` window paging, out-of-range indices, `FormatMediaTime`, `ComputeMediaProgressWidth`, and `test_decode_id3_tags` for ASCII/UTF-8/UTF-16LE/UTF-16BE) and add `test_media_decoders_short_input` + `test_media_playtime_ballache_filter` to `src/hmi/tests/test_proxies.cpp`.
- [x] **Step 3:** Implement `vmedia_com_def.h`, `proxy_decoders.{h,cpp}` additions, `vmediabrowsecache.{h,cpp}`, and `media_format.{h,cpp}`. Wire into `src/hmi/CMakeLists.txt` and `src/hmi/tests/CMakeLists.txt`.
- [x] **Step 4:** Run `python3 src/hmi/tools/gen_trace.py`, `./tools/build_hmi.sh --host-tests --no-assets`, and `./tools/build_hmi.sh`. Verify 100% pass.
- [x] **Step 5:** Commit: `git add ... && git commit -m "hmi: media RX decoders, formatting, and VMediaBrowseCache"`.

---

### Task 3: Full `VMediaProxy` Port, `VAudioProxy` Media Source Hooks & Minimal `VBTProxy` Surface

**Files:**
- Modify: `src/hmi/control_logic/subsystem/media/vmediaproxy.{h,cpp}`, `src/hmi/control_logic/subsystem/audio/vaudioproxy.{h,cpp}`, `src/hmi/control_logic/subsystem/bt/vbtproxy.{h,cpp}`, `src/hmi/control_logic/vcontroltask.{h,cpp}`, `src/hmi/display/vdisplaytask.{h,cpp}`, `src/hmi/TRACE.json`

**Interfaces:**
- `VMediaProxy` (`0x000d59d0..0x000dc084`):
  - Subscribes to `{0x2a, 0x20, 0x1f, 0x70}` (`0x00969984`).
  - Full `RecieveVmfMsg` (`0x000d9360`): calls `DecodeMediaMsg`, filters `0x0b` via `ShouldAcceptMediaPlayTime`, checks active browse device via lock-free atomic `GetActiveBrowseDevice()` (Review Focus 1), updates cached device state / playmode / automode / tags / names / playtime / browse path & entries / subfolder scope, posts `DISPLAY_MSG` (`grp=0x2a`) to `VDisplayTask::PostSubsystemMsg`, and forwards device/mount/remove/error notifications to `VControlTask::MediasubsystemNotifyMsg`.
  - Ports all TX methods (`OnPlayOpera`, `OnPauseOpera`, `OnNextOpera`, `OnPreviousOpera`, `OnFfOpera`/`OnRwOpera`, `OnShuffleOpera`, `OnRepeatOpera`, `OnDirectSeekOpera`, `OnStartBrowse`, `OnBrowseIn`, `OnBrowseUpdate`, `OnBrowseBack`, `OnBrowseReqPlay`, `OnBrowseReqShuffle`, `OnBrowseReqRepeat`, `OnUnmountOpera`, `OnAutoModeScopeCmd`, `OnNotifyLanguage`, `NotifyMediaUsbReset`, `OnGetMsg`, `HMIPlayModeStatusNotifyCmd`, `HMIAppConnectionStatusNotifyCmd`), `SwitchToNoMediaMode` (`0x000d832c`), `clearMediaData` (`0x000d7dd8`), and getters (`GetDeviceState` `0x000d7088`, `IsMediaSource` `0x000d7120`, `GetSubfolderScope` `0x000d853c`, `GetMountPopupDevice` `0x000d8824` / `SetMountPopupDevice` `0x000d8814`).
- `VAudioProxy`:
  - Add `GetActualAudioChannel()` (`0x0004aec8`), `IsCurrentMediaSource(uint8_t dev_id)` (`0x0004ae04`), `GetPrevAudioMode()` (`0x00046fc0`), and media source bookkeeping in `SetCurPrimaryAudioChannel` (`0x00046f10`).
- `VBTProxy` (`src/hmi/control_logic/subsystem/bt/vbtproxy.{h,cpp}`):
  - Add minimal read-only Phase 3b getters (`GetA2dpConnectState` `0x000c2b90`, `GetBtPowerState` `0x000c32e0`, `GetPairedDeviceCount` / `GetPairedDeviceName` / `RequestA2dpConnect` for `0x50` & `0x53`, returning disconnected/empty with `// TODO(phase3c): full VBTProxy`).

- [x] **Step 1:** Inspect `0x0004ae04.c`, `0x0004aec8.c`, `0x000d7088.c`, `0x000d7120.c`, `0x000d832c.c`, and `0x000337cc.c` to pin exact enum mappings between `opt/media` device IDs (`0=CD, 1=USB, 2=SD, 3=iPod`) and `VAudioProxy` channels (`3=CD, 4=AUX, 5=USB, 6=iPod, 7=SD, 8=BT, 0x10=NoMedia`).
- [x] **Step 2:** Implement `VAudioProxy` media helpers and minimal `VBTProxy` Phase 3b surface.
- [x] **Step 3:** Implement full `VMediaProxy` (`vmediaproxy.{h,cpp}`), wiring `media_cmd` TX builders, `DecodeMediaMsg`, atomic browse-device guard, `VDisplayTask::PostSubsystemMsg`, and `VControlTask::MediasubsystemNotifyMsg`.
- [x] **Step 4:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets`, `./tools/build_hmi.sh`, and `python3 -m unittest discover -s tools/tests -p "test_hmi_*.py" -v`.
- [x] **Step 5:** Commit: `git add ... && git commit -m "hmi: full VMediaProxy port and VAudioProxy media source hooks"`.

---

### Task 4: Media Filter Chain (`VMediaNotifyFilter`, `VMediaCmdFilter`, `HandleLPCLHardKeyMedia`, `VDisplayProxy` Media Popups)

**Files:**
- Create: `src/hmi/control_logic/mode/media/vmediacmdfilter.{h,cpp}`
- Modify: `src/hmi/control_logic/mode/media/vmedianotifyfilter.{h,cpp}`, `src/hmi/control_logic/mode/ipcl/vipclnotifyfilter.cpp`, `src/hmi/control_logic/mode/display/vdisplaycmdfilter.cpp`, `src/hmi/control_logic/mode/ifilteractions.h`, `src/hmi/control_logic/subsystem/display/vdisplayproxy.{h,cpp}`, `src/hmi/control_logic/vcontroltask.{h,cpp}`, `src/hmi/tests/test_filters.cpp`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`

**Interfaces:**
- `VMediaNotifyFilter` (`0x0004432c` `HandleMediaMount`, `0x000445f8` `HandleMediaError`, `0x00044854` `HandleMediaDevice`, `0x0004535c` `HandleMediaReDevice`):
  - Handles mount (`pop 0x5f` -> `scr 0xc9`), ready/removed (`ClosePopPage(0x5f)`, active source removal -> `SwitchToNoMediaMode`), and media error popups (`0x17`, `0x62`, `0x63`, `0x6e`, `0x95`).
- `VMediaCmdFilter` (`0x000acaf8`, `0x000ac75c` `HandleCmdMsg`):
  - Linked after `VPrehandleFilter` in `VControlTask` (`0x0002fd18` line 85), dispatching control-logic media commands (play/pause/next/prev/source switch).
- `VIPCLNotifyFilter::HandleLPCLHardKeyMedia` (`0x00043c1c`):
  - Computes `device_mask = media_dev | (aux << 4) | (bt << 5)`, opens `0x52` (or switches to the active/first available media source, or `0x10` No-Media when `device_mask == 0`, or cycles sources on repeated `MEDIA` press per `0x00043c1c`).
- `VDisplayProxy` popup table (`0x003f3950` / `0x00967a70`):
  - Adds media popup mappings (`0x16 -> 0x00` 2000ms, `0x17/0x62/0x63 -> 0x51`, `0x18 -> 0x77`, `0x1c -> 0x7f`, `0x1f -> 0xb5`, `0x5f -> 0xc9` 2000ms, `0x6e -> 0xca` 5000ms, `0x95 -> 0x51` 2000ms) and single-shot auto-dismiss timer on `VDisplayProxy` for popups with non-zero duration (`0x00053d94` lines 71–76).
  - `VDisplayProxy::SetMainPage` maps audio modes `3/4/5/6/7/8/0x10` -> screen `0x52` (`VMediaMainOverview`).

- [x] **Step 1:** Read `0x00043c1c.c` lines 120–327, `0x000445f8.c`, and disassemble vtable slots `0x0004535c` (`HandleMediaReDevice`) and `0x000ac75c` (`VMediaCmdFilter::HandleCmdMsg`) with `xcrun llvm-objdump -d` on `extracted-fw/5624_vw/opt/hmi` (no separate `.c` exports) to verify every branch.
- [x] **Step 2:** Add unit tests to `src/hmi/tests/test_filters.cpp`: `test_media_hardkey_source_selection` (no media -> `0x10`, USB mounted -> `5`, SD mounted -> `7`, AUX plugged -> `4`, repeat press cycling) and `test_media_mount_and_remove_lifecycle` (Review Focus 4: mount opens `0x5f`, ready closes `0x5f`, unmount active switches away).
- [x] **Step 3:** Implement `VMediaNotifyFilter`, `VMediaCmdFilter`, `HandleLPCLHardKeyMedia`, `VDisplayProxy` popup table + timers, and `VControlTask` wiring (`MediasubsystemNotifySlot`, `SwitchMediaSource` `0x000337cc`).
- [x] **Step 4:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`. Verify all tests pass.
- [x] **Step 5:** Commit: `git add ... && git commit -m "hmi: media filter chain, MEDIA hardkey, and media popup table"`.

---

### Task 5: IGDT Text Metrics & Group Width + Media Controls (`VMediaBrwListBtnCtrl`, `VPopupLoading`, `ControlCreator`)

**Files:**
- Modify: `src/hmi/display/igdt/igdt_runtime.{h,cpp}`, `src/hmi/display/igdt/extend/igdt_wrapper.{h,cpp}`, `src/hmi/display/controls/controlparts/igdttextitem.{h,cpp}`, `src/hmi/display/controls/controlparts/slider.{h,cpp}`, `src/hmi/display/base/controlcreator.{h,cpp}`, `src/hmi/tests/test_igdt_text.cpp`, `src/hmi/tests/test_controls.cpp`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`
- Create: `src/hmi/display/controls/controlparts/vmediabrwlistbtnctrl.{h,cpp}`, `src/hmi/display/controls/controlparts/vpopuploading.{h,cpp}`

**Interfaces:**
- IGDT runtime & wrapper:
  - `IGDT_MeasureText` (`0x00322304` -> `0x00321100` -> `hmi_wrapper_igdt_measure_text` `0x00061984`): measures wide string against `text_layout[id]` using `igdt_text.cpp` (`0x00329ea0`), filling `pixel_w`, `pixel_h`, `truncated` bit 7, and formatted output buffer. Resolves `TODO(phase3b, text metrics)` in `IgdtTextItem::ShowGlow` (Review Focus 5).
  - `IGDT_SetGroupWidth` (`0x003231c8` -> `0x003211e0` -> `hmi_wrapper_igdt_set_group_width` `0x00061a8c`): updates `dyn_grp[idx].clip.w` and marks group dirty (used by `0x52` progress bar foreground).
  - `hmi_wrapper_igdt_set_text_qstring` (`0x00061b9c`) and `hmi_wrapper_igdt_set_text_utf8` (`0x00062004`).
- Controls:
  - `VMediaBrwListBtnCtrl` (`0x00301ff4..0x003026cc`): list-row button with left icon state (folder / audio track / playlist / up / disabled), primary text (`IgdtTextItem`), right active/playing indicator, highlight & pressed states, `SigClicked` / `SigLongPress`.
  - `VPopupLoading` (`0x00337110..0x0033755c`): animated loading spinner widget for `VSystemMediaLoadingPopupPage` (`0xc9`).
  - `Slider::SetLocked(bool)` (`0x002e10a4`, writes the lock byte `m_locked` at `+0x68`; stock callers pass `false`).
  - `ControlCreator`: `0x002d7860` (`CreateImage(parent, ...)`) and `0x002d879c` (`CreateCompositeBackground(parent, ...)`).
  - `Scrollbar::CreateDefault()` (`scrollbarcontrol.cpp`): browse scrollbar factory `0x002e29fc` (up/down buttons + `Slider` + `Scrollbar`, tag `0x40100343`).

- [x] **Step 1:** Add `test_measure_text_metrics` (ASCII, CJK fallback, truncation ellipsis bit 7, and `IGDT_SetGroupWidth` clip update) to `src/hmi/tests/test_igdt_text.cpp`, and `test_media_brw_list_btn_ctrl` + `test_popup_loading` to `src/hmi/tests/test_controls.cpp`.
- [x] **Step 2:** Implement `IGDT_MeasureText`, `IGDT_SetGroupWidth`, and the four `igdt_wrapper` helpers (`0x00061984`, `0x00061a8c`, `0x00061b9c`, `0x00062004`), and remove the `TODO(phase3b, text metrics)` fallback in `igdttextitem.cpp`.
- [x] **Step 3:** Implement `VMediaBrwListBtnCtrl`, `VPopupLoading`, `Slider::SetLocked`, `ControlCreator` helpers (`0x002d7860`, `0x002d879c`), and `Scrollbar::CreateDefault()` (`0x002e29fc`).
- [x] **Step 4:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests` (including full `_ovg.bin` sweep) and `./tools/build_hmi.sh`. Verify 100% pass.
- [x] **Step 5:** Commit: `git add ... && git commit -m "hmi: IGDT text metrics, group clip width, and media controls"`.

---

### Task 6: Media Main Overview (`0x52`) & Synthetic FAT32 SD/USB Parity Harness (`test_hmi_media.py`)

**Files:**
- Create: `src/hmi/display/page/media/vmedia_main_overview.{h,cpp}`, `tools/tests/media_fixture.py`, `tools/tests/test_hmi_media.py`
- Modify: `src/hmi/display/page/base/pagemanager.cpp`, `src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}`, `src/hmi/tests/test_proxies.cpp`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`

**Interfaces:**
- `VMediaMainOverview` (`0x00066498..0x00074a94`, screen `0x52`, layer `0`, IGDT key handler `0x0006992c`):
  - Stores `m_channel` (`+0x88`) at construction from `VAudioProxy::GetActualAudioChannel()` (`0x0004aec8`), enabling the `VPageManager::ShowPage(0x52)` channel-recreate guard (Review Focus 3).
  - Builds all scene `0x52` controls (status line, platform/region tinting PQ red vs MQB blue, device title, Track/Artist/Album/Folder text items, progress bar foreground clipped via `hmi_wrapper_igdt_set_group_width` + `Slider` seek handle, elapsed/remaining `MM:SS` timers, Play/Pause, Prev/Next with short-tap skip and hold FF/RW, Repeat, Mix, Source push-up `VlpushupCtrl` with SD/USB/BT/AUX items, Selection -> `0x4f`, Setup -> `0x53`).
  - Handles all `0x2a` `DISPLAY_MSG` updates cleanly across USB (`5`), SD (`7`), AUX (`4`), BT Audio (`8`), and No-Media (`0x10`) layouts; handles TUNE knob prev/next and `MEDIA` key in `0x0006992c`.
- `tools/tests/media_fixture.py`:
  - Pure-Python deterministic FAT32 image generator (zero external tools like `mkfs.vfat` needed on macOS!) producing:
    - `make_sd_image(path)`: 64 MiB FAT32 image with 2 folders (`Album_A/`, `Album_B/`) containing 4 tiny valid MPEG-1 Layer 3 silent tracks (~15 s duration) with valid ID3v2.3 UTF-16 metadata so `opt/media` indexes, plays, seeks, and browses deterministically.
    - `make_usb_image(path)`: 64 MiB FAT32 image with 2 distinct tracks (`USB_Track_1.mp3`, `USB_Track_2.mp3`) with ID3v2.4 UTF-8 metadata so SD -> USB switching visually changes every metadata field.
    - `make_empty_image(path)`: 64 MiB valid FAT32 image with zero audio files (for Task 9 `No Audio Files` `0xca` test).

  **Ruling:** use 64 MiB images, not the originally specified 8 MB. The builder uses 512-byte sectors and one sector per cluster; an 8 MB volume cannot meet FAT32's minimum cluster-count requirement with that layout. The current 63 MiB partition does, and QEMU mounts it as FAT32.

  **Ruling:** use ID3v2.3 UTF-16 on SD and ID3v2.4 UTF-8 on USB. ID3v2.3 does not define UTF-8 text encoding, so the original requirement to carry UTF-8 inside v2.3 tags would create invalid fixtures.
- `tools/tests/test_hmi_media.py`:
  - Unit tests for `media_fixture.py` (verifies FAT32 BPB, root dir entries, valid MP3 sync/ID3 headers) and touch centers on `0x52`.
  - Live QEMU parity test `test_media_main_frames_and_trace` (`SCENARIO_MEDIA_MAIN`): boots stock and recreated HMIs with `sd_img` + `usb_img`, presses `MEDIA` hardkey -> `0x52` (SD playing), taps Pause (deterministic frozen timestamp for 100% unmasked frame comparison, or masks ONLY the elapsed `MM:SS` + progress bar when playing), taps Next, taps Prev, drags progress slider (verifies `OnDirectSeekOpera` + Review Focus 2 no snapback), toggles Repeat & Mix, opens Source push-up -> switches to USB (Review Focus 3 recreate!) -> plugs VIP `AUX 1` -> switches to AUX -> switches back to SD -> presses `RADIO` -> `MEDIA` round-trip. Threshold: `>= 99.5%` per frame (target `99.88%–100.00%`).

- [x] **Step 1:** Write `tools/tests/media_fixture.py` and verify stock `opt/media` mounts and indexes both synthetic FAT32 images cleanly in QEMU (`Rcd330Qemu(sd_img=..., usb_img=...)`), confirming `MSG_MEDIA_APP_TAG_INFO_RET` and `MSG_MEDIA_APP_PLAYTIME_RET` arrive on stock `opt/hmi`.
  Status: both fixtures mount, index, and play on stock and on the recreated
  HMI. USB is channel 5 / device 1; SD is channel 7 / device 2. The daemon
  reports real totals (`-0:15` per track). The second MEDIA press selects
  USB, so the scenario starts on USB and switches to SD through the source
  push-up. The SD slot needed no emulator VIP change. The live tests that
  start playback are named `*_starts_usb_playback`.
- [x] **Step 2:** Implement `src/hmi/display/page/media/vmedia_main_overview.{h,cpp}`, add `ShowPage(0x52)` channel-recreate logic and `0x0006992c` key handler in `pagemanager.cpp`, add `0x52` to `kPhase2PageScreens` in `proxy_decoders.{h,cpp}` + `test_proxies.cpp`.
- [x] **Step 3:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`.
- [x] **Step 4:** Write `tools/tests/test_hmi_media.py` (`SCENARIO_MEDIA_MAIN`) and run `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_media -v`. Iterate until every `0x52` frame matches stock at `>= 99.5%` (paused frames `>= 99.88%`) and VMF media logs match.
- [x] **Step 5:** Commit: `git add ... && git commit -m "hmi: media main overview (0x52) and FAT32 QEMU parity harness"`.

---

### Task 7: Media Browser (`0x4f`)

**Files:**
- Create: `src/hmi/display/page/media/vmediabrwpage.{h,cpp}`
- Modify: `src/hmi/display/page/base/pagemanager.cpp`, `src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}`, `src/hmi/tests/test_proxies.cpp`, `tools/tests/test_hmi_media.py`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`

**Interfaces:**
- `VMediaBrwPage` (`0x0010c200..0x0011d808`, screen `0x4f`, layer `1`, IGDT key handler `0x0010fdb0`):
  - Outer page (`0x0011d808`) + inner impl (`0x00116034`, `0x001133fc`, `0x0011906c`).
  - Sets atomic `VMediaProxy::SetActiveBrowseDevice(dev)` on `Start` and clears on `Stop` (Review Focus 1).
  - Uses `DynamicList`, `VMediaBrwListBtnCtrl` row widgets, browse `ScrollbarControl` (`0x002e29fc`), `VCursorLogic` rotary-knob focus, and `VMediaBrowseCache` for paged `BROWSE_LIST_UPDATE` (`0x13`) windows.
  - Supports all 17 recovered slots: `OnBtnBackClicked`, `OnBtnFolder1Clicked`, `OnBtnFolder2Clicked`, `OnBtnPathClicked`, `OnBtnSrcRootClicked`, `OnBtnSrcSelClicked`, `OnBtnPlayClicked`, `OnBtnMixClicked`, `OnBtnRepeatClicked`, `OnItemClicked`, `OnUpbuttonHold`/`Release`, `OnDownbuttonHold`/`Release`, `OnIndicatorForPage`, `OnScorllbarbgPress`, `OnScrollBarDisplayed`.
  - Triggers subfolder confirmation popup `0x1f` (`0xb5`) when Mix/Repeat is tapped on a folder containing subfolders (`0x0010ff24` / `0x00110140`).
- `tools/tests/test_hmi_media.py` (`SCENARIO_BROWSE`):
  - From `0x52` (SD), tap Selection -> `0x4f` (root folder list `Album_A`, `Album_B`), rotate TUNE knob down/up, drag-scroll list, tap `Album_A` (`BROWSE_IN` -> shows tracks), tap `Path`/`Up` (returns to root), tap `Album_B` -> tap track 2 (`BROWSE_PLAY` -> returns to `0x52` playing track 2), reopen `0x4f` and tap Back.

- [x] **Step 1:** Implement `src/hmi/display/page/media/vmediabrwpage.{h,cpp}`, wire `0x4f` and key handler `0x0010fdb0` into `pagemanager.cpp`, add `0x4f` to `kPhase2PageScreens` + `test_proxies.cpp`.
- [x] **Step 2:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`.
- [x] **Step 3:** Add `SCENARIO_BROWSE` & `test_browse_frames_and_trace` to `tools/tests/test_hmi_media.py` and run `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_media.HmiMediaTest.test_browse_frames_and_trace -v`. Verify `>= 99.5%` (target `100.00%` on `0x4f` frames).
- [x] **Step 4:** Commit: `git add ... && git commit -m "hmi: media browser page (0x4f)"`.

---

### Task 8: Media Setup (`0x53`) & BT Audio Device Selection (`0x50`)

**Files:**
- Create: `src/hmi/display/page/media/vmedia_setup.{h,cpp}`, `src/hmi/display/page/media/vmedia_bt_setup_device_selection.{h,cpp}`
- Modify: `src/hmi/display/page/base/pagemanager.cpp`, `src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}`, `src/hmi/tests/test_proxies.cpp`, `tools/tests/test_hmi_media.py`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`

**Interfaces:**
- `VMediaSetup` (`0x000a65ac..0x000a7c00`, screen `0x53`, layer `1`, IGDT key handler `0x000a65ac`):
  - `VSelectButtonCtrl` for "Mix/repeat including subfolders" -> `VMediaProxy::OnAutoModeScopeCmd` (`0x000d5a98`).
  - `VDropdownCtrl` for "Remove safely" -> SD (`OnBtnDropdownSdClicked`) / USB (`OnBtnDropdownUsbClicked`) -> `VMediaProxy::OnUnmountOpera` (`0x000d66d4`), dynamically enabled/disabled based on mounted device bitmask (`GetDeviceState()`).
  - "Bluetooth Audio" row (`OnBtnBluetoothClicked` -> `PushPage(0x50)`).
  - "Sound" row (`OnBtnSoundClicked` -> `PushPage(0xe6)`, Phase 3d stub, disabled during active projection nav per `OnNaviUpdateSoundState`).
  - Back button (`RemovePage(0x53)`).
- `VMediaBtSetupDeviceSelection` (`0x000770fc..0x00078a80`, screen `0x50`, layer `2`, IGDT key handler `0x000770fc`):
  - Back button + 6 paired-device item buttons (`OnItem1..OnItem6`) reading from `VBTProxy`'s Phase 3b stubbed paired list (empty state matches stock with no paired phone).
- `tools/tests/test_hmi_media.py` (`SCENARIO_MEDIA_SETUP`):
  - From `0x52` (USB playing, SD mounted), open the push-up and tap its BT row -> `0x50` (no A2DP device; capture frame, tap Back -> `0x52`). Then tap Setup -> `0x53`, toggle the subfolders checkbox (verify `AUTO_MODE_SCOPE`), open the "Remove safely" dropdown, tap USB unmount (verify `UMOUNT_DEVICE`, the source switch and popup `0x1d`), and tap Back -> `0x52`. The setup page's Bluetooth row pushes `0x5d` (stock `0x000a6b98`, Phase 3c) and Sound pushes `0xe6` (Phase 3d); neither is tapped.

- [x] **Step 1:** Implement `vmedia_setup.{h,cpp}` and `vmedia_bt_setup_device_selection.{h,cpp}`, wire `0x53` (`kh 0x000a65ac`) and `0x50` (`kh 0x000770fc`) into `pagemanager.cpp`, add both to `kPhase2PageScreens` + `test_proxies.cpp`.
- [x] **Step 2:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`.
- [x] **Step 3:** Add `SCENARIO_MEDIA_SETUP` & `test_media_setup_frames_and_trace` to `tools/tests/test_hmi_media.py` and run it live in QEMU. Verify `100.00%` on `0x53`/`0x50` frames.
- [x] **Step 4:** Commit: `git add ... && git commit -m "hmi: media setup (0x53) and BT audio device selection (0x50)"`.

---

### Task 9: Media Popups (`0x00`, `0x51`, `0x77`, `0x7f`, `0xb5`, `0xc8`, `0xc9`, `0xca`, `0xcb`, `0xcc`)

**Files:**
- Create:
  - `src/hmi/display/page/media/vpopup_com.{h,cpp}` (`0x00`, `0x00141a08`, kh `0x00140358`)
  - `src/hmi/display/page/media/vmedia_btactivecall_pop.{h,cpp}` (`0x7f`, `0x00249e38`, kh `0x00249c1c`)
  - `src/hmi/display/page/popup/vconfirmmediarcperrornofiles.{h,cpp}` (`0x77`, `0x002bebf4`, kh `0x002be87c`)
  - `src/hmi/display/page/popup/vconfirmmixrepeatsubfolder.{h,cpp}` (`0xb5`, `0x002bcf20`, kh `0x002bcce0`)
  - `src/hmi/display/page/system_setup/vsystemmedia_error_popuppage.{h,cpp}` (`0x51`, `0x0020635c`, kh `0x0020540c`, plus thin subclasses `0xc8` CD `0x00160be4`, `0xcb` SD `0x00160e94`, `0xcc` USB `0x00160d38`)
  - `src/hmi/display/page/system_setup/vsystemmedialoadingpopuppage.{h,cpp}` (`0xc9`, `0x0015efc8`, kh `0x0015ee2c`, uses `VPopupLoading`)
  - `src/hmi/display/page/system_setup/vsystemmedianoaudiofilespopuppage.{h,cpp}` (`0xca`, `0x0016056c`, kh `0x0015f920`)
- Modify: `src/hmi/display/page/base/pagemanager.cpp`, `src/hmi/control_logic/subsystem/proxy_decoders.{h,cpp}`, `src/hmi/tests/test_proxies.cpp`, `tools/tests/test_hmi_media.py`, `src/hmi/CMakeLists.txt`, `src/hmi/TRACE.json`

**Interfaces:**
- All 10 screens live on layer `18` (popup layer), wired into `VPageManager::ShowPage`, `kPhase2PageScreens`, and IGDT key handler registration (`0x00`, `0x51`, `0x77`, `0x7f`, `0xb5`, `0xc8`, `0xc9`, `0xca`, `0xcb`, `0xcc`; thunks `0x00160bdc`/`0x00160e8c`/`0x00160d30` documented as `// Stock 0x... (no decompile export).`).
- `VConfirmMixRepeatSubfolder` (`0xb5`, `pop 0x1f`) OK/Cancel sends `OnAutoModeScopeCmd(1)`/`(0)` and closes `0x1f`, returning to `0x4f`.
- `VSystemMediaLoadingPopupPage` (`0xc9`, `pop 0x5f`) animates `VPopupLoading` while `opt/media` mounts/scans and closes automatically on `ClosePopPage(0x5f)`.
- `VSystemMediaNoAudioFilesPopupPage` (`0xca`, `pop 0x6e`) displays the localized `"No playable files available."` popup when an empty FAT32 SD/USB medium is selected.
- `tools/tests/test_hmi_media.py` (`SCENARIO_MEDIA_POPUPS`):
  - Boots with `make_empty_image()` on `--sd` -> press `MEDIA` -> captures `0xca` (No Audio Files) parity against stock.
  - Boots with `make_sd_image()` (2 nested folders) -> opens `0x4f` -> taps Mix on a folder with subfolders -> captures `0xb5` (Subfolder confirmation) parity against stock -> taps Confirm and verifies `AUTO_MODE_SCOPE`.

- [x] **Step 1:** Implement all 7 popup source pairs (covering all 10 popup screens `0x00`, `0x51`, `0x77`, `0x7f`, `0xb5`, `0xc8`, `0xc9`, `0xca`, `0xcb`, `0xcc`) and wire into `pagemanager.cpp` + `kPhase2PageScreens`.
- [x] **Step 2:** Regenerate `TRACE.json`, run `./tools/build_hmi.sh --host-tests --no-assets` and `./tools/build_hmi.sh`.
- [x] **Step 3:** Add `SCENARIO_MEDIA_POPUPS` & `test_media_popups_frames_and_trace` to `tools/tests/test_hmi_media.py` and run live in QEMU. Verify `>= 99.5%` on `0xca` and `0xb5` (with spinner region masked only on `0xc9` if captured mid-mount). (Done for `0xca` at 100%; `0xb5` is unreachable with stock `opt/media`, see the Task 9 report.)
- [x] **Step 4:** Commit: `git add ... && git commit -m "hmi: media popups (0x00, 0x51, 0x77, 0x7f, 0xb5, 0xc8-0xcc)"`.

---

### Task 10: Area Close-Out — Docs, Trace, Full Regression (PQ + MQB) & Phase 3c Plan

**Files:**
- Modify: `docs/hmi-internals.md`, `docs/ipc-and-vgw.md`, `src/hmi/README.md`
- Move: `docs/superpowers/plans/2026-12-07-hmi-phase3b-media.md` -> `docs/superpowers/plans/completed/2026-12-07-hmi-phase3b-media.md`
- Create: `docs/superpowers/plans/<date>-hmi-phase3c-phone-bt.md`

- [x] **Step 1:** Sweep `TODO(phase3b)` markers (`grep -rn 'TODO(phase3b)' src/hmi/` must return zero matches) and ensure any remaining deferred items name their exact target phase (`TODO(phase3c)`, `TODO(phase3d)`, etc.).
- [x] **Step 2:** Run all offline verification gates:
  - `./tools/build_hmi.sh --force` (14/14 ABI gate)
  - `python3 src/hmi/tools/gen_trace.py --check`
  - `./tools/build_hmi.sh --host-tests` (including `_ovg.bin` sweep)
  - `python3 -m unittest discover -s tools/tests -p "test_hmi_*.py" -v`
- [x] **Step 3:** Run all live QEMU regression suites sequentially (PQ and MQB):
  - `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_media -v` (PQ)
  - `RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_media -v` (MQB — blue accent parity)
  - `RCD330_QEMU_TESTS=1 python3 -m unittest tools.tests.test_hmi_tuner tools.tests.test_hmi_boot tools.tests.test_hmi_interactive tools.tests.test_hmi_parity -v` (PQ regression)
  - Restore default PQ staged rootfs (`./tools/build_rootfs.sh`) after MQB run.
- [x] **Step 4:** Update documentation:
  - `docs/ipc-and-vgw.md`: add **§6 Media Protocol (`opt/media` <-> `VMediaProxy`, VMF `0x28`/`0x29`/`0x2a`/`0x71`)** with verified wire table.
  - `docs/hmi-internals.md`: add **"Media Area (Phase 3b)"** subsection under §7 (all 14 screens, `VMediaBrowseCache`, `m_ballacheIndex`, `ShowPage(0x52)` channel guard, `IGDT_MeasureText` / `IGDT_SetGroupWidth`, documented deviations).
  - `src/hmi/README.md`: update Layout and Status tables with Phase 3b Media parity numbers and `test_hmi_media` commands.
- [x] **Step 5:** Move this plan to `docs/superpowers/plans/completed/`, verify all repo-relative markdown links resolve (no `file://` or machine-specific paths), and commit `docs: phase 3b media area complete`.
- [x] **Step 6:** Draft the [Phase 3c Phone / BT plan](../2026-12-09-hmi-phase3c-phone-bt.md).

PQ Media passed all nine cases. MQB Media passed all nine cases across
the full run and focused reruns using the 5532 MQB RH850 image with the
5624 host. The PQ tuner, boot, interactive and App-Connect regression
passed all 27 cases across the full run and the interactive rerun.
The default PQ rootfs was restored after the final MQB run.
