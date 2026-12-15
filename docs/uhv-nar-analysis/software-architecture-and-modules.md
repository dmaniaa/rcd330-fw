# Software Architecture, Hardware Platform, RTOS & Module Inventory

This guide describes the hardware platform, memory layout, build toolchain, Vector OSEK OS configuration, and Parrot CK5050+ Bluetooth/DSP interface. It also lists all **`63` software modules** (`341,134` LOC) in `code_composer_build`.

For the full machine-readable module table, see [catalogs/modules_inventory.tsv](catalogs/modules_inventory.tsv).

---

## 1. Hardware Architecture (TMS470R1SF55BA + Parrot CK5050+)

From `doc/SoftwareArchitecture/UHV_NAR_SW Architecture.doc`, `BUILD/SYS/ucopts`, and `BUILD/MOD/SF55B_link32.cmd`:

```mermaid
flowchart TB
    subgraph Vehicle["Vehicle Harness & Bus"]
        CAN["PQ35/46 Infotainment CAN\n(100 kBaud, HECC1)"]
        MIC["External Microphone\n(+ ADC15 Diag)"]
        AUD["Stereo Audio Out L/R\n(A2DP + Voice + Diag)"]
        MUTE["HW Mute Line"]
        BM3["3-Button Module (3BM)\n(Voltage Ladder + LED)"]
        CRADLE["Phone Cradle\n(Buttons + Power + Antenna)"]
        PWR["Kl. 30 / Kl. 31 (12V)"]
    end

    subgraph ECU["UHV-NAR ECU (J412 / 7P6 035 730)"]
        MCU["TI TMS470R1SF55BA\nARM7TDMI-S @ 60 MHz\n768 KB Flash / 48 KB RAM"]
        EEP["2 KB SPI EEPROM\n(SPI1)"]
        WDT["External Watchdog"]
        PARROT["Parrot CK5050+\nBluetooth + DSP + SDS\n(HFP, PBAP, A2DP, AVRCP)"]
    end

    CAN <--> MCU
    BM3 <--> MCU
    CRADLE <--> MCU
    PWR --> MCU
    MCU <--> EEP
    MCU <--> WDT
    MCU <-- "SCI1 UART (122 AT cmds)\n+ Reset / Boot GPIOs" --> PARROT
    MIC --> PARROT
    PARROT --> AUD
    MCU --> MUTE
    MCU -. "SCI2 UART\n(Trace-ID log)" .-> DBG["Debug Trace"]
```

### Hardware Evolution Across SOPs (`BUILD/SYS/ucopts`)

| SOP Milestone | TI TMS470 Variant | Linker Script | Notes |
|---|---|---|---|
| **SOP1** | `TMS470R1VF45AA` | `BUILD/MOD/VF45AA_link32.cmd` | Initial hardware; signed BT update enabled |
| **SOP2** | `TMS470R1VF55BA` | `BUILD/MOD/VF55B_link32.cmd` | Added BAP MDI (`A2DP/AVRCP`), RX ALC, Trace-ID, Cradle restriction |
| **SOP2 Running Change (Active)** | **`TMS470R1SF55BA`** | **`BUILD/MOD/SF55B_link32.cmd`** | Current build target + SOP3 VCR prompts & MDI time position |

---

## 2. Memory Map (`OUT/UhvNar.map`, Linked `2014-04-09`)

Linked with **TMS470 COFF Linker PC `v4.1.4`** (`_c_int00` at `0x0008BC14`):

| Region | Origin | Length | Used | Utilization | Contents |
|---|---:|---:|---:|---:|---|
| `VECTORS1` | `0x00000000` | `0x000020` (`32 B`) | `32 B` | 100.0% | Bootloader ARM exception vectors |
| `ADLATUS` | `0x00000020` | `0x007FD0` (`32 KB`) | *(merged via hex)* | — | SMART ADLATUS UDS Flash Bootloader (`CHKS1` at `0x00007FFC`) |
| `VECTORS2` | `0x00008000` | `0x000024` (`36 B`) | `32 B` | 88.9% | Application reset + OSEK vectors (`.osarmvect` `0x8004`, `.startup` `0x8030`, `.osvtable` `0x8080`) |
| `ROM` | `0x00008024` | `0x097CDA` (`607.2 KB`) | `0x08D37E` (`564.9 KB`) | 93.0% | Application `.text`, `.const`, `.cinit` |
| `KOMBI_TEXT_ROM` | `0x0009FCFE` | `0x0200FF` (`128.2 KB`) | `0x02004C` (`128.1 KB`) | **99.9%** | `APP_SD_FrameDataBase.obj(.const)` + `APP_SD_Mailbox.obj(.const)` (16 languages) |
| `CHKS2` | `0x000BFFFC` | `0x000004` (`4 B`) | `4 B` | 100.0% | Application CRC-32 (`0x104C11DB7`, big-endian over `0x00008024..0x000BFFFB`, signed by `uhv_crc.py`) |
| `FLASH_REQ` | `0x00400000` | `0x000004` (`4 B`) | `4 B` | 100.0% | Retained RAM handoff cell for App → FBL programming request (`_r_F_REQUEST`) |
| `RAM` | `0x00400004` | `0x00BFFC` (`48.0 KB`) | `0x00BBFE` (`47.0 KB`) | **97.9%** | `.bss`, `.sysmem`, OSEK task stacks (`48 KB` SRAM almost completely full) |

