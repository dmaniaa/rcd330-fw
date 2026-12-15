# HOST (i.MX6 Linux AP) Source Architecture & Symbol Catalog

This reconstruction uses these sources.
- `STD+6.5INCH_SourceCode_FileList_7.4.8.2.xlsx` (`1,867` HOST source files across 20 subsystems)
- Coverity `FileMatrix_HOST.csv` (`1,881` files, **`660,047` LOC**, `630` outstanding defects)
- Coverity `FunctionMatrci_HOST.csv` (`16,013` unique `(symbol, file)` pairs, including **`10,760`** in `ai-hmi-igdt-stdplus`)
- QAC `QAC_HOST_C.csv` (`4,590` C functions across `168` files in 18 C services)
- `Warnings_HOST.txt` (`339` GCC 4.6.2 warnings)

Full searchable catalogs:
- [catalogs/host_source_files.tsv](catalogs/host_source_files.tsv) (`1,881` files)
- [catalogs/host_functions_hmi.tsv](catalogs/host_functions_hmi.tsv) (`10,760` HMI functions)
- [catalogs/host_functions_services.tsv](catalogs/host_functions_services.tsv) (`7,202` service functions across QAC + Coverity)

Because **`3,434 / 3,443` files in `SW5515` are byte-identical to `5624_vw`** (and `opt/hmi` is 99.92% identical), this source architecture applies directly to `5624_vw` and `src/hmi/`.

---

## 1. Visteon RTC HOST Repositories (`ai-*-stdplus`)

| Repository | Deployed Binary / Library | Files (FileList / QAC / Coverity) | Functions (Cataloged) | Role |
|---|---|---:|---:|---|
| `ai-hmi-igdt-stdplus/` | `opt/hmi` | 923 (FileList) / 959 (Cov) | **10,760** (Cov) | Main Qt4+IGDT HMI (`src/`, `service/`, `3rdparty/`) |
| `ai-infrastructure-sysupdate-stdplus/` | `opt/sysupdate` | 252 (FileList) / 356 (Cov) | **2,213** (Cov+QAC) | Firmware update UI (shares IGDT renderer) & updater |
| `ai-bt-stdplus/` | `opt/bt` | 119 (FileList) / 32 (QAC+Cov) | **1,673** (QAC+Cov) | Bluetooth HFP/A2DP/AVRCP/PBAP/MAP + SQLite PIM DB + `bt_upgrade` |
| `ai-media-stdplus/` | `opt/media` | 142 (FileList) / 22 (QAC) | **1,332** (QAC) | USB/SD/iPod media playback & AllGo/iAP2 integration |
| `ai-audio-stdplus/` | `opt/audio_proc` | 56 (FileList) / 24 (QAC) | **612** (QAC) | Audio routing, volume, GALA, EQ, source arbitration (`core/`, `app/`) |
| `ai-exlap-stdplus/` | `opt/exlap` | — / 6 (QAC) | **232** (QAC) | VW EXLAP telemetry server (MQB / GP RoW) |
| `ai-network-diagnostic-stdplus/` | `opt/diag` | 19 (FileList) / 6 (QAC) | **168** (QAC) | Host-side diagnostic proxy & coding/adaptation handler |
| `ai-screenshot-stdplus/` | screenshot utility | 34 (FileList) / 35 (Cov) | **140** (Cov) | Framebuffer screenshot capture daemon (VMF `193`/`194`) |
| `ai-power_agent-stdplus/` | `opt/pwr_agent` | 39 (FileList) / 9 (QAC) | **129** (QAC) | Master process supervisor, power state & health monitor (`pwr_code/`, `pa_test/`) |
| `ai-infrastructure-osal-stdplus/` | `libOSAL.so` | 15 (FileList) / 14 (QAC+Cov) | **111** (QAC+Cov) | OS Abstraction Layer (threads, queues, timers, mutexes) |
| `ai-androidauto-stdplus/` | `opt/AndroidAuto/bin/AAP_Application` | — / 8 (QAC) | **104** (QAC) | Android Auto dispatcher (`AAA_Dispatcher.c`) & HMI/audio bridge |
| `ai-infrastructure-hal-stdplus/` | `libHAL.so` / `hal_init` | 10 (FileList) / 6 (QAC) | **100** (QAC) | Hardware Abstraction Layer (GPIO, I2C, backlight, etc.) |
| `ai-infrastructure-pss-stdplus/` | `opt/pss` | 15 (FileList) / 8 (QAC) | **100** (QAC) | Persistent Storage System (`/pss1`, `/pss2`) |
| `ai-connection_manager-stdplus/` | `opt/connect_mgr` | 2 (FileList) / 3 (QAC) | **82** (QAC) | USB hotplug, iOS role-switch, AOAP (AA/CarLife), MirrorLink NCM |
| `ai-carplay-stdplus/` | `CarPlay_App` | 5 (FileList) / 5 (QAC) | **69** (QAC) | CarPlay state machine, VMF bridge, audio/screen arbitration |
| `ai-infrastructure-vgw-stdplus/` | `opt/vgw` | 35 (FileList) / 16 (QAC) | **68** (QAC) | VIP Gateway (UART/SPI IPCL ↔ VMF bridge, `src/`, `protected/`) |
| `ai-network-eol-stdplusSTDPlus/` | `opt/diag_eol` | 12 (FileList) / 5 (QAC) | **39** (QAC) | End-of-Line factory test service |
| `ai-rvc-stdplus/` | `opt/camera` | 3 (FileList) / 1 (QAC) | **12** (QAC) | Early-boot Rear View Camera (`camera.c`) |
| `ai-sdk-stdplus/` | shared headers | 79 (FileList) / 48 (Cov) | — | Public IPC/VMF headers (`infrastructure/`, `hmi/`, `audio/`, `power_agent/`, `bt/`, `diag/`, `media/`, `network/`, `carplay/`, `connect_mgr/`) |

