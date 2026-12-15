# Release Metadata, Component Versions & Build System (`SW5515` / `7.4.8.2`)

This guide uses these source files.
- `2016_MIBG2_STDPLUS_6.5_INCH_RELEASE_NOTES_7.4.8.2(ROW_5515).xlsx`
- `2016_MIBG2_STDPLUS_6.5_INCH_Release_Readiness_Checklist.xls`
- `ROW SOP1 task_7482.csv`
- `ROW_SW_Functional_Test_Summary_Report_7482.xlsx`
- `ROW_SW_Integration_Test_Summary_Report_7482.xlsx`
- `ROW_SW_UT_Summary_Report_7482.xlsx`

---

## 1. Program & Release Identity

| Field | Value |
|---|---|
| Product / Module Name | VW MIB2-G STD+ 6.5 inch (RoW, CR215.3) |
| Release Organization | YanFeng Visteon |
| RTC Project Area | `AI EAGLE2` |
| RTC Team Area | `2016 VW MIB2G STDPlus 6.5 inch` |
| Project ID (`EnterProj#`) | `22914` |
| Release Date | `2017-04-21` (Excel serial `42846`) |
| Release Type | Customer Formal (`CF`) — Validation / SOP1 |
| Release Label | `Stdplus6.5inch_Rel_7.4.8.2` |
| Customer Hardware Version | `555` (both VW PQ and VW MQB) |
| Customer Software Version | `5515` (PQ & MQB) |
| Internal Software Version | `7.4.8.2` (both AP and VIP) |
| RTC Snapshot — VIP | `ss-eagle2-stdplus6.5inch-I20170421-7.4.8.2-VW-VIP` |
| RTC Snapshot — AP | `ss-eagle2-stdplus6.5inch-I20170421-7.4.8.2-VW-AP` |
| Release Note Part Number | `SWM10-22914-7482X01` |

### Software Part Numbers & Official MD5 Checksums (`winMd5Sum`)

| Variant | USB Package PN | Mfg + VIP PN | `PACK_TYPE` | VIP Hex MD5 | Rootfs MD5 | USB Package `.tar` MD5 |
|---|---|---|---|---|---|---|
| **VW MQB (HS)** | `SWM12-22914-7482R01` | `SWM12-22914-7482R02` | `VW_MQB_PSS` | `3485a3a53625cc464b07644b8ba7dedd` | `5c17d53555734458ed56eeedbb073965` | `a0f1a03658b38a676bb69ecd7a834eed` |
| **VW PQ HS** | `SWM11-22914-7482R01` | `SWM11-22914-7482R02` | `VW_PQ_PSS_HS` | `b9f6c263108019809ec876192bd72a2a` | `bc3288ec2f14bd9b081591a37e4fde4a` | `6cb0d7e264d324be509dd542a7ce7589` |
| **VW PQ LS** | `SWM13-22914-7482R01` | `SWM13-22914-7482R02` | `VW_PQ_PSS` | `85c5348983163c1691c2cf0b3fd3b2a0` | `740e828b0408f82606c30f1b88c9509a` | `adaceace2080547f37da133e2115aab2` |

All three `.tar` files in `SW5515 package/` match the published USB Package MD5s bit-for-bit.

---

## 2. Exact Component, Middleware & Specification Versions

