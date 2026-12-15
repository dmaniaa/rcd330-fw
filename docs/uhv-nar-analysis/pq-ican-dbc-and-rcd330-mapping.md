# PQ35/PQ46 Infotainment CAN DBC & RCD 330 Cross-Reference

This document analyzes the authoritative VW **PQ35/PQ46 Infotainment CAN** database ([PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](../references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc)). The database comes from `MOD/MOD_CAN_DYN/cfg/` along with its Vector CANdb++ companion files `.ext`, `.fms`, `.ini`, `.msg`, `.sig`, `UHV_NAR_CanCfg.ccf`, and generated `UHV_NAR.h`/`UHV_NAR.c`. This guide compares the database with the RCD 330 (`5624_vw`) Renesas RH850 PQ VIP CAN tables.

For the full machine-readable tables, see [catalogs/pq_ican_messages.tsv](catalogs/pq_ican_messages.tsv) (`235` messages) and [catalogs/pq_ican_signals.tsv](catalogs/pq_ican_signals.tsv) (`2,084` signals).

---

## 1. DBC Overview & Bus Parameters

| Property | Value |
|---|---|
| **Reference File** | [PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](../references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc) |
| **Matrix Version / Date** | VW PQ35/PQ46 Infotainment CAN `V3.6.9 F` (`2008-11-04`) + `ASR V1.2` extension |
| **File Size** | `1,512,836` bytes (`29,239` lines) |
| **Bus Speed** | `100 kBaud` (Low-Speed / Infotainment CAN, fault-tolerant) |
| **ECU Nodes (`BU_`)** | `26` nodes |
| **Messages (`BO_`)** | `235` standard 11-bit messages (`0x151..0x7DD`), `0` extended 29-bit messages |
| **Signals (`SG_`)** | `2,084` signals (`799` `VAL_` enumeration tables) |
| **Byte Order** | Intel little-endian (`@1`) across standard signals |

### All 26 PQ35/PQ46 Infotainment CAN Nodes (`BU_`)

| Category | Nodes |
|---|---|
| **Gateways** | `Gateway_PQ35`, `Gateway_PQ46` |
| **Head Units / Radios / Nav** | `Radio_2DIN`, `Radio_Modul`, `Radio_SKODA`, `RNS_300_NF`, `RNS_MFD2`, `RNS_midline` |
| **Telephone / Handsfree / Telematics** | `UHV_NAR`, `UHV_High`, `UHV_Premium`, `UHV_UMTS`, `UHV_low`, `Telematik_Basis`, `GSM_Pager`, `Tastatur` |
| **Media / Audio / Video** | `MDI`, `Booster_AMP`, `DSP_SKODA`, `SDARS_Tuner`, `TV_hybrid`, `Rearview` |
| **Auxiliary / Voice / Diagnostic** | `Kompassmodul`, `Standheizung`, `Sprachbedienung`, `BAP_Tester` |

> [!NOTE]
> **Node Sharing in UHV-NAR:** In the DBC, `UHV_NAR` is explicitly listed as transmitter (`TX`) on **`8`** messages (`0x62C` `BAP_MDI_02`, `0x7A0..0x7A5` `mASR0..5`, and `0x7D5` `ISO_Telefon_Resp`) and receiver (`RX`) on **`36`** messages. At runtime, UHV-NAR also transmits the shared telephone frames whose nominal DBC owner is `UHV_High` or `UHV_UMTS`: `0x43A` `NWM_Telefon`, `0x665` `mTelefon_3`, `0x6D2` `BAP_Telefon_01`, `0x6D5` `BAP_Telefon_02`, `0x63B` `BAP_Telefon_03`, and `0x66F` `BAP_Telefon_04` (verified in `MOD/MOD_CAN_DYN/inc/UHV_NAR.h` and `MOD/MOD_BAP/xml/BAP-SW_UHVhigh_NAR_Phone_PB_MDI.xml`).

---

## 2. RCD 330 (`5624_vw`) PQ VIP Cross-Reference (`40 / 43` Matched)

