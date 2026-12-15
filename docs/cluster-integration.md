# Instrument Cluster (Maxi-DOT / MFA+ / MFD) Integration — PQ vs. MQB

This specification describes the messages that the head units send to and receive from VW/ŠKODA instrument cluster displays (**Maxi-DOT**, **MFA+**, **MFD**, **AID**).

The reverse engineering covers the Noname/Visteon RCD 330 (`6RD 035 187 B/C/E/F`, `5624_vw` & `5606_skoda`) and its MQB siblings (`5532` / `280B`, RCD 780 `8.5.9.7`, and `8.5.9.9` `CR222` / `5GD 035 280 C`). The analysis compares **PQ (`platform == 1`)** and **MQB (`platform == 2`)** at two levels.

- Linux userspace (`opt/hmi`, `opt/bt`, `opt/vgw`, `opt/media`, `opt/exlap`)
- **All four decompiled Renesas RH850 VIP MCU firmwares** (`5624_vw`, `5606_skoda`, `5532` unsigned MQB `5.5.6.2`, and `8.5.9.9` signed MQB `CR222`).

Every CAN ID, BAP LSG/FctID, VMF/IPCL opcode, struct byte offset, and cross-version delta below is verified directly against the Ghidra 12.2 decompilation archives in [docs/decompiled/](decompiled/README.md). For official `SW5515` (`7.4.8.2`) MQB vs. PQ BAP memory budgets (`87 KB → 267 KB` ROM, `7.5 KB → 60.6 KB` RAM), Renesas VIP BAP symbols, `0B3D` FSG lists, and `vmf_send 143 36` BAP integration tests, see [r340-analysis/vip-architecture-and-memory-maps.md](r340-analysis/vip-architecture-and-memory-maps.md), [r340-analysis/ipc-vmf-and-interfaces.md](r340-analysis/ipc-vmf-and-interfaces.md), and [r340-analysis/diagnostics-coding-and-uds.md](r340-analysis/diagnostics-coding-and-uds.md).

> [!NOTE]
> **Reference DBCs ([references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc), [references/vw_mqb.dbc](references/vw_mqb.dbc), [references/vw_pq.dbc](references/vw_pq.dbc)):** CAN message names in this document follow these databases where they define the ID (`vw_mqb.dbc` and `vw_pq.dbc` are community opendbc-style databases focused on powertrain, chassis, and body messages without BAP/infotainment/diagnostic IDs, whereas `PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc` is the official VW PQ35/PQ46 Infotainment CAN matrix). Coverage against the VIP CAN tables:
> - Bit positions are written `start|length` (`start:length` inside tables) in the DBC's little-endian (Intel) bit numbering.
> - **MQB** (unified ID space): `23` of the `31` 11-bit RX IDs in `5532` / `8.5.9.9` resolve in `vw_mqb.dbc`. Where both sides could be checked, the VIP RX change-detection masks match the DBC bit layouts exactly: `0x6B2` `Diagnose_01` (`0x51bca`), `0x6B7` `Kombi_02` (`0x519ce`, `KBI_Standzeit_02` `20|17`), `0x6B4` `VIN_01` (`0x51a50`, 3-page `VIN_01_MUX`), `0x5F0` `Dimmung_01` (`0x51f3a`), `0x3C0` `Klemmen_Status_01` (`0x522b0`, `ZAS_Kl_S` / `ZAS_Kl_15`), `0x3DB` `Gateway_72` (`0x52194`, bit 38 `BCM1_RFahrlicht_Fzg_Anf`), `0x394` `WBA_03` (`0x5235c`, `WBA_Fahrstufe_02` `12|4`), and `0x30B` `Kombi_01` (`0x523b0`, `KBI_V_Digital` `24|9`, `KBI_angez_Geschw` `48|10`). Not in the DBC: `0x3DA`, `0x3EA`, `0x147`, `0x5BF` (MFL), `0x663`, `0x6AF`, the diagnostic IDs `0x700` / `0x773`, all `0x1733xxxx` BAP IDs, and every VIP TX ID. The VIP's `0x17F00073` and `0x1B000073` follow the DBC's `KN_<node>` (`0x17F000xx`) and `NMH_<node>` (`0x1B0000xx`) patterns for node `0x73`.
> - **PQ**: `vw_pq.dbc` describes the PQ **drivetrain** CAN. The RCD 330 uses the PQ **infotainment** CAN. The buses use different ID maps. The gateway changes the frame IDs. Only `3` of the `32` PQ VIP RX IDs appear in `vw_pq.dbc`.
>   - `0x470` `BSG_Kombi` (VIP bit usage matches: byte 0 bit 5 `Rueckfahrlicht`, byte 1 bits 0–3 doors, bit 5 `Heckdeckel`)
>   - `0x497` `Parkhilfe_01`
>   - `0x60E` `Einheiten_1`
>
>   The official PQ **infotainment** CAN DBC ([references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc](references/PQ35_46_ICAN_V3_6_9_F_20081104_ASR_V1_2.dbc), `235` messages / `2,084` signals) resolves **`29 / 32` PQ VIP RX IDs** and **`11 / 11` static TX IDs**. The official names include `0x661` `mRadio_4` and `0x361` `mRadio_3`. See [uhv-nar-analysis/pq-ican-dbc-and-rcd330-mapping.md](uhv-nar-analysis/pq-ican-dbc-and-rcd330-mapping.md) and [uhv-nar-analysis/bap-and-fis-cluster-protocol.md](uhv-nar-analysis/bap-and-fis-cluster-protocol.md) for the full cross-reference and VW's **KPB / BAP `LSG 0x2B` Secondary Display** PQ FIS menu protocol.

---

## 1. Executive Summary: What Actually Reaches the Cluster

| Feature / Cluster Domain | PQ Red Dot-Matrix (**DDP**) | PQ White/Color Maxi-DOT (**BAP**, `platform == 1`) | MQB Maxi-DOT / MFA+ / AID (**BAP**, `platform == 2`, verified in `5532` & `8.5.9.9` VIP) |
|---|---|---|---|
| **Protocol over CAN** | **None** — zero DDP CAN IDs (`0x261`/`0x263`/`0x680`/`0x6C0`) exist in any `vipImage.bin` | **11-bit BAP Audio (`LSG 0x31`) FSG ONLY** (`TX 0x66C` / `RX 0x67C`), plus 6-bit status in `0x661` | **29-bit BAP Telephone (`LSG 0x28`) FSG** (dual-channel `TX 0x17332810`/`11`, `RX 0x17332800`/`01`) + **25–26 ASG BAP LSGs** (`0x0F` MFA, `0x11` Clock, `0x13` UnitMaster, `0x0D` Personalization, etc.) + non-BAP `0x650` / `0x17F00073` |
| **Active Phone Calls (BT HFP & Apple CarPlay)** | Not sent | **YES — via BAP Audio (`LSG 0x31`) hijack!** Single priority call only: caller number (`≤48 B`, fallback `"Unknown number"`) + caller name (`≤48 B`) stuffed into `CurrentStation_Info` (`FctID 0x15`) with `ActiveSource` = `0x11` or `0x12` | **YES — native BAP Telephone (`LSG 0x28`):** up to **3** simultaneous calls (VIP clamps `opt/hmi`'s 6-slot payload to `3`), call start-time sync (`FctID 0x18`, BT HFP only), signal bars (`×20` → `0..100`), carrier name (`FctID 0x14`), battery (`×20` → `0..100`, `FctID 0x2B`), active user/device name (`"Apple CarPlay"` when active), mic mute (`FctID 0x22`), private/hands-free (`FctID 0x21`) |
| **Cluster Call Control (MFL / OK buttons → Answer, Hangup, Hold, Swap)** | None | **Not handled by PQ VIP** (MFL volume/track keys work via `0x5C1`, not BAP Telephone) | **YES (BT HFP only; disabled in `MobileServiceSupport` during CarPlay):** bidirectional BAP methods `HangUpCall` (`0x1D`), `AcceptCall` (`0x1E`), `CallHold` (`0x1F`), `ResumeCall` (`0x20`), `MPSwap` (`0x24`), `MPCallHoldAcceptWaitingCall` (`0x25`), plus `HandsFreeOnOff` (`0x21`) & `MicroMuteOnOff` (`0x22`) |
| **Cluster Phonebook / Call History Browsing & Dialing** | Not sent | **Not implemented** | **Disabled in both VIP and Linux:** `LSG 0x28` `FunctionList` (`0x6b932`/`0x9d47c`) omits `DialNumber` (`0x19`), `DialService` (`0x1A`), and all Phonebook/CallList FctIDs (`0x28..0x3F`); `opt/bt` has no BAP PBAP RX handler |
| **AM/FM Radio Station Name, Frequency, Presets** | Not sent | **NEVER sent** (`LSG 0x31` is Standby/Off whenever no call is active) | **NO cluster display (`LSG 0x31` Audio is completely absent from MQB VIP).** Raw tuned RF frequency + band + radio-on bit are transmitted on non-BAP `CAN 0x650` (`0x3adc6` → `0x3d0be`) for antenna/gateway suppression, but zero station name / RDS PS / RT / preset list is ever sent |
| **Media Track / Artist / Album (USB, SD, BT A2DP, CarPlay, AA)** | Not sent | **NEVER sent** | **NEVER sent** (`LSG 0x31` absent from MQB VIP; `VMediaProxy` only feeds BAP for CarPlay *phone calls*) |
| **Navigation Turn-by-Turn Arrows (CarPlay / Android Auto)** | Not sent | **NEVER sent** | **NEVER sent** (`LSG 0x32` Navigation completely absent from MQB VIP; `VAndroidAutoProxy::HandleNavigationReq` `0x384360` only ACKs focus over `0xDD:0x0D`) |
| **MFA / MFD Visibility Checkboxes, Trip Reset, Units, Clock, Language, Personalization** | Not sent | **Read-only (`Kombi → VIP → HMI`)**; PQ `vipImage.bin` drops all outbound HMI write commands | **YES — full bidirectional ASG BAP:** `LSG 0x0F` MFA checkboxes (`FctID 0x10`/`0x1B`) & trip reset (`FctID 0x11`), `LSG 0x13` UnitMaster language + 6 units (`FctID 0x10..0x16`), `LSG 0x11` Clock date/time/DST (`FctID 0x10`/`0x11`/`0x13`), `LSG 0x0D` Personalization (`FctID 0x24`/`0x26`/`0x27`), plus Kombi/gateway RX (`0x6B2` `Diagnose_01` date/time, `0x6B7` `Kombi_02`, `0x30B` `Kombi_01`, `0x643` `Einheiten_01`, `0x6AF`, `0x5F0` `Dimmung_01`, `0x5BF` MFL) |

> [!IMPORTANT]
> **Key Discovery #1 — Why Neither PQ Nor MQB Shows Radio/Media/Navigation on the Cluster:**
> - **PQ `vipImage.bin` (`5624_vw` & `5606_skoda`)** has **no** BAP Telephone (`LSG 0x28`) and **no** BAP Navigation (`LSG 0x32`). Instead, it implements a stripped-down **BAP Audio (`LSG 0x31`) FSG** (`CAN TX 0x66C` / `RX 0x67C`) with only 8 enabled `FctID`s (`0x01..0x04, 0x0E, 0x0F, 0x10, 0x15`) wired exclusively to the **phone-call handler** ([`0x2ffae`](decompiled/5624/vip/functions/0x2ffae.c) → [`0x4df8a`](decompiled/5624/vip/functions/0x4df8a.c)). When no call is active, `LSG 0x31` is put in Standby/Off.
> - **MQB `vipImage.bin` (`5532` unsigned `5.5.6.2` & `8.5.9.9` signed `CR222`)** completely drops `LSG 0x31` (Audio) and `LSG 0x32` (Navigation) — its **only** FSG (server) is native **29-bit BAP Telephone (`LSG 0x28`, `0x17332810`/`11` ↔ `0x17332800`/`01`)**, paired with `25` (`5532`) or `26` (`8.5.9.9`) ASG (client) LSGs for vehicle/cluster settings.

> [!NOTE]
> **VIP Image Platform Scope (No Dual-Platform PQ+MQB VIP Binary Exists):**
> Unlike Linux userspace (`opt/hmi`, `opt/bt`, `opt/vgw`), which is genuinely dual-platform at runtime (`VPowerProxy::GetPlatformType() == 1` PQ vs. `2` MQB), **every RH850 `vipImage.bin` Stage 2 application is compile-time single-platform** (identifiable by its `BAP_VER` middle token: **`337` = PQ**, **`321` = MQB**):
> - `5624_vw` (`VIPAP 5.5.6.1`, `VIPBL 2.0.4.0`, `BAP V2.25.337.120`, unsigned) & `5606_skoda` (`VIPAP 6.5.5.1`, `VIPBL 2.0.4.0`, `BAP V2.25.337.120`, unsigned): **Pure PQ** (`16` TX / `32` RX, 11-bit CAN only).
> - `5532` / `280B` (`VIPAP 5.5.6.2`, `VIPBL 2.0.4.0`, `BAP V2.25.321.123`, unsigned): Uses the **exact same unsigned Stage 0+1 bootloader (`0x0..0xFFFF`) as PQ `5624_vw`** (and its `stdplus.ini` lists `CUSTM_PQ=5532` & `CUSTM_MQB=5532`), which makes the firmware package look hybrid — **but its Stage 2 RH850 application (`0x10000..0x9FFFF`) is 100% pure MQB** (`41` TX / `65` RX, 29-bit `0x1733xxxx` BAP, zero PQ CAN IDs). Note that `VIPAP 5.5.6.2` was shipped by Visteon in **both** PQ and MQB builds: the RCD 780 dump's runtime `[VIP]` reported `PLAT=PQ`, `PARTSTR="6RD035187B "`, `VIPAP_VER=5.5.6.2`, `VIPBL_VER=2.0.4.0`, and **`BAP_VER=V2.25.337.12`** (PQ `337` — **not** `5532`'s MQB `321`).
> - `8.5.9.9` `CR222` (`5GD 035 280 C` / `5712`, `VIPAP 8.5.9.9`, `VIPBL 2.0.6.0`, `BAP V2.26.321.143`, RSA-2048 signed): **Pure MQB** (`0x40000..0xFFFFF`), identical CAN TX/RX table and `LSG 0x28` Telephone stack to `5532`, plus `LSG 0x2D` SoundSystem Amplifier and RTA/Climate additions.

