# MQB Car Page & Bidirectional BAP Emulation Design

**Date:** 2026-12-06  
**Scope:** End-to-end MQB Car page support (Driving Data, Vehicle Status, Climate/Heaters, Driving Profile/FPA, Personalization, and all interactive Car Settings submenus) via genuine RH850 CAN/BAP hardware inputs + new Qt6 GUI controls.

---

## 1. Goals & Non-Negotiable Principles

1. **Zero RH850 bypass / zero hot-wiring**: The i.MX6 Linux guest (`opt/vgw` + `opt/hmi`) never receives synthetic IPCL or VMF packets. Every Car screen value, warning, status, and setting enters the RH850 strictly through its real peripherals (`RSCAN0` CAN bus for BAP/vehicle frames, `RLIN30` EOL UART / UDS `0x773` for adaptations) and reaches Linux exclusively over the RH850's own `CSIH3`+`DMAC` SPI IPCL link. Custom RH850 `vipImage.bin` builds will see the exact same authentic MQB CAN bus.
2. **Keep it minimal and table-driven**: No extra daemons, no new socket bridges, and no 25 hand-coded ECU state machines. Extend the existing `VipBridgeMsg` socket with the missing CAN-TX direction (~25 lines in `f1l_periph.c` + `f1l_csih_dmac.c`), and implement one compact, data-driven MQB BAP FSG responder (`rcd330_mqb_bap.{c,h}`) backed by a generic `(lsg, fct) -> bytes` property store.
3. **Full MQB Car suite**: Make all MQB Car main views (Driving Data & Range, Vehicle Status / Warnings / Start-Stop / TPMS / Personalization, Climate / Aux Heater) and all Car Settings submenus (ESC, Tires, Driver Assistance, Parking & Maneuvering, Lights, Mirrors & Wipers, Opening & Closing, Seats, Instrument Cluster / MFA, Time & Date, Units, Service, Driving Profile / FPA, Personalization, Factory Reset) work interactively on `5532`, `8.5.9.9`, and `SW5515_MQB`.
4. **Zero PQ regression**: PQ (`5624_vw`, `5606_skoda`) behavior, CAN tables, and `VehicleTab` controls remain completely unchanged.

---

## 2. Root Cause of Empty MQB "Car" Page

Verified directly against `qemu/hw/misc/rcd330_vip.c`, `qemu/hw/rh850/f1l_periph.c`, `opt/hmi` (`VCarEntryMain`, `VCarSetupPage`, `VDiagProxy::0x1fd628`), and MQB `vipImage.bin` (`5532` & `8.5.9.9`):

1. **Incomplete `0x0B3D` / `0x0B3C` adaptations**:
   - `vip_bridge_push_mqb_bap_adp()` only sends EOL `0x03:0x55` (bytes `0..31` of `0x0B3D`) with `LSG 0x0A` (OPS) enabled and all other bytes `0xFC` (disabled). It never sends EOL `0x03:0x57` (bytes `32..63`, covering LSGs `0x22`, `0x26`, `0x27`, `0x2D`, `0x3A`).
   - `vip_bridge_push_mqb_carmenu_adp()` only sets byte `2` (`menu_display_pdc`) of `0x0B3C` (60 bytes). All other 25 Car menu feature bytes read by `VDiagProxy::0x1fd628` remain `0x00`, so `opt/hmi` hides Driving Data, Vehicle Status, Climate, and every Car Settings submenu, rendering `"---"` for Range.
2. **RH850 `RSCAN0` TX not completed or forwarded**:
   - `f1l_rscan_write()` does not handle writes to TX control registers `TMCp` (`0xFFD00250 + buf`), never updates `TMSTSp` (`0xFFD002D0 + buf`) / `TMTCSTS0` (`0xFFD00370`), never raises `INTRCAN0TRX` (EIINT ch 18, verified at `0x10248` in `5532` and `0x40248` in `8.5.9.9`), and never forwards outbound CAN frames over the bridge.
   - As a result, RH850's CAN TX buffer `0xA0` stalls after its first transmission and outbound BAP `Reset` / `GetAll` / `Get` / `SetGet` / `StartResult` requests never reach the simulated vehicle.
3. **RX FIFO depth (`16`) too small for multi-LSG BAP bursts**:
   - Handshaking 25 MQB BAP LSGs generates multi-frame CAN bursts that can overflow the current 16-entry `RH850_F1L_RSCAN_FIFO_DEPTH` ring buffer.