In [../cluster-integration.md](../cluster-integration.md), the community drivetrain DBC ([../references/vw_pq.dbc](../references/vw_pq.dbc)) matched only `3 / 32` PQ VIP RX IDs. Against `PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc`, **11 / 11 static TX IDs** and **29 / 32 RX IDs** resolve directly:

### 2.1 All 11 Static PQ VIP TX IDs (`5624_vw` `0x5922c`)

| CAN ID | Official DBC Name | DLC | DBC TX Node | Cycle | RCD 330 PQ VIP Role |
|---|---|---:|---|---|---|
| `0x252` | `mTP_Er_Radio` | 7 | `Radio_2DIN` | Event | KWP2000 / TP 2.0 channel setup & keepalive |
| `0x300` | `mTP_Dyn_Diag_1_1` | 8 | `Booster_AMP` *(shared pool)* | Event | TP 2.0 dynamic diagnostic channel |
| `0x301` | `mTP_Dyn_Diag_1_2` | 8 | `Booster_AMP` *(shared pool)* | Event | TP 2.0 dynamic diagnostic channel |
| `0x361` | `mRadio_3` | 5 | `Radio_2DIN` | — | Radio status/address frame (zeroed & unused in RCD 330 VIP; previously informally called `mRadio_2`) |
| `0x439` | `NWM_Radio` | 8 | `Radio_2DIN` | NM | PQ Network Management (`47` signals) |
| `0x661` | `mRadio_4` | 8 | `Radio_2DIN` | `1000 ms` | Radio on/mute/mode status (`15` signals; previously informally called `mRadio_1`) |
| `0x66C` | `BAP_AUDIO` | 8 | `Radio_2DIN` | Event | **BAP `LSG 0x31` (Audio) FSG TX** → Kombi / Maxi-DOT |
| `0x67A` | `BAP_Anzeige_02` | 8 | `Radio_Modul` | Event | **BAP `LSG 0x0A` (OPS) ASG TX** → Gateway |
| `0x6C7` | `BAP_ASG_03` | 8 | `Radio_Modul` | Event | **BAP `LSG 0x2D` (SoundSystem Amp) ASG TX** → Amplifier |
| `0x6CB` | `BAP_ASG_05` | 8 | `Radio_Modul` | Event | Unused BAP ASG TX buffer in RCD 330 VIP |
| `0x6D7` | `BAP_Debug_Data` | 7 *(VIP: 8)* | `Booster_AMP` *(shared)* | Event | BAP debug / diagnostic trace TX |

> [!TIP]
> **Clarification of `0x661` & `0x361` Naming:** In the official PQ35/PQ46 Infotainment CAN DBC, `0x661` is **`mRadio_4`** (`RA4_Radio_on` bit 0, `RA4_Show_Radio` bit 1, `RA4_Radio_mute` bit 2, `RA4_Radio_Master_locked` bit 3, `RA4_VNC_OFF` bit 4, `RA4_Radio_Surround` bit 5, `RA4_Radio_Wake_Up_Komfort` bit 6, `RA4_Radio_Error_flag` bit 7, `RA4_Radio_Mode` byte 1, `RA4_Radio_Para1..6` bytes 2–7), and `0x361` is **`mRadio_3`** (`RA3_Radio_SS_1..4` + `RA3_Adress`). This matches the exact 6-bit byte-0 layout reverse-engineered in `5624_vw` VIP `0x2d952`!

### 2.2 All 32 PQ VIP RX IDs (`5624_vw` `0x5936c`)

