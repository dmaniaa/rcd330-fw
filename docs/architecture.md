# RCD 330 Firmware & Hardware Architecture

Technical reference derived from direct Ghidra 12.2 decompilation of all 31 core ARMv7 ELF binaries and libraries plus the RH850 VIP firmware in `5624_vw` (`6RD 035 187 B/C/E/F`, Noname/Visteon) and `5606_skoda` firmware images ([docs/decompiled/README.md](decompiled/README.md)), cross-checked against the official YanFeng Visteon `SW5515` (`7.4.8.2`) engineering package ([docs/r340-analysis/README.md](r340-analysis/README.md)) and community hardware analysis ([online-sources-summary.md](online-sources-summary.md)).

---

## 1. Hardware Platform Overview

| Subsystem | Component / Specification | Notes |
|---|---|---|
| **Application SoC (ApP)** | NXP / Freescale i.MX6 Solo / DualLite (`MCIMX6S6AVM08AC`, ARMv7-A Cortex-A9) | Visteon Eagle board (`MACH_TYPE 4400` / `0x1130`), runs Linux 3.0.35 in every build (`5624` `3.0.35-5.1.10`, `5606` `3.0.35-5.1.6`; the `3.0.38` / `3.1.15` `KERNL_VER` values in `opt/stdplus.ini` are package metadata only), `/dev/fb0` 800x480 |
| **GPU & Display** | Vivante GC880 / GC320 / GC355 (`libGAL`, `libEGL`, `libGLESv2`) + i.MX6 IPUv3 | Hardware 2D/3D acceleration for IGDT (`opt/hmi`), IPUv3 Channel 23 (`MEM_BG_SYNC`) scanout |
| **System RAM** | 512 MB DDR3 (187B/C/E/F) · 256 MB on early 187A | 512 MB required for CarPlay / Android Auto `5xxx` builds |
| **NAND Flash & MTD** | 256 MB SLC NAND (Spansion `ML02G100BHA00`; Micron `MT29F2G08ABAEAH4` confirmed on an RCD 360 Pro 2), `mtd0`..`mtd5` | `mtd0` U-Boot, `mtd1` Kernel, `mtd2` UBIFS `/`, `mtd3` `/pss1`, `mtd4` `/pss2`, `mtd5` splash logo |
| **Vehicle MCU (VIP)** | Renesas RH850/F1L (`R7F7010253`, QFP-100, 1 MB flash `vipImage.bin`, 128 KB RAM, 32 KB DataFlash; built with Renesas `CC-RH V1.01.00`) | CAN transceiver controller, PQ/MQB identity, power rail `EN` sequencing, hardware watchdog, audio/tuner DSP & amp control ([vip-architecture-and-memory-maps.md](r340-analysis/vip-architecture-and-memory-maps.md)) |
| **Audio DSP & Power Amp** | NXP `TEF663x` ("HERO") DSP/AM-FM tuner + NXP `TDF8546` quad BTL audio power amplifier | Controlled over I2C by VIP (`audio.driver.dsp.tef663x` / `audio.driver.amp.tdf8546`); see [vip-architecture-and-memory-maps.md](r340-analysis/vip-architecture-and-memory-maps.md) |
| **VIP <-> SoC Link** | SPI IPCL (`/dev/spidev0.0`, `/dev/v850srq`, GPIO 83) | Driven by `opt/lib/libHAL.so.1.0.0` (`spi_ipcl_read` / `spi_ipcl_write`) and `opt/vgw` |
| **Touchscreen** | Atmel maXTouch T100 (`atmel_mxt_ts`, I2C4 `0x021f8000` / `/dev/i2c-3`, addr `0x4b`, GPIO1_27 IRQ) | Configured via `/lib/firmware/maxtouch.cfg`; read via `tslib` (`/dev/event1`, `/etc/pointercal`, `/etc/ts.conf`) |
| **Faceplate Buttons & Knobs** | `/dev/event0` (`EV_KEY` codes `1..10`) & `/dev/tuner_knob` (`0x32`/`0x33`) | Read by `VKeyDriver` ([`0xaa77c`](decompiled/5624/hmi/functions/0xaa77c.c)) & `VKnobDriver` ([`0xaa3e0`](decompiled/5624/hmi/functions/0xaa3e0.c)) in `opt/hmi` |
| **Reverse Camera (RVC)** | Analog Devices `ADV7182` (I2C4 `/dev/i2c-3`, addr `0x21`) | CVBS-to-digital V4L2 video decoder (`/dev/video0`, overlay `/dev/video17`), managed by `opt/camera` and `VCameraTask` |
| **Bluetooth Module** | ALPS (`BT_VER = C210`, UART) | Firmware stored in `bt_ac_firm/`, managed by `opt/bt` (`libcidb_sdk.so`) |