4. **No MQB BAP FSG responder beyond OPS (`0x0A`)**:
   - `LSG 0x0F` (MFA / Driving Data & Range) and the remaining 23 MQB Car/Climate/Setup/Status ASG LSGs never receive `BAP_Config`, `FunctionList`, `FSG_Setup`, `FSG_OperationState`, or `Status` replies.

---

## 3. Architecture & Data Flow

```
Qt6 GUI (MqbCarTab)
   │  TCP control cmds (CAR_RANGE, CAR_TRIP, CAR_WARN, CAR_SS, CAR_TPMS,
   │  CAR_SVC, CAR_CLIM, CAR_FPA, CAR_DRIVE, ...)
   ▼
qemu-system-arm: rcd330_vip.c ──▶ rcd330_mqb_bap.c (Virtual MQB Vehicle ECUs)
   │                                   ▲
   │  VIP_BRIDGE_CAN_RX (0x1733xx10)   │  VIP_BRIDGE_CAN_TX (0x1733xx00)
   │  VIP_BRIDGE_UART_RX (EOL 0B3C/3D) │
   ▼                                   │
qemu-system-rh850: f1l_csih_dmac.c ◄───┴── f1l_periph.c (RSCAN0 RX/TX + IRQ 15/18)
   │
   ▼  Stock or custom vipImage.bin (CAN → BAP → CarIf → IPCL)
   │
   ▼  CSIH3+DMAC SPI (VIP_BRIDGE_SPI_REQ/RESP)
qemu-system-arm: opt/vgw → opt/vmf → opt/hmi (VCarEntryMain / VCarSetupPage)
```

---

## 4. Component Design

### 4.1 RH850 `RSCAN0` TX & Bridge Extension (`qemu/`)

Files:
- `qemu/include/hw/misc/rcd330_vip_bridge.h`
- `qemu/include/hw/rh850/f1l_periph.h`
- `qemu/hw/rh850/f1l_periph.c`
- `qemu/hw/rh850/f1l_csih_dmac.c`
- `qemu/hw/rh850/f1l.c`

Changes:
1. **Bridge message type**: Add `VIP_BRIDGE_CAN_TX = 11` to `enum VipBridgeType` with the exact same 13-byte wire layout as `VIP_BRIDGE_CAN_RX`: `LE u32 can_id` (bits 28:0) + `u8 dlc` (`0..8`) + `u8 data[dlc]`.
2. **Enlarge `RSCAN0` RX FIFO**: Increase `RH850_F1L_RSCAN_FIFO_DEPTH` from `16` to `256` (updating `vmstate` cleanly).
3. **`RSCAN0` TX IRQ & callback**:
   - Define `RH850_F1L_RSCAN_TX_IRQ = 18` (`INTRCAN0TRX`, verified in both `5532` `0x10248` and `8.5.9.9` `0x40248`) and wire `rscan-tx` GPIO from `f1l_periph` to `intc` channel `18` in `f1l.c`.
   - Register a small TX callback (`rh850_f1l_rscan_set_tx_cb()`) wired by `f1l.c` to `f1l_csih_dmac`'s `bridge_send(VIP_BRIDGE_CAN_TX, ...)`.
4. **`RSCAN0` TX register handling in `f1l_rscan_write()`**:
   - Channel 0 TX buffers `p = 0..15` (firmware passes `param_1 = 0xA0 + p`):
     - `TMCp` byte at `0x0250 + p` (firmware writes `0xFFD001B0 + 0xA0 + p` |= `0x01` to trigger TX).
     - `TMSTSp` byte at `0x02D0 + p` (firmware reads `0xFFD00230 + 0xA0 + p` checking `& 0x18 == 0`, clears `& 0xF9` in ISR `0x42780`).
     - `TMTCSTS0` word at `0x0370` (bits `0..15` indicate completed TX buffers; read by `0x414b8`).
     - Message RAM at `0x1000 + p * 0x10`: `TMIDp` (`+0x00`), `TMPTRp` (`+0x04`, DLC in bits `31:28`), `TMDF0p` (`+0x08`), `TMDF1p` (`+0x0C`).
   - When guest writes `TMCp` with bit 0 (`TMTR`) set:
     - Extract `can_id = tmid & 0x1fffffffu`, `dlc = (tmptr >> 28) & 0x0fu` (clamped `<= 8`), and 8 data bytes from `tmdf0`/`tmdf1`.
     - Clear `TMCp` bit 0, set `TMSTSp` `TMTRF = 0b10` (`0x04`, TX complete), set bit `p` in `TMTCSTS0` (`0x0370`).
     - Emit `VIP_BRIDGE_CAN_TX` via the callback.
     - Pulse `rscan_tx_irq` (EIINT ch 18).
   - When guest writes `TMSTSp` clearing bits `2:1` (`TMTRF = 0`), clear bit `p` in `TMTCSTS0` (`0x0370`) so the ISR does not re-trigger on stale bits.