---

## 2. End-to-End Architecture & IPC Routing (`opt/vgw`)

All cluster traffic crosses the SPI IPCL link between Linux (`opt/vgw`) and the Renesas RH850 VIP MCU (`vipImage.bin`). From `opt/vgw`'s static 5-byte routing tables (`extracted-fw/5624_vw/opt/vgw`, file offsets `0x321c..0x33c6`, byte-identical across all builds — see [ipc-and-vgw.md](ipc-and-vgw.md)):

```mermaid
flowchart LR
    subgraph Linux["i.MX6 Linux Userspace (Dual-Platform PQ + MQB)"]
        HMI["opt/hmi\nVBAPProxy / VBTProxy /\nVMediaProxy / VTimeProxy"]
        BT["opt/bt\n(ALPS HFP/PBAP/A2DP)"]
        EXLAP["opt/exlap"]
        VGW["opt/vgw\n(VMF ↔ SPI IPCL)"]
    end
    subgraph VIP["Renesas RH850 VIP MCU (Single-Platform Stage 2 APP)"]
        IPCL0C["IPCL 0x0C Handler\nPQ: 0x2ffae\nMQB: 0x468c8 (5532) / 0x76a88 (8599)"]
        BAP["BAP / CarIf Stack\nPQ: 5 LSGs (FSG 0x31)\nMQB: 28–29 LSGs (FSG 0x28 + 25–26 ASGs)"]
        CAN["RSCAN Driver\nPQ: 16 TX / 32 RX\nMQB: 41 TX / 65 RX"]
    end
    CLUSTER["Instrument Cluster\n(Kombi / Maxi-DOT / MFA+ / AID)"]

    HMI -- "VMF 0x8F:0x24" --> VGW
    BT  -- "VMF 0x8F:0x26" --> VGW
    VGW -- "IPCL 0x0C:0x01 / 0x0C:0x05" --> IPCL0C
    IPCL0C --> BAP --> CAN
    CAN -- "PQ: 0x66C (LSG 0x31), 0x661\nMQB: 0x17332810/11 (LSG 0x28),\n0x17330F00/1100/1300/0D00, 0x650" --> CLUSTER
    CLUSTER -- "PQ: 0x67C, 0x65D, 0x653, 0x470, 0x5C1\nMQB: 0x17332800/01, 0x1733xx10,\n0x6B2/6B4/6B7/6AF, 0x5F0, 0x5BF" --> CAN
    CAN --> BAP --> VGW
    VGW -- "VMF 0x70:0x01 / 0xA2:*" --> HMI
    VGW -- "VMF 0x1E:0x01 (unused by VIP)" -.-> BT
    VGW -- "VMF 0xC6:0x00" --> EXLAP
```

### Cluster-Relevant `opt/vgw` Routes (Identical Across `5624`, `5606`, `5532`, `RCD 780`, `8.5.9.9`)

| Direction | VMF `(Group, Sub)` | SPI IPCL `(Group, Sub)` | Producers / Consumers | Role |
|---|---|---|---|---|
| **TX** (Linux → VIP) | `(0x8F, 0x24)` | `(0x0C, 0x01)` | `opt/hmi` (`VBAPProxy`, `VSystemTimeCalendarProxy`) → VIP (PQ `0x2ffae` / MQB `0x468c8` / `0x76a88`) | Primary BAP channel: calls (`0x6F`), MQB BT/CarPlay telemetry (`0x5D..0x79`), MQB MFA/units/clock/language/personalization/car settings, OPS/RVC popup (`0x49`) |
| **TX** (Linux → VIP) | `(0x8F, 0x25)` | `(0x0C, 0x03)` | `opt/hmi` (`VDiagProxy`) → VIP | BAP diagnostic/EOL commands |
| **TX** (Linux → VIP) | `(0x8F, 0x26)` | `(0x0C, 0x05)` | `opt/bt` ([`0xdaa8`](decompiled/5624/services/bt/functions/0xdaa8.c)) → VIP (enters **same** `IPCL 0x0C` switch as `0x0C:0x01`) | Direct Bluetooth daemon BAP feed: on MQB, VIP uses `param_2 == 5` to distinguish BT HFP (`source=3`) from HMI CarPlay (`param_2 == 1`, `source=2`) and handles `0x53`, `0x5E`, `0x5F`, `0x62`, `0x6C`, `0x6D` (§4.3) |
| **TX** (Linux → VIP) | `(0x8F, 0x2F)` | `(0x0C, 0x07)` | `opt/exlap` → VIP | EXLAP / CarIf version query (`[0x00]` → reply `IPCL 0x0C:0x08`) |
| **TX** (Linux → VIP) | `(0x8F, 0x29)` / `(0x8F, 0x2B)` / `(0x8F, 0x30)` | `(0x06, 0x02)` / `(0x06, 0x09)` / `(0x06, 0x0D)` | `opt/hmi` / services → VIP | Network status (PQ `0x06:0x02 sub 0x04` sets CAN `0x661` bit 2; `0x06:0x0D` sends HMI startup & SAFE Code lock state) |
| **RX** (VIP → Linux) | `(0x70, 0x01)` | `(0x0C, 0x02)` | VIP (PQ `0x303a0` / MQB `0x43376`, `0x48ce4`, `0x48e58` / `0x73434`, `0x78f24`, `0x79098`) → `opt/hmi` (`VBAPProxy::RecieveVmfMsg` [`0xb9970`](decompiled/5624/hmi/functions/0xb9970.c)) | **All** BAP status updates & cluster Telephone commands (`0x62..0x66`, `0x6C`, `0x6D`, `0x6F`, `0x71..0x73`), OPS/RVC, MFA/Clock/Units/Car status, Car Menu adaptation (`0x70`) |
| **RX** (VIP → Linux) | `(0x1E, 0x01)` | `(0x0C, 0x06)` | *(Never emitted by PQ or MQB VIP)* → `opt/bt` ([`0x11970`](decompiled/5624/services/bt/functions/0x11970.c)) | Reserved route; verified unused in all four decompiled VIP binaries (`5624`, `5606`, `5532`, `8.5.9.9`) — cluster call actions always go via `0x0C:0x02` → `VBAPProxy` → `VBTProxy` → `0x22` |
| **RX** (VIP → Linux) | `(0xC6, 0x00)` | `(0x0C, 0x08)` | VIP (PQ `0x303a0` / MQB `0x48fbe`, `0x491b8` / `0x791fe`, `0x793f8`) → `opt/exlap` ([`0xd4e4`](decompiled/5624/services/exlap/functions/0xd4e4.c)) | Raw CAN vehicle telemetry (`LSG 0x89`/`0x8A`: PQ 51 props, MQB 59 props) for EXLAP smartphone apps |
| **RX** (VIP → Linux) | `(0xA2, 0x00..0x09)`, `(0x10, 0x06)` | `(0x06, 0x00..0x0C)` | VIP → `opt/hmi` / `opt/pwr_agent` | Vehicle & Kombi CAN telemetry (speed, RPM, clamps, light/temp/RHD, Kombi RTC clock, Kombi language, odometer, doors, BEM warnings) |

---

## 3. PQ Platform (`platform == 1`): Complete RH850 VIP CAN & BAP Analysis

### 3.1 Complete CAN TX & RX Table in PQ `vipImage.bin` (`5624_vw` & `5606_skoda`)

The PQ RH850 RSCAN driver (`0x28a8c`, `0x29148`, `0x2938e`) uses a **16-entry static TX table** at `0x5922c` (`5624_vw`) / `0x58ad4` (`5606_skoda`) — **all 16 TX CAN IDs are identical between `5624` and `5606`** — and a **32-handle RX table** (41-slot hash table at `0x5936c`).

#### All 16 PQ CAN TX Handles (`0x5922c`)