---

## 3. Build System, Toolchain & Feature Flags

- **Self-contained Windows/Cygwin build tree**: bundles TI `CCStudio_v3.3` (`cl470.exe`, `asm470.exe`, `ar470.exe`, `hex470.exe`, `rts32tiabi.lib`), Vector `OILTool` (`oilc2223.exe`, `genTMS470.exe`), `cygwin` (`sh`, `make`, coreutils), and Python 2 build helpers:
  - `TOOLS/Python_scripts/TraceScripts/GenerateTraceID.py`: preprocesses every `.c` file to assign numeric Trace IDs (`.id`, `.tr`, `.enum`) aggregated into `OUT/UhvNar.tr` (`2.25 MB`) and `OUT/UhvNar.enum` (`1.60 MB`).
  - `TOOLS/Python_scripts/Crc_Script/uhv_crc.py`: computes CRC-32 (polynomial `0x104C11DB7`) over `0x00008024..0x000BFFFB` and writes it to `0x000BFFFC`.
  - `TOOLS/Python_scripts/BuildScripts/CompleteFlashHexBuild.py`: overlays `FBL/.../ADLATUS_cc_TMS470_VW_UDS.hex` onto the application Intel HEX to produce the combined production flash image (`UhvNar_Prod.hex`).
- **Compiler Flags (`BUILD/SYS/makeopts`)**: `-g -as -mn --abi=tiabi -o2 --small-enum --diag_suppress=232 --diag_error=225 --diag_error=190 --diag_error=193 --diag_error=188`.
- **Static Analysis & Unit Tests**: `BUILD/tools/S1nn-misra.lnt` (PC-Lint MISRA-C ruleset), `BUILD/tools/map-diff.py` (linker map size-regression script), `TESTS/CUnit/` + `TESTS/UnitTests.sln`.

### Active vs. Disabled Compile-Time Feature Flags (`BUILD/SYS/ucopts`)

| Status | Flags |
|---|---|
| **Enabled** | `PROCESSOR_TMS470R1SF55BA`, `SYSTEM_TARGET_PRINT`, `USE_DEBUGGING_WITH_TRACE_ID`, `SDSEXT_SERVICE86_ALLOWED`, `SDSEXT_SERVICE23_ALLOWED`, `SDSEXT_SERVICE3D_ALLOWED`, `SUPPORT_BT_UPDATE`, `ERM_USE_SIGNED_BT_UPDATE`, `ERM_FULL_DEVICE_TABLE`, `ENABLE_ERM_JINGLE`, `UHV_ACTIVATE_FEATURE_BAP_MDI`, `APP_MDI_BAP_TIME_POSITION_SUPPORTED`, `CRADLE_RESTRICTION_ACTIVE`, `USE_AUTOMATIC_LEVEL_CONTROL_IN_RX`, `UHV_ACTIVATE_FEATURE_VCR_SOP3_PROMPTS` |
| **Disabled / Dropped** | `UHV_ACTIVATE_FEATURE_SMS`, `UHV_ACTIVATE_FEATURE_CCSPLIT`, `UHV_ACTIVATE_FEATURE_SET_AUDIO_MODE`, `UHV_ACTIVATE_FEATURE_PLAY_CALLER_NAME`, `UHV_ACTIVATE_FEATURE_HEADSET`, `UHV_ACTIVATE_FEATURE_LED`, `APP_MDI_BAP_RANDOM_REPEAT_SUPPORTED`, `UHV_SHOW_UP_TO30_DEVICES`, `UHV_BLUETOOTH_NO_CAN` |

---

## 4. Vector OSEK OS Configuration (`MOD/MOD_OSEK_DYN/cfg/UHV_NAR.oil`)

- **Clock & Tick**: `60.0 MHz` (`(15 MHz / 2) × 8`), `1 ms` tick on `COMP1` (`SystemTimer`), `STATUS = EXTENDED`, `WithStackCheck = TRUE`, `IRQMaxNesting = 4`.
- **6 OSEK Tasks**:

| Task | Priority | Preemption | Stack | Trigger / Period | Responsibility |
|---|---:|---|---:|---|---|
| `OsHostTask_10ms` | `10` | `NON` | `460 B` | Autostart + `10 ms` alarm | CAN driver, NWM, ISO-TP, UDS, BAP 1.4 stack, MFL, ASR CAN TX |
| `OsAppTask_event_100ms` | `8` | `FULL` | `1,500 B` | Event / `100 ms` alarm | Core app logic: ERM, Phone, Phonebook, MDI, SMS, KPB, APP_SD, VCR, ContextMan, AppDiag |
| `OsSystemTask_event` | `7` | `NON` | `240 B` | Event | Central State Handler (`MOD_CSHDL` / `MOD_APP_CSHDL`: clamp & shutdown lifecycle) |
| `OsDriverTask_1ms` | `4` | `FULL` | `400 B` | `1 ms` alarm | Parrot CK5050+ UART AT parser (`MOD_AT_Parser`), `10 ms` 3BM/cradle button debounce |
| `OsMonitorTask_50ms` | `2` | `FULL` | `300 B` | `50 ms` alarm | ADC voltage/temperature monitoring, Power Manager, audio/mic DTC supervision |
| `OsDatabaseTask_event` | `1` | `FULL` | `200 B` | Event | Cyclic SPI EEPROM page writing & external hardware watchdog trigger (`CTA_WD`) |

- **6 ISRs**: `Can0Interrupt` (Cat 2), `UART1_TxISR` / `UART1_RxISR` (Cat 1, CK5050+), `UART2_TxISR` / `UART2_RxISR` (Cat 1, debug trace), `UART_ErrorISR` (Cat 1).
- **7 Resources**: `CK5050_WRITE_Resource`, `UART_LockResource`, `EEPROM_LockResource`, `EEPROM_LAYOUT_LockResource`, `POOL_LockResource`, `CRC_LockResource`, `DEH_LockResource`.
- **19 OSEK Inter-Task Messages** & **39 Alarms** (including supervision timers `CTA_ASG_SV_TIMEOUT`, `CTA_FRAME_DATA_ACK_TIMEOUT`, `CTA_BTMOD_TIMEOUT`, `CTA_VCR_SUPERVISOR`, `CTA_UART_SUPERVISION`, `CTA_APP_CAN_TO_NACHLAUFZEIT`).

---

## 5. Parrot CK5050+ Bluetooth & DSP Interface (`MOD_ERM`, `MOD_AT_*`, `MOD_VCR`)

All Bluetooth radio, HFP/PBAP/A2DP/AVRCP protocol stacks, acoustic echo cancellation (AEC), noise reduction (NR), automatic level control (ALC), audio EQ, and speaker-independent/dependent voice recognition (SDS) run on the **Parrot CK5050+** co-processor.

- **`MOD_ERM`** (`21,381` LOC) manages CK5050+ reset/power-on handshaking, UART locking, paired device tables, audio parameter sets (`ERM_AudioSets.c`), startup jingle, and signed Bluetooth firmware updates.
- **`MOD_AT_Cmd_Handler`** (`6,636` LOC) & **`MOD_AT_Parser`** (`13,982` LOC) implement **`122` AT commands** (`8` standard `AT+` + `114` Parrot proprietary `AT*`):
  - **DSP & Audio Tuning (`16`)**: `AT*PALGOADC`, `AT*PALGOAEC`, `AT*PALGOAECDELAY`, `AT*PALGOALCRX`, `AT*PALGONOISECOMFORT`, `AT*PALGONR`, `AT*PALGORX`, `AT*PALGORXEQ`, `AT*PALGOSELECT`, `AT*PALGOSELECTRX`, `AT*PALGOSETMIC`, `AT*PALGOSLPGTX`, `AT*PALGOSLRX`, `AT*PALGOTXEQ`, `AT*PAGM`, `AT*PAGT`.
  - **Device / Pairing / Update (`30+`)**: `AT*PBSU`/`PBSV`/`PBSC`/`PBSA`/`PBSM`/`PBCD`/`PBCV`/`PBDI`/`PBSF`, `AT*PBFREQ`/`PBFREQEX`, `AT*PBTESTMODE`, `AT*PFLASHERASE`, `AT*PRST`, `AT*POFF`, `AT*PSBD`, `AT*PSFN`, `AT*PSMD`, `AT*PSSN`, `AT*PSSP`.
  - **Call Control & HFP**: `AT*PLCC`/`PLCCEX`, `AT*PATR`, `AT*PASA`, `AT*PAVP`, `AT*PECA`, `AT*PEDS`, `AT*PMMU`, `AT*PIND`, `AT+BLDN`, `AT+CHUP`, `AT+VGM`, `AT+VTS`.
  - **Phonebook / SMS / Media (A2DP/AVRCP)**: `AT*PPAD`/`PPAS`/`PPASEX`/`PPBCEX`/`PPBD`/`PPBP`/`PPBR`/`PPBS`/`PPCH`/`PPDE`/`PPMS`/`PPNC`/`PPNO`/`PPRQ`/`PPRT`, `AT*PMCS`/`PMDE`/`PMLS`/`PMPC`/`PMRD`/`PMSD`/`PMSDEX`, `AT*DGED`/`DGPS`/`DPLY`/`DCPN`/`DSRA`/`DSRE`.
  - **Voice Recognition / Prompts (`MOD_VCR`, `20,652` LOC)**: `AT*RGSL`, `AT*RPDR`, `AT*RPMT`, `AT*RPRE`, `AT*RREC`, `AT*RSCL`, `AT*RSRF`, `AT*RVTA`, `AT*PTVK`/`PTVP`/`PPVK`/`PPVP`/`PRVK`/`PRVP`/`PDVK`/`PDVP`.

