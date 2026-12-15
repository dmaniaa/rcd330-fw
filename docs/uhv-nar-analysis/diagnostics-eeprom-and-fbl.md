# Diagnostics (UDS / ODX), EEPROM Datasets & ADLATUS Flash Bootloader

This document covers the UDS diagnostic stack (`MOD_SDS_UDS`, `MOD_APP_DIAG`, `MOD_APP_DTC`, `MOD_DEH`, `doc/Diagnose/`). It also describes the 2,048-byte production EEPROM layout (`MOD_EEPROM_LAYOUT_CFG`, `doc/EEPROM_Layout/`) and the SMART ADLATUS Flash Bootloader (`FBL/`).

For the full machine-readable catalog of all `125` UDS DIDs/IO-controls/Routines and `41` DTCs, see [catalogs/uds_dids_and_dtcs.tsv](catalogs/uds_dids_and_dtcs.tsv).

---

## 1. UDS Diagnostics & ODX Package (`doc/Diagnose/`)

- **Diagnostic Address**: `0x77` (Telephone), System Short Name `J412`.
- **ISO-TP CAN IDs**: Request `0x76B` (`ISO_Telefon_Req`), Response `0x7D5` (`ISO_Telefon_Resp`), Functional Broadcast `0x700` (`ISO_Funktionaler_Req_All`), `100 kBaud` PQ Infotainment CAN.
- **ODX / SOD / PDF Descriptions (`doc/Diagnose/`)**:
  - Current ODX: `EV_UHVNA_002720.odx` (matches `Version.c` `AsamOdxFileVersion = "002720"`), plus earlier revisions `EV_UHVNA_A01719.odx`, `EV_UHVNA_A02001.odx`, base variant `BV_TelepUDS_002007.odx`, library `BL_LIBEPHVA_001021.odx`, and vehicle info `VI_VW36X_001001.odx`.
  - Pre-compiled `VW36X.sod` containers for both `100 kBaud` (`SOD_100`) and `500 kBaud` (`SOD_500`), plus German user (`_anw_de.pdf`) and developer (`_entw_de.pdf`) diagnostic manuals.
- **Enabled Non-Standard / Extended UDS Services (`ucopts`)**:
  - `0x23` (`ReadMemoryByAddress` — `SDSEXT_SERVICE23_ALLOWED`)
  - `0x3D` (`WriteMemoryByAddress` — `SDSEXT_SERVICE3D_ALLOWED`)
  - `0x86` (`ResponseOnEvent` — `SDSEXT_SERVICE86_ALLOWED`)
- **Security Access (`MOD/MOD_SDS_UDS/src/SDS_UDS_Service_SecurityCheck_C1.c`)**:
  - 4-byte seed/key arithmetic offset check (`3`-attempt lockout stored via `MASK_SEED_COUNTER` + bootloader time-lock):
    - **Normal Login (`FIX_LOGIN_OFFSET`, `SDS_UDS_CI.h:189`)**: `Key = Seed + 9281`
    - **Dataset Download (`FIX_DD_LOGIN_OFFSET`)**: `Key = Seed + 20103` (standard VW VAS5163 / ZDC dataset login)

### 1.1 UDS DIDs, Adaptations, IO Controls & Routines (`125` Total)

From `MOD/MOD_APP_DIAG/inc/APP_DIAG_ID_CHART.h`:
- **Read Data By Identifier (`0x22`, `82` DIDs)**:
  - **VW/ASAM Identification (`0xF1xx`)**: `0xF15B` Fingerprint, `0xF17B` Last Coding Date, `0xF17C` FAZIT Serial, `0xF17E` Manufacturer Change State, `0xF181` Standard SW ID, `0xF182` Parameterization ID, `0xF187` VW Part Number (`7P6035730J/K/L`), `0xF189` SW Version (`4000`), `0xF18C` Serial Number, `0xF191` HW Part Number, `0xF197` System Designation, `0xF199` Programming Date, `0xF19A`/`0xF19B` Adaptation WSC/Date, `0xF19E` ASAM/ODX File ID (`EV_UHVNA`), `0xF1A0`/`0xF1A1` Parameter Set Variant/Version, `0xF1A2` ASAM/ODX Version (`002720`), `0xF1A3` HW Version (`H14`), `0xF1A4` Vehicle Equipment Code, `0xF1A5` Coding WSC, `0xF1A8`/`0xF1A9` Param WSC/Date, `0xF1AA` System Short Name (`J412`), `0xF1AB` SW Module Versions, `0xF1AC` Build Status, `0xF1AE` Number of Logins, `0xF1DF` Programmability Status, `0xF1E0` EEPROM Consistency.
  - **Programming Counters (`0x04xx`)**: `0x0405` Program Memory Status, `0x0407`/`0x0408` Flash Attempts/Successes, `0x0409`/`0x040A` Param Attempts/Successes, `0x040F` Logical SW Block Lock Value.
  - **Coding (`0x0600`, `0x0601`)**: `8`-byte `VWCodingValue` + `1`-byte coding length.
  - **Measured Values & Adaptations**: mirror all writeable adaptations below plus live hardware/BT/audio telemetry.