---

## 2. Complete `ai-hmi-igdt-stdplus` (`opt/hmi`) Directory Architecture

Coverity scanned **959 files** inside `ai-hmi-igdt-stdplus/` containing **`10,760` unique mangled functions** — giving us the exact original Visteon folder structure, filenames, and per-module LOC for `src/hmi/` recreation:

### Top-Level Layout
```text
ai-hmi-igdt-stdplus/
├── 3rdparty/include/allgo/            (6 files, 2,270 LOC — AllGo MirrorLink/Media SDK headers)
├── service/
│   ├── config/config.h                (19 LOC)
│   ├── utility/                       (vbaseproxy.{h,cpp}, vsubsystem.{h,cpp}, vthread.{h,cpp},
│   │                                   vtimer.{h,cpp}, vtimeelapse.{h,cpp}, match.h,
│   │                                   singleton.h, safe_check.h, safe_delete.h, countof.h)
│   └── vmf/                           (VmfBase.{h,cpp}, VmfThread.{h,cpp})
└── src/
    ├── main.cpp                       (150 LOC)
    ├── camera_detect/                 (vcameratask.{h,cpp}, i2c.h, i2c-dev.h, mxcfb.h)
    ├── control_logic/                 (vcontroltask.{h,cpp} [3,966 LOC], base/, input/, mode/, subsystem/)
    ├── debug_interface/               (hmi_debug.{h,cpp})
    ├── device_detect/                 (vdevicetask.{h,cpp})
    ├── display/                       (vdisplaytask.{h,cpp} [1,823 LOC], base/, cache/, controls/,
    │                                   engine/, gui/, igdt/, mouse/, multitouch/, page/, public/)
    └── mlc_cb_ctrl/                   (vmlcmaincbtask.{h,cpp} [3,031 LOC], vmlcaudiocbtask.{h,cpp},
                                        vmlcdisplaycbtask.{h,cpp}, vmlcaudioplaytask.{h,cpp})
```

### Detailed Subdirectory Breakdown (Sorted by LOC)