---

## 6. Module Breakdown by Subsystem (`63` Modules, `341,134` LOC)

| Subsystem | Modules | `.c` / `.h` / `.asm` | Total LOC | Key Modules |
|---|---:|---|---:|---|
| **HMI & FIS Display** | 13 | 47 / 72 / 0 | `149,549` | `MOD_APP_SD` (`88,039`), `MOD_APP_DEVICE` (`11,152`), `MOD_APP_PHONE` (`8,665`), `MOD_APP_PHONEBOOK_BAP` (`6,159`), `MOD_APP_PHONE_BAP` (`6,065`), `MOD_APP_PHONEBOOK` (`5,592`), `MOD_APP_MDI` (`4,479`), `MOD_APP_SMS` (`3,553`), `MOD_APP_MDI_BAP` (`2,936`), `MOD_CONTEXT_MAN`, `MOD_APP_COMMON`, `MOD_LOGI_BUT_MAN`, `MOD_MFL_MGR` |
| **BT / Parrot Gateway** | 3 | 17 / 19 / 0 | `41,999` | `MOD_ERM` (`21,381`), `MOD_AT_Parser` (`13,982`), `MOD_AT_Cmd_Handler` (`6,636`) |
| **BAP & KPB Protocol** | 3 | 18 / 29 / 0 | `28,011` | `MOD_BAP` (`18,825`), `MOD_KPB` (`6,022`), `MOD_BAP_Dispatcher` (`3,164`) |
| **Diagnostics & UDS** | 9 | 23 / 33 / 0 | `28,009` | `MOD_SDS_UDS` (`8,575`), `STD_DEH` (`7,303`), `MOD_APP_DIAG` (`3,178`), `MOD_APP_DTC` (`2,281`), `MOD_DEH` (`2,131`), `STD_UDS`, `STD_SDS_UDS`, `MOD_MONITOR_ADC`, `MOD_UDS` |
| **OS & System Core** | 14 | 39 / 63 / 4 | `32,590` | `MOD_OSEK_ST` (`13,242`), `MOD_OSEK_DYN` (`4,578`), `SYS_OSEK_INTERFACE` (`3,030`), `MOD_CSHDL`, `SYS_MAIN`, `MOD_POOL`, `SYS_CALLBACK`, `MOD_CRC`, `MOD_TRACE`, `MOD_SYS_INIT`, `MOD_POWERMANAGER`, `MOD_APP_CSHDL`, `MOD_TEMPERATURE`, `MOD_WD`, `MOD_FBL_DATA`, `SYS_VERSION` |
| **CAN / NM / ISO-TP** | 7 | 11 / 17 / 0 | `24,625` | `MOD_CAN_ST` (`9,518`), `STD_NM` (`9,092`), `MOD_CAN_DYN` (`2,627`), `MOD_APP_CAN` (`2,434`), `STD_ISOTP` (`1,609`), `MOD_NM`, `MOD_ISOTP` |
| **Voice Control & ASR** | 2 | 10 / 10 / 0 | `22,043` | `MOD_VCR` (`20,652`), `MOD_ASR` (`1,391`) |
| **HAL & EEPROM** | 10 | 17 / 47 / 0 | `14,308` | `CONFIG_PLATFORM` (`6,190`), `MOD_UART`, `MOD_EEPROM_LAYOUT_CFG`, `MOD_PHY_BUT_DRV`, `MOD_EEPROM_LAYOUT`, `MOD_EEPROM`, `MOD_SPI`, `MOD_ADC`, `MOD_GIO`, `MOD_PORT` |
