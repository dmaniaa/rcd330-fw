# IPC, VMF Message Protocol & Internal C Interfaces

The interface definitions come from the **1,210 Integration Test cases** in `2016_MIBG2_STDPLUS_6.5INCH_Integration_Test_7482.xls` (19 subsystem tabs). This supplements [../ipc-and-vgw.md](../ipc-and-vgw.md) with Visteon's **official C message symbol names, exact VMF Group IDs & Event IDs, payload byte layouts, and VIP-internal C API signatures**.

Full machine-readable table of all **619 deduplicated interfaces**: [catalogs/vmf_interfaces.tsv](catalogs/vmf_interfaces.tsv).

> **Note on radix in Visteon test sheets:** Some sheets (`01 Media`, `03 BT`, `05 MFL`, `06 Upgrade`, `12 Mirrorlink`, `19 ETM`, `20 STM`) write Group/Event/Payload values in **hex** (`0x22`, `0x29`, `0xBD`, `0x74`, `0x6F`, `0xA2`), while others (`04 Audio`, `08 Exlap`, `10 Carplay`, `11 Android auto`, `13 App Connect`, `16 Diag`, `18 BAP`, `21 Infrastructure`) write Group/Event IDs in **decimal** (e.g., `143` = `0x8F` VGW_IN, `112` = `0x70`, `129` = `0x81`, `195` = `0xC3`, `221` = `0xDD`). Both forms are noted below.

---

## 1. Master VMF Group ID Directory