| Path inside `ai-hmi-igdt-stdplus/` | Files | LOC | Functions | Notes |
|---|---:|---:|---:|---|
| `src/display/igdt/autogen/` | 6 | 170,910 | — | Generated IGDT scene-graph / resource / string tables |
| `src/display/page/car/` | 49 | 37,447 | (in `page`: 6,029) | Car menu, Driving Assistants, Personalization, FPA, OPS/RVC, MFA |
| `src/display/page/popup/` | 172 | 25,462 | 〃 | All system, SAFE, climate, BAP, AppConnect, phone, and warning popups |
| `src/display/controls/controlparts/` | 104 | 25,067 | (in `controls`: 1,163) | Composite UI widgets (sliders, lists, buttons, scrollbars, rotary cursors) |
| `src/display/page/phone/` | 26 | 20,289 | (in `page`) | BT Phone dialer, contacts, call history, SMS, active/held calls |
| `src/display/page/system_setup/` | 58 | 18,634 | 〃 | Setup menus (Screen, Language, Units, Factory Reset, System Info) |
| `src/display/page/etm/` | 78 | 16,703 | 〃 | Engineering Test Mode & Service Test Mode screens |
| `src/display/page/media/` | 12 | 14,669 | 〃 | USB / SD / iPod / BT-Audio player & file browser |
| `src/display/page/climate/` | 16 | 13,876 | 〃 | 2/3-zone Climatronic, Seat Heater/Ventilation, ParkHeater timers |
| `src/control_logic/subsystem/bap/` | 3 | 11,132 | (in `subsystem`: 2,258) | `VBapProxy` — largest subsystem proxy in `opt/hmi` |
| `src/control_logic/subsystem/bt/` | 2 | 10,156 | 〃 | `VBtProxy` — BT phone/audio/PIM VMF client |
| `src/display/page/tuner/` | 18 | 7,038 | (in `page`) | FM/AM tuner, presets, station list, scan, RDS |
| `src/display/page/base/` | 17 | 6,989 | 〃 | Base page classes & navigation frame |
| `src/control_logic/subsystem/power/` | 3 | 6,252 | (in `subsystem`) | `VPowerProxy` — power modes, standby clock, wake states |
| `src/display/page/phone_setup/` | 14 | 5,776 | (in `page`) | BT pairing, device management, ringtone, user profile settings |
| `src/display/page/keypad/` | 10 | 5,742 | 〃 | On-screen speller (`QWERTY` / `ABC` / Pinyin / handwriting) |
| `src/display/page/mirrorlink/` | 10 | 5,605 | 〃 | MirrorLink app list & framebuffer container |
| `src/display/igdt/extend/` | 17 | 5,378 | (in `igdt`: 132) | IGDT wrapper & platform extensions |
| `src/display/page/appconnect/` | 24 | 4,681 | (in `page`) | App-Connect desktop, device selection, first-run & data-transfer popups |
| `src/display/page/sound/` | 12 | 4,628 | 〃 | Sound settings (EQ, Balance/Fader, GALA, Max-on volume, Beep) |
| `src/display/page/service/` | 14 | 4,599 | 〃 | Service / SW update / version screens |
| `src/display/engine/` | 17 | 4,282 | 123 | Display scene manager & page transition engine |
| `src/control_logic/subsystem/display/` | 2 | 4,268 | (in `subsystem`) | `VDisplayProxy` — screen brightness, display-off timer, proximity |
| `src/display/page/system_time_calendar/` | 8 | 4,100 | (in `page`) | Clock, date, summer-time, GPS/CAN time settings |
| `src/control_logic/subsystem/media/` | 3 | 3,997 | (in `subsystem`) | `VMediaProxy` |
| `src/control_logic/vcontroltask.cpp` | 1 | 3,966 | 164 | Central HMI state controller & event router |
| `src/control_logic/subsystem/audio/` | 2 | 3,479 | (in `subsystem`) | `VAudioProxy` |
| `src/mlc_cb_ctrl/` | 8 | 4,375 | 118 | MirrorLink Client callbacks (`main`, `audio`, `display`, `audioplay`) |
| `src/display/controls/controlbase/` | 49 | 2,932 | (in `controls`) | Core IGDT control base classes |
| `src/control_logic/subsystem/diag/` | 2 | 2,906 | (in `subsystem`) | `VDiagProxy` |
| `src/control_logic/subsystem/androidauto/` | 3 | 2,762 | 〃 | `VAndroidAutoProxy` |
| `src/control_logic/subsystem/appconnect/` | 5 | 2,479 | 〃 | `VAppConnectProxy` |
| `src/display/base/` | 5 | 2,332 | 185 | Display base types & geometry |
| `src/display/igdt/language/` | 1 | 2,241 | (in `igdt`) | Multi-language string decompression & lookup |
| `src/control_logic/subsystem/carplay/` | 2 | 2,221 | (in `subsystem`) | `VCarPlayProxy` |
| `src/display/igdt/core/` | 14 | 2,106 | (in `igdt`) | `hmi.gfx.manager.02`, `animation.core.02` |
| `src/control_logic/subsystem/pss/` | 2 | 1,997 | (in `subsystem`) | `VPssProxy` |
| `src/display/cache/` | 14 | 1,870 | 75 | Texture / glyph / sprite LRU cache |
| `src/display/vdisplaytask.cpp` | 1 | 1,823 | 103 | Display render thread & UI dispatch |
| `src/control_logic/base/` | 7 | 1,792 | 115 | `vctrlfilter.{h,cpp}` and control filter infrastructure |
| `src/control_logic/mode/*` | 46 | 5,642 | 114 | Event/notification filters per domain (`ipcl`, `audio`, `media`, `bt`, `power`, `display`, `amfm`, `camera`, `test`, `other`, `bap`, `video`, `mirrolink`) |
| `src/control_logic/subsystem/{mirrorlink,camera,carlife,amfm,video,service,system_time_calendar,keypad,test,exlap,navi}/` | 26 | 7,755 | (in `subsystem`) | Remaining `VBaseProxy` subsystem proxies |
| `src/control_logic/input/` | 6 | 1,120 | 55 | `VKeyDriver`, `VKnobDriver`, hardkey/rotary event filters |
| `src/display/multitouch/` & `mouse/` | 4 | 893 | 13+ | `VMultiTouch` (`tslib` on `/dev/event1`) & mouse/cursor handling |
| `src/display/page/{eol_test,carlife,carplay,diag,andrdoidauto}/` | 14 | 1,812 | (in `page`) | EOL test, CarLife, CarPlay, Diag, and Android Auto (`andrdoidauto` sic) container pages |

