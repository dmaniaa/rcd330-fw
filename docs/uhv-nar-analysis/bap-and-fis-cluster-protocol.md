# BAP 1.4 Stack, KPB, and PQ FIS (Maxi-DOT / MFA+) Cluster Protocol

UHV-NAR implements VW **BAP 1.4 (`LargeFSG`)** across **four Logical Control Units (LSGs)**. Three LSGs communicate with the head unit (`Telephone`, `Phonebook`, `MDI`). The fourth uses a dedicated **instrument-cluster FIS menu protocol (`SD` / UHV Secondary Display via `MOD_KPB` + `MOD_APP_SD`)**.

For the complete function-by-function machine-readable catalog (`76` FctIDs), see [catalogs/bap_functions.tsv](catalogs/bap_functions.tsv).

---

## 1. BAP 1.4 Architecture & LSG Topology

`MOD/MOD_BAP/` contains the full layered VW BAP 1.4 C stack:
- **BAL** (`bap_bal.c`, `bap_balutil.c`): BAP Application Layer (cache, property/array/method dispatch)
- **BPL** (`bap_bpl.c`, `bap_bplutil.c`): BAP Protocol Layer (heartbeat `10 × 10 ms`, retry timers)
- **BCL** (`bap_bcl.c`, `bap_bclcan.c`, `bap_bclcan_vector_TMS470struct.c`): BAP Communication Layer (variable DLC, 4-channel segmentation, inhibit timers)
- **Generated Config** (`BAP-SW_UHVhigh_NAR_Phone_PB_MDI.xml` → `BAP-SW_UHVhigh_NAR_Phone_PB_MDI.c`): `TaskTimeMs = 10`, `RxRingBufferSize = 8`, `useVarDLC = true`
- **Dispatcher** (`MOD/MOD_BAP_Dispatcher/`): decouples `OsHostTask_10ms` (CAN/BAP tick) from `OsAppTask_event_100ms` via OSEK message queues (`msgPhoneBap*`, `msgPhoneBookBap*`, `msgMdiBap*`, `msgKpbBap*`).

```mermaid
flowchart LR
    subgraph Cluster["PQ White/Color FIS Cluster (Kombi ASG)"]
        KOMBI["Maxi-DOT / MFA+\n(BAP ASG_07)"]
    end
    subgraph HU["Head Unit (RCD 510 / RNS 510 / RNS 315 ASG)"]
        HU_TEL["Phone UI\n(BAP ASG_03)"]
        HU_PB["Phonebook / BT Audio UI\n(BAP ASG_06)"]
    end
    subgraph UHV["UHV-NAR / 7P6 035 730 (BAP 1.4 LargeFSG)"]
        BCL["MOD_BAP (BAL/BPL/BCL)\n+ MOD_BAP_Dispatcher"]
        KPB["MOD_KPB + MOD_APP_SD\n(LSG 0x2B: 165 screens,\n607 prompts x 16 langs)"]
        PH["MOD_APP_PHONE_BAP\n(LSG 0x28)"]
        PB["MOD_APP_PHONEBOOK_BAP\n(LSG 0x29)"]
        MDI["MOD_APP_MDI_BAP\n(LSG 0x30)"]
    end

    KOMBI -- "RX 0x67C (BAP_ASG_07)" --> BCL
    BCL -- "TX 0x66F (BAP_Telefon_04)" --> KOMBI
    HU_TEL -- "RX 0x6C7 (BAP_ASG_03)" --> BCL
    BCL -- "TX 0x6D2 (BAP_Telefon_01)" --> HU_TEL
    HU_PB -- "RX 0x6C6 (BAP_ASG_06)" --> BCL
    BCL -- "TX 0x63B / 0x6D5 (BAP_Telefon_03 / 02)" --> HU_PB
    BCL -- "TX 0x62C (BAP_MDI_02)" --> HU_PB
    BCL <--> KPB
    BCL <--> PH
    BCL <--> PB
    BCL <--> MDI
```