| TX Handle | CAN ID | DLC | RAM Buffer | Periodic / Trigger | Purpose |
|---:|---|---:|---|---|---|
| `TX[0]` | `0x6CB` | 8 | `0xFEE010F0` | On demand | BAP TX buffer (unused by active 3-channel table `0x59828`) |
| `TX[1]` | **`0x6C7`** | 8 | `0xFEE010E8` | BAP ch 2 (`0x46906`) | **BAP `LSG 0x2D` (SoundSystem / External Amplifier)** — ASG TX (paired with RX `0x6D8`) |
| `TX[2]` | **`0x67A`** | 8 | `0xFEE010E0` | BAP ch 1 (`0x46906`) | **BAP `LSG 0x0A` (ParkPilot / OPS)** — ASG TX (paired with RX `0x6DA` / `0x678`) |
| `TX[3]` | **`0x66C`** | 8 | `0xFEE010FC` | BAP ch 0 (`0x46906`) & init (`0x4c9f6`) | **BAP `LSG 0x31` (Audio — Cluster / Maxi-DOT)** — **FSG TX** (paired with RX `0x67C`) |
| `TX[4]` | **`0x661`** | 8 | `0xFEE01188` | Periodic (`0x597a8[0]`) + change (`0x2a72e`) | **PQ `mRadio_1` radio status frame** — 6 status bits in byte 0 only; bytes 1–7 always `0x00` (§3.4) |
| `TX[5]` | `0x439` | 8 | `0xFEE00760` | NM ring (`0x2ad2a`) | PQ Network Management (`NMH_Radio`) |
| `TX[6]` | **`0x361`** | 5 | `0xFEE01180` | Periodic (`0x597a8[1]`) | **PQ `mRadio_2` frame** — zeroed at init (`0x2a036`) and **never written** by any function |
| `TX[7..8]` | `0x301`, `0x300` | 8 | `0xFEE011A8` / `0x11A0` | Diag | TP 2.0 / diagnostic channels |
| `TX[9..10]` | `0x252` | 7 | CB `0x2d184` / `0x2d128` | TP 2.0 (`0x2c8a4`) | KWP2000 / TP 2.0 channel setup & keepalive |
| `TX[11]` | `0x6D7` | 8 | `0xFEE010B4` | BAP debug (`0x465ea`/`0x4854c`) | BAP diagnostic / trace TX (paired with RX `0x6D6`) |
| `TX[12..15]` | `0x7FF` (dyn) | 8 | `0xFEE010C4..11D0` | Dynamic (`0xfedeb2a0`) | Dynamic TP 2.0 KWP2000 diagnostic response IDs |

> **DDP Confirmation:** Not a single DDP CAN ID (`0x261`, `0x263`, `0x680`, `0x681`, `0x6C0`, `0x6C1`) appears anywhere in any `vipImage.bin`. PQ cars with red dot-matrix (DDP-only) instrument clusters receive zero display data from the RCD 330.

#### Cluster-Relevant PQ CAN RX Handles (`0x5936c` / `0x594b0`)

| RX Handle | CAN ID | DLC | Callback / Consumer | Purpose |
|---:|---|---:|---|---|
| `RX[24]` | **`0x67C`** | 2–8 | `0x2df9a` → `0x47a46` (`LSG 0x31`) | **BAP `LSG 0x31` (Audio) requests from PQ Maxi-DOT / Kombi ASG** |
| `RX[21]`, `RX[25]` | `0x6DA`, `0x678` | 2–8 | `0x2df9a` → `0x47a46` (`LSG 0x0A`) | BAP ParkPilot / OPS FSG status |
| `RX[22]` | `0x6D8` | 2–8 | `0x2df9a` → `0x47a46` (`LSG 0x2D`) | BAP External Amplifier / SoundSystem FSG status |
| `RX[23]` | `0x6D6` | 2–8 | `0x2df9a` → `0x465ea` | BAP debug / diagnostic RX |
| `RX[0]` | `0x65D` | 8 | `0x445ea` → `0x2d670` / `0x2d70a` / `0x2e126` | **Kombi odometer & RTC date/time** (`0xFEE010BC..10C3` → `IPCL 0x06:0x07` & `0x06:0x0C sub 3`) |
| `RX[2]` | `0x653` | 4 | `0x4461a` → `0x2d360` | **Kombi cluster language & BEM info** (`0xFEE01128..112B` → `IPCL 0x06:0x08`) |
| `RX[4]` | `0x635` | 3 | `0x44632` → `0x2d554` | Illumination dimmer / night mode (`0xFEE0111C..111E` → `IPCL 0x06:0x06`) |
| `RX[11]` | `0x5C1` | 4 | MFL handler | **Multifunction Steering Wheel (MFL)** buttons (Vol +/-, Track Next/Prev, Phone, Voice/Mute) |
| `RX[15]` | `0x527` | 8 | `0x44692` → `0x2d554` | Exterior temperature & unit (`0xFEE01134..113B` → `IPCL 0x06:0x06`) |
| `RX[17]` | `0x470` | 2 (DBC: 5) | `0x446aa` → `0x2d7ba` / `0x2d360` | **`BSG_Kombi`** — door states & reverse/trunk (`0xFEE01118..1119` → `IPCL 0x06:0x0C sub 4`). VIP keeps bytes 0–1 only: byte 0 bit 5 `Rueckfahrlicht` (`0x2e858`), byte 1 bits 0–3 `Fahrertuer` / `Beifahrertuer` / `Tuer_hinten_links` / `_rechts` (`0x2e76c`, `0x2e75c`, `0x2e73c`, `0x2e74c`), byte 1 bit 5 `Heckdeckel_geoeffnet` (`0x2e8ee`) |
| — | `0x497`, `0x60E` | 8, 2 | — | Also in the PQ RX table: **`Parkhilfe_01`** (PDC status / OPS trigger, see [coding.md](coding.md)) and **`Einheiten_1`** (`MFA_v_Einheit_02` speed unit) |
| `RX[5..7, 14, 27, 30, 31]` | `0x629/62B/62D`, `0x555`, `0x523`, `0x367`, `0x369` | 6–8 | `0x2df9a` → `0x4681e` (`0x4b804`) | Raw CAN telemetry mapped to virtual `LSG 0x89`/`0x8A` → `IPCL 0x0C:0x08` → `VMF 0xC6:0x00` → `opt/exlap` |

---

### 3.2 All 5 BAP LSGs Inside PQ `vipImage.bin` (`0x5d354` & `0x5cd90..0x5ce50`)

The PQ VIP BAP stack ([`0x45e66`](decompiled/5624/vip/functions/0x45e66.c)) initializes exactly **5** CarIf LSG objects (`0xFEE011E0`..`0xFEE012B0`, stride `0x34`) and a **73-entry (`0x49`) property tree** at `0x5d354` (searched by [`0x4aeac`](decompiled/5624/vip/functions/0x4aeac.c)):

| # | LSG ID | Role | CAN TX / RX | Property IDs (`0x5d354`) | Purpose |
|---:|---|---|---|---|---|
| 0 | `0x0A` | **ASG** | `0x67A` / `0x6DA`, `0x678` | `0x8A, 0x8C..0x93, 0x98..0x9A` (12) | ParkPilot / OPS (2 profiles: 19-fct & 36-fct) |
| 1 | `0x2D` | **ASG** | `0x6C7` / `0x6D8` | `0x257, 0x262..0x263, 0x266..0x268, 0x26B..0x26D` (9) | External SoundSystem Amplifier (Dynaudio/Fender/Beats, enabled when Coding Byte 1 `== 0x02`) |
| 2 | `0x89` | **Virtual** | RX-only raw CAN (`0x4b804`) | `0x2AA..0x2EA` (48, 8 B each) | Vehicle CAN signals forwarded to `opt/exlap` via `IPCL 0x0C:0x08` |
| 3 | `0x8A` | **Virtual** | RX-only / date (`0x48b76`) | `0x2FC, 0x2FD, 0x303` (3, 8/24 B) | Vehicle CAN / calendar date (`5624` added date sync in `0x2e126`) forwarded to `opt/exlap` |
| 4 | **`0x31`** | **FSG** | **`0x66C` / `0x67C`** | **`0x009F` (`FctID 0x15`, `116 B`, setter `0x4df8a`)** | **BAP Audio FSG — the ONLY cluster-facing FSG on PQ!** |

Notice that **`LSG 0x28` (Telephone)**, **`LSG 0x32` (Navigation)**, **`LSG 0x0F` (MFA/MFD)**, **`LSG 0x11` (Clock)**, **`LSG 0x13` (UnitMaster)**, and **`LSG 0x01` (Climatronic)** are **completely absent** from PQ `vipImage.bin`.

---

### 3.3 How PQ Maxi-DOT Displays Phone Calls via BAP Audio (`LSG 0x31`)

#### Initialization (`0x4e12c` & `0x4c9f6`)
When the PQ VIP starts `LSG 0x31` ([`0x4e12c`](decompiled/5624/vip/functions/0x4e12c.c)), although the ROM descriptor (`0x5ce20`) lists 17 FctID slots (`0x01..0x04, 0x0E..0x15, 0x17, 0x18, 0x1A..0x1C`), `0x4e12c` enables **only 8 FctIDs** in the BAP `FunctionList` (`FctID 0x03`):

| FctID | BAP Audio Name | Initial Value Set by `0x4e12c` | Updated at Runtime? |
|---:|---|---|---|
| `0x01` | `GetAll` | Enabled | Responds to cluster `GetAll` |
| `0x02` | `BAP_Config` | Enabled (ROM `0x5ce20`) | Startup/Reset (`0x4c9f6` sends `[0x40, 0x00, 0x02, 0x0A]` on `0x66C`) |
| `0x03` | `FunctionList` | 8-byte bitmask for `{0x01..0x04, 0x0E, 0x0F, 0x10, 0x15}` | Static |
| `0x04` | `HeartbeatConfig` | Enabled | Static |
| `0x0E` | `FSG_Setup` | `0xFF` (`0x4c6c2`) | Never updated |
| `0x0F` | `FSG_OperationState` | `0x01` (**Standby / Off**) | **`0x4df8a` only** (`0x00` during call, `0x01` when idle) |
| `0x10` | `ActiveSource` | `00 00 00 00` (`0x5e330`) | **`0x4df8a` only** (`0x11` or `0x12` during call, `0x00` when idle) |
| `0x15` | `CurrentStation_Info` | `00 00 00 00 00 00` (`0x5e334`) | **`0x4df8a` only** (caller number + caller name) |

All media/radio FctIDs in `DF 3.1` (`0x11` `SourceText`, `0x12` `Volume`, `0x13` `Mute`, `0x14` `SourceState`, `0x16` `List`, `0x17` `DedicatedAudioControl`, `0x18` `GeneralInfoSwitches`, `0x1A` `Announcement`, `0x1B` `AnnouncementOk`, `0x1C` `StatusMessage` — see [bap-protocol-reference.md](bap-protocol-reference.md)) are **disabled** and never written anywhere in PQ `vipImage.bin`.

#### End-to-End PQ Call Wire Path (`HMI 0xb544c` → `VIP 0x2ffae` → `0x4df8a` → `CAN 0x66C`)