---

### 4.2 Table-Driven MQB BAP Virtual Car Engine (`qemu/hw/misc/rcd330_mqb_bap.{c,h}`)

Files:
- `qemu/include/hw/misc/rcd330_mqb_bap.h` (new)
- `qemu/hw/misc/rcd330_mqb_bap.c` (new, registered in `qemu/hw/misc/meson.build`)
- `qemu/hw/misc/rcd330_vip.c` (hooks `VIP_BRIDGE_CAN_TX`, boot/reset adaptations, 500 ms tick, and `CAR_*` commands)

#### A. MQB Diagnostic Adaptations (`0x0B3D`, `0x0B3C`, `0x0B5B`)
Pushed strictly via RH850's native `RLIN30` EOL queue (`vip_bridge_send_eol`):
- **`0x0B3D` (`Car_Function_List_Bap`, 64 bytes via EOL `0x03:0x55` [0..31] + `0x03:0x57` [32..63])**:
  - Value `0x01` (available, bus 0) for every supported MQB ASG LSG:
    `0x01, 0x02, 0x03, 0x05, 0x07, 0x08, 0x09, 0x0A (if OPS enabled), 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x17, 0x19, 0x1A, 0x1B, 0x1F, 0x22, 0x26, 0x27, 0x3A`.
  - Unused slots remain `0xFC` (bytes `0x00` and `0x1C` stay `0x00`; `0x2D` external amp stays `0xFC` unless coded so internal amplifier stays active).
- **`0x0B3C` (`Car_Func_OP`, 60 bytes via EOL `0x03:0x53`)**:
  - Set `0x07` (`bit0 = menu_display`, `bit1 = clamp_15_off`, `bit2 = over_threshold_high`, `bit3 = 0` no standstill lockout) on all 26 byte indices read by `VDiagProxy::0x1fd628`:
    `0x00..0x0F, 0x11, 0x13, 0x14, 0x17, 0x1C, 0x21, 0x23, 0x26, 0x27, 0x2F` (with byte `0x02` gated by `ops_enabled`).
- **`0x0B5B` (`Car_Function_List_Can`, 8 bytes via EOL `0x03:0x59`)**:
  - Keep MFL enabled (`0xF1` at byte 0) and enable any CAN-list Car bits required (e.g., Personalization / VIN / Kombi if checked).
- **Personalization CAN gate**: Include CAN `0x16A9540A` (bit 3 = `1`) in periodic MQB CAN keepalive if Personalization requires it (per `FTP_Car.xls`).

#### B. Generic BAP 2.x/3.x Framing & Segmentation Layer
- **CAN ID mapping**: Every ASG LSG `L` transmits requests on `0x1733<L>00` (`VIP_BRIDGE_CAN_TX`) and receives FSG responses on `0x1733<L>10` (`VIP_BRIDGE_CAN_RX`). (`LSG 0x0A` OPS continues to use its existing handlers, or unifies cleanly through the same dispatcher.)
- **BAP Header encoding**:
  - Single frame (`len <= 6`): `[ (op << 4) | (lsg >> 2), ((lsg & 3) << 6) | (fct & 0x3F), payload[0..len-1] ]`, padded to 8 bytes (DLC 8).
  - Segmented TX (`len > 6`):
    - Start frame: `[ 0x80 | (ch << 4) | ((total_len >> 8) & 0x0F), total_len & 0xFF, hdr0, hdr1, payload[0..3] ]` where `total_len = len + 2` (includes the 2-byte BAP opcode/LSG/FctID header).
    - Continuation frames (`seq = 0, 1, ...`): `[ 0xC0 | (ch << 4) | (seq & 0x0F), payload[4 + seq*7 ..] ]`.
  - Segmented RX reassembler (small 4-channel RX buffer for multi-frame `SetGet` from RH850, e.g., MFA checkboxes `0x0F:0x10` 10 B, Personalization profile names `0x0D:0x24` up to 66 B, FPA Individual `0x17`).
- **Paced TX queue**: A small CAN-RX outbox (`256` frames, drained at up to `12` frames per 10 ms timer tick) so `GetAll` bursts across 24 LSGs never overrun RH850's `RSCAN0` FIFO or starve SPI IPCL.

