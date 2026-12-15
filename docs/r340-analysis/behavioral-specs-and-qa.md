# Behavioral Specifications, Memory/Boot Budgets & QA Architecture

The QA requirements come from these sources.
- `2016_MIBG2_STDPLUS_6.5_INCH_ROM_RAM_AP_VW_{MQB,PQ}_7482.xlsx`
- `2016_MIBG2_STDPLUS_6.5INCH_START_TIME_7482.xlsx`
- All 9 Functional Test Plans (`2016_MIBG2_STDPLUS_6.5_INCH_7.4.8.2_FT_Report.zip`: Android Auto, BT-Audio, BT-Phone, Car, CarPlay, Climate, Power, RVC&OPS, Safe)
- All 12 VectorCAST Unit Test Reports (`2016_MIBG2_STDPLUS_6.5_INCH_7.4.8.2_UT_Report.zip`)

---

## 1. AP (i.MX6) Memory Map & Startup Timing Budgets

### AP DDR & NAND Flash Allocation (HW `555`, Tuner Desktop, No CAN/USB/SD/Phone)

| Resource | Partition / Region | Actual (MQB / PQ) | Plan / Budget | Notes |
|---|---|---:|---:|---|
| **RAM** (512 MB DDR total = `524,288` KB) | Linux `used` (`free -m`) | `64` MB (`65,536` KB) / `69` MB (`70,656` KB) | — | MQB `29.69%` / PQ `30.66%` total |
| | `logo (FB0)` | `16` MB (`16,384` KB) | — | Reserved framebuffer |
| | `uboot, Kernel` | `8` MB (`8,192` KB) | — | |
| | `gpu` (Vivante) | `64` MB (`65,536` KB) | — | Contiguous GPU memory |
| **ROM** (256 MB NAND = `262,144` KB) | `uboot` | `0.139` MB (`142.3` KB) | `4` MB | |
| | `kernel` | `2.81` MB (MQB) / `2.79` MB (PQ) | `12` MB | |
| | `logo (MTD3)` | `1.46` MB (`1,495` KB) | `12` MB | Excel sheet's internal label; Linux `/proc/mtd` maps `mtd3`=`pss1`, `mtd4`=`pss2`, `mtd5`=`logo` (see [architecture.md](../architecture.md)) |
| | `PSS1` | `10` MB | `10` MB | Primary persistent storage |
| | `PSS2` | `10` MB | `10` MB | Backup persistent storage |
| | `UBI file system` overhead | `29.5` MB | `29.5` MB | Bad-block/wear-leveling reserve |
| | `rootfs` | `141.6` MB (`144,998` KB) | `178.5` MB | |
| | `Update buffer` | `40` MB | `40` MB | Staging area for USB/SD updates |
| **Total NAND** | | `241,161` KB (`91.99%`) | `262,144` KB | |

### Startup & RVC Timing Benchmarks (`START_TIME_7482.xlsx`, Bench, Camera Connected)

| Case | Measurement | Requirement ID | VW Target | MQB Actual (4–8 runs) | PQ LS Actual (4–8 runs) |
|---|---|---|---:|---:|---:|
| `1_1` | **Logo ready** (KL15 ON → VW logo) | `[150671-3]`, `[150672-3]` | `< 1.0 s` | `1.35 – 1.37 s` | `1.29 – 1.34 s` |
| `2_1` | **Tuner/Aux HMI ready** (KL15 ON → Tuner UI) | `[150672-3]` | `< 6.0 s` | `8.48 – 8.55 s` | `8.20 – 8.28 s` |
| `3_1` | **RVC transition** (normal op, Reverse → color bar) | `[150673-3]` | `< 2.0 s` | `1.04 – 1.16 s` | `1.01 – 1.16 s` |
| `4_1` | **RVC cold wakeup** (sleep + Reverse + KLS/KL15 ON) | `[150674-3]` | `< 2.6 s` | `2.77 – 2.80 s` | `2.78 – 2.81 s` |

---

## 2. Power Management State Machine, Voltage Windows & Factory Defaults

Extracted from `FTP_Power.xls` (220 cases) & `Integration_Test` Sheet `14 Power` (54 cases):

### 11 VIP Power States (`power_mode.c`)
`OFF`, `STANDBY`, `RUN` (Active), `SLEEP`, `ABNORMAL` (`= 5`, LVI/OVI shutdown), `TEMP_ON` (30-minute timer without KL15), `OFF_USER` (User Off / Standby clock), `PARTIALRUN` (CAN active, no display), `TRANSPORT` (Transport Mode), `DEV_ACTIVE` (wake for CD eject/insert), `ONE_MINUTE` (1-min screen-off delay with active BT).