**Note on `opt/sysupdate`:** `ai-infrastructure-sysupdate-stdplus/` (`356` files in Coverity, `2,213` functions) embeds its own copy of `display/igdt/` (`igdt_wrapper.cpp`, `hmi.gfx.manager.02`, `animation.core.02`) so it can render the update progress UI standalone while `opt/hmi` is stopped.

---

## 3. Code Quality & Static Analysis Hotspots (Coverity, QAC, GCC)

### Coverity Summary (`FileMatrix_HOST.csv`)
- **Total scanned**: `1,881` files (`660,047` LOC), **`630` outstanding defects**.
- **Top defect hotspots**:
  1. `ai-hmi-igdt-stdplus/src/control_logic/base/vctrlfilter.h` — `66` defects in `93` LOC (macro/template header)
  2. `ai-bt-stdplus/bt_code/src/bt_function/bt_pim/db/SQLite3.cpp` — `30` defects (`1,024` LOC)
  3. `ai-bt-stdplus/bt_code/src/bt_function/bt_pim/db/db_wrapper.cpp` — `21` defects (`876` LOC)
  4. `ai-infrastructure-sysupdate-stdplus/sysupdate/src/display/igdt/extend/igdt_wrapper.cpp` — `21` defects (`1,209` LOC)
  5. `ai-hmi-igdt-stdplus/src/control_logic/base/vctrlfilter.cpp` — `16` defects (`462` LOC)
  6. `ai-hmi-igdt-stdplus/src/control_logic/vcontroltask.cpp` — `14` defects (`3,966` LOC)
  7. `ai-sdk-stdplus/bt/bt_code/include/public/bt_function_main.h` — `14` defects (`1,117` LOC)
  8. `ai-hmi-igdt-stdplus/src/control_logic/mode/ipcl/vipclnotifyfilter.cpp` — `13` defects (`1,669` LOC)

### QAC C Code Quality (`QACCodeQuality_HOST_C.html` / `QACWarnings_HOST_C.txt`)
- **4,590 C functions** across `168` files; **`4,991` warning lines** (`QACWarnings_HOST_C.txt`).
- Complexity Risk Factor formula: `0.4 × STCYC + 0.2 × STMIF + 0.4 × STPTH`:
  - `M_RF <= 1`: `4,295` functions (`93.57%`)
  - `M_RF > 1`: `295` functions (`6.43%`)
  - `M_RF >= 5` (high risk): `91` functions (`1.98%`)

### GCC 4.6.2 Compiler Warnings (`Warnings_HOST.txt`)
- **339 total warnings** across HOST builds.
- Top categories: `[-Woverflow]` (`89`, mostly in `display/igdt/autogen`), `[enabled by default]` (`62`), `[-Wreorder]` (`29`), `[-Wunused-variable]` (`27`), `[-Wunused-parameter]` (`24`), `[-Wpointer-sign]` (`16`), `[-Wsign-compare]` (`15`), `[-Wimplicit-function-declaration]` (`13`, including `camera.c:546,909`), `[-Wstrict-aliasing]` (`12`), `[-Wtype-limits]` (`9`).
- Notably, `Warnings_HOST.txt` confirms third-party SDK paths such as `ximage/include/ximage.h` (`CxImage` / `libximage.so.1`) and IGDT internal core paths (`display/igdt/core/hmi.gfx.manager.02/src`, `animation.core.02/src`).