- **Write Data By Identifier / Adaptations (`0x2E`, `32` DIDs)**:
  - `0x0600` Long Coding (`8 B`)
  - `0x0500` Analyse 1, `0x1001` Developer Testmode
  - `0x0909..0x090C` Info/Service Call Numbers (Roaming & Home), `0x2448` Emergency Number
  - `0x0911` SMS Functionality Operating Unit, `0x0A07` CDMA IMSI On/Off, `0x0914` Bluetooth Acknowledgement Signal
  - `0x2233` Masking of Languages (`2 B` bitmask for the 16 FIS languages)
  - `0x2416` Bluetooth Device Name (`UniversalPreparationForMobileTelephone`, `31 B`)
  - `0x241C` Telephone Basic Volume, `0x241D` Voice Output Basic Volume, `0x241E` Microphone Sensitivity, `0x2429` Media Device Basic Volume
  - `0x2420` Bluetooth PIN Code (`2 B` BCD, e.g. `0000` / `1234`), `0x2422` User Profiles, `0x2423` Mute Delay, `0x2424` Reference Channel Delay
  - Security-protected ID writes (`CASE_ALL_ID_SECURITY`): `0xF15A`, `0xF197..0xF199`, `0xF19E`, `0xF1A0..0xF1A4`, `0xF1AC`.
- **Input/Output Control (`0x2F`, `10` Controls)**:
  - `0x016B` Audio Test Signal, `0x016C` Audio Mute by Wire, `0x016D` Audio Mute by CAN, `0x0170` Test Voice Prompt, `0x0171` 3BM Illumination, `0x0172` Alternating Audio Test Signal, `0x02E1` Audio Loopback, `0x0410` Cradle Power Supply Test, `0x0411` Operating Unit Illumination Test, `0x0412` Bluetooth Audio Path Loopback Test.
- **Routine Control (`0x31`, `1` Routine)**:
  - `0x0317` Reset to Factory Settings.

### 1.2 8-Byte Long Coding Structure (`0x0600`, `EV_UHVNA_002720.odx`)

| Byte | Parameter (`STRUC_VWCodinValueTextu`) | Description |
|---:|---|---|
| **Byte 0** | `Param_Fallb` | Fallback language (e.g., `0x0A` = US English / default) |
| **Byte 1** | Bit 0: `Param_VoiceContr` / Bit 4: `Param_PhoneSortiOrder` | Voice Control (SDS) enable & Phonebook sorting order |
| **Byte 2** | `Param_AudioParamSet` | Vehicle acoustic / DSP audio parameter set index |
| **Byte 3** | `Param_MuteType` | Audio mute type (CAN vs. hardware mute line) |
| **Byte 4** | `Param_MultiFunct` | Multimedia functionality (A2DP / BAP MDI) |
| **Byte 5** | `Param_AeriaDiagn` | External GSM antenna diagnosis enable |
| **Byte 6** | `Param_BasepDiagn` | Phone cradle baseplate diagnosis enable |
| **Byte 7** | `Param_RooflModulType` | 3-Button Roofline Module (3BM) type / presence |

### 1.3 Diagnostic Trouble Codes (`41` DTCs in `MOD_DEH/inc/DEH_DTC_CFG.h`)

| Range / Category | DTC Codes (3-byte UDS) | Fault Coverage |
|---|---|---|
| **Microphone (`0..2`)** | `0x904811`, `0x904812`, `0x904813` | Short to GND, short to B+, open circuit |
| **Audio L/R (`3..10`)** | `0x904F11/12/F0/13`, `0x904E11/12/F0/13` | Left & right audio outputs: short to GND, B+, inter-channel, open |
| **Thermal (`11`)** | `0x905000` | Overtemperature functional restriction |
| **3-Button Module (`12..15`)** | `0x905207/11/12/13` | Mechanical stuck button, short to GND/B+, open |
| **CAN & ECUs (`16..23`, `28`)** | `0x000021/22`, `0xC06400/C06500`, `0xC14000`, `0xC15500`, `0xC21200`, `0xD00900`, `0x000016` | Comfort/Infotainment CAN fault/no-comm, BCM1, Kombi, Steering Column, Gateway J533 implausible, Radio no signal |
| **Power & Coding (`24..27`, `29..30`)** | `0xD01100/D01200`, `0xD01300/D01400`, `0xD40000/D40100` | Supply under/overvoltage, ECU not coded / wrongly coded, voltage restriction |
| **Internal Memory (`31..34`)** | `0xA00045/46/47`, `0xA00500` | Program Flash CRC error, EEPROM fault, Watchdog reset, invalid dataset |
| **Baseplate / Antenna / Cradle (`35..40`)** | `0x905111/12/13`, `0x905311/15`, `0x905707` | Cradle baseplate shorts/open, GSM antenna short/open, cradle mechanical fault |

---

## 2. Production EEPROM Layout & Variant Diff (`doc/EEPROM_Layout/PROD/`)