#### C. Complete MQB LSG Registry (Exact `BAP_Config` Verified Against `5532` & `8.5.9.9` ROM)

| LSG | Domain | Exact `BAP_Config` (6 B) | Key FctIDs in Property Store |
|---|---|---|---|
| `0x01` | Climatronic (Air Conditioning) | `03 00 01 00 06 06` | `0x0D`–`0x34` (temps, fan, auto, sync, AC, seat heat/vent, steering/windshield heat, rear zone) |
| `0x02` | Auxiliary Heater (`Climate_2`) | `03 00 01 00 06 06` *(ROM slot 1 @ `0x8b79a`)* | `0x1B` (aux heater mode/timers) |
| `0x03` | Battery / Energy | `03 00 03 00 04 01` | `0x11`, `0x14`–`0x1C` |
| `0x05` | ACC (Adaptive Cruise) | `03 00 05 00 03 06` | `0x12`–`0x14` (drive program, distance, last distance) |
| `0x07` | Vehicle Status / Display / Warnings | `03 01 07 00 04 02` | `0x17` (warning list / status) |
| `0x08` | Interior Lighting | `03 00 08 00 05 01` | `0x15`–`0x19` (footwell, instrument, door/ambient brightness) |
| `0x09` | Exterior Lighting | `03 00 09 00 05 04` | `0x10`–`0x1F` (coming/leaving home, switch-on time, DRL, cornering, travel mode, auto headlight) |
| `0x0A` | ParkPilot / OPS | `03 01 0A 00 04 02` | Existing OPS/RVC handler (`0x0E`–`0x33`) |
| `0x0C` | Mirrors & Wipers | `03 00 0C 00 03 01` | `0x12`, `0x14` (mirror sync/lower/fold, rain sensor, rear wiper in reverse) |
| `0x0D` | Door Locking & Personalization | `03 01 0D 00 04 07` | `0x0A`–`0x29` (central locking, convenience open, auto-lock, acoustic confirm, driver profiles `0x24..0x29`) |
| `0x0E` | TPMS / Tires (`RKA`) | `03 00 0E 00 03 01` | `0x10` (tire pressure loss indicator, winter tire speed warning, SET calibration) |
| `0x0F` | MFA / BCmE (Driving Data) | `03 00 0F 00 06 04` | `0x10`/`0x1B` (11 MFA checkboxes), `0x11` (trip reset), `0x15`/`0x16` (range), `0x18`/`0x19`/`0x1A` (Since Start / Long-Term / Since Refueling), `0x1C` (consumers/eco), `0x20` (ext temp) |
| `0x10` | Driver Seat / Memory | `03 00 10 00 04 02` | `0x10` (seat memory / easy entry) |
| `0x11` | Clock (Time & Date) | `03 00 11 00 04 01` | `0x10` (date), `0x11` (time), `0x13` (DST / summer time) |
| `0x12` | Service Interval (`SIA`) | `03 00 12 00 03 01` | `0x10`–`0x13` (oil change km/days, inspection km/days) |
| `0x13` | UnitMaster | `03 00 13 00 03 05` | `0x10` (language), `0x11`–`0x16` (distance, speed, temp, volume, consumption, pressure) |
| `0x17` | Charisma (Driving Profile / FPA) | `03 01 17 00 05 06` | `0x11` (active profile), `0x12` (Individual config: DCC/steering/engine/ACC/light), `0x13`/`0x19` |
| `0x19` | Lane Assist (`LDW`/`HCA`) | `03 00 19 00 04 03` | `0x0D`, `0x10`–`0x12` |
| `0x1A` | Side Assist (`SWA`/`RTA`) | `03 00 1A 00 03 02` | `0x05`, `0x11`, `0x13`–`0x18` (blind spot, rear traffic alert, brightness) |
| `0x1B` | Front Assist (`AWV`) | `03 00 1B 00 04 03` | `0x05`, `0x0D`, `0x12`, `0x15`–`0x16` (active, advance warning, distance warning) |
| `0x1F` | PreCrash / Belt Tightener | `03 01 1F 00 03 02` | `0x10`, `0x12` |
| `0x22` | Fatigue Detection (`MKE`) | `03 00 22 00 03 00` | `0x0D` |
| `0x26` | Brake / ESC System | `03 00 26 00 03 03` | `0x0E`, `0x10`, `0x12` (ESC Active / ASR Off / ESC Sport) |
| `0x27` | Start-Stop Reasons | `03 00 27 00 03 03` | `0x10`–`0x12` (BAP arrays: active/stop/prevent reasons), `0x13` (Start-Stop state) |
| `0x3A` | Pedestrian Assist | `03 00 3A 00 03 01` | `0x0D`, `0x10`, `0x11` |