### Summary of the 4 BAP FSG LSGs

| LSG ID | Name | BapConfig (`PV / Class.Sub / DF`) | RX CAN ID | TX CAN ID(s) | Inhibit | Enabled FctIDs | Counterpart |
|---|---|---|---:|---|---:|---:|---|
| `40` (`0x28`) | **Telephone** | `3.0 / 40.0 / 3.0` | `0x6C7` (`BAP_ASG_03`) | `0x6D2` (`BAP_Telefon_01`) | `30 ms` | `28` (+ `0x01 GetAll`) | Head Unit |
| `41` (`0x29`) | **Phonebook** | `3.0 / 41.0 / 3.0` | `0x6C6` (`BAP_ASG_06`) | `0x63B` (`BAP_Telefon_03`), `0x6D5` (`BAP_Telefon_02` for `Fct 0x17`) | `20 / 30 ms` | `18` (+ `0x01 GetAll`) | Head Unit |
| `43` (`0x2B`) | **SD (UHV Secondary Display)** | `3.0 / 43.0 / 3.1` | `0x67C` (`BAP_ASG_07`) | `0x66F` (`BAP_Telefon_04`) | `20 ms` | `12` (+ `0x01 GetAll`) | **PQ FIS / Kombi Cluster** |
| `48` (`0x30`) | **MDI (BT Audio)** | `3.0 / 47.0 / 3.1` | `0x6C6` (`BAP_ASG_06`) | `0x62C` (`BAP_MDI_02`) | `50 ms` | `14` (+ `0x01 GetAll`) | Head Unit |

*(Note: `BAP-SW14_UHVhigh_NAR_V1.03_F.xml` is an earlier baseline XML where `SD` used `DF 3.0`; `BAP-SW_UHVhigh_NAR_Phone_PB_MDI.xml` is the active generated config with `SD DF 3.1`.)*

### BAP Application Error Codes (`0x80..0xA2`)

Shared across Telephone/Phonebook/MDI XMLs: `0x80` Unknown, `0x81` NotSuccessful, `0x82` OutOfMemory, `0x83` DataInvalid, `0x88` NoUserActive, `0x89` NoNetwork, `0x8A` NotSupportedByNetwork, `0x8B` NotRegistered_EmergencyCallOnly, `0x8E` NoCodeRequired, `0x8F` NoRedialnumber, `0x90` ActiveCallPresent_Dialing, `0x91` HeldCallPresent, `0x93` NoCall, `0x94` NoCallRelatedToCallID, `0x95` NoActiveCall, `0x96` NoCallOnHold, `0x97` NoIncoming_WaitingCall, `0x9A` NoConference, `0x9B` NoMemberOfConference, `0x9C` MaxConferenceMembersReached, `0x9D` NotSupportedForConferenceCalls, `0x9E` PhonebookDownloadInProgress, `0xA0` NotSupportedByMobilePhone_HFP, `0xA1` NoHeadsetConnected, `0xA2` NoPairedHeadset.

---

## 2. How PQ FIS / Maxi-DOT Remote Menus Work (`LSG 0x2B` + `MOD_KPB` + `MOD_APP_SD`)

Unlike **BAP Audio (`LSG 0x31`)** — where the cluster owns the UI layout and only receives station/track metadata — **BAP `LSG 0x2B` (`SD` / Secondary Display)** implements VW's **KPB (`Kombi-Protokoll-Baustein`)** client-server UI protocol. The telephone ECU (FSG) owns the entire menu tree, localization, list scrolling, and speller logic, and streams structured **frames of cells** to the white/color instrument cluster (ASG) for rendering.

### 2.1 `LSG 0x2B` (`SD`) Function Catalog

