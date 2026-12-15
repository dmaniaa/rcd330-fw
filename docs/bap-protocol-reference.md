# VW BAP (Bedien- und Anzeigeprotokoll) Wire Reference for Emulator & Custom Firmware

Use the wire formats in this reference to implement both the emulator's PQ/MQB FIS cluster simulator (ASG) and custom RCD 330 VIP/HMI cluster integration (FSG). The formats cover Radio, Media, CarPlay/Android Auto metadata, turn-by-turn Navigation, Telephone, and PQ Secondary Display menus.

> [!NOTE]
> **Sources & Acknowledgments:**
> This reference cross-checks our direct Ghidra 12.2 decompilations of RCD 330 PQ (`5624_vw`, `5606_skoda`) and MQB (`5532`, `8.5.9.9`) RH850 VIP firmwares and the VW UHV-NAR `7P6 035 730` source tree ([uhv-nar-analysis/bap-and-fis-cluster-protocol.md](uhv-nar-analysis/bap-and-fis-cluster-protocol.md)) against:
> - **[MIGINC/BAP_RE](https://github.com/MIGINC/BAP_RE)** (MIT License) — real Passat B7 PQ car captures, MIB2 bench tests, per-LSG/DF function catalogues, and protocol lifecycle/segmentation/array rules.
> - **[MIGINC/revag-bap](https://github.com/MIGINC/revag-bap)** (fork of **[norly/revag-bap](https://github.com/norly/revag-bap)**, GPLv2) — early Golf Mk6 RCD 310 + MDI SocketCAN BAP dissector (its framing assumptions were later superseded by `MIGINC/BAP_RE`).
> - Upstream community contributors credited by those projects: Karl Dietmann, `tmbinc/kisim`, `ronaldocordeiro`, and Drive2 user `VanHighlander` (MQB `0x1733LLxx` ID map).

---

## 1. Framing, 16-Bit Header & Critical Wire Rules

PQ (`100 kBaud`, 11-bit CAN IDs) and MQB (`500 kBaud`, 29-bit `0x1733<LSG><subid>` CAN IDs) use the **exact same 2-byte BAP header and BCL segmentation**:

```text
BAP 16-bit header:
  byte 0:  0 | O O O | L L L L        O = 3-bit OpCode (0..7)
  byte 1:  L L | F F F F F F          L = 6-bit LSG ID (high 4 + low 2)
                                      F = 6-bit FctID (0x00..0x3F)

Single frame        [hdr_hi][hdr_lo][0..6 payload bytes]
Start frame         [10 CC NNNN][NNNNNNNN][hdr_hi][hdr_lo][0..4 payload bytes]
Continuation frame  [11 CC SSSS][1..7 payload bytes]
                    CC = logical channel (0..3), N = 12-bit payload_len (excl. 2B header),
                    SSSS = 4-bit sequence counter (0..15, wraps to 0)
```

### Five Wire Rules That Break Real Clusters If Ignored

1. **Segmentation is fixed per function (NOT chosen by payload length).**
   - Variable-length functions (`Array`, `byteSequence`, `string`, `StatusAll`, and `FunctionList` on `0x31`/`0x32`/`0x2B`) **MUST** be sent as segmented Start frames (`80 LL hdr_hi hdr_lo ...`) **even when `payload_len <= 4` bytes** (for example, an empty `CurrentPositionInfo` is `80 01 4C 93 00`, and a 3-byte `GetArray` is `80 03 1C 96 00 00 03`).
   - Fixed-size functions (`fixedByteSequence`, `int8`) **MUST** be sent as single frames.
   - Real VW clusters and MIB2 units **silently drop** messages sent in the wrong frame form (making it look like a heartbeat or timeout failure).
   - Error frames (`OpCode 7`) also inherit the target function's frame form (segmented if the function is segmented).
2. **Track reassembly per `(can_id, channel)` across all 4 logical channels (`0..3`).**
   - Real PQ Audio (`0x66C`) and Navigation (`0x67D`) actively interleave **channels 0, 1, and 2** simultaneously (e.g., `0x67D` runs `DistanceToNextManeuver` on ch 2 while `ManeuverDescriptor` runs on ch 1 and single-frame `RG_Status` fires between continuations).
   - A new Start frame on an open `(can_id, ch)` silently aborts the previous transfer; wrong sequence numbers or DLC-1 continuations are abandoned silently without emitting `OpCode 7`.
3. **Tolerate stale trailing padding bytes in single-frame requests.**
   - Real PQ clusters (e.g., Passat B7) often pad single-frame `SetGet` requests to `DLC = 8` with stale buffer bytes; parse by the function's declared RX length instead of rejecting `dlc > expected`.
4. **Always answer `GetArray`, even when empty.**
   - If a list has 0 elements (e.g., `ManeuverDescriptor` with no active route), return a segmented `StatusArray` carrying the array header with `elements = 0` (e.g., `80 03 4C 96 00 00 00`). Silence causes clusters to re-poll every `500 ms`.
5. **Respect BAP version checks (`BAP_Config` `FctID 0x02`).**
   - `BAP_Config` is 6 bytes: `[BAP_major, BAP_minor, LSG_class, LSG_subclass, DF_major, DF_minor]`.
   - Real PQ clusters check **DF major** and reject any **BAP minor higher than expected** (sending `3.1` to a `3.0` cluster causes the cluster to skip `GetAll` and log DTC `B200100`). For custom PQ `LSG 0x31` / `0x32` / `0x2B` FSGs, advertise **`BAP 3.0`** (`03 00 31 00 03 01`, `03 00 32 00 03 00`, `03 00 2B 00 03 01`).

---

## 2. Wire OpCodes vs. Function Classes

The 3-bit wire OpCode depends on the function's class (`Property`, `Array`, `Method`, or `Cache`). Note that internal Vector BAP C stack enum values inside RH850 VIP (such as `8` = Processing, `9` = Result) are **API enums**, not wire OpCodes:

| Wire OpCode (3-bit) | Property | Array | Method | Cache (`0x01`) | Direction |
|---:|---|---|---|---|---|
| `0` | `Set` (`Reset` on `0x02` from FSG) | `SetArray` | `Start` | — | ASG → FSG *(except `Reset`)* |
| `1` | `Get` | `GetArray` | `Abort` | `GetAll` | ASG → FSG |
| `2` | `SetGet` | `SetGetArray` | `StartResult` | — | ASG → FSG |
| `3` | `HeartbeatStatus` | `ChangedArray` | `Processing` | — | FSG → ASG |
| `4` | `Status` | `StatusArray` | `Result` | `StatusAll` | FSG → ASG |
| `5` | `StatusAck` | — | — | — | FSG → ASG *(echoed by ASG `Ack`)* |
| `6` | `Ack` | — | — | — | ASG → FSG *(only in reply to `5`)* |
| `7` | `Error` | `Error` | `Error` | `Error` | FSG → ASG *(1-byte error code)* |

### Session Lifecycle & Timing
1. **FSG startup**: Emits `BAP_Config` with `Reset` (`OpCode 0`), then starts its heartbeat rotation (`FctID 0x04`, typically `0x0A` = `10 × 100 ms = 1 s`), cycling one cached property per tick as `HeartbeatStatus` (`OpCode 3`). Any non-heartbeat TX resets the heartbeat timer.
2. **ASG startup**: Polls `Get BAP_Config` (bursts of 5, `500 ms` apart, `20 s` pause) until a valid `BAP_Config` arrives, drops stale cache, and sends `GetAll` (`FctID 0x01`).
3. **`StatusAll` length prefixes vs. Array string lengths**:
   - Inside `StatusAll` (`FctID 0x01`), all cached properties are concatenated in FctID order; **variable-length properties (`byteSequence` / `string`) get a 2-byte little-endian length prefix**, whereas fixed-size properties have no prefix.
   - Inside **Property/Array string fields** (like `NowPlaying`, `FrameData`, `TurnToInfo`), strings use a **1-byte length** for `<= 127` bytes, or 2 bytes `[0x80 | len_hi][len_lo]` for `> 127` bytes.
4. **Watchdog & frame pacing**: ASG watchdog fires after ~`5 × heartbeat_period` (`5 s` at `1 s` HB) of total silence; **any** valid frame from the FSG feeds it. Inter-frame pacing on Infotainment IDs (`0x66C`, `0x66F`, `0x67D`) is `20–30 ms` in car captures (`50 ms` on comfort/assist IDs).
5. **Array header**:
   - Classic PQ arrays (`0x31:0x16`, `0x32:0x16`, `0x2B:0x14`): `[mode][start][elements]` (3 B when `indexSize == 0`, 5 B LE when `indexSize == 1`), where `mode = (indexSize<<7)|(transmitPos<<6)|(direction<<5)|(shift<<4)|recordAddress`.
   - Newer MQB arrays (DF-dependent): prepend `[ASG_ID<<4 | TAID]` (`ASG_ID`: `1`=Cluster, `2`=HUD; `TAID`: `1..15`, never `0`) on `GetArray`/`StatusArray`, but **never** on `ChangedArray`.

---

## 3. Cluster-Relevant CAN ID Map (PQ vs. MQB)

| Domain / LSG | PQ 11-bit FSG TX → Cluster | PQ 11-bit Cluster ASG TX → FSG | MQB 29-bit FSG TX | MQB 29-bit ASG TX | Role on RCD 330 |
|---|---|---|---|---|---|
| **`LSG 0x31` Audio** | **`0x66C`** (`BAP_AUDIO`) | **`0x67C`** (`BAP_ASG_07`) | `0x17333110` | `0x17333100` (Cluster), `..01` (HUD) | Headunit = **FSG** *(stock PQ: phone hijack only; stock MQB: absent)* |
| **`LSG 0x32` Navigation** | **`0x67D`** (`BAP_NAVI`) | **`0x67C`** (`BAP_ASG_07`) | `0x17333210` | `0x17333200` (Cluster), `..01` (HUD) | Headunit = **FSG** *(absent on stock PQ & MQB; target for CarPlay/AA nav hints)* |
| **`LSG 0x2B` Secondary Display (KPB)** | **`0x66F`** (`BAP_Telefon_04`) | **`0x67C`** (`BAP_ASG_07`) | *(PQ-only)* | *(PQ-only)* | Headunit/9W7 = **FSG** *(MIB2 PQ hosts this itself; absent on stock RCD 330)* |
| **`LSG 0x28` Telephone** | `0x6D2` (`BAP_Telefon_01`, UHV→HU) | `0x6C7` (`BAP_ASG_03`, HU→UHV) | **`0x17332810` / `11`** | **`0x17332800` / `01`** | Headunit = **FSG** on MQB (`5532`/`8.5.9.9`) |
| **`LSG 0x0F` MFA / BC** | *(not on PQ ICAN)* | *(not on PQ ICAN)* | `0x17330F10` | `0x17330F00` | Cluster = **FSG**, Headunit = **ASG** |
| **`LSG 0x11` Clock / TimeDate** | *(plain CAN `0x65D`)* | *(read-only)* | `0x17331110` | `0x17331100` | Cluster = **FSG**, Headunit = **ASG** |
| **`LSG 0x13` UnitMaster** | *(plain CAN `0x653`/`0x60E`)* | *(read-only)* | `0x17331310` | `0x17331300` | Cluster = **FSG**, Headunit = **ASG** |
| **`LSG 0x0D` DoorLocking / Pers.** | `0x6DE` (BCM→Cluster) | `0x6C8` | `0x17330D10` | `0x17330D00` (HU), `..01` (Cluster) | BCM = **FSG**, Headunit & Cluster = **ASGs** |

> **Important PQ CAN ID Note:** PQ Navigation (`LSG 0x32`) transmits on **`0x67D`** (`BAP_NAVI`), sharing Cluster ASG request ID **`0x67C`** (`BAP_ASG_07`) with `LSG 0x31` Audio (`0x66C`) and `LSG 0x2B` Secondary Display (`0x66F`).

---

## 4. Target LSG Catalogues: PQ (`DF 3.x`) vs. MQB (`DF 4.x`)

### 4.1 `LSG 0x31` Audio — PQ `DF 3.1` vs. MQB `DF 4.4`

Major DF versions change both payload sizes and FctID assignments above `0x15`:

| FctID | PQ `DF 3.1` (`03 00 31 00 03 01`) | PQ Type / TX Size | MQB `DF 4.4` | MQB Type / TX Size | Notes for Custom FW & FIS Sim |
|---:|---|---|---|---|---|
| `0x01` | `GetAll` | `byteSequence` (seg, `304 var`) | `GetAll` | `byteSequence` (seg, `727 var`) | Full cached state on startup |
| `0x02` | `BAP_Config` | `fixed` (`6 B`) | `BAP_Config` | `fixed` (`6 B`) | PQ: `03 00 31 00 03 01` |
| `0x03` | `FunctionList` | `byteSequence` (seg, `8 B`) | `FunctionList` | `byteSequence` (seg, `8 B`) | MSB-first bitmask (bit N = FctID N) |
| `0x04` | `HeartBeat` | `int8` (`1 B`) | `HeartBeat` | `int8` (`1 B`) | `0x0A` = 1 s |
| `0x0E` | `FSG_Setup` | `int8` (`1 B`) | `FSG_Setup` | `fixed` (`4 B`) | PQ Passat B7 sends `0x1E` |
| `0x0F` | `FSG_OperationState` | `int8` (`1 B`) | `FSG_OperationState` | `fixed` (`2 B`) | `0x00`=Normal, `0x01`=Standby/Off |
| `0x10` | `Source` | `fixed` (`4 B`) | `ActiveSource` | `fixed` (`6 B`) | Source enum (`0x11`/`0x12` = PQ stock phone hijack; `0xFF` = BT Audio in Passat B7 trace) |
| `0x11` | `SourceText` | `byteSequence` (seg, `49 var`) | `ActiveSourceName` | `byteSequence` (seg, `61 var`) | Length-prefixed UTF-8; supports VW PUA icons (e.g., `03 EF 9F BE` = Bluetooth icon `U+F7FE` in Passat B7!) |
| `0x12` | `Volume` | `fixed` (`2 B`) | `CurrentVolume` | `fixed` (`6 B`) | Current audio volume |
| `0x13` | `Mute` | `int8` (`1 B`, RX `1 B`) | `Mute` | `int8` (`1 B`, RX `1 B`) | Mute state (`0`/`1`) |
| `0x14` | `SourceState` | `int8` (`1 B`) | `SourceState` | `fixed` (`2 B`, RX `2 B`) | Playback/tuner state (e.g., playing/paused/scanning — **not** TrackInfo) |
| `0x15` | **`NowPlaying`** | `byteSequence` (seg, `150 var`) | **`CurrentStationInfo`** | `byteSequence` (seg, `302 var`) | **Main display metadata!** PQ layout verified from Passat B7 trace + `5624_vw` VIP `0x4df8a`: `[len1, str1][len2, str2][len3, str3][3 trailing bytes]` (e.g., `09 "Bluetooth" 05 "Audio" 00 01 00 00`) |
| `0x16` | `List` (Array, `319 var`, RX `5 B`) | Array: `{u16 Total}` + `{Icon, Text}` | `CurrentStation_Handle` | `byteSequence` (`10 var`) | Preset/track list on PQ vs. handle on MQB |
| `0x17` | `DedicatedAudioControl` (Method) | `int8` (RX `3 B`) | `ReceptionList` (Array) | `byteSequence` (`363 var`, RX `9 B`) | Next/prev/seek on PQ vs. station list on MQB |
| `0x18` | `GeneralInfoSwitches` | `int8` (`1 B`, RX `1 B`) | `DedicatedAudioControl` (Method) | `int8` (RX `4 B`) | Shifted by `+1` on MQB DF 4.4 |
| `0x1A`/`0x1C` | `Announcement` (`0x1A`) / `StatusMessage` (`0x1C`) | seg `32 var` / `1 B` | `AnnouncementInfo` (`0x1C`) / `InfoStates` (`0x1E`) | seg `50 var` / `1 B` | Traffic/system announcements |
| `0x20`/`0x24`/`0x34` | *(absent on DF 3.1)* | — | `SourceList` (`0x20`), `MediaBrowser` (`0x24`), `PlayPosition` (`0x34`, `6 B`) | Array / Array / `fixed 6 B` | MQB DF 4.4 source switching & playback progress |

### 4.2 `LSG 0x32` Navigation — PQ `DF 3.0` vs. MQB `DF 4.4`

Watch the **FctID shift starting at `0x15`** between PQ `DF 3.0` and MQB `DF 4.4`:

| FctID | PQ `DF 3.0` (`03 00 32 00 03 00`, CAN `0x67D`) | PQ Class / Type / TX Size | MQB `DF 4.4` (CAN `0x17333210`) | MQB Class / Type / TX Size |
|---:|---|---|---|---|
| `0x01..0x04` | `GetAll`, `BAP_Config`, `FunctionList`, `HeartBeat` | Cache / fixed `6 B` / seg `8 B` / `1 B` | Same | Cache / fixed `6 B` / seg `8 B` / `1 B` |
| `0x0F` | `FSG_OperationState` | Property / `int8` (`1 B`) | `FSG_OperationState` | Property / `int8` (`1 B`) |
| `0x10` | `CompassInfo` | Property / `fixed` (`3 B`) | `CompassInfo` | Property / `fixed` (`3 B`) |
| `0x11` | `RG_Status` | Property / `int8` (`1 B`) | `RG_Status` | Property / `int8` (`1 B`) |
| `0x12` | `DistanceToNextManeuver` | Property / `byteSequence` (seg, `7 var`) | `DistanceToNextManeuver` | Property / `byteSequence` (seg, `8 var`) |
| `0x13` | `CurrentPositionInfo` | Property / `byteSequence` (seg, `75 var`) | `CurrentPositionInfo` | Property / `byteSequence` (seg, `97 var`) |
| `0x14` | `TurnToInfo` | Property / `byteSequence` (seg, `75 var`) | `TurnToInfo` | Property / `byteSequence` (seg, `107 var`) |
| `0x15` | **`DistanceTimeToDestination`** (combined!) | Property / `byteSequence` (seg, `11 var`) | **`DistanceToDestination`** (separate) | Property / `fixed` (`6 B`) |
| `0x16` | **`ManeuverDescriptor`** (**Array!** up to 3 elems `{A,B,C,Text}`) | **Array** / `byteSequence` (seg, `63 var`, RX `3 B`) | **`TimeToDestination`** (separate) | Property / `byteSequence` (seg, `7 var`) |
| `0x17` | **`LaneGuidance`** | **Array** / `byteSequence` (seg, `20 var`, RX `3 B`) | **`ManeuverDescriptor`** (**Property!**) | **Property** / `byteSequence` (seg, `60 var`) |
| `0x18` | `Fct_18` | void | **`LaneGuidance`** | **Array** / `byteSequence` (seg, `181 var`, RX `4 B`) |
| `0x37` | *(absent)* | — | `ManeuverState` | Property / `fixed` (`4 B`) |

- **PQ `LSG 0x32` startup sequence (verified in Passat B7 trace)**:
  1. Cluster polls `0x67C: 1C 82` (`Get BAP_Config`) every `500 ms`.
  2. Nav sends `0x67D: 0C 82 03 00 32 00 03 00` (`Reset BAP_Config`, DF `3.0`).
  3. Cluster sends `0x67C: 1C 81` (`GetAll`) → Nav sends segmented `StatusAll` (`0x67D: 80 32 4C 81 ...`).
  4. Cluster immediately sends `0x67C: 80 03 1C 96 00 00 03` (`GetArray FctID 0x16 ManeuverDescriptor`, start `0`, elements `3`) → Nav MUST answer (`80 03 4C 96 00 00 00` when idle, or populated elements when navigating).
  5. Whenever a maneuver updates on PQ, Nav sends `ChangedArray` (`90 03 3C 96 00 00 FF` on ch 1), prompting the cluster to fetch the updated `ManeuverDescriptor` array with `GetArray`.

### 4.3 `LSG 0x2B` PQ Secondary Display (KPB) — Practical Bench Notes

Our UHV-NAR source analysis ([uhv-nar-analysis/bap-and-fis-cluster-protocol.md](uhv-nar-analysis/bap-and-fis-cluster-protocol.md)) matches `MIGINC/BAP_RE`'s Passat B7 car logs and bench tests (`SW1104` cluster) down to every FctID and VW PUA UTF-8 icon (`U+F7F4..U+FC0B`). Additional bench findings from `BAP_RE` useful when emulating or building custom PQ FIS screens:
- **MFL Steering Wheel Keys on PQ `0x5C1`** (`[key, 0x00, counter, 0x60]` pressed, `[0x00, 0x00, counter, 0x60]` released `100 ms` later): `0x22` Up, `0x23` Down, `0x09` Left, `0x0A` Right, `0x28` OK, `0x29` Back.
- **`FrameStatus` (`0x13`) must NOT simply echo the cluster's `SetGet`**: Echoing closes the page; answer `FE 00 00 00 03 FF` ("page wanted") with `07 00 00 00 03 02` (frame 7 accepted), then `07 00 00 07 01 FF` with `07 00 07 07 01 01` (frame 7 focused).
- **Frame 7 layout on a real PQ cluster** (tested on `SW1104`): Cell `0` = top small (`~15` chars), Cell `1` = middle large (`~9` chars, no PUA icons), Cells `2` & `3` = bottom left & right (`~8` chars each; in car logs cell 2 holds battery + space + Bluetooth `EF B0 80 20 EF 9F BE` and cell 3 holds the 5 signal-bar characters `U+F803..U+F80C`).

---

## 5. Evaluation of `MIGINC/revag-bap` (`norly/revag-bap`)

We also inspected `MIGINC/revag-bap` (fork of `norly/revag-bap`, GPLv2-only). It is an early Linux SocketCAN sniffer (`vag-bap-dump`, `vag-bap-sniffer`, `vag-bap-send`) from a Golf Mk6 RCD 310 + MDI bench setup. **Do not reuse its C code** in QEMU or custom firmware:
- Its reassembler (`src/bap-rx.c`) does not check continuation sequence numbers, does not scope channels by CAN ID, and has a NULL-dereference bug on orphan continuation frames (`bap-rx.c:87-94`).
- Its TX path is unfinished and it is GPLv2-only.
- Every valid protocol detail from `revag-bap` is already cleanly documented, corrected, and expanded with real car traces in MIT-licensed `MIGINC/BAP_RE` and our own standalone `qemu/hw/misc/rcd330_mqb_bap.c`.
