# VIP (Renesas RH850/F1L MCU) Architecture, Memory Maps & Linker Symbols

This reconstruction uses these sources.
- `2015_MIBG2_STDPLUS_6.5INCH_MEMORY_VIP_PQ_Auto_T_LS_7482.xls` (`Application Map file` + `BootLoader Map file` + `Detailed_CRE`)
- `2015_MIBG2_STDPLUS_6.5INCH_MEMORY_VIP_PQ_Auto_T_HS_7482.xls`
- `2015_MIBG2_STDPLUS_6.5INCH_MEMORY_VIP_MQB_Auto_7482.xls`
- Coverity `FileMatrix_VIP.csv` (`253` files, `116,748` LOC, `93` defects) & `FunctionMatric_VIP.csv` (`2,225` functions)
- QAC `QAC_VIP_MQB.csv` (`1,721` functions), `QAC_VIP_PQ.csv` (`1,361` functions), `Warnings_VIP.txt` (`9` RH850 warnings)
- `STD+6.5INCH_SourceCode_FileList_7.4.8.2.xlsx` (`146` VIP `.c`/`.h` source files)

Full searchable symbol & memory catalogs:
- [catalogs/vip_symbols_bootloader.tsv](catalogs/vip_symbols_bootloader.tsv) (`270` symbols: `178` funcs, `60` data)
- [catalogs/vip_symbols_pq_ls.tsv](catalogs/vip_symbols_pq_ls.tsv) (`4,734` symbols: `2,930` funcs, `1,691` data)
- [catalogs/vip_symbols_pq_hs.tsv](catalogs/vip_symbols_pq_hs.tsv) (`4,582` symbols: `2,803` funcs, `1,666` data)
- [catalogs/vip_symbols_mqb.tsv](catalogs/vip_symbols_mqb.tsv) (`8,737` symbols: `4,087` funcs, `4,301` data)
- [catalogs/vip_object_memory.tsv](catalogs/vip_object_memory.tsv) (`221` `.obj` files with per-variant ROM & RAM bytes)
- [catalogs/vip_source_files.tsv](catalogs/vip_source_files.tsv) (`253` VIP source files with LOC & Coverity defects)

---

## 1. Hardware & Toolchain Summary

- **MCU**: Renesas `RH850/F1L` — `1,048,576` B (`1 MB`) Code Flash ROM, `131,072` B (`128 KB`) RAM, `32,768` B (`32 KB`) DataFlash NVM.
- **Compiler / Linker**: Renesas `CS+` / `CC-RH V1.01.00` (`ccrh`) & `Renesas Optimizing Linker (V1.01.01)`.
- **Hardware Drivers Confirmed in VIP Source Tree**:
  - **Amplifier**: NXP `TDF8546` quad BTL audio power amplifier (`audio.driver.amp.tdf8546/amp_tdf8546_driver.c`, `amp_driver_cfg.h` — `4,974` LOC).
  - **DSP & AM/FM Tuner**: NXP `TEF663x` ("HERO") DSP/tuner (`audio.driver.dsp.tef663x/*` — `14,539` LOC; `tuner/hero.h`, `tuner_controller.c` [6,594 LOC], `tuner_driver.c`, `rdsproc.c`, `rds_block_decoder.c`, `reception_manager.c`).
  - **Flash / EEPROM Emulation**: Renesas `R_FCL` (Flash Control Library in Bootloader), `R_FDL` (Flash Data Library), and `R_EEL` (EEPROM Emulation Library, `r_eel_basic_fct.c` [3,529 LOC]).
  - **CAN / Network Stack**: Vector `GENy` generated CAN / IL / NM (`Nmh`) / TP (`tp20scv.c` / ISO-TP) / CCL + VW `BAP SSW 1.7.1` + `DEH` + `SDS` (`KWP2000 V3.00` on PQ, `UDS V2.1.10` on MQB).
  - **Bootloader PWM/GPIO Drivers**: `hal_gpio.obj`, `hal_pwm.obj` (`5vsw`, `key1_back`, `key2_back`, `vcore`, `lcd_display`, `imx6_32K` clock PWM).

---