---

## 2. Flash & Filesystem Layout

On the target Linux system (`/etc/rc.d/rcS` & `/opt/launch.sh`):
- **`/` (`ubi0:rootfs` on `mtd2`)**: UBIFS root filesystem holding Linux system libraries (`/lib`, `/usr/lib`, `/usr/local/qte4.7.4`), certificates (`/etc`), MirrorLink kernel modules (`/mirrorlink`), and the `/opt` application tree. Remounted read-only (`mount -o remount,ro /`) by `rcS` prior to launching `/opt/launch.sh`.
- **`/opt`**: All infotainment binaries, shared libraries (`opt/lib/`), UI bitmap packs (`opt/gresfiles/`), TTF fonts (`opt/data/sysupdate_source/`), shell scripts, and Android Auto / CarPlay / CarLife / MirrorLink components.
- **`/pss1` & `/pss2` (`ubi1:pss1` on `mtd3`, `ubi2:pss2` on `mtd4`)**: Persistent Vehicle Settings Store (10 MB primary + 10 MB backup with automatic mutual recovery in `rcS` `pss_handle_with_recovery`) containing `stdplus.ini`, `hmi_autotest.ini`, `config/*.conf`, coding (`DIAG_PSS_CODING.pss`), feature flags (`FEATURE_MANAGER_PSS_BLK.pss`), BT state, safecode lock state, and `/pss2/app_data`.

For official Visteon DDR/NAND memory budgets (`512` MB DDR / `256` MB NAND breakdown), cold-boot & RVC timing benchmarks, AP GCC `4.6.2` / Qt `4.7.4` / `CC-RH V1.01.00` toolchains, and the complete host repository tree (`1,881` source files), see [r340-analysis/release-and-build-system.md](r340-analysis/release-and-build-system.md), [r340-analysis/source-architecture-host.md](r340-analysis/source-architecture-host.md), and [r340-analysis/behavioral-specs-and-qa.md](r340-analysis/behavioral-specs-and-qa.md).

---

## 3. True Boot Sequence & Runtime Process Supervision

Decompiling `opt/pwr_agent` ([`FUN_0000d59c`](decompiled/5624/services/pwr_agent/functions/0xd59c.c), `start_next_group_transition`) revealed why most services are commented out in `/opt/launch.sh`: **`opt/pwr_agent` is the runtime process supervisor** that spawns the remaining infotainment daemons in power-state groups after establishing the VIP handshake.

