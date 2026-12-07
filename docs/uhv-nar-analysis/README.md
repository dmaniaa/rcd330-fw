# VW UHV-NAR / UHV High (`7P6 035 730 J/K/L`, SW `4000`) Engineering Analysis

This directory documents the complete reverse-engineering and technical analysis of the `code_composer_build` firmware workspace (locally archived under `extracted-fw/fis_related_maybe/code_composer_build`, gitignored).

---

## 1. What `code_composer_build` Actually Is

Despite the exploratory folder name (`fis_related_maybe`), this repository is **not** an instrument-cluster (Kombi / FIS) firmware image. It is the complete **S1nn GmbH & Co. KG** production firmware workspace for the **Volkswagen Group UHV-NAR / UHV High Bluetooth Telephone ECU** (commonly known as the **"9W7"** module, VW diagnostic address **`0x77` Telephone**, system short name **`J412`**, part numbers **`7P6 035 730 J / K / L`** across VW, ŠKODA, and SEAT).

However, it is **directly and heavily relevant to both PQ35/PQ46 Infotainment CAN reverse-engineering and white/color FIS (MFA+ / Maxi-DOT) cluster integration** for two major reasons:

1. **Authoritative PQ35/PQ46 Infotainment CAN DBC ([PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](../references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc))**:
   - The workspace includes the complete **2008-11-04 VW PQ35/PQ46 Infotainment CAN (`100 kBaud`) DBC** (`235` standard 11-bit messages, `2,084` signals, `799` value tables, `26` ECU nodes).
   - Previously, the community [vw_pq.dbc](../references/vw_pq.dbc) covered the PQ **drivetrain** CAN and resolved only **`3 / 32`** PQ RX IDs in the RCD 330 `5624_vw` RH850 VIP firmware.
   - This Infotainment CAN DBC resolves **`29 / 32` PQ VIP RX IDs** and **`11 / 11` static PQ VIP TX IDs** (**`40 / 43` = 93%**) with exact official VW message names, signal bit layouts, scaling, and ECU ownership — including `0x661 mRadio_4`, `0x361 mRadio_3`, `0x651 mSysteminfo_1`, `0x653 mGateway_3`, `0x65D mDiagnose_1`, `0x621 mKombi_K1`, `0x625 mKombi_K3`, `0x629..0x62D mMFA_1..3`, `0x62F mDisplay_1`, `0x635 mDimmung`, `0x527 mGW_Kombi`, `0x5C1 mMFL_Tasten`, and the entire PQ BAP CAN ID matrix.
2. **Complete PQ FIS / Maxi-DOT Remote Menu Protocol (`MOD_KPB` + `MOD_APP_SD` + BAP `LSG 0x2B`)**:
   - UHV-NAR renders its entire interactive phone UI onto PQ white/color instrument clusters (MFA+ / Maxi-DOT) using VW's **KPB (`Kombi-Protokoll-Baustein`)** over **BAP 1.4 `LSG 0x2B` (`SD` / UHV Secondary Display)** on `TX 0x66F` (`BAP_Telefon_04`) ↔ `RX 0x67C` (`BAP_ASG_07`).
   - The repo contains the full C source for `MOD_BAP`, `MOD_BAP_Dispatcher`, `MOD_KPB`, `MOD_APP_SD` (`165` screen contexts, `607` prompts across `16` languages in `131 KB` `KOMBI_TEXT_ROM`), `MOD_MFL_MGR`, and the exact **VW FIS Private-Use-Area UTF-8 glyph/icon table** (`U+F7F4..U+FC0B`).

---

## 2. Target Hardware & Build Provenance