| CAN ID | Official DBC Name | DLC | DBC TX Node | Cycle | Signals | RCD 330 PQ VIP Consumer / Purpose |
|---|---|---:|---|---|---:|---|
| `0x2C1` | `mLSM_1` | 6 | `Gateway_PQ35` | `100 ms` | 39 | Steering column / stalk switches & wipers |
| `0x359` | `mGW_Bremse_Getriebe` | 8 | `Gateway_PQ35` | `100 ms` | 29 | Vehicle speed, gear / reverse gear, brake/ABS status |
| `0x35B` | `mGW_Motor` | 8 | `Gateway_PQ35` | `100 ms` | 25 | Engine RPM, coolant/oil temp, throttle/engine status |
| `0x367` | *(Not in 2008 DBC)* | 8 | — | — | — | Post-2008 PQ telemetry frame → EXLAP (`LSG 0x89`/`0x8A`) |
| `0x369` | *(Not in 2008 DBC)* | 8 | — | — | — | Post-2008 PQ telemetry frame → EXLAP (`LSG 0x89`/`0x8A`) |
| `0x470` | `mBSG_Kombi` | 8 | `Gateway_PQ35` | `50 ms` | 44 | Reverse light (`bit 5`), doors (`byte 1 bits 0..3`), trunk (`bit 5`) |
| `0x497` | `Parkhilfe_01` | 8 | `Gateway_PQ35` | `100 ms` | 23 | PDC / ParkPilot status & OPS trigger |
| `0x4DA` | `mTP_Dyn_Radio_1` | 8 | `Gateway_PQ35` | Event | 1 | TP 2.0 dynamic diagnostic RX channel 1 |
| `0x4DB` | `mTP_Dyn_Radio_2` | 8 | `Gateway_PQ35` | Event | 1 | TP 2.0 dynamic diagnostic RX channel 2 |
| `0x523` | `mGW_KOM_INF` | 8 | `Gateway_PQ35` | `200 ms` | 18 | Comfort/Infotainment gateway bridge → EXLAP |
| `0x527` | `mGW_Kombi` | 8 | `Gateway_PQ35` | `200 ms` | 14 | Exterior ambient temperature & cluster status |
| `0x555` | `mMotor7` | 8 | `Gateway_PQ35` | `100 ms` | 22 | Engine telemetry (fuel consumption, etc.) → EXLAP |
| `0x56F` | `mDSP_Status_1` | 2 | `Booster_AMP` | `1000 ms` | 10 | External DSP amplifier status |
| `0x571` | `mBSG_2` | 6 | `Gateway_PQ35` | `500 ms` | 30 | Battery voltage (`BS2_U_BATT`, `0.05 V` + `5 V`), BEM load shedding (`BS2_aus_Infotainment`, `BS2_Warn_Infotainment`) |
| `0x575` | `mBSG_3` | 4 | `Gateway_PQ35` | `200 ms` | 30 | Terminal clamps (`BS3_Klemme_S` bit 0, `BS3_Klemme_15` bit 1, `X` bit 2, `50` bit 3, `P` bit 4) |
| `0x5C1` | `mMFL_Tasten` | 4 | `Gateway_PQ46` | Event | 7 | Multifunction Steering Wheel (`MLT_Symbol`, `MLT_DW_Ticks`, `MLT_Marke`, `MLT_Variante`) |
| `0x60E` | `mEinheiten` | 2 | `Gateway_PQ35` | `1000 ms` | 10 | Cluster unit settings (speed, temp, consumption, date/time format) |
| `0x621` | `mKombi_K1` | 7 | `Gateway_PQ35` | `100 ms` | 20 | Cluster status: fuel level, handbrake, standstill time (`KO1_Standzeit`), display backlight |
| `0x625` | `mKombi_K3` | 5 | `Gateway_PQ35` | Event | 5 | Cluster info (`mKombi_K3`) |
| `0x629` | `mMFA_1` | 7 | `Gateway_PQ35` | `1000 ms` | 10 | MFA trip computer block 1 → EXLAP |
| `0x62B` | `mMFA_2` | 8 | `Gateway_PQ35` | `1000 ms` | 11 | MFA trip computer block 2 → EXLAP |
| `0x62D` | `mMFA_3` | 8 | `Gateway_PQ35` | `1000 ms` | 11 | MFA trip computer block 3 → EXLAP |
| `0x635` | `mDimmung` | 3 | `Gateway_PQ35` | `200 ms` | 5 | Illumination dimmer (`DI1_Display` `0..100%`, `DI1_Schalter`, `DI1_Sensor`) |
| `0x651` | `mSysteminfo_1` | 8 | `Gateway_PQ35` | `100 ms` | 27 | Vehicle class/brand/derivative/gen, RHD (`bit 28`), Transport Mode (`bit 30`), Infotainment sleep (`bit 4`) |
| `0x653` | `mGateway_3` | 3 | `Gateway_PQ35` | `500 ms` | 7 | Country variant (`GW3_Laendervariante` `0|6`), Cluster language (`GW3_Sprachvariante` `8|8`), Engine type (`16|6`) |
| `0x655` | `mSollverbau_neu` | 8 | `Gateway_PQ35` | `500 ms` | 64 | Gateway installation list (`Verbauliste` bitmask) |
| `0x65D` | `mDiagnose_1` | 8 | `Gateway_PQ35` | `1000 ms` | 10 | Odometer (`DN1_KM_Stand` `8|20` km) & RTC (`DN1_Jahr` `28|7 +2000`, `Monat` `35|4`, `Tag` `39|5`, `Stunde` `44|5`, `Minute` `49|6`, `Sekunde` `55|6`) |
| `0x678` | *(Not in 2008 DBC)* | 8 | — | — | — | Post-2008 PQ ParkPilot / OPS 36-fct BAP FSG channel (supplements `0x6DA`) |
| `0x67C` | `BAP_ASG_07` | 8 | `Gateway_PQ35` | Event | 1 | **Kombi / Maxi-DOT BAP ASG TX** → Radio (`LSG 0x31`), UHV (`LSG 0x2B`), Kompass |
| `0x6D6` | `BAP_Debug_Cmd` | 8 | `BAP_Tester` | Event | 1 | BAP diagnostic/debug command RX |
| `0x6D8` | `BAP_DSP` | 8 | `Booster_AMP` | Event | 1 | **BAP `LSG 0x2D` (SoundSystem Amp) FSG TX** |
| `0x6DA` | `BAP_OPS` | 8 | `Gateway_PQ35` | Event | 1 | **BAP `LSG 0x0A` (ParkPilot / OPS) FSG TX** |