*(During implementation, each FctID's exact default payload length and field encoding will be verified directly from the decompiled CarIf decoders in `docs/decompiled/diff-5624vs5532/vip/functions/` and `docs/decompiled/diff-5624vs8599/vip/functions/`.)*

#### D. Generic Request Handling vs. Small Special Handlers
- **Default rule (covers ~90% of all FctIDs)**:
  - `Reset` / `Get(0x02)`: reply `Status(0x02 BAP_Config)` + `Status(0x03 FunctionList)` + `Status(0x04 HeartbeatConfig)` + `Status(0x0E FSG_Setup)` + `Status(0x0F FSG_OperationState=0x00)`.
  - `GetAll(0x01)`: reply `StatusAll` (or individual `Status` frames per supported FctID in the LSG's property table).
  - `Get(fct)`: reply `Status(fct, stored_bytes)`.
  - `SetGet(fct, new_bytes)`: copy `new_bytes` into `(lsg, fct)` store, reply `Status(fct, stored_bytes)`.
- **Special handlers (~6 small hooks)**:
  1. **MFA Trip Reset (`LSG 0x0F FctID 0x11`, `StartResult`)**: zeroes the requested trip bank (Since Start `0x18`, Long-Term `0x19`, or Since Refueling `0x1A`), emits `Result(0x11, 0x00)` + updated `Status` for that bank.
  2. **TPMS Calibration SET (`LSG 0x0E FctID 0x10`)**: clears any active tire pressure warning and replies `Status(0x10)` with calibrated/OK state.
  3. **Factory Reset (`FctID 0x0E` / `FSG_Setup` or `SetGet` reset commands)**: restores default bytes for the requested LSG (or all Car LSGs) and broadcasts updated `Status` frames.
  4. **BAP Array Queries (`LSG 0x27 FctID 0x10..0x12` Start-Stop reasons, `LSG 0x07` warnings, `LSG 0x0D FctID 0x24` Personalization profiles)**: parse the 4-byte BAP ArrayHeader (`ASG_ID`, `TAID`, `start`, `elements`) and reply with matching `StatusArray` header + active records.
  5. **Clock (`LSG 0x11 FctID 0x10/0x11`)**: syncs back to `Rcd330VipState`'s `can_time_*` fields so `0x6B2 Diagnose_01` stays consistent.
  6. **Optional Live-Drive Integrator**: When enabled (`CAR_DRIVE 1`), the 500 ms timer integrates `speed_kmh` and `rpm` into the 3 Driving Data trip banks (`distance`, `travel_time`, `avg_speed`, `avg_consumption`) and decrements `range_km`, pushing updated `LSG 0x0F` `Status` frames every 2 s while moving.

---

### 4.3 Control Socket Commands & Qt6 GUI (`MqbCarTab`)

#### Control Protocol Additions (in `rcd330_vip.c`, forwarded to `rcd330_mqb_bap`)
Simple text commands matching existing `SPEED` / `RPM` / `OPS` conventions:
- `CAR_RANGE <km>` — sets remaining range (`LSG 0x0F FctID 0x16`), pushes `Status`.
- `CAR_TRIP <bank 0..2> <dist_km10> <time_min> <avg_spd_kmh10> <cons_10>` — sets Driving Data bank (`0`=Since Start, `1`=Long-Term, `2`=Since Refueling) in `0.1` units (`LSG 0x0F FctID 0x18..0x1A`).
- `CAR_DRIVE <0|1>` — toggles live-drive simulation (integrates trips & range from `SPEED` / `RPM`).
- `CAR_WARN <preset>` — sets Vehicle Status warning preset (`NONE`, `WASHER`, `TPMS`, `BULB`, `OIL`, `SERVICE`, `MULTI`) on `LSG 0x07` / `0x0E`.
- `CAR_SS <state> <reason>` — sets Start-Stop status (`OFF`/`AVAILABLE`/`ACTIVE`/`UNAVAILABLE`) and reason code (`LSG 0x27`).
- `CAR_TPMS <0|1|2>` — `0`=OK, `1`=Pressure Loss Warning, `2`=System Fault (`LSG 0x0E`).
- `CAR_SVC <oil_km> <oil_days> <insp_km> <insp_days>` — sets Service Interval counters (`LSG 0x12`).
- `CAR_CLIM <fl_c2> <fr_c2> <fan 0..7> <flags> <seat_l 0..3> <seat_r 0..3>` — sets Climatronic state (`fl_c2` in `0.5 °C` steps, `flags` = Auto/AC/Sync/AuxHeater/Windshield) on `LSG 0x01`/`0x02`.
- `CAR_FPA <mode>` — sets active Driving Profile (`0`=Comfort, `1`=Normal, `2`=Sport, `3`=Eco, `4`=Individual) on `LSG 0x17`.

#### Qt6 GUI (`tools/rcd330_gui/src/mqb_car_tab.{h,cpp}`)
Add a 4th dock tab **`"MQB Car (BAP)"`** in `MainWindow` (leaving `VehicleTab` uncluttered for PQ/common controls), laid out in 2 compact columns fitting the existing `395 px` dock height:
- **Left Column — Driving Data & Vehicle Status**:
  - **Driving Data (BCmE / `LSG 0x0F`)**: Range slider (`0..1200 km`, default `520 km`), Avg Consumption slider (`2.0..25.0 L/100km`, default `6.4`), Trip Bank selector (`Since Start` / `Long-Term` / `Since Refueling`) + Distance / Time / Avg Speed spinboxes + `"Apply"` button, and `"Live Drive Sim (from Speed/RPM)"` toggle.
  - **Vehicle Status, Warnings & TPMS (`LSG 0x07` / `0x0E` / `0x27`)**: Warning preset buttons (`No Warnings`, `Low Washer`, `TPMS Alert`, `Bulb Fault`, `Oil Low`), Start-Stop state/reason combo, TPMS status combo.
- **Right Column — Service, Climate & Driving Profile**:
  - **Service Intervals (`LSG 0x12`)**: Oil Change (`km` / `days`) & Inspection (`km` / `days`) quick presets (`Fresh 15k/365d`, `Due Soon 500km/14d`, `Overdue`).
  - **Climatronic & Heaters (`LSG 0x01` / `0x02`)**: Driver/Passenger temp sliders (`16.0..29.5 °C`), Fan slider (`0..7`), `AUTO` / `A/C` / `SYNC` / `Aux Heater` toggles, Left/Right Seat Heater (`0..3`).
  - **Driving Profile (`LSG 0x17`)**: `Eco` / `Normal` / `Sport` / `Comfort` / `Individual` mode buttons + a brief hint noting that all Car Settings submenus are controlled live on the headunit touchscreen.
- `resetForReboot()` resets tab visual state cleanly on headunit reboot, matching `VehicleTab`.

---

## 5. Testing & Verification Strategy

1. **RH850 `RSCAN0` TX & Bridge Unit Test** (`tools/tests/test_rh850_vip_boot.py`):
   - Verify `qemu-system-rh850` running stock MQB `vipImage.bin` (`5532` / `8.5.9.9`) emits `VIP_BRIDGE_CAN_TX` frames (`NMH 0x1B000073`, `KN 0x17F00073`, `0x650`, and BAP `0x1733xx00` requests) and receives TX-complete IRQ 18 without stalling.
2. **MQB BAP Protocol & State Persistence Tests** (new `tools/tests/test_mqb_car_bap.py`):
   - Headless dual-QEMU test booting an MQB firmware (`5532` or `8.5.9.9`, skipped cleanly if firmware tarball/cache absent):
     - Confirms `0x0B3C` & `0x0B3D` adaptations propagate from RH850 to `opt/hmi`.
     - Sends `CAR_RANGE 640`, `CAR_TRIP ...`, `CAR_WARN ...`, `CAR_SVC ...`, `CAR_CLIM ...`, `CAR_FPA ...` via VIP control socket and verifies RH850 receives BAP CAN RX and emits the corresponding `IPCL 0x0C:0x02` updates to Linux.
     - Verifies touchscreen / `SetGet` round-trip (RH850 CAN TX → `rcd330_mqb_bap` state update → BAP `Status` CAN RX → RH850 IPCL back to HMI).
3. **Qt6 GUI Unit Tests** (`tools/rcd330_gui/tests/`):
   - Add `MqbCarTab` tests verifying all widget controls emit exact `CAR_*` wire commands and `resetForReboot()` restores defaults (`./tools/build_gui.sh --test`).
4. **PQ Regression Check**:
   - Run existing PQ boot/VIP tests (`test_rh850_vip_boot.py`) to confirm zero regressions on `5624_vw`.
