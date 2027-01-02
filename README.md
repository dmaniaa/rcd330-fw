# RCD 330 QEMU Firmware Emulator & Recreated Headunit Software Project

This project supports Volkswagen and ŠKODA RCD 330 / 340 / 780 Noname / Visteon head units (`6RD 035 187 B/C/E/F`, `5GD 035 280 B/C`).

It includes three components.

- A dual-QEMU **full-system hardware emulator (`-M rcd330` + `-M rh850-f1l`)**
- A complete **reverse-engineering knowledge base & decompilation archive (`docs/`)**
- A clean-room **C++ recreation of `opt/hmi` (`src/hmi/`)**

The primary reference builds are VW **`5624`** (`std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar`) and ŠKODA **`5606`** (`std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar`). MQB co-simulation tests also covered **`5532`** (`280B`) and **`8.5.9.9`** (`5GD035280C` / `5712`).

---

## Project Overview & Current State

The emulator runs the retail firmware or the recreated HMI. The archive documents the stock binaries that both projects use.

1. **Dual-QEMU Full-System Emulator (`qemu/` + `tools/`) — *Full PQ & MQB Co-Simulation***:
   - The ARM emulator boots the **unmodified retail Linux 3.0.35 kernel (`kernelImage`) and ARMv7 userland (`opt/vmf`, `opt/hal_init`, `opt/vgw`, `opt/pwr_agent`, `opt/sysupdate`, `opt/media`, `opt/bt`, `opt/hmi`, etc.)** in `qemu-system-arm` (`-M rcd330`). The second emulator runs the **unmodified stock Renesas RH850/F1L VIP MCU firmware (`vipImage.bin`)** in `qemu-system-rh850` (`-M rh850-f1l`). The emulators communicate through virtual SPI IPCL, GPIO SRQ and RSCAN0 CAN. The VIP supports persistent DataFlash (`vip_dflash.bin`) and optional VIP GDB debugging (`--vip-gdb`).
   - The emulator models these devices on the Freescale i.MX6 Eagle board (`MACH_TYPE 4400`).
     - The i.MX6 IPUv3 display controller (`800x480` `/dev/fb0` + foreground overlay)
     - The Atmel maXTouch T100 I2C capacitive touchscreen (`atmel.mxt` at `0x4b` on I2C4)
     - The Silicon Labs `Si47xx` AM/FM tuner (live seek, scan, RDS PS, 15 presets, auto-store)
     - The `ADV7182` RVC video decoder
     - USB mass storage (`--usb`) & SD card (`--sd`)
     - UART5 Bluetooth HCI.
   - The ARMv7 guest uses an OpenGL ES 2.0 / EGL software framebuffer renderer ([tools/arm_gl/gl_fb_shim.c](tools/arm_gl/gl_fb_shim.c)) for Visteon's proprietary **IGDT** graphics engine. It also uses an `LD_PRELOAD` HAL/SPI IPCL/GPIO/button shim ([tools/arm_hal_shim/hal_gpio_shim.c](tools/arm_hal_shim/hal_gpio_shim.c)).
   - The native **Qt6** headunit window (`tools/rcd330_gui/`) shows the live 800×480 touchscreen inside the virtual RCD 330 faceplate. Press and hold a hardware button, or right-click it for a quick hold.
     - Hold times for each action (`2.5 s` Long, `4.5 s` Service Mode, `10.0 s` Engineering Testmode, `10.5 s` `POWER` cold reboot)
     - PQ/MQB CAN simulator
     - **MQB Car (BAP) dock tab** (Driving Data / MFA, Vehicle Status / TPMS / Start-Stop, Service Intervals, Climate / AirCare, Driving Profile / FPA, Outdoor Temperature, Mirrors/Wipers/Lights)
     - **Headunit Coding (`DID 0x0600`) / VRM / Adaptation editor** backed by persistent coding storage ([tools/rcd330_coding.py](tools/rcd330_coding.py)).
   - **Current status**. The emulator boots both **PQ** (`5624_vw`, `5606_skoda`) and **MQB** (`5532`, `8.5.9.9`) retail `.tar` packages from start to finish with the real RH850 `vipImage.bin` (the project no longer uses the legacy HLE VIP).

     The emulator supports full 800×480 rendering, touchscreen & faceplate buttons/knobs and a live AM/FM tuner. It also supports the top-bar volume overlay, exterior temperature, RVC & 29-bit/11-bit OPS parking overlays. Other features include full MQB Car menu BAP telemetry & controls, ignition OFF/ON standby & wake, and System Information / ETM diagnostics.