```mermaid
flowchart TD
    UB["u-boot.bin (mtd0)"] --> K["kernelImage (mtd1)"]
    K --> RCS["/etc/rc.d/rcS"]
    RCS --> CAM["/opt/camera (Early RVC V4L2 Daemon)"]
    RCS --> RCL["/etc/rc.d/rc.local & rc.ts"]
    RCS --> PSSMNT["pss_handle_with_recovery (/pss1 & /pss2)"]
    PSSMNT --> LAUNCH["/opt/launch.sh"]
    LAUNCH --> VMF["opt/vmf (VMF Message Bus Daemon)"]
    LAUNCH --> HAL["opt/hal_init + libHAL/libOSAL"]
    LAUNCH --> PWR["opt/pwr_agent -o -v (Watchdog & Process Supervisor)"]
    LAUNCH --> SYS["opt/sysupdate (USB/SD Tar Updater)"]
    LAUNCH --> MFID["opt/mfid (Apple MFi Auth Daemon)"]
    PWR -->|"Staged Power Group Startup (0xd59c)"| VGW["opt/vgw (VMF <-> SPI IPCL Gateway)"]
    PWR -->|"Staged Power Group Startup"| PSS["opt/pss (Persistent Storage Service)"]
    PWR -->|"Staged Power Group Startup"| AUD["opt/audio_proc (Audio Manager)"]
    PWR -->|"Staged Power Group Startup"| MED["opt/media (USB/SD/AUX Media Service)"]
    PWR -->|"Staged Power Group Startup"| BT["opt/bt (ALPS Bluetooth Service)"]
    PWR -->|"Staged Power Group Startup"| HMI["opt/hmi (Qt4 Event Loop + IGDT GLES2 UI)"]
    PWR -->|"Staged Power Group Startup"| DIAG["opt/diag & opt/diag_eol (UDS/EOL Diagnostics)"]
    PWR -->|"Staged Power Group Startup"| EXLAP["opt/exlap (Exlap Vehicle Telemetry Server)"]
    PWR -->|"Staged Power Group Startup"| CONN["opt/connect_mgr + start_carplay.sh + launch_aa.sh + start_carlife.sh + start_mdnsd.sh"]
    VMF <--> VGW
    VMF <--> PWR
    VMF <--> HMI
    VMF <--> AUD
    VMF <--> MED
    VMF <--> BT
    VMF <--> PSS
    VMF <--> DIAG
    VMF <--> SYS
    VMF <--> CONN
    VGW <-->|"SPI IPCL (libHAL.so)"| VIP["Renesas RH850 VIP MCU"]
    VIP <-->|"CAN Bus"| CAR["Vehicle PQ/MQB Cluster & Modules"]
```