| Component | Version / Revision | Notes |
|---|---|---|
| AP Application | `7.4.8.2` | i.MX6 Linux user-space |
| AP Bootloader (`uboot`) | `1.4.1` (`142,576` B) | Release notes also list AP BL `7.4.8.2` |
| Linux Kernel | `3.0.35` (`2,977,500` B) | `uImage_7.6.10` (PQ: `-gd7a715a`), `uImage_7.1.10` (MQB: `-ga2d881b`) |
| Rootfs Image | `144,179,200` B (~137.5 MiB) | Mounted over UBI/UBIFS |
| PSS Partition Image | `1,966,080` B | Persistent Storage System |
| Boot Logo Image | `1,536,004` B | `800 × 480 × 4` B + 4-byte header (`MTD3`) |
| VIP Application | `7.4.8.2` | Renesas RH850/F1L |
| VIP Bootloader | `2.0.5` | `55,976` B ROM (`0x00000000..0x00007fff`) |
| Clean Dataflash Required | `yes` | Dataflash wipe required on flash |
| AllGo Media/Connectivity Stack | `2.8.33` | Media / iAP / CarPlay / MirrorLink stack |
| Android Auto SDK | `5.2.3` | |
| GAL (Google Automotive Link) | `1.3.0` | |
| Android Auto | `6.0.0` | |
| EXLAP | `v2.23.353.11` | MQB / GP RoW vehicle telemetry server |
| BAP SSW (System Software) | `20140410_BAP_v1.7.1` | Common across PQ HS, PQ LS, MQB |
| BAP Baseline — PQ HS | `V2.25.369.125` | |
| BAP Baseline — PQ LS | `V2.25.337.120` | |
| BAP Baseline — MQB | `V2.26.385.132` | |
| Diagnostic Event Handler (DEH) | PQ: `V1.3.0` / MQB: `V2.3.3` | |
| KWP2000 Protocol (PQ) | `V3.00` | |
| UDS Protocol (MQB) | `V2.1.10` | |
| ALPS Bluetooth Firmware | `C210` | `bt_ac_firm/20161124_UGZZC-X501A_C210_bt_ac_firm.bin` (`1,250,724` B); BT update required |
| Fonts | `FZHT_GB18030` (11/20), `VWThesis MQB Regular` (11/11), `VWThesis MQB Light` (11/11) | |
| Text Table | `M10` | |
| HMI Spec | `CW32 + CR407 & CR408` | Also references `05_MIB2-G_Standard_Plus_GP_Car_Statecharts_V3.3E_16CW04_LX.pdf` |
| HMI Graphics (VW) | `CW45` | |
| OPS Chart | `0.9-1` | |
| SRD (System Requirements Doc) | `Stdplus 6.5" RoW SRD Ver8.0` | |
| EOL Spec | `VW_STDplus_EOLV5.9` | |

---

## 3. Development, Build & CI Environment

| Aspect | AP (i.MX6 Linux Host) | VIP (Renesas RH850/F1L MCU) |
|---|---|---|
| Build OS | `Ubuntu 13.10` | `Microsoft Windows 7 Professional` |
| Application Framework | `Qt 4.7.4` (Core/event loop/signals/threads only) | Bare-metal cooperative/task OS (`os.c` / `task_cfg.c`) |
| Compiler / Assembler / Linker | `gcc-4.6.2` (ARMv7) | `CC-RH V1.0.1` (`CS+_RRCH_V1.01.00`, `Renesas Optimizing Linker V1.01.01`); Release notes also mention `PM+` for legacy PQ toolchain lineage, though actual `7482` PQ & MQB linker maps both use `Renesas Optimizing Linker (V1.01.01)` / `ccrh` |
| Hardware Debugger / Emulator | UART / ADB / `vmf_send` | Renesas `E1` on-chip debugger |
| SCM & ALM | IBM Rational Team Concert (`RTC` Jazz), `vFile`, `eP`, `TcUA` (Teamcenter) | Same |
| CI Jenkins Workspaces | `STDPLUS_6.5INCH_HOST_SUCCESS` (Linux Coverity), `STD+6.5INCH_HOST_STATICTEST` (QAC) | `STDPLUS_6.5INCH_VIP_CI` |
| Static Analysis | Coverity `7.6.1`, QA-C (`QAC`) | Coverity `cov-analysis-win32-7.6.1`, QA-C (`QAC`) |
| Unit Testing | VectorCAST (`Vcast`, Built-in MinGW / Linux) | VectorCAST (`Vcast`) |