1. **HMI priority selection (`VBAPProxy` [`0xb544c`](decompiled/5624/hmi/functions/0xb544c.c))**:
   - Triggered by `VBTProxy` ([`0xcb140`](decompiled/5624/hmi/functions/0xcb140.c) lines 1346, 1399), `VMediaProxy` for Apple CarPlay ([`0xd91d4`](decompiled/5624/hmi/functions/0xd91d4.c), [`0xdbfec`](decompiled/5624/hmi/functions/0xdbfec.c)), or VIP refresh (`case 0x6f` in [`0xb9970`](decompiled/5624/hmi/functions/0xb9970.c) line 1655).
   - Calls `VPowerProxy::GetPlatformType()` (`0x5a0a0`). When `platform == 1` (PQ):
     - Always sends a **fixed `0x6b`-byte (`107` B) single-call payload** on `VMF(0x8F, 0x24)` → `IPCL(0x0C, 0x01)` with sub-opcode `0x6f`.
     - If `num_calls == 2`, picks the higher-priority call (`5/6` incoming/waiting > `3/4` dialing/alerting > `1` active > `2` held). If `num_calls >= 3`, scans up to 6 slots and prefers the last slot in state `5` or `6`, otherwise slot `0`.
   - Single-call payload layout (`param_3` seen by VIP `0x2ffae`):
     - `[0] = 0x6f` (sub-opcode)
     - `[1] = call_id` (`call[0]`)
     - `[2] = call_state` (`call[1]`: `0`=idle, `1`=active, `2`=held, `3`=dialing, `4`=alerting, `5`=incoming, `6`=waiting)
     - `[3] = call_type` (`call[2]`), `[4] = call_direction` (`call[3]`)
     - `[5] = number_len` (clamped `≤ 0x1e` = 30 B by HMI; VIP clamps `≤ 0x30` = 48 B)
     - `[6..0x23]` = `number[30]` (UTF-8 / ASCII phone number)
     - `[0x24..0x28]` = call metadata (`[0x25]` = total active call count on MQB, `[0x26..0x28]` flags/duration)
     - `[0x29] = fullname_len` (clamped `≤ 0x41` = 65 B by HMI; VIP clamps `≤ 0x30` = 48 B)
     - `[0x2a..0x6a]` = `fullname[65]` (UTF-8 contact name)
2. **PQ VIP IPCL handler ([`0x2ffae`](decompiled/5624/vip/functions/0x2ffae.c) lines 150–202)**:
   - Accepts `IPCL(0x0C, 0x01)` (from HMI) or `IPCL(0x0C, 0x05)` (from `opt/bt`) when `param_3[0] == 0x6f`.
   - Builds a 116-byte (`0x74`) struct on stack (`auStack_ec`):
     - `+0x00..0x2F` (`48 B`): `caller_name` from `param_3 + 0x2a` (if `param_3[0x29] >= 2`, clamped `≤ 48 B`; else empty)
     - `+0x30..0x5F` (`48 B`): `caller_number` from `param_3 + 6` (if `param_3[5] >= 2`, clamped `≤ 48 B`; **if `< 2`, substitutes literal `"Unknown number"`**, length `15`)
     - `+0x60` (`bStack_8c`): `caller_name_len`, `+0x61` (`bStack_8b`): `caller_number_len`
     - `+0x64` (`uStack_88`): remapped call state:

       | Input `param_3[2]` (HMI/BT Call State) | Internal `uStack_88` | BAP `LSG 0x31` `FctID 0x0F` (`FSG_OperationState`) | BAP `LSG 0x31` `FctID 0x10` (`ActiveSource`) |
       |---:|---:|---|---|
       | `0` (Idle / No call) | `0` (also zeroes both lengths) | `0x01` (**Standby / Off**) | `00 00 00 00` (No source) |
       | `5` (Incoming) / `6` (Waiting) | `1` | `0x00` (**Normal Operation**) | **`12 00 00 00`** (BAP Audio source `0x12`: Incoming Phone / Ring) |
       | `1` (Active) | `2` | `0x00` (**Normal Operation**) | **`11 00 00 00`** (BAP Audio source `0x11`: Active Phone / Call) |
       | `3` (Dialing) / `4` (Alerting) | `3` | `0x00` (**Normal Operation**) | **`11 00 00 00`** |
       | `2` (Held) | `5` | `0x00` (**Normal Operation**) | **`11 00 00 00`** |

   - Calls `FUN_ram_0004579e(0x9f, auStack_ec)` → [`0x4df8a`](decompiled/5624/vip/functions/0x4df8a.c).
3. **BAP `LSG 0x31` encoder ([`0x4df8a`](decompiled/5624/vip/functions/0x4df8a.c))**:
   - Emits `BAP Status` (wire `OpCode 4`, periodic `HeartbeatStatus` `OpCode 3`) on `CAN 0x66C` for `FctID 0x0F`, `FctID 0x10`, and `FctID 0x15` (`NowPlaying` / `CurrentStation_Info`).
   - Wire format of `FctID 0x15` payload (`DAT_ram_fedec258`, always segmented per `DF 3.1` `byteSequence` rule):
     ```text
     [name_len (1 B)] [caller_name (name_len B)] [number_len (1 B)] [caller_number (number_len B)] [0x00 (empty 3rd string)] [0x00, 0x00, 0x00 (3 trailing status bytes)]
     ```

#### Everything PQ `vipImage.bin` Silently Drops
Because [`0x2ffae`](decompiled/5624/vip/functions/0x2ffae.c) is the **sole** handler for `IPCL 0x0C` (per handler table `0x56878`), any `IPCL(0x0C, 0x01)` or `IPCL(0x0C, 0x05)` packet whose first byte is **not** in `{0x01, 0x49, 0x57, 0x68, 0x6F, 0x72}` returns immediately:
- `0x01` → `0x4579e(0x9a)` (OPS mute), `0x49` → `0x45806(0x8a)` (OPS/RVC popup), `0x57` → ACK `0x69` (HMI startup + OPS/Amp dump), `0x68` → replies `0x67` (`"V2.25.337.120"`) and `0x68` (`"20140410_BAP_v1.7.1"`), `0x6F` → `0x4579e(0x9f)` (PQ single-call via `LSG 0x31`), `0x72` → ACK `0x6B` (HMI exit).
- Consequently, **all** MQB Telephone opcodes and **all** MFA/Clock/Units/Language/Car-Setup writes are silently ignored on PQ.

---

### 3.4 Non-BAP PQ Radio Status Frame (`CAN 0x661`, `mRadio_1`)

Updated by [`0x2d952`](decompiled/5624/vip/functions/0x2d952.c) via bit-setters `0x45090..0x4525a` on `DAT_ram_fee01188` (`TX[4]`, DLC 8, bytes `1..7` always `0x00`):

| Byte 0 Bit | Setter VA | Source Condition (`0x2d952`) | Meaning |
|---:|---|---|---|
| Bit 0 (`0x01`) | [`0x45090`](decompiled/5624/vip/functions/0x45090.c) | VIP power state `0x15c64() ∈ {3, 6, 12}` | Radio active / audio on |
| Bit 1 (`0x02`) | [`0x450ce`](decompiled/5624/vip/functions/0x450ce.c) | Same as Bit 0 | Radio active mirror |
| Bit 2 (`0x04`) | [`0x45110`](decompiled/5624/vip/functions/0x45110.c) | `DAT_ram_fee00058 == 1` (written by `IPCL 0x06:0x02 sub 0x04` → `0x2d282`) | Audio/phone active status flag from Linux |
| Bit 3 (`0x08`) | [`0x45152`](decompiled/5624/vip/functions/0x45152.c) | Hardcoded `0` | Unused |
| Bit 6 (`0x40`) | [`0x45218`](decompiled/5624/vip/functions/0x45218.c) | `DAT_ram_fee00060 != 1` (`0x2dec4`) | Clamp / sleep readiness flag |
| Bit 7 (`0x80`) | [`0x4525a`](decompiled/5624/vip/functions/0x4525a.c) | `0x242de(0xff00)` DTC count `!= 0` | Radio DTC stored indicator |

`TX[6]` (`CAN 0x361`, DLC 5, `0xFEE01180`) is zeroed on init (`0x2a036`) and never written.

---

## 4. MQB Platform (`platform == 2`): Complete RH850 VIP & Linux Cluster Integration

Verified directly across both decompiled MQB RH850 VIP images:
- **Unsigned MQB `5532` (`VIPAP 5.5.6.2`, `BAP V2.25.321.123`)**: [docs/decompiled/diff-5624vs5532/vip/README.md](decompiled/diff-5624vs5532/vip/README.md) (`3,796` funcs; Stage 2 APP `0x10000..0x9FFFF`)
- **Signed MQB `8.5.9.9` `CR222` (`VIPAP 8.5.9.9`, `BAP V2.26.321.143`)**: [docs/decompiled/diff-5624vs8599/vip/README.md](decompiled/diff-5624vs8599/vip/README.md) (`3,897` funcs; Stage 2 APP `0x40000..0xFFFFF`)

### 4.1 Complete CAN TX (`41` Handles) & RX (`65` Handles) Architecture in MQB `vipImage.bin`

The MQB RSCAN driver (`5532`: [`0x41b40`](decompiled/diff-5624vs5532/vip/functions/0x41b40.c) / [`0x421fe`](decompiled/diff-5624vs5532/vip/functions/0x421fe.c) / [`0x423f4`](decompiled/diff-5624vs5532/vip/functions/0x423f4.c); `8.5.9.9`: [`0x71b44`](decompiled/diff-5624vs8599/vip/functions/0x71b44.c) / [`0x72202`](decompiled/diff-5624vs8599/vip/functions/0x72202.c) / [`0x723f8`](decompiled/diff-5624vs8599/vip/functions/0x723f8.c)) uses **100% identical CAN TX and RX IDs** in `5532` and `8.5.9.9` (TX table `0x75478` / `0xa7480`, 41 handles; RX 11-bit hash table `0x7570c` / `0xa7714`, 31 IDs; RX 29-bit hash table `0x75760` / `0xa7768`, 34 IDs).

#### All 41 MQB CAN TX Handles (`5532` @ `0x75478` / `8.5.9.9` @ `0xa7480`)

