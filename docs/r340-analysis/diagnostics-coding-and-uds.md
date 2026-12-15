# Diagnostics, UDS/KWP2000 DIDs & Adaptation Coding (`fdiag` + Car BAP)

This reconstruction uses these sources.
- `UTReport_DIAGNETWORK.html` (`286 / 286` PASS, `97%` statement / `94%` branch coverage on `ai-network-diagnostics-stdplus.vip/diagnostic_MQB/Appl/fdiag.c`, exposing all **162 `fdiag_*` handler functions**)
- `2016_MIB2-G_STD_PLUS_6.5inch_FTP_Car.xls` (exact `0B3C`, `0B3D`, and `0B5B` adaptation channel semantics and `Dia_Anp_*` IDs)
- `2016_MIBG2_STDPLUS_6.5_INCH_RELEASE_NOTES_7.4.8.2(ROW_5515).xlsx` (DEH `V1.3.0` PQ / `V2.3.3` MQB, KWP2000 `V3.00`, UDS `V2.1.10`, EOL `V5.9`)

Complements [../coding.md](../coding.md) and [../cluster-integration.md](../cluster-integration.md).

---

## 1. Core `fdiag.c` Lifecycle, Security & Memory Access Functions

| Function | Purpose |
|---|---|
| `fdiag_KSColdinit`, `fdiag_KSWarminit`, `fdiag_KSWakeup` | Diagnostic stack cold/warm/wakeup initialization |
| `fdiag_diag_entry_check`, `fdiag_diag_exit_check` | Preconditions for entering/exiting diagnostic session |
| `Prod_Spec_Mode10_02_Handler` | UDS Service `0x10 0x02` (Programming Session) entry handler |
| `fdiag_get_seed`, `fdiag_seedtokey`, `fdiag_verify_key` | UDS Service `0x27` Security Access seed/key challenge |
| `dg_app_validate_mode_23_DMR_address_range` | UDS Service `0x23` (`ReadMemoryByAddress` / DMR) address validation |
| `fdiag_dfa_read`, `fdiag_dataflash_read`, `fdiag_app_Save_Reserve_ID_Table` | DataFlash NVM read & reserve table persistence |
| `ApplDiagReadDataByCommonIdPosthandler`, `ApplDiagWriteDataByCommonIdPosthandler`, `ApplDiagWriteDataByLocalIdentifierPosthandler` | Post-handlers for UDS `0x22` / `0x2E` and KWP2000 local ID writes |
| `fdiag_app_Write_Coding_0600_from_eol` | EOL factory coding write bypass into DID `0x0600` |

---

## 2. Complete UDS DID Directory (All Read & Write Handlers from `fdiag.c`)

### Identification, Hardware/Software & Flash Programming DIDs (`0xF1xx`, `0x04xx`, `0x2A30`)