## 2. Memory Budgets Across All Three VIP Variants

| Variant | ROM Used / 1 MB | RAM Used / 128 KB | NVM Used / 32 KB | Linked `.obj` Files | Map Symbols (Funcs / Data) |
|---|---:|---:|---:|---:|---|
| **VIP PQ LS** | `410,938` B (`39.19%`) | `27,519` B (`21.00%`) | `3,410` B (`10.40%`) | 145 | `4,734` (`2,930` / `1,691`) |
| **VIP PQ HS** | `396,066` B (`37.77%`) | `27,001` B (`20.60%`) | `3,410` B (`10.40%`) | 140 | `4,582` (`2,803` / `1,666`) |
| **VIP MQB** | `653,613` B (`62.33%`) | `90,737` B (`69.23%`) | `9,148` B (`27.91%`) | 210 | `8,737` (`4,087` / `4,301`) |
| **VIP Bootloader** (shared) | `55,976` B (`5.34%`) | `42,954` B (`32.77%` — incl. 32 KB `FCL_RESERVED.bss`) | `0` B | — | `270` (`178` / `60`) |

### Per-Subsystem ROM / RAM Breakdown (`Detailed_CRE`)

Why does MQB use **+242 KB ROM** and **+63 KB RAM** over PQ_LS? Primarily because the MQB BAP stack (`bap_hmi_app.c` + FSG/ASG tables) triples in ROM (`87 KB → 267 KB`) and grows **8× in RAM** (`7.5 KB → 60.6 KB`), alongside UDS diagnostics (`47 KB → 74 KB` ROM):

| Subsystem | PQ_LS ROM / RAM (objs) | PQ_HS ROM / RAM (objs) | MQB ROM / RAM (objs) |
|---|---:|---:|---:|
| **BAP** | `87,450` / `7,467` (39) | `78,639` / `7,245` (36) | **`267,032` / `60,612` (67)** |
| **DIAGNOSTIC** | `47,399` / `1,317` (11) | `47,363` / `1,317` (11) | **`73,859` / `4,497` (13)** |
| **AUDIO** | `50,221` / `2,635` (4) | `50,221` / `2,635` (4) | `61,434` / `5,761` (5) |
| **NETWORK** | `34,767` / `770` (18) | `29,940` / `710` (16) | `39,088` / `1,417` (21) |
| **TUNER** | `37,268` / `2,616` (5) | `37,268` / `2,616` (5) | `37,612` / `2,632` (5) |
| **NVM (`R_FDL`+`R_EEL`)** | `22,394` / `800` (11) | `22,394` / `800` (11) | `22,414` / `810` (11) |
| **System / SYSTEM** | `12,762` / `1,066` (9) | `11,622` / `866` (9) | `26,197` / `3,879` (7) |
| **SERVICES** | `9,596` / `637` (18) | `9,502` / `601` (18) | `13,972` / `857` (51) |
| **DRIVERS** | `13,249` / `906` (16) | `13,249` / `906` (16) | `13,121` / `906` (16) |
| **POWER** | `10,461` / `267` (3) | `10,461` / `267` (3) | `11,459` / `289` (3) |
| **IOMGR** | `10,432` / `358` (1) | `10,468` / `358` (1) | `10,960` / `365` (1) |
| **HMI (VIP buttons/audio stack)** | `6,408` / `115` (3) | `6,408` / `115` (3) | `7,180` / `143` (3) |
| **ILLUMINATION** | `4,105` / `156` (1) | `4,105` / `156` (1) | `4,859` / `160` (1) |
| **OS / STACK** | `3,716` / `4,696` (4) | `3,716` / `4,696` (4) | `3,716` / `4,696` (4) |
| **IPCL (UART/SPI link)** | `3,002` / `3,107` (1) | `3,002` / `3,107` (1) | `3,002` / `3,107` (1) |
| **PSS** | `1,732` / `606` (1) | `1,732` / `606` (1) | `1,732` / `606` (1) |

---

## 3. Exact RH850 Flash & RAM Section Map

### Bootloader Flash (`0x00000000..0x00007fff`) & RAM (`0xfede8000..0xfee07fff`)