| TX Handle(s) | CAN ID(s) | Format / DLC | Purpose |
|---|---|---|---|
| **`TX[4]`, `TX[3]`** | **`0x17332810`, `0x17332811`** | EXT 29-bit / 8 | **BAP `LSG 0x28` (Telephone) — the ONLY FSG TX!** Dual channels (`0x17332810` primary Kombi/Maxi-DOT + `0x17332811` secondary ASG/HUD; paired with RX `0x17332800` / `0x17332801`) |
| **`TX[14]`** | **`0x17330F00`** | EXT 29-bit / 8 | **BAP `LSG 0x0F` (MFA / MFD / BCmE)** — ASG TX (paired with RX `0x17330F10`) |
| **`TX[33]`** | **`0x17331100`** | EXT 29-bit / 8 | **BAP `LSG 0x11` (Clock / Date / DST)** — ASG TX (paired with RX `0x17331110`) |
| **`TX[32]`** | **`0x17331300`** | EXT 29-bit / 8 | **BAP `LSG 0x13` (UnitMaster — Cluster Language & Units)** — ASG TX (paired with RX `0x17331310`) |
| **`TX[16]`** | **`0x17330D00`** | EXT 29-bit / 8 | **BAP `LSG 0x0D` (DoorLocking & Personalization)** — ASG TX (paired with RX `0x17330D10`) |
| `TX[1..2, 5..13, 15, 17..23, 31, 34..35]` | `0x1733<LSG>00` (`LSG ∈ {01, 02, 03, 05, 07, 08, 09, 0A, 0C, 0E, 10, 12, 17, 19, 1A, 1B, 1F, 22, 26, 27, 2D, 3A}`) | EXT 29-bit / 8 | Remaining **22 ASG BAP channels** (Climate, AuxHeater, Energy, ACC, Seat/Display, IntLight, ExtLight, ParkPilot/OPS, Mirrors/Wipers, TPMS, Service, Car/FPA, Lane/Side/Front Assist, VZE, MKE, Hybrid, CarStatus, SoundSystem `0x2D`, Ambient) |
| `TX[30]` | `0x1733FF30` | EXT 29-bit / 8 | BAP debug / trace TX (paired with RX `0x1733FF20`) |
| **`TX[28]`** | **`0x650`** | STD 11-bit / 8 | **MQB `Radio_01` (name not in the reference DBC) / Tuner RF Frequency frame** (`0x3d0be` + `0x3adc6`, §4.5) — radio active bit, 14-bit tuned FM/AM frequency, band, seek/mute flag (no RDS station text) |
| **`TX[29]`** | **`0x17F00073`** | EXT 29-bit / 8 | **MQB Infotainment node status (`KN_Infotainment` by the DBC's `KN_<node>` pattern) / clamp / DTC flag frame** (`0x3d0be`, §4.5) |
| `TX[27]` | `0x1B000073` | EXT 29-bit / 8 | MQB Network Management (`NMH_Infotainment` by the DBC's `NMH_<node>` pattern, `0x407f6`) |
| `TX[24]`, `TX[25]`, `TX[26]`, `TX[0]` | `0x12DD546E`, `0x481`, `0x7DD`, `0x1BFF9A14` | EXT / STD / 8 | UDS diagnostic response (`J794`, paired with `0x773`/`0x700`), gateway / display / BEM sync |
| `TX[36..40]` | `0x7FF` (dyn) | STD 11-bit / 8 | 5 dynamic diagnostic TX slots (`0xfedf4f90` / `0xfedf5088`) |

> **MQB `LSG 0x31` & `LSG 0x32` Absence Confirmed on Wire:** Neither `0x173331xx` (BAP Audio) nor `0x173332xx` (BAP Navigation) exists anywhere in `5532` or `8.5.9.9` `vipImage.bin`. Likewise, zero PQ 11-bit BAP IDs (`0x66C`, `0x67C`, `0x661`, `0x361`) exist.

#### Cluster-Relevant MQB CAN RX Handles (`5532` @ `0x7570c`/`0x75760` / `8.5.9.9` @ `0xa7714`/`0xa7768`)

| RX Handle(s) | CAN ID(s) | Format / DLC | Consumer (`5532`) | Purpose |
|---|---|---|---|---|
| **`RX[37]`, `RX[36]`** | **`0x17332800`, `0x17332801`** | EXT / 8 | BAP stack → `0x6be74` / `0x6bf20` | **BAP `LSG 0x28` (Telephone) requests & call-control commands from MQB Cluster / HUD** |
| **`RX[50]`, `RX[48]`, `RX[46]`, `RX[52]`** | **`0x17330F10`, `0x17331110`, `0x17331310`, `0x17330D10`** | EXT / 8 | BAP stack → `0x43376` | BAP FSG status from Cluster MFA (`0x0F`), Clock (`0x11`), UnitMaster (`0x13`), DoorLocking/Personalization (`0x0D`) |
| `RX[34..35, 38..45, 47, 49, 51, 53..62]` | `0x1733<LSG>10` (plus `0x17330A11`) | EXT / 8 | BAP stack | Remaining 22 ASG BAP FSG replies (note `0x17332D10` SoundSystem is wired in `8.5.9.9` CarIf tree, unused in `5532` tree) |
| **`RX[6]`** | **`0x6B2`** | STD / 8 | `0x51bca` → `0x3e692`/`0x3e69e`/`0x3e6ba` | **`Diagnose_01`** (sent by the gateway): `KBI_Kilometerstand` `8:20`, RTC `UH_Jahr`/`Monat`/`Tag`/`Stunde`/`Minute`/`Sekunde` `28..60`, and byte 0 `DGN_Verlernzaehler` (`0x3e6ba`); e.g. `0x3e69e` returns `UH_Minute` (`byte6 >> 1 & 0x3F`) — also read by `0x468c8`/`0x48efa` to compute BAP Telephone `CallDurationSync` (`FctID 0x18`) start timestamps! |
| **`RX[4]`** | **`0x6B7`** | STD / 8 | `0x517a0` → `0x519ce` | **`Kombi_02`**: odometer `KBI_Kilometerstand`, standing time `KBI_Standzeit_02` (the field `0x519ce` change-detects), tank level, filtered outside temperature (`0.5 °C`, `−50` offset) |
| **`RX[5]`** | **`0x6B4`** | STD / 8 | `0x517b8` → `0x51a50` | **`VIN_01`** — VIN, multiplexed on `VIN_01_MUX` (byte 0 bits 0–1, pages `0..2`, 7 bytes each into `0xFEE01990` / `1998` / `19A0`); not an odometer/language frame |
| **`RX[7]`** | **`0x6AF`** | STD / 8 | `0x51dca` | Not in the reference DBC; only byte 0 bit 0 is change-detected |
| `RX[28]`, `RX[25]` | `0x30B`, `0x394` | STD / 8 | `0x51890` → `0x523b0`, `0x51878` → `0x5235c` | **`Kombi_01`** (`KBI_MFA_v_Einheit_01`, `KBI_V_Digital`, `KBI_angez_Geschw`) and **`WBA_03`** (gear selector `WBA_Fahrstufe_02`) |
| — | `0x643` | STD / 8 | *(handler not mapped)* | **`Einheiten_01`** in the RX table: cluster date/pressure/distance/temperature/time/consumption/volume units and `KBI_Einheit_Sprache` (cluster language, byte 2) |
| **`RX[15]`** | **`0x5BF`** | STD / 4 | `0x51fba` → `0x3e32a` | **MQB MFL** (Multifunction Steering Wheel buttons & thumbwheel) |
| **`RX[14]`** | **`0x5F0`** | STD / 8 (VIP reads 2) | `0x517e8` / `0x51f3a` → `0x3e2f4` | **`Dimmung_01`** — `DI_KL_58xd` (byte 0), `DI_KL_58xs` (`8:7`, %), `DI_Display_Nachtdesign` (bit 15); the first two correspond to the MQB `CL_58d` / `CL_58s` bytes of `VMF 0xA2:0x05` |
| `RX[23]` | `0x3C0` | STD / 4 | `0x51848` → `0x522b0` | **`Klemmen_Status_01`** — `ZAS_Kl_S` (bit 16) and `ZAS_Kl_15` (bit 17) |
| `RX[18]`, `RX[19]`, `RX[20]` | `0x3DC`, `0x3DB`, `0x3DA` | STD / 8 | `0x5211e`, `0x51800` → `0x52194`, `0x51818` → `0x521e0` | **`Gateway_73`** (DBC: `GE_Fahrstufe`, `EPB_Status`; the VIP reads bit 8 and bytes 2–3, which the DBC leaves undefined), **`Gateway_72`** (VIP reads bit 38 `BCM1_RFahrlicht_Fzg_Anf` = reversing-light request; likely the input behind the `RflReceived` RVC state), and `Gateway_71` (not in the DBC). Together: reverse gear, speed, handbrake, OPS/RVC visibility |
| `RX[63..64]` | `0x773`, `0x700` | STD / 8 | `0x3fe8e` | MQB UDS physical (`0x773`) and functional (`0x700`) diagnostic requests (`J794`) |

---

### 4.2 Complete MQB BAP LSG Inventory (`28` LSGs in `5532`, `29` in `8.5.9.9`)

The MQB CarIf property tree (`5532`: `0x8c6d0`, `232` entries; `8.5.9.9`: `0xbe750`, `243` entries; stride `0x2c`, byte `+2` = LSG ID, byte `+3` = FctID) registers **28 LSG objects** (`0xFEE019D8..0xFEE01FC0`, stride `0x38`) in `5532` and **29 LSG objects** (`0xFEE019D0..0xFEE01FF0`) in `8.5.9.9`. Each ASG LSG is dynamically enabled/disabled at runtime from the 60-byte Car Menu adaptation list (`DAT_ram_fee005e8 + lsg`, synced to HMI as `IPCL 0x0C:0x02 sub 0x70`) inside [`0x3d382`](decompiled/diff-5624vs5532/vip/functions/0x3d382.c) (`8.5.9.9` equivalent).

| LSG ID | Role | CAN TX / RX | Props (`5532` / `8.5.9.9`) | Cluster / Vehicle Domain |
|---|---|---|---|---|
| **`0x28`** | **FSG** | **`0x17332810`/`11` ↔ `0x17332800`/`01`** | **22 / 22** (`0xA2..0xB7`) | **BAP Telephone (ONLY FSG; enabled by MQB coding `DAT_ram_fee003fb & 0x05 == 0x05`)** (§4.3) |
| **`0x0F`** | **ASG** | **`0x17330F00` ↔ `0x17330F10`** | **19 / 19** (`0xD0..0xF2`, `0x2EE..0x2F8`) | **Cluster MFA / MFD / BCmE** (11 visibility checkboxes, trip computer reset, trip data readback) (§4.4) |
| **`0x11`** | **ASG** | **`0x17331100` ↔ `0x17331110`** | **3 / 3** (`0x2A`, `0x2B`, `0x31`) | **Cluster Clock** (Date `FctID 0x10`, Time `FctID 0x11`, Daylight Saving Time `FctID 0x13`) (§4.4) |
| **`0x13`** | **ASG** | **`0x17331300` ↔ `0x17331310`** | **7 / 7** (`0x03`, `0x0E`, `0x11`, `0x17`, `0x1B`, `0x1F`, `0x27`) | **UnitMaster** (Cluster Language `FctID 0x10`, Distance/Speed/Temp/Vol/Consumption/Pressure `FctID 0x11..0x16`) (§4.4) |
| **`0x0D`** | **ASG** | **`0x17330D00` ↔ `0x17330D10`** | **17 / 17** (`0xF7..0x122`, `0x2FA`) | **DoorLocking & Personalization** (Profile names `FctID 0x24`, active profile/action `0x26`/`0x27`, central locking) (§4.4) |
| `0x01`, `0x02` | ASG | `0x17330100`/`0200` ↔ `..10` | 20 / 20, 1 / 1 | Climatronic (`8.5.9.9` wires HMI `0xB9`/`0xBA` → `0x63`/`0x64` driver/co-driver temp), Aux Heater |
| `0x03`, `0x05`, `0x07`, `0x08`, `0x09` | ASG | `0x17330300`..`0900` ↔ `..10` | 9, 3, 1, 5, 11 | Battery/Energy, ACC/Assist, Seat/Display, Interior Light, Exterior Light |
| `0x0A` | ASG | `0x17330A00` ↔ `0x17330A10`/`11` | 17 / 17 | ParkPilot / OPS (dual RX) |
| `0x0C`, `0x0E`, `0x10`, `0x12`, `0x17` | ASG | `0x17330C00`..`1700` ↔ `..10` | 2, 1, 1, 4, 4 | Mirrors/Wipers, TPMS, Service/Oil, Seats/Memory, Car/Driving Profile (FPA) |
| `0x19`, `0x1A`, `0x1B`, `0x1F`, `0x22`, `0x26`, `0x27`, `0x3A` | ASG | `0x17331900`..`3A00` ↔ `..10` | 4, **4→6**, 5, 2, 1, 3, 4, 3 | LaneAssist, SideAssist/RTA (`8.5.9.9` adds `0x1FA`/`0x1FC` + HMI `0xB8`), FrontAssist, VZE, MKE, Hybrid/Drive, CarStatus, Ambient |
| **`0x2D`** | **ASG** | `0x17332D00` ↔ `0x17332D10` | **0 / 9** | **External SoundSystem Amplifier** (CAN IDs present in `5532`, but property tree & CarIf LSG slot added only in **`8.5.9.9`**) |
| `0x89`, `0x8A` | Virtual | RX-only raw CAN | 52 / 52, 7 / 7 | Vehicle CAN telemetry forwarded to `opt/exlap` via `IPCL 0x0C:0x08` (`0x48fbe`/`0x491b8`) |

---

### 4.3 MQB BAP Telephone (`LSG 0x28`): Full VIP & Linux Wire Specification

Both `5532` and `8.5.9.9` run the **exact same `LSG 0x28` FSG implementation** (`5532`: [`0x6b932`](decompiled/diff-5624vs5532/vip/functions/0x6b932.c), [`0x6b016`](decompiled/diff-5624vs5532/vip/functions/0x6b016.c)..[`0x6bf20`](decompiled/diff-5624vs5532/vip/functions/0x6bf20.c); `8.5.9.9`: [`0x9d47c`](decompiled/diff-5624vs8599/vip/functions/0x9d47c.c), [`0x9cb60`](decompiled/diff-5624vs8599/vip/functions/0x9cb60.c)..[`0x9da6a`](decompiled/diff-5624vs8599/vip/functions/0x9da6a.c)).

#### Initialization & All 27 Enabled `LSG 0x28` FctIDs (`5532` `0x6b932` / `8.5.9.9` `0x9d47c`)

When Clamp 15 / Ignition turns ON (`0x3e2c8() == 1` in [`0x3d382`](decompiled/diff-5624vs5532/vip/functions/0x3d382.c)), VIP starts the BAP stack (`0x5384c(1)`) and sends **`IPCL(0x0C, 0x02)` sub `0x6F`** ([`0x48ce4`](decompiled/diff-5624vs5532/vip/functions/0x48ce4.c) / `8.5.9.9` [`0x78f24`](decompiled/diff-5624vs8599/vip/functions/0x78f24.c)) to request a full state sync from `opt/hmi`. `0x6b932` enables **exactly 27 FctIDs** in the `LSG 0x28` `FunctionList`:

| FctID | BAP Telephone Name | CarIf Prop | Wire Length / Encoding (`5532` Encoder) | Driven By (`IPCL 0x0C:0x01` / `0x05`) |
|---:|---|---:|---|---|
| `0x01..0x04` | `GetAll`, `BAP_Config`, `FunctionList`, `HeartbeatConfig` | — | Core BAP; `HeartbeatConfig = 10` | BAP stack |
| `0x0E` | `FSG_Setup` | — | 2 B (`init: 04 00`; updated alongside `0x0F` by [`0x6b016`](decompiled/diff-5624vs5532/vip/functions/0x6b016.c)) | `0x5D`, `0x5E`, `0x5F`, `0x62`, `0x75` |
| `0x0F` | `FSG_OperationState` | `0xA2` | 3 B (`init: 03 00 00`; `0x05`=off, `0x07`=on, `0x0A`=paired, `0x0C`=connecting, `0x0F`=connected, `0x12`=disconnected) | `0x5D`, `0x5E`, `0x5F`, `0x62`, `0x75` |
| `0x10` | `MobileServiceSupport` | `0xA3` | 8 B (`init: 00 00 7B 87 9F 10 00 00`; bytes 2–5 bit-reversed via `0x6b0c6` in [`0x6b0ea`](decompiled/diff-5624vs5532/vip/functions/0x6b0ea.c)) | `0x6C`, `0x73`, `0x74` (BT HFP: `00 00 FE E1 FF/FB 08`; CarPlay: `00 00 FE 00 00 00`) |
| `0x11` | `ActiveUser` | `0xA4` | `1 + len` B (`len ≤ 49`, [`0x6b1b6`](decompiled/diff-5624vs5532/vip/functions/0x6b1b6.c)) — phone name or `"Apple CarPlay"` | `0x5E`, `0x75` (cleared by `0x62` / disconnect) |
| `0x12` | `RegisterState` | `0xA5` | 3 B (`[reg_status, bt_flag, roam_flag]`, [`0x6b1ee`](decompiled/diff-5624vs5532/vip/functions/0x6b1ee.c)) | `0x71` (cleared on disconnect) |
| `0x13` | `LockState` | `0xA7` | 1 B (`0..15`, [`0x6b25c`](decompiled/diff-5624vs5532/vip/functions/0x6b25c.c)) | `0x6D` (`opt/bt` private/lock status) |
| `0x14` | `NetworkProvider` | `0xA8` | `[1, len1 ≤32, name1, 1, len2 ≤39, name2]` ([`0x6b294`](decompiled/diff-5624vs5532/vip/functions/0x6b294.c)) | `0x71` (from `opt/hmi` BT HFP or CarPlay iAP2) |
| `0x15` | `SignalQuality` | `0xA9` | 1 B (`0..100`, scaled **`bars × 20`**, [`0x6b366`](decompiled/diff-5624vs5532/vip/functions/0x6b366.c)) | `0x53` (`opt/bt`) & `0x76` (`opt/hmi`) |
| `0x16` | `CallState` | `0xAA` | 16 B: 7 call slots × 2 B (`(state<<4)\|type`, action capability bits) + 2 bitmask bytes ([`0x6b3a0`](decompiled/diff-5624vs5532/vip/functions/0x6b3a0.c)) | `0x6F` (VIP populates **at most 3 active calls**) |
| `0x17` | `CallInfo` | `0xAB` | Variable: 7 slots × `[name_len ≤64, name, num_len ≤30, num, call_opt]` ([`0x6b52a`](decompiled/diff-5624vs5532/vip/functions/0x6b52a.c)) | `0x6F` (VIP populates **at most 3 active calls**) |
| `0x18` | `CallDurationSync` | `0xAC` | 14 B: 7 × 16-bit packed call-start timestamps `(hh<<12)\|(mm<<6)\|ss` computed from Kombi `0x6B2` RTC (`0x3e692`/`0x3e69e`/`0x3e6ae`) minus duration ([`0x6b670`](decompiled/diff-5624vs5532/vip/functions/0x6b670.c), [`0x48efa`](decompiled/diff-5624vs5532/vip/functions/0x48efa.c)) | `0x6F` & `0x77` (**BT HFP only**; omitted during CarPlay; re-queried via `IPCL 0x0C:0x02 sub 0x71` 500 ticks after any Clock write `0x0A` in `0x48e58`) |
| `0x21` | `HandsFreeOnOff` | `0xAD` | 1 B `SetGet` (`0`/`1`, [`0x6b694`](decompiled/diff-5624vs5532/vip/functions/0x6b694.c), RX [`0x6bf20`](decompiled/diff-5624vs5532/vip/functions/0x6bf20.c)) | Cluster → `0x6C`; HMI → `0x73` |
| `0x22` | `MicroMuteOnOff` | `0xAE` | 1 B `SetGet` (`0`/`1`, [`0x6b70c`](decompiled/diff-5624vs5532/vip/functions/0x6b70c.c), RX [`0x6bf20`](decompiled/diff-5624vs5532/vip/functions/0x6bf20.c)) | Cluster → `0x6D`; HMI → `0x74` |
| `0x2B` | `MobileBatteryLevel` | `0xA6` | 5 B (`[charge×20, warning, 0xFF, 0xFF, flags]`, [`0x6b784`](decompiled/diff-5624vs5532/vip/functions/0x6b784.c)) | `0x70` (`opt/hmi` BT HFP) |
| `0x1D..0x20`, `0x23..0x27` | **9 Call-Control Methods** | `0xAF..0xB7` | BAP `StartResult` (wire op `2`) / `Processing` (wire op `3`, Vector C API enum `8`) / `Result` (wire op `4`, Vector C API enum `9`) / `Error` (wire op `7`, code `0x50` busy; 300-tick timeout in [`0x6ae78`](decompiled/diff-5624vs5532/vip/functions/0x6ae78.c) & [`0x6af0e`](decompiled/diff-5624vs5532/vip/functions/0x6af0e.c)) | See Cluster Command Table below |

**Disabled FctIDs in `LSG 0x28`:** `0x19` (`DisconnectReason`), `0x1A` (`DialNumber`), `0x1B` (`DialService`), `0x1C` (`ConfirmEmergencyCall`), and all Conference/Phonebook/CallList FctIDs (`0x28..0x3F`, except `0x2B` `MobileBatteryLevel`) are **never enabled** in `0x6b932`/`0x9d47c`.

#### Key MQB VIP Behavioral Details & Quirks (`0x468c8` / `0x76a88`)

1. **3-Call VIP Ceiling (`case 0x6F`)**: Although `opt/hmi` [`0xb544c`](decompiled/5624/hmi/functions/0xb544c.c) packs up to **6** BT calls (`6 × 107` B) and BAP `CallState`/`CallInfo` carry 7 slots on CAN, MQB VIP clamps `uVar14` to **`3`** (`if (3 < uVar14) uVar14 = 3;`, line 673).
2. **Bluetooth HFP (`source = 3`) vs. Apple CarPlay (`source = 2`) Split**:
   - In `case 0x5E`, VIP records `DAT_ram_fede8e64 = (param_2 == 5) ? 3 : 2` (`IPCL 0x0C:0x05` from `opt/bt` → `3`; `IPCL 0x0C:0x01` from `opt/hmi` CarPlay → `2`).
   - When CarPlay (`DAT_ram_fede8e64 == 2`) is active:
     - `0x6C` sends `MobileServiceSupport` = `00 00 FE 00 00 00` (vs. `00 00 FE E1 FF 08` for BT HFP), **advertising no cluster hold/swap/mute/handsfree controls**;
     - `0x6F` suppresses all per-call action flags (`auStack_240`) and **does not transmit `CallDurationSync` (`FctID 0x18`)**;
     - `0x71` sets `RegisterState` bytes `[1..2]` to `[0x00, 0xFF]` (vs. `[0x01, 0x01]` for BT HFP).
3. **Direct `opt/bt` (`IPCL 0x0C:0x05`) Opcodes — What MQB VIP Actually Accepts vs. Drops**:
   Because both `IPCL(0x0C, 0x01)` (`opt/hmi`) and `IPCL(0x0C, 0x05)` (`opt/bt`, [`0xdaa8`](decompiled/5624/services/bt/functions/0xdaa8.c)) enter the **exact same switch** (`0x468c8` / `0x76a88`):

   | `opt/bt` `0xdaa8` Case | Byte 0 (`0x0C:0x05`) | MQB VIP Handling (`0x468c8` / `0x76a88`) |
   |---:|---|---|
   | `0x06` | `0x62` | **HANDLED** — calls `0x48d76(0, 3)`: sets `FSG_OperationState = 0x12` (Disconnected) and clears `ActiveUser`, `MobileBatteryLevel`, `RegisterState`, and `NetworkProvider` |
   | `0x20` | `0x53` | **HANDLED** — scales `bars × 20` → `SignalQuality` (`FctID 0x15`, `prop 0xA9`) |
   | `0x6C`/`0x6D` | `0x5F` | **HANDLED** — updates `DAT_ram_fede8fa9` (`1` → sets `FSG_OperationState = 0x0C` connecting/busy; `0` → clears if disconnected) |
   | `0x71` | `0x5E` & `0x6C` | **HANDLED** — `0x5E` sets `source = 3` (BT HFP), updates `ActiveUser` (`0xA4`) & `FSG_OperationState` (`0xA2`); `0x6C` enables full BT HFP `MobileServiceSupport` (`00 00 FE E1 FF 08`) |
   | `0x73` | `0x6D` | **HANDLED** — writes `LockState` (`FctID 0x13`, `prop 0xA7`) |
   | `0x22`, `0x1F` | `0x51`, `0x52` | **DROPPED** — empty `break;` in switch (operator name reaches cluster via `opt/hmi` `0x71` instead) |
   | `0x1E` | `0x04` | **OPCODE COLLISION (stock quirk!)** — `case 0x04` maps to `prop 0x17` (**UnitMaster Temperature Unit**, `LSG 0x13 FctID 0x13`), not phone battery! Actual phone battery reaches `LSG 0x28 FctID 0x2B` via `opt/hmi` `0x70` |
   | `0x0A`/`0x75` | `0x00`.. (call struct) | **Not matched** as `0x6F` — active call list is driven exclusively by `opt/hmi`'s `0x6F` |

#### Cluster Refresh Handshake (`RX 0x6F` in `VBAPProxy::RecieveVmfMsg` [`0xb9970`](decompiled/5624/hmi/functions/0xb9970.c) L1556–1664)
When MQB VIP sends `IPCL(0x0C, 0x02)` sub `0x6F` (`0x48ce4` / `0x78f24` on Clamp 15 ON), `opt/hmi` executes a 3-way branch:
1. **Apple CarPlay active (`VCarPlayProxy::0x32d154() != 0`)**: sends `0x5E` (`"Apple CarPlay"`), `0x6C` (`OnSendBapPhoneSupport`), `0x76` (iAP2 signal), `0x71` (iAP2 carrier), and `0x6F` (up to 3 CarPlay calls).
2. **MQB (`platform == 2`) with BT HFP**: sends `0x75` (BT status + device name), `0x71` (carrier/registration), `0x76` (signal), `0x70` (battery + low-battery warning), `0x6F` (active calls), `0x74` (mic mute), and `0x73` (private/handsfree).
3. **PQ (`platform == 1`) with BT HFP**: sends only the single priority call via `0x6F`.

#### Complete Bidirectional Cluster Call-Control Path (`Cluster 0x17332800/01 ↔ VIP ↔ HMI`)

When the driver presses an MFL/OK cluster call button, MQB VIP (`0x6be74` / `0x6bf20` → `0x6ae78`) immediately replies `BAP Processing` (wire `OpCode 3`, Vector C API enum `8`) on `0x17332810`/`11`, starts a 300-tick watchdog timer (`0x5b33e`), and forwards the request to `opt/hmi` on `IPCL(0x0C, 0x02)` (`VMF 0x70:0x01`, [`0x43376`](decompiled/diff-5624vs5532/vip/functions/0x43376.c) L815–900). When `opt/hmi` replies with `op=3` (Result) or `op=0x0f` (Error), VIP (`0x6af0e`) emits `BAP Result` (wire `OpCode 4`, Vector C API enum `9`; or wire `Error` `OpCode 7`) back to the cluster:

| BAP `LSG 0x28` FctID | CarIf Prop | VIP RX (`0x6be74`/`0x6bf20`) → `IPCL 0x0C:0x02` | `opt/hmi` `VBAPProxy` Handler (`5624_vw`) | HMI ACK (`0x8F:0x24`) → VIP `0x468c8` |
|---:|---:|---|---|---|
| `0x1D` `HangUpCall` | `0xAF` | `0x62` `[0x62, 1, call_slot]` | [`0xb8bc4`](decompiled/5624/hmi/functions/0xb8bc4.c) (`slot-1`: `0` reject, `1` hangup active/held, `2` reject waiting) | `0x63` (`0xb5200`) → `0xAF` |
| `0x1E` `AcceptCall` | `0xB0` | `0x63` `[0x63, 1]` | [`0xb86c4`](decompiled/5624/hmi/functions/0xb86c4.c) (incoming `5` or waiting `6`) | `0x64` (`0xb5254`) → `0xB0` |
| `0x1F` `CallHold` | `0xB1` | `0x64` `[0x64, 1]` | [`0xb87b0`](decompiled/5624/hmi/functions/0xb87b0.c) (`VMF 0x22:0x7c`) | `0x65` (`0xb52a8`) → `0xB1` |
| `0x20` `ResumeCall` | `0xB2` | `0x65` `[0x65, 1]` | [`0xb8864`](decompiled/5624/hmi/functions/0xb8864.c) (`VMF 0x22:0x7d`) | `0x66` (`0xb52fc`) → `0xB2` |
| `0x21` `HandsFreeOnOff` | `0xAD` | `0x6C` `[0x6C, mode]` | [`0xb9970`](decompiled/5624/hmi/functions/0xb9970.c) L1513 (`OnBTSetHfAudioTransferCmd`) | `0x73` (`0xb5a6c`) → `0xAD` + `0xA3` |
| `0x22` `MicroMuteOnOff` | `0xAE` | `0x6D` `[0x6D, mute]` | [`0xb9970`](decompiled/5624/hmi/functions/0xb9970.c) L1531 (`OnBTSetMicroMuteCmd`) | `0x74` (`0xb5ac0`) → `0xAE` + `0xA3` |
| `0x24` `MPSwap` | `0xB4` | `0x72` `[0x72, 1]` | [`0xb891c`](decompiled/5624/hmi/functions/0xb891c.c) (`OnBTSwapCallCmd`) | `0x78` (`0xb53a4`) → `0xB4` |
| `0x25` `MPCallHoldAcceptWaitingCall` | `0xB6` | `0x73` `[0x73, 1]` | [`0xb8a24`](decompiled/5624/hmi/functions/0xb8a24.c) (`OnBTReqHoldAndAcceptCmd`) | `0x79` (`0xb53f8`) → `0xB6` |
| `0x27` `MPSetWaitingCallOnHold` | `0xB3` | `0x66` `[0x66, 1]` | *(Sent by VIP, not dispatched in `VBAPProxy`)* | *(Unused slot `0x67` / `0xb5350`)* |
| `0x23`, `0x26` | `0xB5`, `0xB7` | *(Accepted by `0x6be74`, skipped in `0x43376` L883/899)* | *(Not implemented in HMI)* | — |

---

### 4.4 MQB Cluster MFA/MFD, Units, Clock, Language & Personalization (Exact BAP LSG/FctID Mapping)

Every outbound cluster configuration command from `opt/hmi` (`VMF 0x8F:0x24` → `IPCL 0x0C:0x01`) is now verified end-to-end through MQB VIP [`0x468c8`](decompiled/diff-5624vs5532/vip/functions/0x468c8.c) / [`0x76a88`](decompiled/diff-5624vs8599/vip/functions/0x76a88.c) to its exact MQB BAP `(LSG, FctID)` and CAN ID:

| Category | HMI Sub-Op(s) (`0x8F:0x24`) | MQB VIP CarIf Prop | MQB BAP `(LSG, FctID)` | CAN TX / RX | Data Sent to / Read from Cluster |
|---|---|---|---|---|---|
| **MFA Display Checkboxes (9 primary)** | `0x29..0x2B`, `0x2E..0x33` (10 B) | `0xD0` | **`LSG 0x0F`, `FctID 0x10`** | `0x17330F00` / `0x17330F10` | Current/Avg Consumption, Refuel Amount, Travel Time, Distance Traveled, Avg Speed, Digital Speed, Speed Warning, Oil Temperature (`VCarMfaPage` `0x297308`) |
| **MFA Display Checkboxes (2 eco/conv)** | `0x2C`, `0x2D` (2 B) | `0xD3` | **`LSG 0x0F`, `FctID 0x1B`** | `0x17330F00` / `0x17330F10` | Convenience Consumers (`0x2C`), Eco Tips (`0x2D`) |
| **MFA Trip Reset** | `0x34` (`0xb3588`) | `0xDB` | **`LSG 0x0F`, `FctID 0x11`** | `0x17330F00` / `0x17330F10` | Reset cluster trip computer ("Since Start" / "Long-Term"); factory reset `0x45` (`0xb5d18`) calls `0x53928(0x100)` |
| **Cluster Language** | `0x19` (`0xb2c00`) | `0x03` | **`LSG 0x13`, `FctID 0x10`** | `0x17331300` / `0x17331310` | Syncs HMI language (`VDisplayProxy::SetLanguage` `0x508f0`) to UnitMaster / Kombi |
| **Cluster & Car Units** | `0x02` Dist, `0x03` Speed, `0x04` Temp, `0x05` Vol, `0x48` Cons, `0x06` Press | `0x0E`, `0x11`, `0x17`, `0x1B`, `0x27`, `0x1F` | **`LSG 0x13`, `FctID 0x11..0x16`** | `0x17331300` / `0x17331310` | `km`/`mi`, `km/h`/`mph`, `°C`/`°F`, `L`/`gal`, `L/100km`/`mpg`/`km/L`, `bar`/`psi`/`kPa` |
| **Clock: Date, Time & DST** | `0x09` Date, `0x0A` Time, `0x35` DST | `0x31`, `0x2A`, `0x2B` | **`LSG 0x11`, `FctID 0x10, 0x11, 0x13`** | `0x17331100` / `0x17331110` | Date (`Y/M/D`), Time (`H/M/S`, triggers 500-tick `CallDurationSync` refresh), Daylight Saving Time toggle |
| **Personalization (Profiles)** | `0xA0` list/rename, `0xB5` active, `0xB6` action, `0xB7` reset | `0x11E`, `0x117`, `0x119` (reset `0x800`) | **`LSG 0x0D`, `FctID 0x24, 0x26, 0x27`** | `0x17330D00` / `0x17330D10` | Driver profile name (VIP clamps `≤ 66` B), active profile selection, profile action/reset |

---

### 4.5 Non-BAP MQB Radio & Infotainment Status Frames (`CAN 0x650` & `0x17F00073`)

Updated periodically by [`0x3d0be`](decompiled/diff-5624vs5532/vip/functions/0x3d0be.c) (identical logic in `8.5.9.9`):

1. **`TX[28] CAN 0x650` (`0xFEE01964..196B`, DLC 8 — `Radio_01` / Tuner RF Frequency)**:
   - `byte 0 bit 0` (`0x5338a`): Radio / headunit audio active (`0x1f348() == 1 && DAT_ram_fede8d70 != 1`).
   - `byte 1` + `byte 2[5:0]` (`0x534d0`, 14-bit LE, sourced from tuner [`0x3adc6`](decompiled/diff-5624vs5532/vip/functions/0x3adc6.c)): Currently tuned frequency — **FM** in 100 kHz steps (`raw_freq / 10`) or **AM** in kHz (`raw_freq`), zeroed when power state `∉ {3, 6, 12}` or during AM seek/mute (`0x3acec() == 1`).
   - `byte 2[7:6]` (`0x53510`): Band (`1` = FM, `0` = AM).
   - `byte 3 bit 0` (`0x5354e`): Tuner seek / invalid flag.
   - *Note:* This is raw RF frequency telemetry used on MQB vehicles for rear-window diversity antenna / heated-glass interference suppression and gateway diagnostics — it carries **no** RDS PS/RT station text and does **not** populate a cluster Audio menu.
2. **`TX[29] CAN 0x17F00073` (`0xFEE018F8..18FF`, DLC 8 — Infotainment Status)**:
   - `byte 0 bit 1`: `0` when active (`0x333cc() == 2`), `1` otherwise.
   - `byte 0 bit 2`: `1` when power state `0x32c6e() == 9`.
   - `byte 0 bit 5`: Hardcoded `1` (`| 0x20`).
   - `byte 7 bit 7`: DTC stored indicator (polled every 50 ticks via `0x2e328`).
   - *DBC cross-check:* every `KN_<node>` frame in [references/vw_mqb.dbc](references/vw_mqb.dbc) uses the same template: bit 0 `<node>_KompSchutz`, bits 4–7 `<node>_Nachlauftyp`, bit 63 `<node>_KD_Fehler`. Bit 63 matches the DTC flag above; the hardcoded `0x20` lands in the `Nachlauftyp` field (value `2` if bits 4, 6, 7 stay clear); bits 1–2 are not defined by the template.

---

## 5. What Is Never Sent to the Cluster (Verified on Both PQ and MQB VIP + Linux)

Exhaustive inspection of `VAMFMProxy`, `VMediaProxy`, `VAudioProxy`, `VAndroidAutoProxy`, `VCarPlayProxy`, `opt/media`, `opt/audio_proc`, `opt/bt`, and **all four decompiled `vipImage.bin` firmwares (`5624`, `5606`, `5532`, `8.5.9.9`)** confirms that **none** of the following exist on either platform:

1. **Radio Station Name / RDS PS / RT / Presets**: On PQ, `LSG 0x31` is wired exclusively to phone calls. On MQB, `LSG 0x31` (BAP Audio) does not exist at all; only raw tuned RF frequency/band is emitted on non-BAP `CAN 0x650`.
2. **Media Track / Artist / Album / Source Name**: `VMediaProxy` never sends media track metadata to `opt/vgw`; its only `VBAPProxy` calls ([`0xd91d4`](decompiled/5624/hmi/functions/0xd91d4.c), [`0xdbccc`](decompiled/5624/hmi/functions/0xdbccc.c), [`0xdbfec`](decompiled/5624/hmi/functions/0xdbfec.c)) exclusively handle **Apple CarPlay iAP2 phone calls**. Neither PQ nor MQB VIP has any BAP Audio track-info encoder.
3. **Navigation / Turn-by-Turn Guidance (`LSG 0x32`)**: `LSG 0x32` is completely absent from all PQ and MQB VIP images, and neither CarPlay nor Android Auto forwards turn-by-turn maneuvers to VIP (`VAndroidAutoProxy::HandleNavigationReq` [`0x384360`](decompiled/5624/hmi/functions/0x384360.c) only ACKs focus back to `AAP_Application` over `VMF(0xDD, 0x0D)`).
4. **Cluster Phonebook, Call History Lists & Dialing**: Disabled in MQB `LSG 0x28` `FunctionList` (`0x6b932` / `0x9d47c`), absent on PQ, and unimplemented in `opt/bt` (`VMF 0x1E:0x01` is never sent by any VIP).

---

## 6. Cross-Version Diff Summary (All 5 Firmware Generations)

| Component | `5624_vw` (`8.8.9.1` PQ ROW) | `5606_skoda` (`7.1.2.2` PQ GP) | `5532` / `280B` (`5.7.9.2` MQB `SOP2_GP`) | RCD 780 (`8.5.9.7` MQB `CR222`) | `8.5.9.9` `CR222` (`5GD 035 280 C` / `5712`) | Cluster-Integration Delta |
|---|---|---|---|---|---|---|
| **RH850 `vipImage.bin` Platform & Boot** | **Pure PQ** (`VIPAP 5.5.6.1`, unsigned `VIPBL 2.0.4.0`, `BAP V2.25.337.120`) | **Pure PQ** (`VIPAP 6.5.5.1`, unsigned `VIPBL 2.0.4.0`, `BAP V2.25.337.120`) | **Pure MQB APP** (`VIPAP 5.5.6.2`, `BAP V2.25.321.123`) + **PQ-identical unsigned `VIPBL 2.0.4.0`** | *(not in dump; runtime `[VIP]` reports `PLAT=PQ`, `6RD035187B`, `VIPAP 5.5.6.2`, `VIPBL 2.0.4.0`, **`BAP V2.25.337.12`** — PQ `337` sibling of `5532`!)* | **Pure MQB** (`VIPAP 8.5.9.9`, RSA-2048 signed `VIPBL 2.0.6.0`, `BAP V2.26.321.143`) | **PQ (`5624`/`5606`)**: 16 TX / 32 RX, 5 LSGs, `LSG 0x31` Audio phone hijack. **MQB (`5532`/`8.5.9.9`)**: identical 41 TX / 65 RX, native `LSG 0x28` Telephone (27 FctIDs, 3-call cap) + `LSG 0x0F`/`0x11`/`0x13`/`0x0D`. `8.5.9.9` adds `LSG 0x2D` SoundSystem (9 props), `LSG 0x1A` RTA (`0x1FA`/`0x1FC`), and HMI cases `0xB8`/`0xB9`/`0xBA` (RTA + Climate temps) — **zero cluster-display delta vs. `5532`**. |
| **`opt/hmi` `VBAPProxy` Phone/Cluster Layer** | 132 methods (`0xb5200..0xb667c`, `0xb544c`) | 132 methods (`0xafb1c..0xb0c98`) | 132 methods (matches `5624` cluster/phone protocol) | 137 methods (`+5` CR222 RTA/Climate/FPA) | 137 methods (identical `VBAPProxy` to RCD 780) | **Identical cluster/telephone/MFA/units/clock IPC contract across all five builds.** |
| **`opt/bt` `VMF 0x8F:0x26` Feed** | 12 calls (`0xdaa8`) | 12 calls (`0xd9d4`) | 12 calls (same opcodes) | 12 calls (`0xd980`) | Byte-identical to RCD 780 | **100% identical** set of 12 `IPCL(0x0C, 0x05)` notifications across all builds. |
| **`opt/vgw` Routing Tables** | 44 TX / 36 RX | Byte-identical `.text`/`.rodata` | Byte-identical `.text`/`.rodata` | 100% byte-identical | 100% byte-identical | **Unchanged** across all builds. |

---

## 7. Verified RH850 `RSCAN0` TX & MQB BAP Emulation Details

- **`RSCAN0` TX Completion & `INTRCAN0TRX` (EIINT ch `18`)**: Identical across PQ (`5624_vw` `@0x10248 -> 0x28498`), unsigned MQB (`5532` `@0x10248 -> 0x4154a`), and signed MQB (`8.5.9.9` `@0x40248 -> 0x7154e`). Channel-0 TX buffers `p = 0..15` live at `0xFFD01000 + p*0x10`, triggered by `TMCp` (`0xFFD00250 + p`, bit `0` = `TMTR`), reporting completion via `TMSTSp` (`0xFFD002D0 + p`, `TMTRF = 0b10` / `0x04`) and `TMTCSTS0` (`0xFFD00370`, bit `p`, cleared when the ISR clears `TMSTSp` bits `[2:1]`).
- **MQB ROM BAP Schema (`5532` & `8.5.9.9`)**: Exact 6-byte `BAP_Config` expectations live at `0x8b794` (`5532`), active LSG pointers at `0xfedf2224`, and per-FctID `FctRomTable` entries (stride `0x34`, `rx_wire_size` at `+0x14`) at `0x7a2ec`. Segmented BCL start frames encode `payload_len` (excluding the 2-byte BAP header) in the 12-bit length field (`5532` `0x55b6e`). Each ASG LSG requires every cached property in its `FunctionList` (including `FctID 0x0D` `FSG_Control`) before `0x6e652` sets `CacheValid` and `0x6f2fc` -> `0x5d31c` unlocks app-layer `IPCL 0x0C:0x02` emissions.

---

## 8. Related Specifications

- [VW BAP Wire Reference for Emulator & Custom FW](bap-protocol-reference.md) (PQ `DF 3.x` vs. MQB `DF 4.x` `LSG 0x31`/`0x32`/`0x28`/`0x2B` catalogues, per-function segmentation, session lifecycle)
- [VMF IPC Protocol & `opt/vgw` SPI IPCL Routing Matrix](ipc-and-vgw.md)
- [VW Long Coding (`DID 0x0600`), Feature Manager & RVC/OPS Wire Spec](coding.md)
- [`opt/hmi` Internals (Qt4 Event Loop, IGDT & All 18 Proxies)](hmi-internals.md)
- [Decompiled RH850 PQ VIP Firmware (`5624_vw/vipImage.bin`)](decompiled/5624/vip/README.md)
- [Decompiled RH850 Unsigned MQB VIP Firmware (`5532/vipImage.bin`)](decompiled/diff-5624vs5532/vip/README.md)
- [Decompiled RH850 Signed MQB VIP Firmware (`8.5.9.9/vipImage.bin`)](decompiled/diff-5624vs8599/vip/README.md)
- [5624 (VW) vs. 5606 (ŠKODA `7.1.2.2`) Firmware Diff](diff-5624-vs-5606.md)
- [5624 (VW) vs. `5532` (`280B` / `5.7.9.2` MQB) Firmware Diff](diff-5624-vs-5532.md)
- [5624 (VW) vs. RCD 780 (`8.5.9.7` CR222) Firmware Diff](diff-5624-vs-rcd780.md)
- [5624 (VW) vs. Official `8.5.9.9` CR222 (`5GD 035 280 C` / `5712`) Firmware Diff](diff-5624-vs-8599.md)