| Attribute | Value |
|---|---|
| **Product / OEM** | VW UHV-NAR / UHV High ("9W7") — S1nn GmbH & Co. KG |
| **Part Numbers** | `7P6 035 730 J` (VW), `7P6 035 730 K` (VW / ŠKODA / SEAT), `7P6 035 730 L` (VW / ŠKODA) |
| **Hardware Revision** | `H14`, System Short Name `J412`, Diagnostic Address `0x77` (Telephone) |
| **Software Version** | `4000` (`MOD/SYS_VERSION/src/Version.c`), Copyright `2012 S1nn GmbH & Co. KG` |
| **ASAM / ODX Version** | `EV_UHVNA` / `002720` (`doc/Diagnose/ODX/TelephoneUDS_UHV_NAR/EV_UHVNA_002720.odx`) |
| **EEPROM Dataset** | `DS_050101E` (`2012-02-17`, `2,048` bytes external SPI EEPROM) |
| **Host MCU** | Texas Instruments **TMS470R1SF55BA** (ARM7TDMI-S @ `60 MHz`, `768 KB` Flash, `48 KB` RAM) |
| **Bluetooth / DSP Co-Processor** | **Parrot CK5050+** connected via UART (`122` proprietary `AT*` / `AT+` commands) |
| **RTOS** | **Vector OSEK OS** (`UHV_NAR.oil`: `6` tasks, `6` ISRs, `7` resources, `19` messages, `39` alarms) |
| **CAN Bus** | PQ35/PQ46 Infotainment CAN (`100 kBaud`, Vector CANbedded + VW NWM + VW ISO-TP + BAP 1.4) |
| **Flash Bootloader** | **SMART ADLATUS** (`TMS470R1` VW UDS, `32 KB` at `0x00000000..0x00007FFF`, linked `2010-07-15`) |
| **Toolchain & Build Date** | TI Code Composer Studio v3.3 (`cl470` / TMS470 COFF Linker `v4.1.4`), `UhvNar.out` linked `2014-04-09` |
| **Workspace Scale** | `2,477` files (`201.40 MB`), `63` `MOD/` modules (`190` `.c`, `293` `.h`, `4` `.asm`, `341,134` LOC) |

---

## 3. Workspace Top-Level Inventory

| Directory | Files | Contents |
|---|---:|---|
| `MOD/` | 1,819 | Complete application & middleware source tree across `63` modules + `debug/` copies (`341,134` LOC) |
| `FBL/` | 212 | SMART ADLATUS UDS Flash Bootloader (`01_adlatus`, `03_fsw`, `08_corelib`), TMS470 + Parrot (`MucSuc`) updater, MISRA reports, VAS traces, handbooks |
| `doc/` | 136 | Software architecture (`.doc`, `.xls`), UDS ODX/SOD/PDF diagnostic descriptions (`EV_UHVNA_*`), and production/archive EEPROM datasets (`BIN`/`XML`/`Output`) |
| `TOOLS/` | 135 | Bundled TI `CCStudio_v3.3` TMS470 compiler/linker/runtime, Vector `OILTool`, `cygwin` utilities, and Python build/trace/CRC-32 scripts |
| `OUT/` | 68 | Prebuilt static `.lib` archives for all modules plus linked `UhvNar.out`, `UhvNar.map`, `UhvNar.hex`, `UhvNar_Prod.hex`, `UhvNar.tr`, `UhvNar.enum` |
| `TESTS/` | 58 | `CUnit` host unit-test framework and Visual Studio `UnitTests.sln` |
| `BUILD/` | 34 | Top-level makefiles, `makeopts`, `ucopts` feature flags, TMS470 linker scripts (`VF45AA`, `VF55B`, `SF55B`), PC-Lint MISRA rules, Doxygen config |
| `TEMP/` | 7 | Generated recursive module list, linker/ROM command files, PC-Lint include lists |
| *(root)* | 8 | Eclipse CDT `.project`/`.cproject` and top-level `.bat` build wrappers |

---

## 4. Documentation Index

### Technical Guides