| DID | Access | Handler Function (`fdiag_app_*`) | Description |
|---|---|---|---|
| `0xF15B` | R / Update | `Read_Fingerprint_And_Programming_Date_Of_Logical_Software_Blocks_F15B` / `Update_SW_FingerPrint_F15B` | Logical block fingerprint & programming date |
| `0xF17B` | R | `Read_VW_Coding_Date_F17B` | VW Coding Date |
| `0xF17C` | R | `Read_VW_FAZIT_Identification_String_F17C` | VW FAZIT Identification String |
| `0xF17F` | R | `Read_VW_Supplier_Number_F17F` | VW Supplier Number |
| `0xF182` | R | `Read_VW_Application_Data_Id_F182` | VW Application Data ID |
| `0xF186` | R | `Read_Active_Diagnostic_Session_F186` | Active Diagnostic Session |
| `0xF187` | R | `Read_VW_SparePart_Number_F187` | VW Spare Part Number (e.g. `6RD035187B`) |
| `0xF189` | R | `Read_VW_Application_Software_Version_Num_F189` | Customer SW Version (e.g. `5515`) |
| `0xF18C` | R / W | `Read_VW_ECU_SN_F18C` / `Write_VW_ECU_SN_F18C` | VW ECU Serial Number |
| `0xF191` | R | `Read_VW_ECU_Hardware_Num_F191` | VW ECU Hardware Part Number |
| `0xF197` | R | `Read_VW_System_Name_Or_Engine_Type_F197` | VW System Name |
| `0xF198` | R / W | `Read_Tester_Serial_Number_F198` / `Write_Repair_Shop_Code_Or_Tester_Serial_Number_F198` | Repair Shop Code / Tester SN |
| `0xF199` | R / W | `Read_Programming_Date_F199` / `Write_Programming_Date_F199` | Programming Date |
| `0xF19A` | R | `Read_VW_Calibration_RepairShop_Code_Or_SN_F19A` | Calibration Repair Shop Code |
| `0xF19B` | R | `Read_VW_Calibration_Date_F19B` | Calibration Date |
| `0xF19E` | R | `Read_ASAM_ODX_File_ID_F19E` | ASAM / ODX File Identifier |
| `0xF1A0` | R / W | `Read_VW_DataSet_Number_Or_ECU_Data_F1A0` / `Write_*` | Dataset Number |
| `0xF1A1` | R / W | `Read_VW_DataSet_Version_Num_F1A1` / `Write_*` | Dataset Version Number |
| `0xF1A2` | R | `Read_ASAM_ODX_File_Version_F1A2` | ASAM / ODX File Version |
| `0xF1A3` | R | `Read_VW_ECU_Hardware_Version_Num_F1A3` | Customer HW Version (e.g. `555`) |
| `0xF1A4` | R / W | `Read_Vehicle_Equipment_Code_Or_Tester_SN_F1A4` / `Write_*` | Vehicle Equipment Code / PR Number |
| `0xF1A5` | R | `Read_VW_Coding_RepairShop_Code_Or_SN_F1A5` | Coding Repair Shop Code |
| `0xF1A8` | R | `Read_VW_Data_Set_RepairShop_Code_OR_SN_F1A8` | Dataset Repair Shop Code |
| `0xF1A9` | R | `Read_VW_Dataset_Program_Date_F1A9` | Dataset Program Date |
| `0xF1AA` | R | `Read_VW_Workshop_System_Name_F1AA` | Workshop System Name |
| `0xF1AB` | R | `Read_VW_App_Software_Module_Identification_F1AB` | App SW Module Identification |
| `0xF1AE` | R | `Read_Number_Of_Logins_F1AE` | Number of Logins |
| `0xF1AF` | R | `Read_AUTOSAR_Std_Application_SW__ID_F1AF` | AUTOSAR Std Application SW ID |
| `0xF1DF` | R / W | `Read_ECU_Programming_Information_F1DF` / `Write_*` | ECU Programming Information |
| `0xF1E0` | R | `Read_ECU_Data_Programming_Information_F1E0` | ECU Data Programming Information |
| `0x0407` | R | `Read_VW_App_Counter_Of_Programming_Attempts_0407` | App Programming Attempt Counter |
| `0x0409` | R | `Read_VW_DataCounter_Of_Programming_Attempts_0409` | Data Programming Attempt Counter |
| `0x040A` | R | `Read_VW_App_Counter_Of_Successful_Programming_Attempts_040A` | Successful App Programming Counter |
| `0x040F` | R | `Read_Logical_Software_Block_Lock_Value_040F` | Logical SW Block Lock Value |
| `0x2A30` | R | `Read_Subsystem_ID_2A30` | Subsystem Identification |

### Live Measurement Values (`0x01xx`, `0x02xx`, `0x0401`, `0x10xx`, `0x18xx`, `0x242C`, `0x2B16`, `0xF40C`)