| Group ID (Dec / Hex) | Direction / Subsystem | Representative Official Message Symbols |
|---:|---|---|
| `11` (`0x0B`) | Clients → Power Agent (`PA_IN`) | `PA_IN_EVT_REPORT_WAKE_STATE` (ev 1), `PA_IN_EVT_REPORT_HEALTH_STATUS` (ev 2), `PA_IN_EVT_INSPECT_DATA` (ev 3), `PA_IN_EVT_SUBSYSTEM_DATA` (ev 4) |
| `12` (`0x0C`) | Power Agent → Clients (`PA_OUT`) | `PA_OUT_MODE_CHG` (1), `WAKE_UP_REASON` (2), `VERSION_NO` (3), `DEV_STS` (4), `DEV_VOLTAGE` (5), `VRM_INTO` (6), `VIP_TEMPERATURE` (7), `MEM_INFO` (8), `DATE_TIME_STS` (9), `ALL_VERSION` (10), `UPGRADE_INFO` (11), `VIP_SETTING` (12), `DIAG_CODING` (13), `STARTUP_INFO` (14), `HOST_STATUS` (15), `NET_SYS_INFO` (16) |
| `16` (`0x10`) | VIP → Power Agent (`PWR_VIP_OUT_*`) | `PM2PA_ROUND_COMM` (1), `PM2PA_VIP_COMMAND` (2), `PM2PA_INFO_NOTIFY` (3), `SERVICE_DATA` (4), `VRM_DATA` (5), `NETWORK_RTC` (6), `HMI_INFO` (7), `AUDIO_INFO` (8) |
| `17` (`0x11`) | Health Monitor Config | `OPTION_SETTING` (ev 1) |
| `30` (`0x1E`) | BT Internal PIM/SMS Thread | `TM_BT_PIM_DB_THREAD_CMD_COMP` (0x78), `TM_BT_SMS_NOTIFICATION_MASK_CMD_MSGID` (0x7E), `AUTO_ENABLE` (0x7F) |
| `33` (`0x21`) | Power Agent → BT (`Pwr*`) | `PwrSetDesiredWakeState` (200 / `0xC8`), `PwrInspectHealthState` (217 / `0xD9`) |
| `34` (`0x22`) | HMI → BT Commands (`TM_BT_*`) | Events `0x01..0x89` (BT on/off, search, pair, HFP call control, A2DP/AVRCP, PBAP, SMS, CarPlay BT handoff) |
| `35` (`0x23`) | Diag/BAP → BT Commands | `TM_BT_DIAG_*` (`0x3F..0x58`, `0x71`, `0x77`), `TM_BT_GETCALLINFO_FOR_BAP_CMD_MSGID` (`0x86`) |
| `37` (`0x25`) | HMI → BT Firmware Update | `TM_BTUPDATE_ENTER` (1), `EXIT` (2), `START_UPDATE` (3), `SET_TIMEOUT` (4), `GET_PROGRESS` (5) |
| `40` (`0x28`) / `41` (`0x29`) / `42` (`0x2A`) | Media Control & Status | `0x28`: `MSG_GET/REGISTER_MEDIA_MESSAGE`; `0x29`: `MSG_MEDIA_*` (play/pause/seek/browse/iAP2/EAP); `0x2A` ev 2: `MEDIA_HMI_IN_GROUP` (media monitor, codec, bitrate, sample rate) |
| `60` (`0x3C`) / `62` (`0x3E`) / `63` (`0x3F`) / `61` (`0x3D`) | Audio Manager (`AUDIO_AM_*`, `AUDIO_CM_*`) | `60`: source connect/remove/user-off; `62`: volume, mute, GALA, balance, fader, EQ, AUX/BT/iPod levels, mic, system tone, speaker/mic test; `0x3D`/`0x3E`/`0x3F`: Audio status notifications to HMI/ETM |
| `68` (`0x44`) / `69` (`0x45`) / `71` (`0x47`) / `74` (`0x4A`) | Audio Provider / Stream Control | `AV_APROVIDER_REQUEST_EV`, `AUDIO_SOURCE_ACTIVITY_SET_REQUEST`, `AUDIO_SOURCE_AUDIO_MUTE_SET_REQUEST`, `AUDIO_SOURCE_ATTENUATION_REQEUST`, `AUDIO_SOURCE_AUDIO_STREAM_REQUEST`, `AV_SOURCE_AUDIO_RESPONSE_EV` |
| `111` (`0x6F`) | VIP Tuner → HMI (`HMI_TUNER_IN_VIP_MSG`) | Sub-ID `0x2B` (FM/AM monitor: freq, PS, quality, multipath, NK, antenna, field strength), `0x2D` (freq update), `0x37` (special setup), `0x3D` (radio monitor freq) |
| `112` (`0x70`) | BAP → EXLAP / HMI (`MSG_BAP_IPCL_*`) | Event 1: sub-IDs `15..74`, `184` (Car/Units/Climate/Doors/Mirrors/Wipers/PDC/FPA/Service/TC) |
| `113` (`0x71`) | HMI Out Notifications (`HMI_OUT_NOTIFY_*`) | `PLAY_MODE_STATUS` (1), `FACTORY_RESET_PHONE` (7), `FACTORY_RESET_BLUETOOTH` (8) |
| `115` (`0x73`) | Diag → HMI | `DiagHMIStartDispTest` / `StopDispTest` (ev 15), `DiagSourceSelect` (ev 17) |
| `116` (`0x74`) | VIP HMI → AP HMI (`VIP_NET_HMI_SWC`, `HMI_VIP_HMI_IN_INFO`) | Ev 1: sub-ID `0x83` (MFL steering-wheel keys), `0x8B` (battery voltage `0.01 V` units), reset counters; Ev `0x84`: display brightness & auto-brightness |
| `123` (`0x7B`) | EOL → MirrorLink | Ev 7: `EOL_MLINK_START_SESSION` (1), `LAUNCH_APP` (2), `CLOSE_APP` (3), `OUT_OF_RANGE` (4) |
| `129` (`0x81`) | HMI → CarPlay (`HMI_CARPLAY_*`) | `REQ_START_CARPLAY` (1), `REQ_RELEASE_SCREEN` (2), `REQ_ACQUIRE_SCREEN` (3), `REQ_RELEASE_AUDIO` (6), `REQ_ACQUIRE_AUDIO` (7), `NOTIFY_CONNECTED` (14) |
| `130` (`0x82`) | HMI → Connection Manager (`HMI_CONNECT_*`) | `MLINK_ACTIVATE` (1), `GET_DEV_NAME` (2), `GET_DEV_SERIAL` (3), `CARLIFE_START` (4), `ANDROID_AUTO_START` (5), `GET_VID_PID` (6) |
| `143` (`0x8F`) | AP → VGW → VIP (`VGW_IN_*`) | Ev `1`/`3` (PA→PM round comm & info), Ev `34` (HMI→VIP Tuner cmds `48..93`), Ev `35` (Audio→VIP Tuner `209`/`64`), Ev `36` (**MQB BAP AP→VIP commands `123..183`**) |
| `153` (`0x99`) | Hardware Mute Pin Status | Ev 15: Mute pin active (`1`) / inactive (`0`) |
| `161` (`0xA1`) | Diag → BT / HMI Notifications | `DiagBTOnOffNotify` (0x0B), `DiagPhonebookAccProNotify` (0x0C), `DiagBTSniffModeNotify` (0x0D), `DiagMMINotify` (0x10 = remote control ON/OFF) |
| `162` (`0xA2`) | VIP Network → HMI (`VIP_NET_*`) | Ev 0: `VIP_NET_SPEED` (`0.01 km/h`, 16-bit), Ev 2: APS active, Ev 3: `VIP_NET_CLAMP` (`CL_S`, `CL_15`, `CL_58d`, `CL_58s`) |
| `189` (`0xBD`) / `190` (`0xBE`) | HMI ↔ SysUpdate (`HMI_REFLASH_*`, `REFLASH_HMI_*`) | `0xBD`: Trigger (5: 0=Customer/BT, 1=System), Entry (6), Select (7), Start (8), Exit (9), DTC response (10), PSSReadResponse (0xC9); `0xBE` ev 3: Update status OK(0)/NOK(1) |
| `193` (`0xC1`) / `194` (`0xC2`) | Screenshot Daemon | `MSG_SCREENSHOT_COM_REQ` (193/1), `MSG_SCREENSHOT_COM_RES` (194/1) |
| `195` (`0xC3`) | CarPlay → HMI (`CARPLAY_HMI_*`) | `NOTIFY_DETECTED` (1), `NOTIFY_DISCONNECT` (2), `NOTIFY_EXIT` (3), `REQ_RELEASE_SCREEN` (5), `REQ_ACQUIRE_SCREEN` (6), `REQ_RELEASE_AUDIO` (9), `REQ_ACQUIRE_AUDIO` (10) (payload: 1=Music, 2=Phone, 3=Siri) |
| `202` (`0xCA`) / `203` (`0xCB`) | Media/PSS → AppConnect | `202/0`: `Media_APP_Notification` (Apple auth result); `203/4`: `PSS_OUT_PROJ_INFO` |
| `221` (`0xDD`) | HMI → Android Auto (`HMI_AA_*`) | Events `1..17` (detected, disconnected, attributes, start, screen/audio focus, touch, navigation, MFL key, sensor data `HMILocationData_ST`, BT pair/auth) |
| Wake-State Target Groups (`ev 200` / `217`) | Power Agent → Daemons | Groups `33` (BT), `46`, `77`, `110`, `140`, `142`, `167`, `168`, `169`, `214` (`WS_IDLE=1`, `WS_RUNNING=2`, `WS_HALTED=3`; health inspect `ev 217`) |