| Document | Scope |
|---|---|
| [pq-ican-dbc-and-rcd330-mapping.md](pq-ican-dbc-and-rcd330-mapping.md) | Complete analysis of `PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc` (`235` messages, `2,084` signals, `26` nodes), full `5624_vw` RCD 330 PQ VIP TX/RX cross-reference (`40/43` matched), BAP/DDP/NM/ISO-TP/ASR ID maps |
| [bap-and-fis-cluster-protocol.md](bap-and-fis-cluster-protocol.md) | VW BAP 1.4 stack (`LSG 0x28` Telephone, `0x29` Phonebook, `0x2B` Secondary Display, `0x30` MDI), KPB/APP_SD PQ FIS menu protocol, VW PUA UTF-8 cluster icons, MFL steering wheel decoding, and RCD 330 comparison |
| [software-architecture-and-modules.md](software-architecture-and-modules.md) | TMS470R1SF55BA + Parrot CK5050+ hardware architecture, Flash/RAM memory map (`UhvNar.map`), build system & `ucopts` flags, Vector OSEK OS tasks/ISRs/messages/alarms, `122` Parrot AT commands, and `63`-module inventory |
| [diagnostics-eeprom-and-fbl.md](diagnostics-eeprom-and-fbl.md) | UDS over ISO-TP (`0x76B`/`0x7D5`), `EV_UHVNA_002720.odx`, Security Access (`+9281` / `+20103`), `125` DIDs/RIDs/IO-controls, 8-byte Long Coding (`0x0600`), `41` DTCs, `2 KB` EEPROM layout & `7P6 035 730 J/K/L` variant diff, and SMART ADLATUS FBL |

### Machine-Readable Catalogs (`catalogs/`)

All catalogs are clean UTF-8 TSV files extracted directly from the workspace artifacts:

| Catalog | Rows | Contents |
|---|---:|---|
| [catalogs/pq_ican_messages.tsv](catalogs/pq_ican_messages.tsv) | 235 | All PQ35/PQ46 Infotainment CAN messages (`can_id_hex`, `name`, `dlc`, `tx_node`, `cycle_ms`, `signal_count`, `rx_nodes`, `uhv_nar_role`, `rcd330_pq_vip_role`) |
| [catalogs/pq_ican_signals.tsv](catalogs/pq_ican_signals.tsv) | 2,084 | Every signal in `PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc` (`can_id_hex`, `msg_name`, `signal_name`, `mux`, `start_bit`, `length`, `byte_order`, `sign`, `scale`, `offset`, `min`, `max`, `unit`, `rx_nodes`) |
| [catalogs/bap_functions.tsv](catalogs/bap_functions.tsv) | 76 | All BAP 1.4 FctIDs across `LSG 0x28`, `0x29`, `0x2B`, `0x30` with enabled status, class, CAN IDs, segmentation, and opcodes |
| [catalogs/modules_inventory.tsv](catalogs/modules_inventory.tsv) | 63 | All `MOD/` modules (`module`, `subsystem`, `c_files`, `h_files`, `asm_files`, `loc_c`, `loc_h`, `lib_bytes`, `role`) |
| [catalogs/uds_dids_and_dtcs.tsv](catalogs/uds_dids_and_dtcs.tsv) | 166 | All `125` UDS DIDs/IO-controls/Routines (`0x22`, `0x2E`, `0x2F`, `0x31`) and `41` DTCs (`MOD_DEH`) |

---

## 5. Cross-References to Existing Repository Documentation

- PQ vs. MQB Cluster Integration (Maxi-DOT / MFA+ / BAP): [../cluster-integration.md](../cluster-integration.md)
- RCD 330 VMF & VGW IPC Routing: [../ipc-and-vgw.md](../ipc-and-vgw.md)
- VW Long Coding & Adaptations: [../coding.md](../coding.md)
- Official `SW5515` (`7.4.8.2`) R340 Knowledge Base: [../r340-analysis/README.md](../r340-analysis/README.md)
- Reference CAN DBCs: [PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](../references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc) (PQ Infotainment), [vw_pq.dbc](../references/vw_pq.dbc) (PQ Drivetrain), [vw_mqb.dbc](../references/vw_mqb.dbc) (MQB)