### Exact Voltage Thresholds & Protection Windows
| Battery Voltage | Behavior |
|---|---|
| `0.0 – 5.7 V` / `5.7 – 6.1 V` | Full shutdown: no power-on, no audio, no CAN |
| `6.1 – 6.2 V` | Radio off, no audio, **CAN stays active** |
| `6.5 V` (rising) | Automatic power-on & full recovery |
| `6.5 – 9.0 V` | **LVI mode**: audio not interrupted; `< 8.5 V` logs MQB under-voltage DTC (`temp_power_under_8V5_flag`); no low-voltage HMI popup below `10 V` |
| `9.0 – 16.5 V` | **Normal full operation** |
| `16.5 – 18.5 V` | **HVI mode**: audio not interrupted; `> 16.5 V` logs MQB over-voltage DTC (`temp_power_over_16v5_flag`); recovery at `17.5 V` |
| `> 18.5 V` / `> 19.5 V` (`VoltOVI`) | Hardware protection shutdown, no audio, no CAN; recovers to previous state when voltage returns to normal |
| **Cranking dip** | Drop from `12 V` to **`7 V` for `55 ms`**: zero reset, zero amplifier mute |

### Key Power Timers & Transport Mode
- **Wakeup timer (CAN/door/dimming wake in Radio Off)**: `120 s` (2 min) → sleep (paused during LVI/HVI; skipped immediately if dimming returns to `0` after CAN sleep).
- **Standby timer (KL15 OFF or User Power OFF)**: `10 min` → sleep.
- **Temp-ON ("30 mins mode")**: Power ON with `KL15 OFF` → runs `30 min` then powers off (BT works if `KLS ON`, unavailable if `KLS OFF`).
- **One-Minute mode**: `KL15 OFF` + Power OFF with BT connected → `1 min` screen-off delay; incoming/outgoing call wakes screen, returns to 1-min countdown on call end.
- **BT Telephone active timer**: `PWR_TELEPHONE_TIMER = TIME_2_HOUR` (2 hours).
- **Transport Mode**: CAN ID **`0x651`**, signal `SY1_Transportmode = 0x01` → no audio, no display; enters sleep within `30 s` after network sleep with quiescent current **`< 0.1 mA`**.
- **10-second hard reset**: Long-press power knob `10 s` → restarts and preserves all user settings + Last Source Mode (LSM).

### Verified Factory-Reset Default Values (`FTP_Power.xls` #101–220)
| Setting | Factory Reset Default | Setting | Factory Reset Default |
|---|---|---|---|
| Source & Frequency | FM `88.3 MHz` (presets & station list cleared) | Beep tone | `ON` |
| Arrow key seek mode | `Station List` | Equalizer | `Manual` (Bass `0`, Mid `0`, Treble `0`) |
| Audio volume | `10` (normal power-on clamps `[5 .. MaxStartVol]`) | Media Mix/Repeat subfolders | `Enabled` |
| Maximum start-up volume | `14` | Bluetooth / A2DP / Cell reminder | `Enabled` / `Enabled` / `Enabled` |
| Speed-dependent volume (GALA) | `3` | BT Visibility / Sort by | `Hidden` / `Last name` |
| Audio lowering (PDC) | `2` | BT Friendly Name | `"VW Radio"` (VW) / `"Skoda Radio"` (Skoda) |
| AUX / BT-Audio / iPod input level | `Minimum` | Keyboard / Screen brightness | `QWERTY` / `Medium` |
| Balance / Fader | Center (`0` / `0`) | 10s screen off / Standby clock | `Disabled` / `Enabled` |

---

## 3. SAFE Anti-Theft Lock & Production Assembly-Line Unlock (`FTP_Safe.xls`)

Applies to **VW PQ RoW** (`49` test cases):
- **Normal Learning**: On cold start with an unlearned or different instrument cluster ID (or swapping clusters within `20 s`), displays the 4-digit SAFE PIN entry screen (`"0000"` in test bench). After 4 digits, `OK` activates and numeric keys disable; upon `KL15 ON`, the unit learns the cluster ID and unlocks.
- **Lockout Policy**: **2 wrong PIN entries** show `PO_SAFECODE_INCORRECT` then lock the unit for **`60 minutes`** (`PO_SAFECODE_LOCKED`). Cold start, warm start, or 10-second reset **restarts the 60-minute timer**; user power off/on preserves remaining time.
- **Secret Assembly-Line Production Unlock (`Safe_29`)**:
  - **Key combo**: Hold **`RRE`** (right rotary/tune knob) and press **`LRE`** (left rotary/power knob).
  - Displays `PO_SAFECODE_UNLOCK_ASSEMBLY_LINE` showing the remaining unlock count and enters normal operation.
  - **Limits**: Auto-relocks after **`15 minutes`** or on restart; hard cap of **`50` production unlocks** total (`51st` attempt is blocked).