---

## 2. Steering-Wheel Controls (MFL / SWC — Group `0x74`, Event `1`, Sub-ID `0x83`)

Exact key codes verified in Sheet `05 MFL`:

| Payload (`0x83 <key>`) | Action / Behavior |
|---|---|
| `0x57` / `0x58` | Volume `+1` / Volume `-1` |
| `0x5B` / `0x9B` / `0xDB` | Track/Seek Up (short) / Fast Forward or ManualRepeatSeekUp (long) / Play-Seek Up (release) |
| `0x5C` / `0x9C` / `0xDC` | Track/Seek Down (short) / Fast Rewind or ManualRepeatSeekDown (long) / Play-Seek Down (release) |
| `0x5D` / `0x9D` | Mute toggle (short / long) |
| `0x5E` | Phone short press: enter Phone menu (idle), Answer (incoming), End call (active/outgoing) |
| `0x9E` | Phone long press (>2s): Redial (idle), Reject (incoming), Private mode (active call) |
| `0x3F` | Phone double press (within 1s): Search devices (disconnected) or Disconnect BT phone (connected idle) |
| `0x60` | PTT / Voice Dial (BT voice dial, Siri in CarPlay, Google Voice in Android Auto) |
| `0x6B` | Source Mode cycle: `FM → AM → (CD) → SD → USB/iPod → AUX → BT Audio → FM` |