---

## 3. Complete PQ35/PQ46 Infotainment CAN Functional Map

The `235` messages in `PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc` partition cleanly into six protocol families:

### 3.1 PQ 11-Bit BAP CAN ID Matrix (`28` IDs)

| CAN ID | DBC Name | Direction (TX → RX) | Protocol / LSG Role |
|---|---|---|---|
| `0x62C` | `BAP_MDI_02` | `UHV_NAR` → `Radio/RNS` | **UHV-NAR `LSG 0x30` (MDI / BT A2DP) FSG TX** |
| `0x63B` | `BAP_Telefon_03` | `UHV_High` (`UHV_NAR`) → `Radio/RNS` | **UHV-NAR `LSG 0x29` (Phonebook) FSG TX** (all FctIDs except `0x17`) |
| `0x63C` | `BAP_MDI` | `MDI` → `Radio/RNS` | Standalone Media-In (MDI) `LSG 0x2F` FSG TX |
| `0x66C` | `BAP_AUDIO` | `Radio_2DIN` → `Gateway` (Kombi) | **Radio/HU `LSG 0x31` (Audio) FSG TX** |
| `0x66E` | `BAP_SHZ` | `Standheizung` → `Gateway` | Auxiliary Heater BAP FSG TX |
| `0x66F` | `BAP_Telefon_04` | `UHV_High` (`UHV_NAR`) → `Gateway` (Kombi) | **UHV-NAR `LSG 0x2B` (SD / Secondary Display) FSG TX → FIS** |
| `0x679` | `BAP_HYB` | `Gateway` → `RNS_midline` | Hybrid energy flow BAP FSG TX |
| `0x67A` | `BAP_Anzeige_02` | `Radio_Modul` → `Gateway` | Radio/HU ASG TX → OPS (`0x0A`), Clima, RV |
| `0x67C` | `BAP_ASG_07` | `Gateway` (Kombi) → `Radio/RNS/UHV/Kompass` | **Kombi / FIS BAP ASG TX** (requests for `LSG 0x31`, `0x2B`, `0x32`) |
| `0x67D` | `BAP_NAVI` | `Kompassmodul` / Nav → `Gateway` (Kombi) | Navigation (`LSG 0x32`) FSG TX |
| `0x6C5` | `BAP_ASG_08` | `Radio_Modul` → `Booster_AMP` | Radio ASG TX → DSP Amp |
| `0x6C6` | `BAP_ASG_06` | `Radio_Modul` → `MDI`, `UHV_*` | **Radio/HU ASG TX → `LSG 0x29` (Phonebook) & `LSG 0x30` (MDI)** |
| `0x6C7` | `BAP_ASG_03` | `Radio_Modul` → `Booster_AMP`, `TV_hybrid`, `UHV_*` | **Radio/HU ASG TX → `LSG 0x28` (Telephone) & `LSG 0x2D` (DSP)** |
| `0x6C9` | `BAP_ASG_02` | `Gateway` → `Standheizung` | Kombi ASG TX → Auxiliary Heater |
| `0x6CA` | `BAP_ASG_04` | `Radio_Modul` → `Rearview` | Radio/HU ASG TX → Rearview Camera |
| `0x6CB` | `BAP_ASG_05` | `Radio_Modul` → `Gateway` | Radio/HU ASG TX → Gateway |
| `0x6D2` | `BAP_Telefon_01` | `UHV_High` (`UHV_NAR`) → `Radio/RNS` | **UHV-NAR `LSG 0x28` (Telephone) FSG TX** |
| `0x6D3` | `BAP_TV_Tuner` | `TV_hybrid` → `RNS_midline` | TV Tuner FSG TX |
| `0x6D5` | `BAP_Telefon_02` | `UHV_High` (`UHV_NAR`) → `Radio/RNS` | **UHV-NAR `LSG 0x29` `FctID 0x17` (Phonebook array) dedicated TX** |
| `0x6D6` | `BAP_Debug_Cmd` | `BAP_Tester` → All BAP ECUs | BAP debug command RX |
| `0x6D7` | `BAP_Debug_Data` | BAP ECUs → `BAP_Tester` | BAP debug trace TX |
| `0x6D8` | `BAP_DSP` | `Booster_AMP` → `Radio/RNS` | SoundSystem Amplifier (`LSG 0x2D`) FSG TX |
| `0x6D9` | `BAP_Anzeige_RV` | `Radio/RNS` → `Gateway` | Rearview display BAP TX |
| `0x6DA` | `BAP_OPS` | `Gateway` → `Radio/RNS` | Optical Parking System (`LSG 0x0A`) FSG TX |
| `0x6DB` | `BAP_Clima` | `Gateway` → `Radio/RNS` | Climatronic (`LSG 0x01`) FSG TX |
| `0x6DC` | `BAP_RV` | `Gateway` → `Radio/RNS` | Rearview Camera FSG TX |
| `0x6E8` | `BAP_BC` | `Gateway` → `RNS_midline` | Board Computer / MFA BAP FSG TX |
| `0x6EE` | `BAP_ASG_09` | `RNS_midline` → `Gateway` | RNS ASG TX → Board Computer / Hybrid |