| FctID | Name | Class | Direction / Wire Size | Role |
|---:|---|---|---|---|
| `0x01` | `GetAll` | Cache | TX seg (`44 B`) | Full state sync on cluster startup |
| `0x02` | `BAP_Config` | Property | TX `6 B` | Protocol/Data version (`PV 3.0`, `DF 3.1`) |
| `0x03` | `FunctionList` | Property | TX `8 B` | Bitmask of supported FctIDs |
| `0x04` | `HeartBeat` | Property | TX `1 B` | `100 ms` base heartbeat factor |
| `0x0F` | `FSG_OperationState` | Property | TX `1 B` | `0` = Normal Operation, `1` = Off, `2` = Kl. 15 follow-up |
| `0x10` | `ASG_Capabilities` | Property | RX/TX `2 B` | Cluster display size class (`0` = Small `21` chars, `1` = Medium `31` chars, `2` = Large) + `visibleElements` |
| `0x11` | `ASG_Config` | Property | RX/TX `2 B` | KPB version negotiation (`v1.0` vs `v1.1`) |
| `0x12` | `MFL_BlockDefinition` | Property | RX/TX `8 B` (seg) | Assigns which MFL steering-wheel key blocks the cluster forwards to UHV |
| `0x13` | `FrameStatus` | Property | RX/TX `6 B` | Display focus & visibility arbitration (`frameId`, `relPrio`, `focussedFrameId`, `mflBlocks`, `asgResponse`, `fsgRequest`) |
| `0x14` | `FrameData` | Array | RX `4 B` / TX up to `685 B` (seg) | Transfers frame cell contents (type, attributes, UTF-8 text + icon glyphs, list animation op) |
| `0x15` | `FrameDataAck` | Property | RX `1 B` Set / TX `1 B` | Cluster confirms rendering of `frameId` (supervised by `CTA_FRAME_DATA_ACK_TIMEOUT`) |
| `0x16` | `ScrollBar` | Property | TX `4 B` | Scrollbar state (`frameId`, flags: `arrows`/`endless_list`/`popup_frame`, `sliderLength`, `sliderPosition`) |
| `0x17` | `LsgStatus` | Property | RX `1 B` Set / TX `1 B` | ASG alive/heartbeat status (`CTA_ASG_SV_TIMEOUT` supervision) |

### 2.2 KPB Frame Templates, Cell Types, Attributes, and List Operations

From `MOD/MOD_KPB/inc/KPB.h` and `KPB_CE.h`:
- **Frame Templates (`KPB_FRAME_ID_1..7`)**:
  - `Frame 1..7` define standardized Kombi screen layouts (status screen, full-screen list `cells 1..11`, header+list `cells 2..7`, popup/info `cells 3..5`, speller `cells 4..7`, etc.), up to **`12` cells per frame** (`KPB_MAX_FRAME_CELL_NUMBER`), transmitted in batches of up to **`6` cells per BAP array** (`KPB_MAX_CELLS_PER_ARRAY`), with up to **`93` bytes per cell** (`KPB_MAX_CELL_CONTENT_SIZE`; phone numbers capped to `32` chars for CK5050+).
- **Cell Entry Types (`KPB_enCellEntryType`)**:
  - `0` `ANY_STRING`, `1` `DIRECTORY`, `2` `FILE_NAME`, `3` `PHONE_NUMBER`, `4` `MENU_ITEM`, `5` `CHECK_BOX`, `6` `RADIO_BUTTON`, `7` `SPELLER`, `8` `SUB_MENU`.
- **Cell Attribute Bitmask (`KpbCellAttributeType`)**:
  - `0x80` `VISIBLE`, `0x08` `ACTIVATED` (checkbox/radio checked), `0x04` `SELECTED` (OK pressed), `0x02` `FOCUSED` (cursor highlight), `0x01` `SELECTABLE`.