---

## 3. MQB BAP Commands (AP → VIP, Group `143`, Event `36`)

Sheet `18 BAP` documents sub-IDs **`123` through `183`** (61 distinct MQB BAP control messages):

| Sub-IDs | Feature Group & Commands |
|---|---|
| `123` | `AMBIENT_LIGHTING_ROOF` (`0..100`) |
| `124–125`, `168–169`, `175–176` | Climate: `AUTO_AIR_CIRCULATION`, `PURE_AIR`, `CLIMATE_SYNC`, `REAR_TEMPERATURE`, `CLIMATE_CLIMATRONIC` (`0=ON, 1=OFF`), `REAR_LOCK` |
| `126–128`, `179–182` | Doors & Personalization: `EASY_OPEN`, `COMFORT_OPEN` (`0=Off, 1=Driver, 2=All`), `RAIN_CLOSING`, `AUTOMATIC_BOOT_COVER`, `DOORLOCKING_ACTIVE_USER`, `DRIVER_MANAGEMENT` (`multiDriver`, `keyAssign`), `USER_PROFILE_ACTION` |
| `129`, `183` | Driving Profile (FPA / Charisma): `DRIVE_PROFILE_CONFIG` (array), `RESET_FPA` |
| `130–148`, `161–162`, `170–171`, `177–178` | Driver Assistance: `AUTOMATIC_DISTANCE` (`0..4`), `LAST_DISTANCE`, `DRIVING_PROGRAM` (`0=Comfort..3=Eco`), `FRONT_ASSIST` (AWV), `PREWARNING`, `PREWARNING_SETUP` (`0..3`), `LOW_DISTANCE_WARNING`, `SIDE_ASSIST` (SWA), `SIDE_ASSIST_BRIGHTNESS` (`0..4`), `BLINDSPORT_WARNING_SOUND`, `LANE_ASSIST`, `MIDDLE_GUIDANCE`, `WARNING_STRENGTH` (`0..2`), `PRECRASH_SYSTEM`, `BELT_PRETENSIONER` (L,R), `FATIGUE_DETECTION` (MKE), `PED_ASSIST_*` (`146..148`), `CITY_EMERGENCY_BRAKE`, `BLIND_SPOT_DETECTION`, `AUTO_ACTIVATION`, `VIBRATION`, `MANEUVER_ASSIST_CONFIG`, `MANEUVER_ASSIST` |
| `149–159` | Exterior Lighting: `DYNAMIC_LIGHT_ASSIST` (MDF), `LIGHT_ASSIST`, `ADVANCED_FRONT_LIGHTNING` (AFS), `LIGHT_SENSITIVITY` (`0..2`), `AUTO_MATIC_LIGHT`, `DAY_TIME_RUNING_LIGHT`, `MOTORWAY_BLINKING`, `TOURIST_LIGHT` (`0=Right, 1=Left`), `HEADLIGH_RANGE` (`0..6`), `COMING_HOME` (`0..30s`), `LEAVING_HOME` (`0..30s`) |
| `160`, `163`, `164–167` | `USER_LIST` (`160`), `SEAT_MEMORY` (`163`), Resets: `RESET_DRIVING_ASSISTANCE` (`164`), `RESET_AMBIANCE_LIGHT` (`165`), `RESET_SEATS` (`166`), `RESET_PERSONALIZATION` (`167`) |
| `172–174` | Start/Stop Reasons: `STOP_VETO_REASON`, `RESTART_REASON`, `RESTART_VETO_REASON` |