| Section | Start | End | Size | Purpose |
|---|---|---|---|---|
| `RESET` | `0x00000000` | `0x00000175` | `374` B | Bootloader exception / reset vector table |
| `EIINTTBL` | `0x00000200` | `0x0000067f` | `1,152` B | Bootloader EI-level interrupt vector table |
| `.INIT_DSEC.const` / `.INIT_BSEC.const` | `0x00000680` | `0x00000693` | `20` B | Init section copy/zero descriptors |
| `.const` | `0x00000694` | `0x000009ab` | `792` B | Bootloader constants |
| `reset_start.text` | `0x000009ac` | `0x000009b1` | `6` B | Entry stub |
| `.text` | `0x000009b2` | `0x00004f9f` | `17,902` B | Bootloader code (`hal_gpio`, `hal_pwm`, UART/flasher) |
| `.data` | `0x00004fa0` | `0x00004fa8` | `9` B | Initialized data image |
| `R_FCL_*` (`CONST`, `CODE_ROM`, `CODE_USR`, `CODE_RAM`, `CODE_ROMRAM`, `RAM_EX_PROT`) | `0x00004fac` | `0x00006ddf` | `7,732` B | Renesas Flash Control Library (self-programming) |
| `BOOT_VER_CHECK.const` | `0x00007fe0` | `0x00007fe0` | `1` B | Bootloader version checksum byte |
| `BOOT_VERSION.const` | `0x00007ffc` | `0x00007fff` | `4` B | Bootloader version word (`2.0.5`) |
| `FCL_RESERVED.bss` | `0xfede8000` | `0xfedeffff` | `32,768` B | Reserved RAM for FCL flash programming |
| `.stack.bss` | `0xfedf0000` | `0xfedf0fff` | `4,096` B | 4 KB Bootloader stack |
| `.bss` / `.data.R` / `R_FCL_DATA.bss` | `0xfedf1000` | `0xfedf27bf` | `6,074` B | Bootloader runtime RAM |
| `_PUBLIC_.bss` | `0xfee07ff0` | `0xfee07fff` | `16` B | **Shared Bootloader ↔ Application 16-byte mailbox** |

### Application Flash (`0x00010000..0x000fffff`) & RAM (`0xfede8000..0xfee07fff`)