### 3.2 Legacy DDP / TP 2.0 Cluster & Diagnostic Channels

- **TP 2.0 Channel Setup**: `0x200` (`mTP_Er_Tester`), `0x22F..0x25C` (`mTP_Er_SH`, `Kompass`, `GSM_Pager`, `Grafik`, `Rearview`, `Tastatur`, `Informationselektronik_1`, `DAB_Tuner`, `Radio` `0x252`, `DSP` `0x253`, `MDI` `0x254`, `Telematik` `0x255`, `TV_Tuner` `0x257`, `Telefon` `0x25A`, `Navigation` `0x25B`, `SBS` `0x25C`).
- **TP 2.0 Dynamic Data Channels**: `0x2D0..0x2D1`, `0x300..0x307`, `0x324..0x325`, `0x4D0..0x4FF` (gateway ↔ ECU dynamic TP 2.0 channels).
- **DDP Static Kombi/Grafik Channels** (Red Dot-Matrix FIS): `0x680`/`0x681` (Radio ↔ Grafik), `0x682`/`0x683` (RNS ↔ Grafik), `0x684`/`0x685` (Telefon ↔ Grafik), `0x686`/`0x687` (Telematik ↔ Grafik), `0x688`/`0x689` (Kompass ↔ Grafik), `0x6C0..0x6C3` (`NSL`/`TM` ↔ `KOM`), plus `0x62F` (`mDisplay_1`: `DY1_Display_OK`, `DY1_MFA_Up/Down/Reset`, `DY1_Bereich1..3`).