### Runtime Services (All 31 Decompiled Binaries & Libraries)
- **`opt/vmf`**, **`opt/lib/libvmf_client.so`**, **`opt/lib/libvmf_trace.so`**: Central publish/subscribe IPC message broker using System V shared memory and message queues. CLI helpers: **`opt/tools/vmf_send`** and **`opt/tools/vmf_rcv`**.
- **`opt/hal_init`**, **`opt/lib/libHAL.so.1.0.0`**, **`opt/lib/libOSAL.so.1.0.0`**: Hardware abstraction (SPI IPCL `/dev/spidev0.0`, `/dev/v850srq`, GPIO sysfs) and OS abstraction (threads, timers, logging, INI access).
- **`opt/vgw`**: Bridges VMF message groups `[0x8f, 0x8d, 0x7c]` and power channel `0x8e` to the Renesas RH850 VIP MCU over SPI IPCL. See [ipc-and-vgw.md](ipc-and-vgw.md).
- **`opt/pwr_agent`**: Manages power state transitions (`CL_S`, `CL_15`, standby/run/user-off, battery warnings), syncs version metadata in `/pss1/stdplus.ini`, supervises power-group service startup/shutdown ([`0xd59c`](decompiled/5624/services/pwr_agent/functions/0xd59c.c)), and feeds the periodic watchdog keepalive (`0x8f:0x03`) so VIP does not power-cycle the SoC after ~60 s.
- **`opt/hmi`**: 800x480 infotainment display and control logic application (`9,580` decompiled functions). See [hmi-internals.md](hmi-internals.md).
- **`opt/audio_proc`**: Audio Manager handling volume (`0..30`), mute, equalizer, fader/balance, and audio source switching with `VAudioProxy` (`0x3C..0x3F`, `0x45`, `0x47`).
- **`opt/media`**: Media indexing, browsing, and playback service for USB, SD, and AUX inputs (`0x28..0x2A`).
- **`opt/bt`**: Bluetooth stack daemon interfacing with the ALPS C210 UART module for HFP calls, phonebook sync, and A2DP streaming (`0x1E..0x20`, `0x22`, `0x26`, `0x27`).
- **`opt/camera`**: Early-boot V4L2 camera helper started by `/etc/rc.d/rcS` for instant Reverse Camera (`ADV7182`) display before userland completes startup.
- **`opt/pss`**: Persistent settings daemon reading/writing `.pss` blocks under `/pss1` and `/pss2` (`0x72`, `0x8C`).
- **`opt/diag`** & **`opt/diag_eol`**: Handle VW UDS and End-of-Line diagnostics, coding bytes, and fault memory reporting (`0x73`, `0xA0`, `0xA1`).
- **`opt/exlap`**: Exlap vehicle data server interfacing with VMF and `VBAPProxy`.
- **`opt/sysupdate`**: Validates and applies USB/SD `.tar` update packages (`0xBD`, `0xBE`). See [firmware-packaging-and-update.md](firmware-packaging-and-update.md).
- **`opt/screenshot`**: VMF listener capable of capturing `/dev/fb0` screenshots to PNG.
- **Smartphone Projection Stack**:
  - **`opt/connect_mgr`**: USB role switcher (`/proc/driver/usbroleswitch/0/mode`) and session coordinator (`0x8D`, `0xC8`, `0xC9`).
  - **Apple CarPlay**: **`opt/carplay_App`** (`0x81`, `0xC2`, `0xC3`), **`opt/carplayd`**, **`opt/iap2d`**, **`opt/mfid`**, **`opt/lib/libCarPlayAudio.so`**, **`opt/lib/libCarPlayPlatformSystem.so`** (launched by `opt/start_carplay.sh`).
  - **Android Auto**: **`opt/AndroidAuto/bin/AAP_Application`** (`0xDC`, `0xDD`) and `aap_service` (launched by `opt/launch_aa.sh`).
  - **Baidu CarLife**: **`opt/carlife_daemon`** (`0x83`, `0xC7`, launched by `opt/start_carlife.sh`).
  - **MirrorLink**: **`opt/lib/mirrorlink/libmlc_iface.so`** (`0xA4`, `0xC4`, `0xD2`, linked directly into `opt/hmi`).

---

## 4. Two-Part Project Architecture: QEMU Emulator & Alternative Headunit Software

This repository is organized around two primary components:

### Part 1: QEMU-Based Full-System Firmware Emulator (`qemu/` + `tools/`)
Boots and executes the **unmodified original retail ARMv7 firmware (`5624_vw`)** by emulating the Freescale i.MX6 Eagle board and its peripheral chips:
- **[qemu/hw/arm/rcd330.c](../qemu/hw/arm/rcd330.c)** (`-M rcd330`): Custom i.MX6 board (`MACH_TYPE 4400`, `digprog = 0x00610000`, 512 MB RAM) with Vivante GPU MMIO stubs (`0x00130000`, `0x00134000`, `0x02204000`), MXS APBH/GPMI reset block stub (`0x00112000`), `ADV7182` I2C stub (`0x20`/`0x21`), I2C4 controller (`0x021f8000`), uSDHC1 SD card slot, and 1x real-time i.MX6DL GPT `EN_24M`/`PRESCALER24M` + continuous Free-Run counter emulation ([qemu/hw/timer/imx_gpt.c](../qemu/hw/timer/imx_gpt.c)).
- **[qemu/hw/display/imx6_ipu.c](../qemu/hw/display/imx6_ipu.c)** (`imx6.ipu`): Emulates i.MX6 IPUv3 registers, 60 Hz VSYNC interrupts, and CPMEM Channel 23 (`MEM_BG_SYNC`) 800x480 framebuffer scanout (exposed over localhost VNC/RFB to the native Qt6 faceplate window, blanking immediately on reset).
- **[qemu/hw/input/atmel_mxt.c](../qemu/hw/input/atmel_mxt.c)** (`atmel.mxt`): Emulates the Atmel maXTouch T100 I2C touchscreen at `0x4b` on I2C4 (GPIO1_27 IRQ), translating mouse/pointer clicks and drags into T100 multi-touch reports for the kernel's `atmel_mxt_ts` driver and `tslib`.
- **[qemu/hw/misc/rcd330_vip.c](../qemu/hw/misc/rcd330_vip.c)** (`rcd330-vip`): Emulates the Renesas RH850 VIP MCU on eCSPI2 and fast MMIO `0x021fc000`, handling SPI IPCL handshakes, BAP startup/exit ACKs (`0x69`/`0x6b`), watchdog keepalives, CAN/BAP vehicle telemetry, physical faceplate button press/hold/release events (`/dev/event0` FIFO at `0x021fc020`), 10 s `POWER` hard-reboot timer with EEPROM persistence across resets, and volume/mute updates, controlled over a TCP chardev socket (`127.0.0.1:4444`).
- **[qemu/hw/dma/imx_sdma.c](../qemu/hw/dma/imx_sdma.c)** (`imx.sdma`, `0x020ec000`, GIC SPI 2): Minimal i.MX6 SDMA host interface for the 3.0.35 `imx-sdma` + `imx_uart` drivers. No SDMA RISC scripts run: Channel 0 `C0_SETDM` context loads (`struct sdma_context_data`, `gReg[6]` = peripheral FIFO address) are parsed directly, and channels whose peripheral address is a UART `URXD`/`UTXD` copy bytes between guest-RAM buffer descriptors and the UART, writing the received count back into `bd.mode.count` (the driver reports `4096 - residue`). RX channels wake on the UART's `dma-rx-req` line (UART5 RX = event 33) and complete with 0 bytes after 1 ms idle, which `dma_rx_callback` (`0x801fb374`) turns back into `UCR1_RRDYEN`. Without this device `imx_startup` hit `imx-sdma: Timeout waiting for CH0 ready` / `error in RX dma configuration.` and freed UART5's IRQ, so `/dev/ttymxc4` never worked. Other memory<->peripheral channels (e.g. `opt/media`'s ALSA stream into the ASRC input FIFO `0x02034060`) have their first buffer descriptor completed at once without moving data and are logged as unimplemented. Peripheral-to-peripheral channels (two peripheral addresses in `gReg[2]`/`gReg[6]` plus two DMA events, e.g. ASRC output `0x02034064` -> ESAI TX `0x02024000` for `asrc_esai`) stay enabled and never complete a BD or raise `H_INTR`, as on hardware; an interrupt on such a mode-3 channel made `sdma_tasklet` log `SDMA MODE other unvalid error` / `Unvalid SDMA MODE!` about 12 times a second.
- **[qemu/hw/audio/imx6_asrc.c](../qemu/hw/audio/imx6_asrc.c)** (`imx6.asrc`, `0x02034000`, GIC SPI 50): Minimal i.MX6 ASRC so the 3.0.35 `mxc_asrc` driver and the `asrc_esai` / `asrc_ssi` DAI links can stream. Stock `opt/media` plays through `/usr/bin/media_player ... hw:0,2` (`asrc_esai`). `asrc_start_conv` (kernel `0x802deba0`) sets `ASRCTR.ASREx` (bit `1+pair`), then spins with IRQs masked until `ASRCFG.INIRQx` (bit `21+pair`) is set. With the ASRC unmapped that register read 0 and the guest hard-hung the moment playback started. The model sets `INIRQx` as soon as the pair is enabled. It discards input-FIFO writes (`ASRDIx`), returns silence from `ASRDOx`, reports `ASRSTR.AIDEx` with no error flags, and keeps every other register as plain storage. It models no rate conversion, FIFO levels, DMA requests or interrupts.
- **Guest ALSA config ([tools/guest_alsa/](../tools/guest_alsa/usr/share/alsa/alsa.conf))**: Retail update `.tar`s are partial overlays without `/usr/share/alsa/` (only full NAND dumps such as `rcd780_dump` carry it). Without `alsa.conf`, every `snd_pcm_open()` fails (`Unknown PCM hw:0,0`), `alsasink` never reaches PAUSED, and `media_player`'s `gst_mp_get_stream_duration` refuses to answer. Every track then showed `0:00` / "Error: Device". [tools/build_rootfs.sh](../tools/build_rootfs.sh) therefore stages the stock upstream alsa-lib `1.0.24.1` text config (`alsa.conf`, `cards/aliases.conf`, `pcm/*.conf`; the guest's `libasound.so.2.0.0` is `1.0.24.1`) into `/usr/share/alsa` when the firmware tree lacks it. `/etc/asound.conf` and the `hw:0,2` routing stay stock. With both fixes the stock HMI reports the fixtures' real 15 s totals and the playtime advances in real time on USB (devid 1) and SD (devid 2).
- **[qemu/hw/misc/rcd330_alps_bt.c](../qemu/hw/misc/rcd330_alps_bt.c)** (`chardev-rcd330-alps-bt` on UART5): ALPS C210 Bluetooth module peer for retail `opt/bt`. The module reboots when `opt/bt` `bt_hw_init` (`0x51a38`) pulses `BT_RST` (gpio176, mirrored by the hal shim to `rcd330-vip` MMIO `+0x28`) and emits `ASIP_INIT` + `BT_APPL_APP_INIT_IND` (`0x0401`) after a 500 ms boot delay (the port is opened and `tcflush()`ed *after* the reset pulse). `0x0401` is held until the host ACKs `ASIP_INIT`, because `opt/bt`'s UART parser (`0x57320`) drops the rest of a read chunk after `ASIP_INIT`. `BtConfigInitSM` then completes (`BT module BT INITIALIZED SUCCESS`); `BT STATUS` / `BT INFO` on the VIP control socket expose the module state.
- **ARM Guest Shims & Native Control Panel (`tools/`)**:
  - [tools/arm_gl/gl_fb_shim.c](../tools/arm_gl/gl_fb_shim.c): Guest `libEGL.so.1` / `libGLESv2.so.2` software renderer implementing the 11 `egl*`, 4 `fb*`, and 58 `gl*` calls used by IGDT in `opt/hmi` and scanning out to `/dev/fb0`.
  - [tools/arm_hal_shim/hal_gpio_shim.c](../tools/arm_hal_shim/hal_gpio_shim.c): Guest `LD_PRELOAD` bridge connecting `libHAL.so` GPIO/SPI IPCL, `/dev/v850srq`, and virtual `/dev/event0` to `rcd330-vip`. `/sbin/init` sets `QEMU_ALPS_UART=1`, so `/dev/ttymxc4` is the real UART5 and gpio176 (`BT_RST`) writes reach the ALPS peer; `QEMU_ALPS_UART=0` selects the old pipe stub.
  - [tools/rcd330_gui/](../tools/rcd330_gui/CMakeLists.txt): Unified cross-platform (macOS + Linux) native C++20 / Qt6 Widgets window (`build/gui/rcd330_gui`) embedding the live 800x480 touchscreen display over localhost RFB/VNC inside the VW RCD 330 faceplate bezel (with real press-and-hold + right-click quick-hold shortcuts, `POWER` 10 s hard reboot, volume/tune rotary knobs, CAN/BAP vehicle & tuner controls, VW Long Coding editor via [tools/rcd330_coding.py](../tools/rcd330_coding.py), and live VIP/IPCL console log).

### Part 2: Recreated Headunit Software (In Progress)
The project also houses a recreation of the stock headunit software, one `src/<binary>/` directory per recreated stock binary. The first is [src/hmi/](../src/hmi/README.md), a C++ structural port of `5624_vw` `opt/hmi` (toolchain and IGDT renderer done), traced to stock VAs via [src/hmi/TRACE.json](../src/hmi/TRACE.json) and verified against the QEMU hardware model.