### Codebase Size (LOC Metrics from Release Notes)

| Comparison | Original LOC | Added | Deleted | Changed |
|---|---|---|---|---|
| `7.4.8.2` vs previous (`7.4.8.1`) | `1,575,352` | `193` | `892` | `2,043` |
| `7.4.8.2` vs project baseline | `1,575,352` | `258,392` | `294,721` | `252,427` |

---

## 4. Release Readiness & SOP1 Changes in `7.4.8.2`

### Release Readiness Checklist (`2016_MIBG2_STDPLUS_6.5_INCH_Release_Readiness_Checklist.xls`)
All 17 formal `SW-TST-PC-01` Customer Formal (`CF`) gates passed on `2017-04-21`:
- QAC static analysis generated & deviations approved by Design Champion (`Y`)
- Debug info stripped for production release (`Y`)
- ROM/NVM checksums verified & all valid NVM configurations tested (`Y`)
- Execution metrics collected & archived (`Y`)
- Peer reviews, unit/integration/functional tests, independent validation, build verification, and CI audit complete (`Y`)
- Missing files (`N` — check pass), process deviations (`N`), SW PNs assigned in TcUA & EBOM acknowledged (`Y`)

### Integrated Tasks (`ROW SOP1 task_7482.csv`)

Only **5 targeted bug-fix tasks** were integrated between `7.4.8.1` and `7.4.8.2`:

| RTC Task ID | Linked Defect | Component | Summary |
|---|---|---|---|
| `846642` | `844931` | `Software/Display` | The `"Voice op."` icon remains permanently greyed out after unplugging USB cable |
| `849446` | `848607` | `Software/Network` | `DTC0351` logged when radio powers on with no CAN bus communication for 5 seconds |
| `849438` | `837962` | `Software/HMI` | `[Car]` Damper slider moves 3 steps forward and jumps 2 steps back |
| `849441` | `846420` | `Software/BT` | `[BT Phone]` Automatic pairing request repeatedly sent to iPhone after canceling pairing in MIB |
| `849440` | `844274` | `Software/Audio` | `[Sound]` No sound in Radio (Amplifier) |

---

## 5. RoW Release History (`7420_Y509` → `7482_5515`)

Extracted from `ROW_SW_Functional_Test_Summary_Report_7482.xlsx`, showing the exact mapping between internal Visteon `7.4.x.y` labels and VW customer SW numbers (`Y509`–`Y512` pre-SOP, `5513`–`5515` SOP):

| # | Milestone / Build | Total Open | New Defects | Closed | Reopened |
|---|---|---|---|---|---|
| 1 | `C Sample (7420_Y509)` | 32 | 26 | 67 | 0 |
| 2 | `SOP (7431_Y510)` | 29 | 8 | 50 | 0 |
| 3 | `SOP (7440_Y511)` | 12 | 8 | 10 | 0 |
| 4 | `SOP (7441_Y511)` | 7 | 7 | 22 | 0 |
| 5 | `SOP (7450_Y512)` | 9 | 4 | 31 | 1 |
| 6 | `SOP (7451_Y512)` | 17 | 15 | 9 | 1 |
| 7 | `SOP (7460_5513)` | 12 | 2 | 18 | 0 |
| 8 | `SOP (7461_5513)` | 13 | 10 | 15 | 0 |
| 9 | `SOP (7470_5514)` | 14 | 10 | 6 | 1 |
| 10 | `SOP (7481_5515)` | 4 | 2 | 31 | 0 |
| 11 | `SOP (7482_5515)` | 13 | 11 | 5 | 1 |

At `7.4.8.2` release sign-off, the 13 open defects were distributed across: **HMI** (`5`: 1 High, 3 Medium, 1 Low), **Display** (`3`: 3 Medium), **BT** (`2`: 2 Medium), **Software** (`2`: 2 Medium), **Audio** (`1`: 1 Medium) — **0 Critical defects**.