### 3.3 Network Management (`0x426..0x43D`)

- Legacy 6-byte NM frames (`mNM_*`): `0x426` Tastatur, `0x427` SH, `0x428` GSM_Pager, `0x42B` Gateway_I, `0x42F` DAB, `0x434` Kompass, `0x43C` SBS, `0x43D` TM_I.
- Extended 8-byte NWM frames (`NWM_*`, `47` signals each): `0x429` Rearview, `0x433` DSP, `0x435` MDI, `0x436` RNS, `0x437` TV, `0x439` Radio, `0x43A` Telefon.

### 3.4 ISO-TP UDS Diagnostics (`0x700..0x7DD`)

| Req CAN ID | Resp CAN ID | Target ECU |
|---|---|---|
| `0x700` | — | `ISO_Funktionaler_Req_All` (functional broadcast) |
| `0x718` | `0x782` | Radio (`0x56`) |
| `0x76B` | `0x7D5` | **Telephone / UHV-NAR (`0x77`)** |
| `0x76C` | `0x7D6` | Navigation (`0x37`) |
| `0x76D` | `0x7D7` | TV Tuner (`0x57`) |
| `0x76E` | `0x7D8` | MDI (`0x2E`) |
| `0x76F` | `0x7D9` | Amplifier / DSP (`0x47`) |
| `0x773` | `0x7DD` | Information Electronics 1 (`0x5F`) |

### 3.5 ASR Speech Recognition Measurement Frames (`0x7A0..0x7A7`)

The `_ASR_V1_2` suffix in the DBC filename refers to VW's **Automatic Speech Recognition performance-measurement CAN interface** implemented by `MOD/MOD_ASR/`:
- `0x7A0` (`mASR0_Status`, 4 B, TX `UHV_NAR`): active/recognition/menuId status
- `0x7A1` (`mASR1_TypeInfo`, 8 B, TX `UHV_NAR`): N-best / sub-command / time-multiplex metadata
- `0x7A2..0x7A5` (`mASR2_String0..mASR5_String3`, 8 B each, TX `UHV_NAR`): recognized utterance ASCII/UTF-8 payload
- `0x7A6` (`mASR6_Param_Request`, 8 B, RX `UHV_NAR`) & `0x7A7` (`mASR7_Param_Feedback`, 8 B, RX `UHV_NAR`): test bench control & ground-truth feedback.

### 3.6 Other Notable PQ Infotainment Messages

- **Airbag crash signal**: `0x151` `mAirbag_1` (`100 ms`, `18` signals — used by UHV-NAR for crash/emergency-call handling)
- **Telephone legacy status**: `0x665` `mTelefon_3` (`1000 ms`, `20` signals — `TF3_Phone_on`, `TF3_Phone_mute`, `TF3_Phone_active_call`, `TF3_Phone_ring`, `TF3_BT_ConnectionState`, `TF3_Feldstaerke`, `TF3_Mute_Msg_Code`, `TF3_Provider`, `TF3_Laendercode`)
- **MFL steering wheel (dual format)**: `0x5C1` `mMFL_Tasten` (classic PQ MFL) and `0x5BF` `MFL_Tasten_Kon_01` (new-generation Konzern MFL with `MFL_Tastencode_1/2`, `MFL_Eventcode_1/2`, `MFL_Marke`, `MFL_Variante`)
- **Climatronic / Auxiliary Heater**: `0x3E1` `mClima_1`, `0x3E3` `mClima_2`, `0x3E5` `mStHeizung_1`, `0x5E1` `mClima_3`, `0x5E3` `mClima_4`
- **Rearview / Steering Angle / Trailer**: `0x3C3` `mLenkwinkel_1`, `0x543` `mRearview_1`, `0x595` `mAnhaenger_1`
- **VIN**: `0x65F` `mFzg_Ident` (`200 ms`, `22` signals)
- **Predictive Navigation (PSD)**: `0x3A1` `PSD_01`, `0x3A2` `PSD_02`
- **CDEF (Comfort Display / Telematics)**: `0x6A0..0x6B2`, `0x6E0..0x6F6`