| Section | `PQ_LS` Range | `PQ_HS` Range | `MQB` Range | Purpose |
|---|---|---|---|---|
| `start.text` / `reset_start.text` | `0x00000000` / `0x00008000` (`6` B ea) | Same | Same | Startup branch stubs (`cstart.obj`) |
| `RESET` | `0x00010000..0x00010175` (`374` B) | Same | Same | Application exception vector table (`vecttbl.obj`) |
| `EIINTTBL` | `0x00010200..0x0001067f` (`1,152` B) | Same | Same | Application interrupt vector table |
| `.INIT_BSEC` / `.INIT_DSEC` | `0x00010680..0x0001069f` (`32` B) | Same | Same | RAM `.bss`/`.data` init tables |
| `.text` | `0x000106a0..0x00055783` (`282,852` B) | `0x000106a0..0x000524a9` (`269,834` B) | `0x000106a0..0x00071cb5` (`398,870` B) | Main firmware code |
| `.const` | `0x00055784..0x0005ffe3` (`43,104` B) | `0x000524ac..0x0005c697` (`41,452` B) | `0x00071cb8..0x000925bb` (`133,380` B) | Read-only tables (BAP/CAN/audio/tuner) |
| `.data` (ROM image) | `0x0005ffe4..0x00061e70` (`7,821` B) | `0x0005c698..0x0005e44d` (`7,606` B) | `0x000925bc..0x0009d298` (`44,253` B) | Initialized globals (copied to `0xfede8000`) |
| `.ram_text.text` (ROM) | `0x00061e72..0x00062065` (`500` B) | `0x0005e44e..0x0005e641` (`500` B) | `0x0009d29a..0x0009d48d` (`500` B) | RAM-resident code (copied to `0xfee00000`) |
| `_no_init.data` + descriptors | `0x00062068..0x00062157` (`237` B) | `0x0005e644..0x0005e72f` (`233` B) | `0x0009d490..0x0009d563` (`209` B) | Warm-reset-retained data (`0xfee01300`) |
| `R_FDL_Text` + `Const` | `0x00062158..0x000636ca` (`5,491` B) | `0x0005e730..0x0005fca2` (`5,491` B) | `0x0009d564..0x0009ead6` (`5,491` B) | Renesas Flash Data Library |
| `R_EEL_Text` + `Const` | `0x000636cc..0x00066b92` (`13,511` B) | `0x0005fca4..0x0006316a` (`13,511` B) | `0x0009ead8..0x000a1f9e` (`13,511` B) | Renesas EEPROM Emulation Library |
| `VERSION_CHECKSUM.const` | `0x000fffe0` (`1` B) | Same | Same | App version checksum |
| `VERSION.const` | `0x000ffffc..0x000fffff` (`4` B) | Same | Same | App version word |
| `.data.R` + `.bss` + `R_EEL/FDL` | `0xfede8000..0xfedec5bb` | `0xfede8000..0xfedec457` | `0xfede8000..0xfedfacf7` | Main application RAM |
| `.ram_text.text.R` | `0xfee00000..0xfee001f3` (`500` B) | Same | Same | RAM-executed code |
| `.stack.bss` | `0xfee001f4..0xfee011f3` (`4,096` B) | Same | Same | 4 KB Application stack |
| `_no_init.data.R` + `_no_init.bss` | `0xfee01300..0xfee0276b` | `0xfee01300..0xfee026bb` | `0xfee01300..0xfee0372b` | Warm-reset-preserved RAM (RTC, power flags, DTCs) |
| `PUBLIC.bss` | `0xfee07ff0..0xfee07fff` (`16` B) | Same | Same | Shared Bootloader ↔ App mailbox |

> **Linker-script delta vs. decompiled `5624_vw` / `5532` binaries:** In these Oct-2016 `SW5515` (`7.4.8.2`) Renesas linker maps, `.ram_text.text.R` + `.stack.bss` occupy `0xFEE00000..0xFEE011F3`, placing `_no_init` at `0xFEE01300`. In the decompiled `5624_vw` (`VIPAP 5.5.6.1`, [`0x45690`](../decompiled/5624/vip/functions/0x45690.c)) and `5532` (`VIPAP 5.5.6.2`) binaries, `_no_init` starts at `0xFEE00010` (`-0x12F0` relative to these maps), which is why `5624_vw` mirrors Adaptation at `0xFEE00014`, PQ 7-byte Coding at `0xFEE00410`, DTC mask at `0xFEE00424`, and CAN buffers at `0xFEE010B4..` (see [5624 VIP README](../decompiled/5624/vip/README.md)).

---

## 4. VIP Source Repository Tree (`ai-*-stdplus.vip`)