- **EOL**: Safe code is readable and writable via End-of-Line diagnostic commands (`Safe_25` / `Safe_26`).

---

## 4. Rear View Camera (RVC) & Optical Parking System (OPS) (`FTP_RVC&OPS.xls`)

- **PQ CAN Triggers**:
  - OPS active: CAN `0x655` bit 2 (`0x10`)
  - RVC active: CAN `0x470` bit 0 (`0x20`)
  - Speed darken threshold: **`> 20 km/h`** switches RVC to darkened overlay.
- **MQB CAN Triggers**:
  - `0x3C0` (`KL15`), `0x585` (`SI_BUS_01~15 = 0` bus active)
  - `0x3DB` (`Gateway_72`): `BCM_Rueckfahrlicht_Anf` (`bit4 = 0x40/0x60`) engages reverse; `ZV_HD_offen = 1` (boot lid open) exits RVC / falls back to OPS; `ZV_02_alt` (`0` = door signals valid, `1` = invalid)
  - `0x3DA`: `ESP_V_Signal` (vehicle speed)
- **OPS Modes & Legal Disclaimers**: Supports `PO_CAR_OPS_4K`, `PO_CAR_OPS_8K`, and `PO_CAR_OPS_360` (obstacle colors: red = `hard`, yellow = `medium`, grey = `low`). Disclaimer priority by `statuslevels`:
  1. `15` → `"Look! Safe to move? Function limited."`
  2. `13` → `"Look! Safe to move? Clean sensors!"`
  3. `0` → `"Look! Safe to move?"`
  - Error popup `PO_ALERT_SYSTEM_OPS_ERROR` when `FSG_OperationStatus == 15`.
- **RVC Settings**: `OVERLAY_CAR_RVC_DISPLAY_SETTINGS` allows Brightness, Contrast, and Color sliders over live video (one slider open at a time). On LVI/HVI during RVC, transitions via **fast RVC** (`opt/camera`) back to normal RVC.

---

## 5. Car Menu, Personalization, FPA & Climate (`FTP_Car.xls`, `FTP_Climate.xls`)

- **Personalization (`CAR_SETUP_PERSONAL_SETTINGS`)**: Up to 4 driver accounts + Guest; max name length `22` characters; Key Assignment `Automatically` (assigns on `KL15 → OFF`) or `Manually` (`BTN_AssignNow`); active-component driver switch enforces `V_threshold < 5 km/h` (`PO_CONFIRM_CAR_SETUP_PERSONAL_SAFETY` if `>= 5 km/h`).
- **Driving Profile Individual (`PO_MISC_FPA_PROFILE_INDIVIDUAL_MAIN`)**:
  - `BTN_Dampers`: **15-step slider (`1..15`)** labeled `1, 2, comfort (3), 4, 5, 6, 7, normal (8), 9, 10, 11, 12, sport (13), 14, 15`.
  - Dropdowns: `Steering`, `Engine`, `Coasting`, `Distance_Control`, `Automatic_Light`, plus `Reset`.
- **Climate (`FTP_Climate.xls`)**:
  - Climate popup timeout in Display-Off / Standby modes: `timeout_climate_off = 10 s` (restarted on any climate adjustment).
  - Seat Heater (`Off`..`Level 3`) & Seat Ventilation (`Off`..`Level 3`), Steering Wheel Heater (driver side only — hides ventilation when active).
  - `CLIMATE_PARKHEATER`: 3 departure timers (default Monday `08:00`), duration `10..60 min` in `10 min` steps, minute adjustment in `5 min` steps, Heating / Ventilation modes.
  - Supports **3-Zone Climatronic** (`CLIMATE_CLIMATRONIC_ON_FRONT` + `CLIMATE_DESKTOP_REAR` when rear zones available).
  - List swipe maximum duration: `2000 ms` (disabled when `< 5` items).

---

## 6. AppConnect, Connection Manager, CarPlay, Android Auto & BT Architectures