| DID | Description | DID | Description |
|---|---|---|---|
| `0x0100` | Status Actuator Test | `0x181B` | Bluetooth MAC Address |
| `0x0102` | Status of Routine | `0x181E` | Status Control Panel (Faceplate Keys) |
| `0x0103` | Invalid Key Counter | `0x182A` | Status SD Card Reader |
| `0x0283` | Status Klemme S (`KL_S`) | `0x182C` | Status AM/FM/IBOC Antenna |
| `0x0284` | Status Klemme 50 (`KL_50`) | `0x1837` | Display Status |
| `0x0286` | Voltage Supply `KL30` | `0x183A` | Status AM/FM/IBOC Tuner 1A/1B |
| `0x0288` | Status Klemme 15 (`KL_15`) | `0x1844` | BAP Function ID Status |
| `0x028A` | Status Klemme X (`KL_X`) | `0x1845` | Video State |
| `0x02B3` | Response On Event | `0x1848` | Bluetooth Device Status |
| `0x02BD` | Standard Ambient Conditions | `0x1849` | Coupled Bluetooth Device |
| `0x02C1` | Dimming `KL58XS` | `0x184A` | Connected Bluetooth Device |
| `0x02C2` | Dimming `KL58XD` | `0x1851`–`0x1855` | Last 5 Coupled BT Telephones (1st..5th) |
| `0x0401` | Software Reset Counter | `0x1856`–`0x185A` | Connected BT Devices 1..5 |
| `0x1000` | Last System Running Time | `0x1860` | State Network Diagnosis |
| `0x1001` | Last System Starting Time | `0x1863` | Internal Temperature Sensor 2 |
| `0x1009` | Status Touchscreen | `0x1866` | Internal Temperature Sensor 5 |
| `0x1017` | Status Byte Coding | `0x242C` | Status Loudspeaker |
| `0x180B` | Operating Time Counter | `0x2B16` | Vehicle Speed |
| `0x180C` | Actual System Running Time | `0xF40C` | Engine RPM |
| `0x180D` / `0x180E` | Last / Current Wakeup Reason | `0x1810` | Speed Dependent Volume Adjustment (GALA) |
| `0x181A` | Status Bluetooth | | |

### Long Coding & All 23 Read/Write Adaptation Channels (`fdiag_app_{Read,Write}_Adp_*`)

| DID | Handler Suffix | Meaning / Function |
|---|---|---|
| `0x0600` | `VW_Coding_Value_0600` | Main VW Long Coding bytes (also writable via EOL) |
| `0x04FC` | `Adp_P_Mode_Para_Deact_04FC` | Production mode deactivation |
| `0x04FE` | `Adp_P_Mode_Para_04FE` | Production mode parameters |
| `0x050B` | `Adp_P_Hmi_Disp_050B` | HMI display parameter |
| `0x050C` | `Adp_P_Damping_Disp_050C` | Display dimming damping parameter |
| `0x050E` | `Adp_Radio_Level_Offset_050E` | Radio audio level offset |
| `0x0902` | `Adp_Activation_Of_Development_Messages_0902` | Development CAN messages activation |
| `0x0909` / `0x090B` | `Adp_Info_Call_Num_Roaming_0909` / `Info_Call_Num_090B` | Info call number (roaming / home) |
| `0x090A` / `0x090C` | `Adp_Serv_Call_Num_Roaming_090A` / `Serv_Call_Num_090C` | Service call number (roaming / home) |
| `0x0929` | `Adp_Bt_Phonebook_Access_Profile_0929` | BT PBAP priority / profile |
| `0x0B12` | `Adp_Calc_Of_Summer_Time_0B12` | Automatic DST / summer time calculation |
| `0x0B20` | `Adp_Ac_Diag_Loudspk_0B20` | Acoustic loudspeaker diagnostic mode |
| `0x0B2C` | `Adp_Test_Tone_Freq_0B2C` | Diagnostic test tone frequency |
| `0x0B2E` | `Adp_Comp_Updt_Conf_Key_0B2E` | Software Update Confirmation Key (SVM / `0x0B2E` XOR key!) |
| `0x0B33` | `Adp_Bt_On_Off_0B33` | Bluetooth On/Off adaptation |
| `0x0B37` | `Adp_Bt_Sniff_Mode_On_Off_0B37` | Bluetooth Sniff Mode On/Off |
| `0x0B3C` | `Adp_Car_Func_OP_0B3C` | **Car Function Adaptations Gen2** (menu visibility, speed threshold, standstill lock) |
| `0x0B3D` | `Adp_Car_Function_List_Bap_0B3D` | **Car Function List BAP Gen2** (FSG availability flags) |
| `0x0B44` | `Adp_Dimming_Ambient_Illu_Central_Cntrl_Unit_0B44` | Ambient illumination dimming curve |
| `0x0B47` | `Adp_Dimming_Illu_For_Intn_And_Extn_Disp_0B47` | Internal/external display illumination dimming |
| `0x0B48` | `Adp_Start_Screen_Sticker_0B48` | Boot splash screen / start-screen variant |
| `0x0B5B` | `Adp_Car_Function_List_Can_0B5B` | **Car Function List CAN Gen2** |
| `0x1021` | `Adp_Bap_Debug_Mode_Release_1021` | BAP Debug Mode release |
| `0x243F` | `Adp_Dev_Mode_243F` | **Developer Mode / Engineering Test Mode (ETM) enable** |