The ECU uses an external **`2,048`-byte (`0x000..0x7FF`) SPI EEPROM** whose field map is auto-generated into `MOD/MOD_EEPROM_LAYOUT_CFG/inc/EEPROM_LAYOUT_generated_ADR.h` (including a primary ID block at `0x000..0x058`, a backup ID block at `0x258..0x2A8`, 4 user voicemail profiles at `0x443..0x523`, and EEPROM schema version at `0x7C2`).

`doc/EEPROM_Layout/PROD/` ships **6 production binary (`BIN/`) & VAS5163 XML (`XML/`) datasets** all dated **`2012-02-17`** (`DS_050101E`, SW `4000`, HW `H14`, ODX `EV_UHVNA 002720`). Every differing field across the 6 binaries is accounted for below:

| Variant (`7P6 035 730 ...`) | Brand | Default Coding (`0x090`, 8 B) | BT Device Name (`0x0D9` / `0x1EB`) | BT PIN (`0x104`) | BT Ack Tone (`0x0D5`) | Language Mask (`0x0D7`) | Voice Rec (`0x217`) |
|---|---|---|---|---:|---:|---|---:|
| **`7P6 035 730 J`** | VW | `0A 01 00 00 00 01 01 01` | `VW PHONE` | `0000` | `1` (On) | `FF F9` | `0x00` |
| **`7P6 035 730 K`** | VW | `0A 00 00 00 00 01 01 00` | `VW PHONE` | `0000` | `1` (On) | `EB FF` | `0x01` |
| **`7P6 035 730 L`** | VW | `0A 00 00 00 00 00 00 01` | `VW PHONE` | `0000` | `1` (On) | `FF F9` | `0x01` |
| **`7P6 035 730 K`** | ŠKODA | `0A 00 00 00 00 01 01 00` | `SKODA_BT` | `1234` | `0` (Off) | `FF F9` | `0x01` |
| **`7P6 035 730 L`** | ŠKODA | `0A 00 00 00 00 00 00 01` | `SKODA_BT` | `1234` | `0` (Off) | `FF F9` | `0x01` |
| **`7P6 035 730 K`** | SEAT | `0A 00 00 00 00 01 01 00` | `W PHONE` *(stock typo)* | `1234` | `0` (Off) | `FF F9` | `0x01` |

*(Notice the exact meaning of the `J` / `K` / `L` suffix coding differences: `K` enables aerial + baseplate diagnosis (`01 01 00` in bytes 5–7), `L` disables aerial/baseplate diagnosis and enables the 3-button roofline module (`00 00 01`), and `J` enables voice control (`Byte 1 = 0x01`) plus all three hardware options (`01 01 01`).)*

---

## 3. SMART ADLATUS Flash Bootloader (`FBL/`)

`FBL/` is a complete **SMART ADLATUS** UDS Flash Bootloader delivery for S1nn (`S1NN-ADLATUS-TMS470R1SF55B-MucSuc`, internal version `V1.00`, reference `Audi_TMS470_UDS_V107`, linked **`2010-07-15`** with TMS470 COFF Linker `v2.71`):

- **Dual-Target Architecture (`MucSuc`)**: flashes **both** the host **TMS470R1** microcontroller (`0x00008000..0x000BFFFF`) and the slave **Parrot CK5050+** Bluetooth module over UART (`0x01_adlatus`, `0x03_fsw` reference app, `0x08_corelib` core library).
- **Bootloader Flash Map (`ADLATUS_cc_TMS470_VW_UDS.map`)**:
  - `0x00000000..0x00000023`: Bootloader exception vectors (`VECTORS`)
  - `0x00000030..0x00003FEF`: Core ADLATUS (`16 KB`), `0x00003FF0..0x00003FFF`: Flash protection keys
  - `0x00004000..0x00005FDF`: `ADLATUS2` + `ROMHAL` + `ROMWDT` (copied to RAM `0x00401B50..0x0040209F` for live flash programming alongside downloadable HIS flash driver at `0x00400F10..0x00401AFF`)
  - `0x00007FFC`: Bootloader checksum `CHKS1` (`0x12345678`)
  - `0x00400000`: 4-byte `FLASH_REQ` magic RAM cell for Application → Bootloader UDS `0x10 0x02` Programming Session handoff.
- **Timing & Transport (`ADLATUS_ConfigProject.c`)**: `100 kBaud` CAN (`d_CCcan_100000Bd`), `P2 max = 1,000 ms`, `P3 max = 5,000 ms`, Erase reset timeout `50,000 ms`, StopComm reset timeout `5,000 ms`.
- **Verification & Documentation Included**:
  - `FBL/04_SW_Test/`: FCT reports (`AUDI TMS470R S1NN_V100.zip`, `S1NN-TMS470R-MucSuc-ParrotErrorCodes.zip`), VAS flash update CAN traces (`S1NN ASW update ADLATUS.sbt` & standalone `.sbt`), and MISRA-C compliance reports for ADLATUS, HIS driver, and Parrot updater.
  - `FBL/05_Dokumentation/`: `Applicationhandbook_V107.pdf`, `086350-S1NN-ADLATUS-TMS470-MucSuc_PHSPEZ_V1.00.pdf`, `20081117_S1NN_TMS470R_BlfIso-Source_V0.50_Review.pdf`, and `Readme_dt.txt`.