| Repository | Subdirectories / Key Files | Files (Cov) | LOC (Cov) |
|---|---|---:|---:|
| `ai-network-network-stdplus.vip/` | `network_MQB/{BAP [bap_hmi_app.c 4,362 LOC], Geny, Vnim, Can, Il, Common, Nmh, Task, Tp, Ccl, VStdLib, SipVersionCheck}` | 56 | ~24,900 |
| `ai-av-audio-stdplus.vip/` | `audio/{audio.driver.dsp.tef663x [22 files, 14,539 LOC], audio.driver.amp.tdf8546 [4 files, 4,974 LOC], audio_task [7 files, 4,523 LOC]}` | 35 | ~24,300 |
| `ai-infrastructure-services-stdplus.vip/` | `Hardware/{Drivers [22 files, 8,416 LOC], Hal [12 files, 2,852 LOC]}`, `NVM/dataflash/{FDL,EEL}` (`8,254` LOC), `Io/io_mgr.c` (`1,992` LOC), `Ipcl/Ipcl_mgr.c` (`731` LOC), `Pss/pss_vip_manager.c` (`640` LOC), `CRC/` | 77 | ~24,500 |
| `ai-network-diagnostics-stdplus.vip/` | `diagnostic_MQB/{Appl [fdiag.c 3,214 LOC, sds_appl.c 2,766 LOC], Eol [diag_eol_com.c 1,949 LOC], Deh, Sds, Task, Uds}` (PQ uses `diagnostic/sds/kwp2k3.0/kwp2k.c`) | 29 | ~17,200 |
| `ai-tuner-fmam-stdplus.vip/` | `tuner/{tuner_controller.c [6,594 LOC], tuner_driver.c [1,905 LOC], rdsproc.c, rds_block_decoder.c, reception_manager.c, hero.h}` | 14 | ~11,000 |
| `ai-infrastructure-hmi-stdplus.vip/` | `HMI/{hmi_btn_drv.c [2,448 LOC], hmi_mgr.c [1,072 LOC], hmi_audio.c [403 LOC]}` | 8 | ~4,300 |
| `ai-infrastructure-power-stdplus.vip/` | `Power/{power_mgr.c [1,720 LOC], power_mode.c [1,378 LOC], power_volt_mgr.c [307 LOC]}` | 6 | ~3,800 |
| `ai-infrastructure-system-stdplus.vip/` | `system/{global.h, system.c, task_cfg.c, GlbMsgDef.h, main.c}`, `config/{variant,stdplus}`, `version/applVersion.c` | 14 | ~3,100 |
| `ai-infrastructure-illumination-stdplus.vip/` | `Illumination/Illumination_mgr.{c,h}` | 2 | ~1,660 |
| `ai-infrastructure-os-stdplus.vip/` | `OS/os.{c,h}` | 2 | ~394 |

---

## 5. Symbol Alignment with Decompiled `5624_vw` VIP (`docs/decompiled/5624/vip/`)

Cross-referencing [catalogs/vip_symbols_bootloader.tsv](catalogs/vip_symbols_bootloader.tsv) and [catalogs/vip_symbols_pq_ls.tsv](catalogs/vip_symbols_pq_ls.tsv) against `docs/decompiled/5624/vip/functions_index.json` (`2,824` unnamed Ghidra functions) reveals near-complete structural alignment:

1. **Bootloader (`0x00000000..0x00007fff`)**: **`102 / 178` functions match `5624_vw` at the same VA and exact same byte size**, e.g.:
   - `0x000009b2` (`0x6b6` B) = `_hal_gpio_open` (`boot1_output/hal_gpio.obj`)
   - `0x0000106a` (`0x340` B) = `_hal_gpio_write`
   - `0x000013aa` (`0x0c0` B) = `_hal_gpio_read`
   - `0x0000146a` (`0x16a` B) = `_hal_pwm_5vsw_init.1` (`boot1_output/hal_pwm.obj`)
   - `0x000017f0` (`0x16a` B) = `_hal_pwm_vcore_init.1`
   - `0x00001978` (`0x090` B) = `_hal_pwm_lcd_display_init.1`
   - `0x00001a26` (`0x164` B) = `_hal_pwm_imx6_32K_init.1`
2. **Application (`0x000106a0..`)**: In `PQ_LS` (and `PQ_HS`), `.text` starts with `output/hmi_audio.obj` → `output/hmi_btn_drv.obj` → `output/hmi_mgr.obj` in the same order as `5624_vw`, shifted by **`-0x0c` (`-12` B)** at the start (`0x00010694` in `5624_vw` = `0x000106a0` `_HMI_audio_mode_stack_init.1`, size `0x24` B) and small piecewise shifts (`-0x22a` for 132 consecutive functions, `-0x308` for 78, `+0x7e` for 84, etc.) where individual `.obj` files changed slightly between Oct 2016 and `5624_vw`.
3. **Static Analysis Health**: VIP has only **9 CC-RH compiler warnings** (`Warnings_VIP.txt`: 8× `W0520177` unused variable/label in `sds.c`/`kwp2k.c`/`tp20scv.c`, 1× `W0520186` in `deh.c:5485`), `93` Coverity defects across `116,748` LOC, and QAC `M_RF <= 1` on `96.17%` of MQB functions (`1,655 / 1,721`) and `96.18%` of PQ functions (`1,309 / 1,361`).