---

## 3. MQB Car Menu Adaptation Details (`0B3C` & `0B3D` from `FTP_Car.xls`)

### `0x0B3C` (`Car_Function_Adaptations_Gen2`) Per-Menu Bit Layout
Each Car submenu entry has a bitfield controlling visibility and driving-safety lockouts (tested with `Gateway_71` `ESP_v_Signal` and default `10 km/h` coding speed threshold):
- **Bit 0 (`menu_display_<feature>`)**: Show/hide menu entry in `CAR_SETUP_MAIN` / `CAR_FACTORY_SETTINGS`.
- **Bit 2 (`menu_display_<feature>_over_threshold_high`)**: When `not_activated`, operating the submenu above the speed threshold (e.g. `10 km/h`) closes sliders and shows the speed-limit popup.
- **Bit 3 (`menu_display_<feature>_standstill`)**: When `activated`, requires vehicle standstill (`ESP_v_Signal == 0`); if `> 0`, shows the standstill popup.
- **Bit 4**: Global submenu activation gate tested across all Car menu items.
- Confirmed `0B3C` menu groups in `FTP_Car.xls`: `ACC`, `AWV` (Front Assist), `Lane_Departure_Warning`, `SWA` (Side Assist), `weariness_recognition` (Fatigue Detection), `Start_Stop_reasons`, `Pedestrian_Assist`, `FPA` (Driving Profile), `BoardCompu`, `Personalization` (also gated by CAN `0x16a9540a` bit 3 = `1`).

### `0x0B3D` (`Car_Function_List_BAP_Gen2`) FSG Availability Mapping

| FSG ID | Function Group | VW ODX Adaptation ID | Controlled HMI Submenus |
|---|---|---|---|
| `0x05` | ACC | — | Driving Assistants → Adaptive Cruise Control |
| `0x09` | Exterior Light | — | Driving Assistants → Light Assistance + Coming/Leaving Home |
| `0x10` | Driver Seat | — | Seats → Seat Memory |
| `0x13` | Door Locking (referenced in tests) | — | Central Locking (`P0x0E` Doors `0` vs `4`) & Personalization (`P0x28` `installation2` bit 2 = Key detection, bit 3 = Active components, bit 4 = Key assign) |
| `0x19` | LDW / HCA (Lane Departure Warning) | `Dia_Anp_5058` | Driving Assistants → Lane Assist |
| `0x1A` | SWA (Lane Change Assistant) | `Dia_Anp_5070` | Driving Assistants → Side Assist & Blind Spot Detection |
| `0x1B` | AWV (Reduced Braking Distance Asst.) | `Dia_Anp_5082` | Driving Assistants → Front Assist & City Emergency Brake |
| `0x1F` | Reversible Seat Belt Tightener | `Dia_Anp_5120` | Seats → Automatic belt pre-tensioner & Pre Crash System |
| `0x22` | Weariness Recognition | `Dia_Anp_5156` | Driving Assistants → Fatigue Detection |
| `0x27` | Start/Stop Reasons | `Dia_Anp_5194` | Car Status → Start-Stop Reasons |
| `0x2D` | External BAP Amplifier | `Dia_Anp_5208` | External BAP Amplifier sound controls |
| `0x3A` | Pedestrian Assist | `Dia_Anp_5239` | Driving Assistants → Pedestrian Assist |