- **List Transition Operations (`KPB_enListOperationType`)**:
  - `0x00` None, `0x01`/`0x02` List Up/Down, `0x03`/`0x04` Page Flip Up/Down, `0x05`/`0x06` Fast Scroll Up/Down, `0x07`/`0x08` Fast Page Flip, `0x09`/`0x0A` Top/Bottom of List, `0x0B` Menu Change (`v1.10`), `0x0C`/`0x0D` Enter/Leave Menu (`v1.11`).
- **Focus & Visibility Arbitration (`FrameStatus` `FctID 0x13`)**:
  - FSG requests (`KPB_enFsgRequest`): `0` `REQ_V_IS_OFF`, `1` `REQ_V_IS_ON`, `2` `ACCEPT_ASG_REQ`, `3` `REFUSE_ASG_REQ`, `4`/`5` `REQ_V_IS_OFF_MENUE_QUIT_SHORT/LONG`.
  - ASG responses (`KPB_enAsgResponse`): `0` `SET_V_IS_OFF`, `1` `SET_V_IS_ON`, `2` `QUEUED_UP`, `3` `REQ_V_IS_ON`.

### 2.3 VW PQ FIS Private-Use-Area UTF-8 Icon Table (`APP_SD_Icons.c`)

PQ white/color Maxi-DOT / MFA+ clusters render status icons inline inside `FrameData` UTF-8 strings using proprietary **Unicode Private Use Area (`U+F7F4..U+FC0B`)** code points:

| Symbol | UTF-8 Byte Sequence | Unicode Code Point(s) | Usage |
|---|---|---|---|
| **Signal Strength (0..5 bars)** | `EF A0 83..87` (filled), `EF A0 88..8C` (empty) — 5 glyphs per meter | `U+F803..U+F807` (filled), `U+F808..U+F80C` (empty) | 5-bar cellular RSSI indicator |
| **Battery Level (0..5)** | `EF B0 84` (empty) → `EF B0 83` → `82` → `81` → `EF B0 80` (full) | `U+FC04` → `U+FC00` | Mobile phone HFP battery icon |
| **Roaming** | `EF B0 8B` | `U+FC0B` | Cellular roaming indicator |
| **Bluetooth Connected** | `EF 9F BE` | `U+F7FE` | Active HFP connection |
| **Bluetooth Visible** | `EF 9F BF` | `U+F7FF` | Pairing / discoverable mode |
| **A2DP Media Player** | `EF AC 8F` | `U+FB0F` | Bluetooth audio player connected |
| **Bluetooth Headset** | `EF A0 80` | `U+F800` | Private headset connected |
| **Phone Category: Office** | `EF 9F B4 20` | `U+F7F4` + space | Work/office number icon |
| **Phone Category: Home** | `EF 9F B5 20` | `U+F7F5` + space | Home number icon |
| **Phone Category: Mobile** | `EF 9F B6 20` | `U+F7F6` + space | Mobile number icon |
| **Phone Category: Other / General** | `EF 9F B9 20` | `U+F7F9` + space | Generic number icon |
| **SMS Read / Unread / New** | `EF 9F B7` / `EF 9F B8` / `EF 9F BB` (+ `0x20`) | `U+F7F7`, `U+F7F8`, `U+F7FB` | SMS list & notification badges |
| **Missed Calls** | `EF 9F BD 20` | `U+F7FD` + space | Missed call badge |

### 2.4 Screen State Machine & `KOMBI_TEXT_ROM` (`MOD_APP_SD`)