---

## 4. VIP-Internal C Module APIs Revealed by Integration Tests

- **Tuner (`tuner_controller.c` / `ipcl_tuner_rcv_callback`)**: `tc_message_processor()`, `tc_change_band()`, `tc_change_bank()` (`FM1..3=0x0A..0x0C`, `AM1..3=0x0D..0x0F`), `tc_set_preset()` (`1..12`), `tc_recall_preset_bank()`, `tc_init_ast_start()`, `tc_scan_start()`, `tc_set_freq()`, `tc_delete_preset()`, `tc_delete_all_preset()`, `tc_autostore_start()`, `tc_send_preset_list()`, `tc_seek_main()`, `tc_seek_start()`, `tc_continue_seek_start()`, `tc_stationlist_confirm()`, `tc_active_tuner()`, `tc_send_engineer_info()`, `tc_send_etm_data()`, `tc_browse_message_handler()`.
- **Audio VIP (`audio.driver.dsp.tef663x`)**: `DSP_Set_Source_Connect()`, `DSP_Set_Mute_Unmute()`, `DSP_Set_Volume()`, `DSP_Set_Source_Level()` (`AUX`, `BT_AUDIO`, `IPOD`), `DSP_Set_Balance()`, `DSP_Set_Fader()`, `DSP_Set_Bass()`, `DSP_Set_Middle()`, `DSP_Set_Treble()`, `DSP_Set_Mic_Mute()`, `DSP_Set_System_Tone()` (`0=Click`, `1=Beep`).
- **Power VIP (`power_mgr.c`, `power_mode.c`, `power_volt_mgr.c`)**: `task_power`, `power_event_handle()`, `power_message_handle()`, `power_mode_state_handle()`, `power_mode_state_shutdown()`, `power_voltage_emergency_shutdown()`, `power_emergency_shutdown_peripheral()`, `power_send_msg_to_host()` (LVI frame `01 01 02` via `IPCL_MsgTransmit`), `power_phone_time_mgr()` (`PWR_TELEPHONE_TIMER = TIME_2_HOUR`), `power_dataflash_updata()`, `power_timer_mgr()`, `power_check_acc_ign_state()`, `power_transport_state_mgr()`, `power_dtc_handle()` (`<8.5V` / `>16.5V` MQB), `host_run_state_handle()`, plus all 11 state-transition handlers (`standby`, `full_run`, `sleep`, `abnormal_run`, `tempon`, `offuser`, `partialrun`, `transport`, `dev_active`, `one_minute`, `off`).
- **Network VIP (`vnim_*`)**: `vnim_can_check_sleep()`, `network_emergency_shut_down()`, `vnim_KL_S_inspect()`, `vnim_ignition_inspect()`, `vnim_dimming_inspect()`, `vnim_lightsensor_inspect()`, `vnim_swc_key_inspect()`, `vnim_vehicle_speed_inspect()`, `vnim_vehicle_type_inspect()`, `vnim_acc_inspect()`, `vnim_day_night_mode_inspect()`, `vnim_nm_limphome_inspect()`, `vnim_dimming_error_inspect()`, `vnim_vehicle_transport_mode_inspect()`, `vnim_KL50_inspect()`, `vnim_cluster_connect_indicate()`, `vnim_diag_std_ff()` (time/date), `vnim_audio_raduce_flag_inspect()`, `vnim_engine_speed_inspect()`, `vnim_audio_reduce_volume_command()`, `vnim_pdc_module_state()`.
- **IPCL Host↔VIP Direct Channels**: `IPCL_PWRAGENT_TO_VRM` (`14/1`), `IPCL_NET_IN_PWRAGENT` (`6/9`), `IPCL_SERVICE_HOST2VIP` (`9/2`), `IPCL_PWR_AGENT_TO_VIP_HMI` (`8/4`), `POWER_PA2PM_*` (`1/1..4`).