2. **Recreated Headunit Software (`src/hmi/`) — *Phases 0–2 & Phase 3a–3h Complete***:
   - The project recreates stock `opt/hmi` (`5624_vw`) one function at a time in C++98. It uses ARMv7 softfp, glibc 2.13 / GCC 4.6 libstdc++ ABI, Qt Embedded 4.7.4 `libQtCore.so.4` only. [src/hmi/TRACE.json](src/hmi/TRACE.json) tracks **`3,608 / 9,580`** stock functions. To cross-compile with `zig` 0.17.1, run `./tools/build_hmi.sh`. To start the HMI in QEMU, run `./tools/run_rcd330.sh --hmi build/hmi/hmi`.
   - **Completed**:
     - **Phase 0–1:** Zig ARMv7 toolchain, 14-check ABI/`DT_NEEDED`/Qt-import gate, IGDT scene-graph & string tables, `_ovg.bin` texture loader, GLES2 + FreeType 2.4.8 text renderer.
     - **Phase 2:** Host Qt 4.7.4 `moc`, `VBaseTask`, `VmfThread`/`VBaseProxy`, subsystem proxies, notify filter chain, key/knob/tslib input drivers, IGDT touch & key focus, `ControlCreator`, `VPageManager`/`VDisplayTask`, and boot / App-Connect pages (`0x04` AppNoConn `99.88%`, `0x03` AppConnectInfo `100.00%` unmasked QEMU parity).
     - **Phase 3a (Tuner / AM-FM)** includes the full `VAMFMProxy`, `VAMFMNotifyFilter`, `VAMFMCmdFilter`, `VTunerData` and `DISPLAY_MSG` routing.
       - Tuner controls (`VTunerPresetsBar`, `DynamicList`, `StaticList`, `ScrollbarControl`, `Slider`, `VDropdownCtrl`, `VLoadingCtrl`, `VlpushupCtrl`, `VCursorLogic`)
       - **All 7 tuner screens** (`0xf9` Main, `0xfa` Setup, `0xfb` Station List, `0xfc` Station Update, `0xfd` Store Preset, `0xf8` Delete Preset, `0xdd` Auto-Store). Tests show **99.83%–100.00%** pixel parity against stock `opt/hmi`. The VIP `EVT TUNERCMD` traces match exactly under both **PQ** (red accent) and **MQB** (blue accent) coding profiles.
     - **Phase 3b (Media)** covers USB, SD, AUX and the Bluetooth audio picker. See the [Media coverage and test results](src/hmi/README.md#status) and the [completed Media plan](docs/superpowers/plans/completed/2026-12-07-hmi-phase3b-media.md).
     - **Phase 3c (Phone and Bluetooth)** adds `VBTProxy` decoders and command builders, 11 stock IGDT controls and all 28 stock-layout Phone/Bluetooth/Keypad/Popup screens. Tests show **99.99%–100.00%** unmasked PQ and **99.67%–100.00%** unmasked MQB pixel parity against stock `opt/hmi`. This phase also adds HFP and emergency-call routing, Bluetooth discovery and profile selection, and AVRCP metadata/playback/browse support for Media. See [Phone and Bluetooth coverage](src/hmi/README.md#status) and the [completed Phone and Bluetooth plan](docs/superpowers/plans/completed/2026-12-09-hmi-phase3c-phone-bt.md).
   - [Phase 3d Sound](docs/superpowers/plans/completed/2026-12-13-hmi-phase3d-sound.md) adds five [Sound pages](src/hmi/display/page/sound/) and audio controls. All 37 unmasked frames per profile passed the 99.5% threshold against saved stock captures. Minimum matches were 99.941% for PQ and 99.672% for MQB. Both profiles matched the stock audio commands in order and payload.
   - [Phase 3e System Setup](docs/superpowers/plans/completed/2026-12-18-hmi-phase3e-system-setup.md) adds SETUP navigation, display settings, languages, units, time, information and factory settings. See [verified behavior and test coverage](docs/hmi-internals.md#system-setup-main-page-ee).
   - [Phase 3f Car and BAP](docs/superpowers/plans/completed/2026-12-20-hmi-phase3f-car-bap.md) adds all 29 Car, Vehicle Settings, Personalization, Climate/AirCare/Park-Heater, PDC, and Optical Parking (`OPS`) screens under `src/hmi/display/page/{car,climate}/` with full `VBAPProxy`/`VDiagProxy` decoding and PQ/MQB live parity verification. See [Car and BAP coverage](docs/hmi-internals.md#phase-3f-car-and-bap-verified-coverage-and-results).
   - [Phase 3g Popups and Priority Arbitration](docs/superpowers/plans/completed/2026-12-28-hmi-phase3g-popups.md) adds the 10-slot popup priority stack (`pop_page_table` + `VDisplayProxy`), `vpopupmanager`, and all 75 remaining non-projection, non-camera popup screens across System/Power/Thermal, SafeCode, Car/FPA/TPMS/Climate/Personalization, Bluetooth, and Phone/Voice Dial. See [Popups coverage and results](docs/hmi-internals.md#phase-3g-popups-and-priority-arbitration-verified-coverage-and-results).
   - [Phase 3h Service Mode, ETM, EOL Test and Diag Display Test](docs/superpowers/plans/completed/2026-12-29-hmi-phase3h-service-etm-eol.md) adds `VServiceProxy` (`0xBD`/`0xBE`), `VDiagProxy` completion (`0xA0`/`0xA1`/`0x73`), `VServiceData`, full `VETMData`, SETUP long-press entry, and all 48 Service/SWDL/EOL/Diag/ETM screens (`223 / 255` `ShowPage` screens implemented). See [Service/ETM/EOL coverage and results](docs/hmi-internals.md#phase-3h-service-mode-etm-eol-test-and-diag-display-test-verified-coverage-and-results).
3. **Complete Reverse Engineering Archive (`docs/` & `resources/`)**:
   - The archive covers **all 31 ARMv7 ELF binaries and libraries** and the **Renesas RH850 VIP MCU firmware (`vipImage.bin`)** from `5624_vw` (`27,422` functions in total). It includes per-binary `README.md` guides, symbol/asset metadata, and cross-cutting specs under [docs/decompiled/](docs/decompiled/README.md). The public GitHub mirror omits raw Ghidra `functions/*.c` dumps. See [docs/decompiled/README.md](docs/decompiled/README.md).
   - **Official YanFeng Visteon `SW5515` (`7.4.8.2`) Engineering Knowledge Base (`docs/r340-analysis/`)**: Release notes, Renesas `CC-RH` linker maps (`18,323` VIP symbols across Bootloader / PQ LS / PQ HS / MQB), host source tree & function catalogs (`1,881` files, `17,962` functions), `619` VMF interfaces, `162` UDS/FDIAG DIDs, memory/boot budgets, and QA behavioral specs ([docs/r340-analysis/README.md](docs/r340-analysis/README.md)).
   - **VW UHV-NAR / PQ35/46 CAN DBC & FIS Knowledge Base (`docs/uhv-nar-analysis/`)**: Authoritative PQ35/PQ46 Infotainment CAN DBC (`235` messages, `2,084` signals), BAP 1.4, and KPB/APP_SD instrument-cluster menu protocol ([docs/uhv-nar-analysis/README.md](docs/uhv-nar-analysis/README.md)).
   - **100% decoded `_ovg.bin` UI texture catalogs** ([gresfiles_catalog_5624.json](docs/decompiled/5624/hmi/gresfiles_catalog_5624.json), [gresfiles_catalog_5606.json](docs/decompiled/5624/hmi/gresfiles_catalog_5606.json)), declarative **IGDT scene graphs** ([resources/scenes/](resources/scenes)), and **multi-language string dictionaries** ([resources/translations/](resources/translations)).

---

## Quickstart: Running Original or Recreated Firmware in QEMU

### 1. Clone (with the modified QEMU submodule)
```sh
git clone https://github.com/dmaniaa/rcd330-fw.git
cd rcd330-fw
git submodule update --init --depth 1 qemu
```
> **Note:** Do not use `--recurse-submodules` — QEMU's own nested `roms/*` submodules (e.g. `edk2` → `libspdm` → `openssl` → `pyca-cryptography`) are unnecessary for building `arm-softmmu` / `rh850-softmmu`, download ~6.5 GB, and exceed Windows' 260-character path limit.

### 2. Prerequisites
- **macOS**:
  ```sh
  brew install ninja meson cmake qt pkg-config glib pixman python3 e2fsprogs
  ```
- **Debian / Ubuntu Linux**:
  ```sh
  sudo apt-get update && sudo apt-get install -y \
    git build-essential cmake ninja-build meson pkg-config qt6-base-dev e2fsprogs cpio \
    python3 python3-venv libglib2.0-dev libpixman-1-dev libslirp-dev libfdt-dev
  ```
- *(Optional, for rebuilding the recreated `opt/hmi` in `src/hmi/`)*: `zig` **0.17.1** and `llvm-readelf`.
- Put the original firmware `.tar` packages in `original-fw/`. Git ignores this directory. Examples include `original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar` or `original-fw/std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar`.

### 3. Build & Launch the Emulator (Stock Firmware)
Run the command below to start the emulator. If necessary, the launcher builds `qemu/build/qemu-system-arm` (`-M rcd330`), `qemu/build/qemu-system-rh850` (`-M rh850-f1l`), and the native Qt6 window (`build/gui/rcd330_gui`). It extracts `zImage` + `vipImage.bin` from the retail firmware `.tar`. It stores the cached initramfs in `build/cache/<fw_id>/`. It opens the unified RCD 330 faceplate + display + CAN/Coding/MQB Car window. Close the window to stop both QEMU instances cleanly.

```sh
./tools/run_rcd330.sh [path/to/firmware.tar]
```

To build and start each component manually, run these commands.
```sh
# 1. Configure and build qemu-system-arm (-M rcd330) and qemu-system-rh850 (-M rh850-f1l):
./tools/build_qemu.sh

# 2. Build and test the native Qt6 display & control panel:
./tools/build_gui.sh --test

# 3. Build (or copy prebuilt) ARM guest shims (libEGL/libGLESv2, libhal_gpio_shim, /sbin/init):
./tools/build_shims.sh

# 4. Stage a retail firmware .tar into build/cache/<fw_id>/{zImage,rootfs.cpio.gz,vipImage.bin}:
./tools/build_rootfs.sh [path/to/firmware.tar]

# 5. Launch dual-QEMU + unified native RCD 330 window:
./tools/run_rcd330.sh [path/to/firmware.tar]
```

### 4. Build & Run the Recreated `opt/hmi` (`src/hmi/`)
```sh
# Cross-build build/hmi/hmi and run the 14-check ABI/Qt gate:
./tools/build_hmi.sh

# Run host C++ unit tests (add --no-assets to skip the full _ovg.bin texture sweep):
./tools/build_hmi.sh --host-tests

# Launch dual-QEMU with the recreated opt/hmi in place of the stock binary:
./tools/run_rcd330.sh --hmi build/hmi/hmi

# Run full QEMU stock-vs-recreated pixel & trace parity tests (PQ or MQB):
RCD330_QEMU_TESTS=1 python3 -m unittest discover -s tools/tests -p "test_hmi_*.py" -v
RCD330_QEMU_TESTS=1 RCD330_CODING_PROFILE=mqb python3 -m unittest tools.tests.test_hmi_tuner -v
```

---

## Documentation Index

- [Architecture, Boot Chain & Process Map](docs/architecture.md)
- [`opt/hmi` Internals (Qt4 + IGDT GLES2, Input & All 18 VMF Proxies)](docs/hmi-internals.md)
- [VMF IPC Protocol & `opt/vgw` SPI IPCL Routing Matrix](docs/ipc-and-vgw.md)
- [Instrument Cluster (Maxi-DOT / MFA+ / MFD) Integration — PQ vs. MQB](docs/cluster-integration.md)
- [Headunit Coding (`DID 0x0600`), Feature Manager & RVC/OPS Wire Spec](docs/coding.md)
- [Vehicle Profiles, Sister-Car Cross-Checks & DSP Frequency Response (EQ)](docs/vehicle-profiles-and-eq.md)
- [IGDT Assets (`_ovg.bin`), Scene Graphs & Multi-Language Strings](docs/assets-and-localization.md)
- [Firmware Packaging (`opt/sysupdate`) & QEMU Rootfs Staging](docs/firmware-packaging-and-update.md)
- [PQ CFW development rootfs, firmware selections and QEMU verification](docs/cfw-rootfs.md)
- [Community & Online Sources Synthesis](docs/online-sources-summary.md)
- [Known Firmware Bugs: Android Auto BT Call Echo (ALPS ECNR State Machine)](docs/bugs/android-auto-echo-ecnr.md)
- [Official YanFeng Visteon `SW5515` (`7.4.8.2`) Engineering Knowledge Base & Symbol Catalogs (`docs/r340-analysis/`)](docs/r340-analysis/README.md)
- [VW UHV-NAR / UHV High (`7P6 035 730 J/K/L`, SW `4000`) Analysis, PQ35/46 Infotainment CAN DBC & KPB FIS Protocol (`docs/uhv-nar-analysis/`)](docs/uhv-nar-analysis/README.md)
- [Decompiled Binary Index (`5624/` + `diff-5624vs5606/` + `diff-5624vs780/` + `diff-5624vs8599/` + `diff-5624vs5532/` + `diff-5624vs5614/`)](docs/decompiled/README.md)
- [5624 (VW) vs. 5606 (ŠKODA `7.1.2.2` + `DE_CV`) Firmware Diff](docs/diff-5624-vs-5606.md)
- [5624 (VW) vs. RCD 780 (`8.5.9.7` CR222 + `5814` DE Overlay) Firmware Diff](docs/diff-5624-vs-rcd780.md)
- [5624 (VW) vs. Official `8.5.9.9` CR222 (`5GD035280C` / `5712`) & RCD 780 Firmware Diff](docs/diff-5624-vs-8599.md)
- [5624 (VW) vs. `5532` (`280B` / `5.7.9.2` MQB + `rcd330plus.com` Mod) Firmware Diff](docs/diff-5624-vs-5532.md)
- [5624 (VW) vs. `5614` (`CarPlayCallSoundFixed` / `5.7.9.2` PQ Hybrid) Firmware Diff](docs/diff-5624-vs-5614.md)
- [Personal RCD 360 Pro 2 (`5606` Škoda Dump) vs. Stock `5606_skoda` & `5624_vw` Forensics](docs/diff-5624-vs-rcd360-pro2.md)
- [AI Agent Guide (`AGENTS.md`)](AGENTS.md)
- [Recreated `opt/hmi` Guide (`src/hmi/README.md`)](src/hmi/README.md)

---

## License

Original code, scripts, shims, Qt6 control panel, recreated HMI source (`src/hmi/`), and documentation are licensed under the [MIT License](LICENSE). Third-party components retain their upstream licenses — including the modified QEMU submodule (`GPL-2.0`) and prebuilt guest helpers in [tools/prebuilt/](tools/prebuilt/README.md) (`BusyBox` GPL-2.0, `libQtCore.so.4` LGPL-2.1). This repository contains no retail firmware images.