### Connection Manager (`opt/connect_mgr` — VectorCAST UT `463/463` PASS, `97.8%` stmt)
Four C modules reveal the exact USB smartphone identification state machine:
- `device_detection.c` (22 funcs): `init_hotplug_sock`, `usb_device_cold_detect`, `cm_hub_device_add`, `cm_detect_hub_remove`, `ios_roleswitch_event_handle`, `get_mirrorlink_ncm_interface`, `usb_ml_net_interface_check`.
- `device_identify.c` (38 funcs): USB enumeration & protocol probing — `iAP1_device_check`, `ios_device_identify`, `ios_carplay_enable_identify`, `ios_start_role_switch_handle`, `android_get_aoa_capability`, `android_auto_setup_accessory`, `android_carlife_setup_accessory`, `cm_android_auto_start_aoap`, `cm_usb_ml_ncm_support_check`, `mass_storage_device_check`.
- `cm_com_vmf.c` (20 funcs): VMF responses (`cm_response_hmi_{aa,cl,ml}_status`, `dev_name`, `dev_serial`, `dev_vid_pid`, `cm_reset_usb_handle`, `cm_update_preference_list`).
- `main.c` (29 funcs): 6 dedicated timers (`roleswitch`, `usb_debug_periodic`, `com`, `active_ml_ncm`, `aoap_accessory`, `waiting_add_uevent`).

### CarPlay (`CarPlay_App` — VectorCAST UT `1,096/1,096` PASS, `96.3%` stmt)
Six C modules (`carplayerVMF`, `cpa_interface` [59 funcs], `cpa_statemachine` [28 funcs], `cpa_smtimer`, `cpa_timer`, `cpa_queue`):
- Arbitrates 4 audio streams (`isMusicActive`, `isAlertActive`, `isPhoneActive`, `isSiriActive`) with duck/unduck callbacks (`_DuckAudio`/`_UnduckAudio`), `CPA_ClearFB1` (CarPlay renders onto `/dev/fb1`!), `touchScreenThread`, and Siri volume linked directly to entertainment volume.
- Disables BT while CarPlay is active (`_DisableBluetooth`) and reconnects BT on exit.

### Android Auto (`FTP_Android Auto.xls`, 128 cases)
- **20-second initialization timeout**; first run shows `PO_GAL_FIRST_RUN_EXPERIENCE` (`10 s` timeout).
- **BT coupling**: Auto-enables BT and pairs/connects the AA phone (blocking other BT devices/A2DP while AA is active); keeps the AA phone's BT connected when AA ends.
- **UI & Input**: Native popups dim AA background and block touch forwarding; volume overlay does not dim background; RVC always overrides AA regardless of AA video focus; supports **DDS (rotary knob) navigation** (touch ends rotary mode); **no multi-touch**; navigation shown only on main screen (not cluster).
- **Engineering Menu**: Dedicated AA section showing Google AA version, toggle for accepting video focus requests, read-only drive-level bitmask & `Status_List`, and toggle for DDS rotary control.

### Bluetooth (`opt/bt` — VectorCAST UT `4,328/4,768` cases across 21 units, `83%` stmt)
The 21 tested BT units map directly to `ai-bt-stdplus/bt_code/`:
- **Diagnostics (5)**: `bt_diag`, `bt_diag_actuator`, `bt_diag_adaption`, `bt_diag_measurevalue`, `bt_diag_routine`
- **Core Function (8)**: `bt_function_audio`, `bt_function_coding`, `bt_function_config`, `bt_function_interface`, `bt_function_main`, `bt_function_phone`, `bt_function_phonebook`, `bt_function_status`
- **PIM / Phonebook / SMS (5)**: `bt_pim_message`, `bt_pim_pbdl`, `bt_pim_sort_search`, `bt_pim_storage`, `pim_db_structure` (SQLite-backed via `SQLite3.cpp` / `db_wrapper.cpp`)
- **Platform (3)**: `bt_log`, `bt_os`, `bt_osal_interfac`

---

## 7. Overall QA Execution Summary (`7.4.8.2` Sign-Off)

| Test Level | Executed / Total | Pass / Fail | Coverage / Scope |
|---|---:|---:|---|
| **Unit Tests (VectorCAST)** | `6,173` / `6,173` | `6,173` Pass / `0` Fail | BT (`83%` stmt / `81%` br), CarPlay (`96.3%` / `92.0%`), DiagNetwork (`97%` / `94%`), CM (`97.8%` / `94.1%`) |
| **Integration Tests** | `1,169` / `1,210` | `1,169` Pass / `0` Fail (`41` N/A) | All 19 HOST & VIP subsystem interfaces |
| **Functional Tests (`FT V1.4`)** | `1,163` / `1,208` | `1,163` Pass / `0` Fail | 9 changed domains re-verified (`Android Auto`, `BT-Audio`, `BT-Phone`, `Car`, `CarPlay`, `Climate`, `Power`, `RVC&OPS`, `Safe`) |