`MOD_APP_SD` is the single largest module in the firmware (`88,039` LOC, `2.79 MB` `.lib`):
- **`165` screen contexts** (`APP_SD_FrameId.h`: `S001..S018` connection/status, `S101..S117` phonebook & voice tags, `S201..S213` call stacks, `S301..S306` dial/voicemail spellers, `S402..S410` SMS, `S500..S661` BT pairing/settings/updates, `S811..S905` active/conference/incoming calls, `SA01..SA03` Info/Breakdown/SOS calls, `SB34` SW version info, `SCxx`/`SP18` v1.1 status/popups).
- **`607` localized prompt strings × `16` languages** generated from `MOD/MOD_APP_SD/cfg/UHV_NAR_Kombi_Instrument_Prompts_all_languages.xls` into `APP_SD_FrameDataBase.c` (`1.43 MB` source) and placed into a dedicated **`131 KB` linker region `KOMBI_TEXT_ROM` (`0x0009FCFE..0x000BFDFC`, `0x2004C` bytes used)**.
- **16 Supported Languages (`APP_SD_ENUM_LANGUAGES`)**: English, German, Czech, Spanish, Italian, French, Portuguese, US English, Russian, Canadian French, Dutch, Swedish, Turkish, Norwegian, Polish, US Spanish — maskable via UDS adaptation `0x2233` (`MaskingOfLanguages`).

### 2.5 MFL Steering Wheel Input (`MOD_MFL_MGR` + `MFL_BlockDefinition`)

- `MOD_MFL_MGR` decodes both classic PQ `0x5C1` (`mMFL_Tasten`) and newer `0x5BF` (`MFL_Tasten_Kon_01`) with `ENUM_MFL_EVENTCODE1`: `0x1` short press, `0x3` double click, `0x4` long press 1 (`800 ms`), `0x5` long press 2 (`2 s`), `0x6` long press 3 (`3 s`), and `0x9..0xF` downward scroll-wheel ticks.
- Through `LSG 0x2B FctID 0x12` (`MFL_BlockDefinition`), UHV negotiates key ownership (`NO_KEYS`, `ALL_SHARED_MFL_KEYS`, `UP_DOWN`, `LEFT_RIGHT`, `UP_DOWN_LEFT_RIGHT_OK`, `ROTARY_1/2`, `OK`, `BACK`) with the cluster so steering-wheel arrows/OK/Back navigate the phone menu only while a UHV KPB frame has focus.

---

## 3. Comparison with RCD 330 PQ & MQB Cluster Integration

| Aspect | UHV-NAR (`7P6 035 730`, PQ) | RCD 330 PQ (`5624_vw`, `vipImage.bin`) | RCD 330 MQB (`5532` / `8.5.9.9`) |
|---|---|---|---|
| **CAN Addressing** | 11-bit PQ Infotainment CAN (`100 kBaud`) | 11-bit PQ Infotainment CAN (`100 kBaud`) | 29-bit MQB BAP (`0x1733xxxx`, `500 kBaud`) |
| **Cluster Phone Display** | **Full interactive FIS menu** via **`LSG 0x2B` (`SD` / KPB)** on `0x66F` ↔ `0x67C` | **Hijacks `LSG 0x31` (Audio)** on `0x66C` ↔ `0x67C` (`CurrentStation_Info` during active call only) | Native **`LSG 0x28` (Telephone)** on `0x17332810/11` ↔ `0x17332800/01` (3 calls, no PB) |
| **Head-Unit Phone/PB/BT Audio** | Acts as **FSG** for `LSG 0x28` (`0x6D2`), `0x29` (`0x63B`/`0x6D5`), `0x30` (`0x62C`) | Built-in Bluetooth (`opt/bt`); no `LSG 0x28`/`0x29`/`0x30` on CAN | Built-in Bluetooth; `LSG 0x28` faces cluster |
| **Red Dot-Matrix FIS (DDP)** | None (white/color BAP clusters only; DDP `0x684`/`0x685` belongs to `UHV_Premium`) | None (no DDP IDs in `vipImage.bin`) | N/A |

This comparison explains why retrofitting an RCD 330 into a PQ car with a factory 9W7 (`7P6 035 730`) module requires disconnecting/coding out the 9W7: both units compete for the user's phone, and the 9W7 provides a rich `LSG 0x2B` KPB FIS menu that the RCD 330's stripped-down PQ `LSG 0x31` stack does not implement.
