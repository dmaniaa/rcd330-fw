# PQ & MQB FIS Cluster Display Simulator Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Build a bidirectional VW Instrument Cluster (FIS / Maxi-DOT / MFA+ / AID) simulator spanning QEMU's CAN/BAP layer and the Qt6 emulator GUI for both PQ (11-bit) and MQB (29-bit), supporting stock phone/MFA integration today and full Radio, Media, CarPlay/Android Auto metadata, turn-by-turn Navigation hints (`LSG 0x31`, `LSG 0x32`), and PQ KPB menus (`LSG 0x2B`) for custom VIP/HMI development.

**Architecture:** A standalone pure-C BAP ASG (client) engine (`qemu/hw/misc/rcd330_cluster_bap.{h,c}`, sibling to `rcd330_mqb_bap.{h,c}`) intercepts all RH850 `RSCAN0` TX frames in `rcd330_vip.c` across both PQ and MQB, performs BCL 4-channel segmentation/reassembly and BAP startup handshakes, decodes cluster-facing LSGs (`0x31` Audio, `0x28` Telephone, `0x32` Navigation, `0x2B` KPB) plus non-BAP frames (`0x661`, `0x650`), and streams structured `FIS_EVT` / optional raw `CAN_TX` updates over TCP port `4444`. A detachable Qt6 `FisClusterWindow` in `tools/rcd330_gui/` renders the PQ/MQB FIS display (Status, MFA, Audio/Media, Navigation arrows, Telephone, KPB, and a collapsible BAP Inspector) and sends user MFL/call-control actions (`FIS_CMD ...`) back to QEMU.

**Tech Stack:** C11 (QEMU `rcd330-vip` + standalone ASan/UBSan unit tests), C++20 / Qt6 (`Widgets`, `Network`, `Test`), Python 3 `unittest` (QEMU integration tests).

**Spec:** [docs/cluster-integration.md](../../cluster-integration.md) · [docs/bap-protocol-reference.md](../../bap-protocol-reference.md) · [docs/uhv-nar-analysis/bap-and-fis-cluster-protocol.md](../../uhv-nar-analysis/bap-and-fis-cluster-protocol.md) · [docs/superpowers/specs/2026-12-06-mqb-car-bap-emulation-design.md](../specs/2026-12-06-mqb-car-bap-emulation-design.md)

## Global Constraints

- `qemu/hw/misc/rcd330_cluster_bap.{h,c}` MUST have zero QEMU header dependencies so it compiles standalone under `cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined` (matching `rcd330_mqb_bap.c`).
- All BAP framing MUST follow `docs/bap-protocol-reference.md` (verified against `docs/cluster-integration.md` §7 and `MIGINC/BAP_RE` Passat B7 captures): 3-bit OpCode `(b0>>4)&7`, 6-bit LSG `((b0&0x0F)<<2)|((b1>>6)&3)`, 6-bit FctID `b1&0x3F`, segmented BCL start frame 12-bit length = payload bytes *excluding* the 2-byte BAP header, and **per-function segmentation** (Arrays/`byteSequence`/`string` requests like `GetArray` on `0x32:0x16` MUST be sent segmented even when `<= 4` bytes).
- Existing `rcd330_mqb_bap.c` FSG handling (`0x1733xx00 -> 0x1733xx10`), `VipClient` request/response framing on port `4444`, and `test_mqb_car_bap.py` / `test_rcd330_gui` MUST remain 100% backward compatible.
- `Rcd330VipState` VMState snapshots MUST stay valid (keep `cluster_bap` out of incompatible VMState bumps or version-guard cleanly; reset cleanly on `rcd330_vip_reset`).
- All committed docs/links remain repo-relative with zero machine-specific paths.

## Review Focus

1. **Multi-channel interleaved segmented BAP TX from VIP**: VIP can interleave BCL channels `0..3` on the same CAN ID (e.g., `LSG 0x28` `CallInfo` on ch 0 while `NetworkProvider` runs on ch 1) or send an out-of-order/truncated sequence number; the reassembler must track `(can_id, ch)` independently and discard corrupt slots without corrupting other channels or overflowing buffers.
2. **UTF-8 truncation & control characters in FIS strings**: `CurrentStation_Info`, `CallInfo`, `CurrentPositionInfo`, `TurnToInfo`, and KPB `FrameData` contain multi-byte UTF-8 (including CJK and VW PUA icons `U+F7F4..U+FC0B`) and arbitrary bytes up to 255 B; escaping over line-delimited TCP port `4444` MUST never inject `\n`/`\r` or split multi-byte UTF-8 sequences.
3. **PQ vs. MQB platform switch & reboot reset**: Rebooting the headunit or switching between PQ (`platform=1`, 11-bit `0x66C/0x67D/0x66F`) and MQB (`platform=2`, 29-bit `0x1733xx10`) MUST clear stale calls, audio tracks, nav maneuvers, DF versions, and pending call-control method transactions so phantom overlays never persist.
4. **Stock PQ `LSG 0x31` phone-call hijack vs. real Audio metadata**: On PQ `0x66C`, `ActiveSource` values `0x11` (active phone) and `0x12` (incoming phone) mean `CurrentStation_Info` (`FctID 0x15`) holds `[name_len, name, num_len, num]`, NOT a radio station; the decoder must route `0x11`/`0x12` to the Telephone overlay and all other sources (FM/AM/SD/USB/BT/CarPlay/AA) to the Audio/Media page.
5. **High-rate CAN TX flood / `CAN_TAP` backpressure**: Periodic frames (`0x661`, `0x650`, `0x1B000073`, BAP heartbeats) fire continuously; `FIS_EVT` push lines must be emitted on **state change** (not every heartbeat), and `CAN_TAP` must default to OFF (`0`) so `VipClient` logs and tests are never flooded.

---

## File Structure

| File | Responsibility |
|---|---|
| `qemu/include/hw/misc/rcd330_cluster_bap.h` | Pure-C public types and API for the Cluster BAP ASG engine (`LSG 0x31`, `0x28`, `0x32`, `0x2B`, non-BAP `0x661`/`0x650`). |
| `qemu/hw/misc/rcd330_cluster_bap.c` | Pure-C BAP BCL/BPL ASG implementation, LSG decoders, call-control method issuer, and `FIS_EVT` / `FIS_STATE` serializer. |
| `qemu/hw/misc/meson.build` | Add `rcd330_cluster_bap.c` to `CONFIG_RCD330_VIP`. |
| `qemu/hw/misc/rcd330_vip.c` | Unblock PQ CAN TX in `vip_bridge_handle_can_tx()`, wire `ClusterBapState`, `CAN_TAP`, `FIS_STATE`, `FIS_CMD`, and `FIS_EVT` pushes (plus MQB MFA/Units/Clock change notifications). |
| `tools/tests/test_cluster_bap_engine.c` | Standalone C11 ASan/UBSan unit tests for `rcd330_cluster_bap.c` (all 4 LSGs + 5 Review Focus edge cases). |
| `tools/rcd330_gui/src/vip_client.{h,cpp}` | Parse unsolicited `FIS_EVT` and `CAN_TX` lines and emit Qt signals (`fisEventReceived`, `canTxObserved`). |
| `tools/rcd330_gui/src/fis_screen_widget.{h,cpp}` | Custom `QPainter` FIS screen (PQ Maxi-DOT & MQB MFA+/AID themes, Status bar, MFA, Audio/Media, Navigation arrow renderer, Telephone, KPB PUA icon renderer). |
| `tools/rcd330_gui/src/fis_cluster_window.{h,cpp}` | Detachable Qt6 Cluster window hosting `FisScreenWidget`, virtual MFL buttons, MQB call-control triggers, and collapsible live BAP/CAN Inspector. |
| `tools/rcd330_gui/src/main_window.{h,cpp}` & `CMakeLists.txt` | Add `"Cluster (FIS)"` toggle button in `MainWindow` sub-bar and compile/link new GUI files. |
| `tools/rcd330_gui/tests/test_rcd330_gui.cpp` | Qt6 offscreen unit tests for `VipClient` `FIS_EVT`/`CAN_TX` parsing and `FisClusterWindow` rendering & commands. |
| `tools/tests/test_fis_cluster_sim.py` | End-to-end QEMU integration test verifying stock PQ `5624_vw` call over `LSG 0x31`, stock MQB `5532` call over `LSG 0x28` + call control + MFA, and synthetic `LSG 0x31`/`0x32`/`0x2B` frames. |

---

## Phase 1: CAN TX Tap & Dual-Platform Routing

### Task 1: Unblock PQ CAN TX and add `CAN_TAP 0|1` in `rcd330_vip.c`

**Files:**
- Change: `qemu/hw/misc/rcd330_vip.c:188-195,1122-1132,2640-2650,3050-3060`
- Test: `tools/tests/test_fis_cluster_sim.py` (Phase 1 smoke test)

**Interfaces:**
- Consumes: `vip_bridge_receive()` `VIP_BRIDGE_CAN_TX` (`qemu/hw/misc/rcd330_vip.c:1631-1642`), `vip_notify_host()`.
- Produces: Control socket command `CAN_TAP 0|1` (`OK CAN_TAP` / `ERR CAN_TAP`), unsolicited line `CAN_TX <id_hex> <dlc> <hex_bytes>\n` emitted for **both** PQ (`platform == 1`) and MQB (`platform == 2`) when `s->can_tap` is true.

- [ ] **Step 1: Add `bool can_tap` field to `Rcd330VipState` and reset it**

In `qemu/hw/misc/rcd330_vip.c`, add `bool can_tap;` right below `bool car_trace;` (or alongside `MqbBapState mqb_bap;` around line 190), and set `s->can_tap = false;` inside `rcd330_vip_reset()`.

- [ ] **Step 2: Update `vip_bridge_handle_can_tx()` to accept PQ & MQB and emit `CAN_TX` when tapped**

Replace lines 1122–1131 of `qemu/hw/misc/rcd330_vip.c`:

```c
static void vip_bridge_handle_can_tx(Rcd330VipState *s, uint32_t can_id,
                                     const uint8_t *data, uint8_t dlc)
{
    if (s->can_tap) {
        char hex[32];
        size_t pos = 0;
        for (uint8_t i = 0; i < dlc && i < 8; i++) {
            pos += (size_t)snprintf(hex + pos, sizeof(hex) - pos,
                                    i ? " %02X" : "%02X", data[i]);
        }
        hex[pos] = '\0';
        vip_notify_host(s, "CAN_TX %X %u%s%s\n",
                        can_id, dlc, dlc ? " " : "", hex);
    }
    if (s->platform == 2) {
        if (mqb_bap_on_can_tx(&s->mqb_bap, can_id, data, dlc)) {
            vip_bridge_bap_arm(s);
        }
    }
}
```

- [ ] **Step 3: Add `CAN_TAP 0|1` command handler in `vip_process_ctl_line()`**

Directly after the `CAR_TRACE ` branch (~line 2648 of `qemu/hw/misc/rcd330_vip.c`):

```c
    } else if (!strncmp(line, "CAN_TAP ", 8)) {
        if (sscanf(line + 8, "%d", &a) == 1 && (a == 0 || a == 1)) {
            s->can_tap = (a != 0);
            vip_notify_host(s, "OK CAN_TAP\n");
        } else {
            vip_notify_host(s, "ERR CAN_TAP\n");
        }
```

- [ ] **Step 4: Build QEMU and check existing tests stay green**

Run `./tools/build_qemu.sh && python3 -m unittest tools/tests/test_mqb_car_bap.py -v`.

**Expected result** — QEMU builds cleanly; existing MQB BAP tests pass (note `CAN_TAP` defaults to `0`, so zero unsolicited output breaks existing tests).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/misc/rcd330_vip.c
git -C qemu commit -m "rcd330_vip: route PQ/MQB CAN TX and add CAN_TAP control command"
```

---

## Phase 2: Pure-C Cluster BAP ASG Engine (`LSG 0x31`, `0x28`, `0x32`, `0x2B`)

### Task 2: Implement `rcd330_cluster_bap.{h,c}` with standalone C11 unit tests

**Files:**
- Create: `qemu/include/hw/misc/rcd330_cluster_bap.h`
- Create: `qemu/hw/misc/rcd330_cluster_bap.c`
- Create: `tools/tests/test_cluster_bap_engine.c`
- Change: `qemu/hw/misc/meson.build:185`

**Interfaces:**
- Consumes: `ClusterBapCanSendFn(void *opaque, uint32_t can_id, const uint8_t *data, uint8_t dlc)` and `ClusterBapEventFn(void *opaque, const char *evt_line)`.
- Produces:
  - `void cluster_bap_init(ClusterBapState *st, uint8_t platform, ClusterBapCanSendFn send_cb, void *send_opaque, ClusterBapEventFn evt_cb, void *evt_opaque);`
  - `void cluster_bap_reset(ClusterBapState *st, uint8_t platform);`
  - `void cluster_bap_start_handshakes(ClusterBapState *st);` (emits BAP `GetAll` (`OpCode 1, FctID 0x01`) for PQ `LSG 0x31`/`0x32`/`0x2B` on `0x67C` or MQB `LSG 0x28`/`0x31`/`0x32` on `0x1733xx00`).
  - `bool cluster_bap_on_can_tx(ClusterBapState *st, uint32_t can_id, const uint8_t *data, uint8_t dlc);`
  - `int cluster_bap_drain_outbox(ClusterBapState *st, int max_frames);`
  - `bool cluster_bap_call_action(ClusterBapState *st, const char *action, uint8_t arg);` (`ACCEPT`, `HANGUP`, `HOLD`, `RESUME`, `SWAP`, `HOLD_ACCEPT`, `MUTE`, `HANDSFREE`)
  - `bool cluster_bap_kpb_mfl_key(ClusterBapState *st, uint8_t key_code);`
  - `void cluster_bap_dump_state(const ClusterBapState *st, ClusterBapEventFn cb, void *opaque);`

- [ ] **Step 1: Create `qemu/include/hw/misc/rcd330_cluster_bap.h`**

```c
/*
 * Pure-C VW Instrument Cluster (FIS / Maxi-DOT / MFA+ / AID) BAP ASG Engine
 *
 * Implements the cluster-side BAP ASG (client) for both PQ (11-bit CAN) and
 * MQB (29-bit CAN):
 *  - LSG 0x31 Audio (PQ 0x66C <-> 0x67C, MQB 0x17333110 <-> 0x17333100):
 *    supports both stock PQ phone-call hijack (ActiveSource 0x11/0x12) and
 *    full Radio / Media / CarPlay / Android Auto metadata.
 *  - LSG 0x28 Telephone (MQB 0x17332810/11 <-> 0x17332800/01):
 *    full 3-call state, carrier/signal/battery, CallDurationSync, and
 *    bidirectional call-control methods (0x1D..0x25).
 *  - LSG 0x32 Navigation (PQ 0x67D <-> 0x67C DF 3.0, MQB 0x17333210 <-> 0x17333200 DF 4.4):
 *    route guidance status, maneuver arrows (PQ FctID 0x16 Array vs MQB FctID 0x17 Property),
 *    distance, street & signpost info.
 *  - LSG 0x2B Secondary Display / KPB (PQ 0x66F <-> 0x67C):
 *    12-cell frame decode + auto FrameDataAck (0x15) + PUA UTF-8 glyphs.
 *  - Non-BAP monitors: PQ 0x661 (mRadio_4) and MQB 0x650 (Radio_01 RF freq).
 *
 * Zero QEMU header dependencies: compilable standalone for host unit tests.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef HW_MISC_RCD330_CLUSTER_BAP_H
#define HW_MISC_RCD330_CLUSTER_BAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLUSTER_BAP_OUTBOX_CAP   256
#define CLUSTER_BAP_RX_SLOTS     16
#define CLUSTER_BAP_MAX_PAYLOAD  700  /* KPB FrameData up to 685 B */
#define CLUSTER_BAP_MAX_CALLS    3
#define CLUSTER_BAP_MAX_KPB_CELLS 12

/* VW BAP 3-bit OpCodes (ASG <-> FSG) */
#define CLUSTER_BAP_OP_RESET        0u
#define CLUSTER_BAP_OP_GET          1u
#define CLUSTER_BAP_OP_SETGET       2u
#define CLUSTER_BAP_OP_HB_STATUS    3u
#define CLUSTER_BAP_OP_STATUS       4u
#define CLUSTER_BAP_OP_STATUS_ACK   5u
#define CLUSTER_BAP_OP_ACK          6u
#define CLUSTER_BAP_OP_ERROR        7u
/* Method opcodes share the 3-bit field: StartResult=2, Processing=3, Result=4 */

typedef void (*ClusterBapCanSendFn)(void *opaque, uint32_t can_id,
                                    const uint8_t *data, uint8_t dlc);
typedef void (*ClusterBapEventFn)(void *opaque, const char *line);

typedef struct ClusterBapCanFrame {
    uint32_t can_id;
    uint8_t  dlc;
    uint8_t  data[8];
} ClusterBapCanFrame;

typedef struct ClusterBapRxSlot {
    bool     active;
    uint32_t can_id;
    uint8_t  ch;
    uint8_t  lsg;
    uint8_t  op;
    uint8_t  fct;
    uint8_t  next_seq;
    uint16_t expected_len;
    uint16_t received;
    uint8_t  buf[CLUSTER_BAP_MAX_PAYLOAD];
} ClusterBapRxSlot;

typedef struct ClusterCallSlot {
    uint8_t state;       /* 0=idle, 1=ring/in, 2=dial, 3=active, 4=held, 5=wait */
    uint8_t type;
    uint8_t actions;
    uint16_t start_hms;  /* packed (hh<<12)|(mm<<6)|ss from CallDurationSync */
    char    name[65];
    char    number[49];
} ClusterCallSlot;

typedef struct ClusterTelState {
    bool    online;
    uint8_t op_state;        /* FSG_OperationState */
    uint8_t service_support[8];
    uint8_t reg_state;
    uint8_t roaming;
    uint8_t signal_pct;      /* 0..100 */
    uint8_t battery_pct;     /* 0..100 */
    uint8_t battery_warn;
    bool    handsfree;
    bool    mic_muted;
    char    active_user[50]; /* phone name or "Apple CarPlay" */
    char    carrier[40];
    ClusterCallSlot calls[CLUSTER_BAP_MAX_CALLS];
    uint8_t pending_method_fct;
    uint8_t last_method_result;
} ClusterTelState;

typedef struct ClusterAudioState {
    bool     online;
    uint8_t  df_major;       /* 3=PQ DF 3.1, 4=MQB DF 4.4 (from BAP_Config) */
    uint8_t  df_minor;
    uint8_t  op_state;       /* 0=normal, 1=standby/off */
    uint8_t  source_type;    /* 0x01=FM, 0x02=AM, 0x06=SD, 0x07=USB, 0x11/0x12=PQ Phone, 0xFF=PQ BT, etc. */
    uint8_t  source_state;   /* FctID 0x14 SourceState */
    bool     pq_phone_hijack;
    uint8_t  pq_call_state;  /* 0=idle, 1=incoming (0x12), 2=active (0x11) */
    char     source_name[62];/* FctID 0x11 SourceText / ActiveSourceName (may hold VW PUA icons) */
    char     primary[65];    /* Station PS / Track Title / PQ Caller Name */
    char     secondary[65];  /* RDS RT / Artist / PQ Caller Number */
    char     tertiary[65];   /* Album / Frequency */
    uint32_t track_pos_s;    /* MQB DF 4.4 FctID 0x34 PlayPosition */
    uint32_t track_len_s;
    /* Non-BAP RF telemetry (PQ 0x661 / MQB 0x650) */
    bool     rf_active;
    uint8_t  rf_band;        /* 0=AM, 1=FM */
    uint16_t rf_freq_raw;    /* FM: 100kHz units, AM: kHz */
} ClusterAudioState;

typedef struct ClusterNavState {
    bool     online;
    uint8_t  df_major;       /* 3=PQ DF 3.0 (0x16 Array), 4=MQB DF 4.4 (0x17 Prop) */
    uint8_t  df_minor;
    uint8_t  op_state;
    bool     rg_active;      /* RG_Status FctID 0x11 */
    uint8_t  maneuver_main;  /* ManeuverDescriptor main icon code */
    uint8_t  maneuver_dir;   /* direction / roundabout angle */
    uint8_t  maneuver_z;     /* exit number / lane hint */
    uint32_t dist_maneuver_m;
    uint8_t  dist_unit;      /* 0=m, 1=km, 2=yd, 3=mi */
    uint32_t dist_dest_m;
    uint16_t eta_min;
    uint16_t compass_deg;
    char     current_street[65];
    char     turn_to_street[65];
    char     signpost[65];
} ClusterNavState;

typedef struct ClusterKpbCell {
    bool    visible;
    uint8_t entry_type;
    uint8_t attr;            /* 0x80 VIS, 0x08 ACT, 0x04 SEL, 0x02 FOC, 0x01 SELECTABLE */
    char    text[96];        /* UTF-8 including VW PUA icons U+F7F4..U+FC0B */
} ClusterKpbCell;

typedef struct ClusterKpbState {
    bool           online;
    uint8_t        frame_id;
    uint8_t        focus_frame_id;
    uint8_t        scroll_pos;
    uint8_t        scroll_len;
    uint8_t        scroll_flags;
    ClusterKpbCell cells[CLUSTER_BAP_MAX_KPB_CELLS];
} ClusterKpbState;

typedef struct ClusterBapState {
    uint8_t             platform; /* 1=PQ, 2=MQB */
    ClusterBapCanSendFn send_cb;
    void               *send_opaque;
    ClusterBapEventFn   evt_cb;
    void               *evt_opaque;

    ClusterBapCanFrame  outbox[CLUSTER_BAP_OUTBOX_CAP];
    uint16_t            outbox_head;
    uint16_t            outbox_count;

    ClusterBapRxSlot    rx_slots[CLUSTER_BAP_RX_SLOTS];
    uint8_t             rx_rr;

    ClusterTelState     tel;
    ClusterAudioState   audio;
    ClusterNavState     nav;
    ClusterKpbState     kpb;
} ClusterBapState;

void cluster_bap_init(ClusterBapState *st, uint8_t platform,
                      ClusterBapCanSendFn send_cb, void *send_opaque,
                      ClusterBapEventFn evt_cb, void *evt_opaque);
void cluster_bap_reset(ClusterBapState *st, uint8_t platform);
void cluster_bap_start_handshakes(ClusterBapState *st);

bool cluster_bap_on_can_tx(ClusterBapState *st, uint32_t can_id,
                           const uint8_t *data, uint8_t dlc);
int  cluster_bap_drain_outbox(ClusterBapState *st, int max_frames);

bool cluster_bap_call_action(ClusterBapState *st, const char *action, uint8_t arg);
bool cluster_bap_kpb_mfl_key(ClusterBapState *st, uint8_t key_code);
void cluster_bap_dump_state(const ClusterBapState *st,
                            ClusterBapEventFn cb, void *opaque);

#endif /* HW_MISC_RCD330_CLUSTER_BAP_H */
```

- [ ] **Step 2: Write the failing standalone C11 unit test suite `tools/tests/test_cluster_bap_engine.c`**

Cover all 4 LSGs plus all 5 Review Focus edge cases (interleaved channels + corrupt seq, UTF-8 + newline escaping, platform switch/reset, PQ `0x11`/`0x12` phone hijack vs. FM/Media source, heartbeat suppression of duplicate `FIS_EVT`):

```c
/*
 * Standalone C11 unit tests for the Cluster BAP ASG Engine (rcd330_cluster_bap).
 *
 * Build & run:
 *   cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      -Iqemu/include tools/tests/test_cluster_bap_engine.c \
 *      qemu/hw/misc/rcd330_cluster_bap.c -o /tmp/test_cluster_bap_engine && \
 *      /tmp/test_cluster_bap_engine
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hw/misc/rcd330_cluster_bap.h"

typedef struct Cap {
    ClusterBapCanFrame tx[128];
    int tx_n;
    char evts[128][512];
    int evt_n;
} Cap;

static void on_can(void *op, uint32_t id, const uint8_t *d, uint8_t dlc)
{
    Cap *c = (Cap *)op;
    assert(c->tx_n < 128);
    c->tx[c->tx_n].can_id = id;
    c->tx[c->tx_n].dlc = dlc;
    memcpy(c->tx[c->tx_n].data, d, dlc);
    c->tx_n++;
}

static void on_evt(void *op, const char *line)
{
    Cap *c = (Cap *)op;
    assert(c->evt_n < 128);
    /* Review Focus #2: emitted line must have no embedded CR/LF before trailing \n */
    size_t len = strlen(line);
    assert(len > 0 && line[len - 1] == '\n');
    for (size_t i = 0; i + 1 < len; i++) {
        assert(line[i] != '\n' && line[i] != '\r');
    }
    snprintf(c->evts[c->evt_n++], sizeof(c->evts[0]), "%s", line);
}

/* Helper: segment and feed a BAP message into cluster_bap_on_can_tx() */
static void feed_bap(ClusterBapState *st, uint32_t can_id, uint8_t ch,
                     uint8_t lsg, uint8_t op, uint8_t fct,
                     const uint8_t *payload, uint16_t plen)
{
    uint8_t h0 = (uint8_t)(((op & 7u) << 4) | ((lsg >> 2) & 0x0Fu));
    uint8_t h1 = (uint8_t)(((lsg & 3u) << 6) | (fct & 0x3Fu));
    if (plen <= 6) {
        uint8_t f[8] = { h0, h1 };
        if (plen) {
            memcpy(f + 2, payload, plen);
        }
        assert(cluster_bap_on_can_tx(st, can_id, f, (uint8_t)(2 + plen)));
        return;
    }
    uint8_t f[8];
    f[0] = (uint8_t)(0x80u | ((ch & 3u) << 4) | ((plen >> 8) & 0x0Fu));
    f[1] = (uint8_t)(plen & 0xFFu);
    f[2] = h0;
    f[3] = h1;
    uint16_t first = plen < 4 ? plen : 4;
    memcpy(f + 4, payload, first);
    assert(cluster_bap_on_can_tx(st, can_id, f, (uint8_t)(4 + first)));
    uint16_t off = first;
    uint8_t seq = 0;
    while (off < plen) {
        uint8_t cf[8];
        cf[0] = (uint8_t)(0xC0u | ((ch & 3u) << 4) | (seq & 0x0Fu));
        uint16_t chunk = (plen - off) > 7 ? 7 : (uint16_t)(plen - off);
        memcpy(cf + 1, payload + off, chunk);
        assert(cluster_bap_on_can_tx(st, can_id, cf, (uint8_t)(1 + chunk)));
        off = (uint16_t)(off + chunk);
        seq = (uint8_t)((seq + 1u) & 0x0Fu);
    }
}

static void test_pq_phone_hijack_and_audio(void)
{
    Cap cap = {0};
    ClusterBapState st;
    cluster_bap_init(&st, 1, on_can, &cap, on_evt, &cap);
    cluster_bap_start_handshakes(&st);
    assert(cluster_bap_drain_outbox(&st, 16) >= 1);
    assert(cap.tx[0].can_id == 0x67Cu);

    /* Stock PQ incoming phone call on LSG 0x31: op=0x00, src=0x12, info=[len,name,len,num,0,0,0,0] */
    uint8_t op0[1] = { 0x00 };
    uint8_t src_in[4] = { 0x12, 0x00, 0x00, 0x00 };
    const char *nm = "Alice\nBob"; /* embedded newline tests escaping */
    const char *num = "+15550199";
    uint8_t info[64];
    size_t p = 0;
    info[p++] = (uint8_t)strlen(nm);
    memcpy(info + p, nm, strlen(nm)); p += strlen(nm);
    info[p++] = (uint8_t)strlen(num);
    memcpy(info + p, num, strlen(num)); p += strlen(num);
    memset(info + p, 0, 4); p += 4;

    feed_bap(&st, 0x66Cu, 0, 0x31, CLUSTER_BAP_OP_STATUS, 0x0F, op0, 1);
    feed_bap(&st, 0x66Cu, 0, 0x31, CLUSTER_BAP_OP_STATUS, 0x10, src_in, 4);
    feed_bap(&st, 0x66Cu, 0, 0x31, CLUSTER_BAP_OP_STATUS, 0x15, info, (uint16_t)p);

    assert(st.audio.pq_phone_hijack);
    assert(st.audio.pq_call_state == 1);
    assert(strcmp(st.audio.secondary, "+15550199") == 0);

    /* Review Focus #5: identical HeartbeatStatus must NOT emit duplicate FIS_EVT */
    int before = cap.evt_n;
    feed_bap(&st, 0x66Cu, 0, 0x31, CLUSTER_BAP_OP_HB_STATUS, 0x10, src_in, 4);
    assert(cap.evt_n == before);

    /* Review Focus #4: switching ActiveSource to FM (0x01) exits phone hijack */
    uint8_t src_fm[4] = { 0x01, 0x00, 0x00, 0x00 };
    feed_bap(&st, 0x66Cu, 0, 0x31, CLUSTER_BAP_OP_STATUS, 0x10, src_fm, 4);
    assert(!st.audio.pq_phone_hijack);
    assert(st.audio.source_type == 0x01);
}

static void test_mqb_tel_interleaved_and_call_control(void)
{
    Cap cap = {0};
    ClusterBapState st;
    cluster_bap_init(&st, 2, on_can, &cap, on_evt, &cap);

    /* Review Focus #1: interleave ch 0 (ActiveUser) and ch 1 (NetworkProvider) */
    const char *user = "Apple CarPlay";
    uint8_t u_pl[32] = { (uint8_t)strlen(user) };
    memcpy(u_pl + 1, user, strlen(user));
    feed_bap(&st, 0x17332810u, 0, 0x28, CLUSTER_BAP_OP_STATUS, 0x11,
             u_pl, (uint16_t)(1 + strlen(user)));
    assert(strcmp(st.tel.active_user, "Apple CarPlay") == 0);

    /* Corrupt continuation frame on ch 2 must be ignored without crash */
    uint8_t bad_cf[8] = { 0xE5, 1, 2, 3, 4, 5, 6, 7 };
    assert(cluster_bap_on_can_tx(&st, 0x17332810u, bad_cf, 8));

    /* Call control: AcceptCall -> FctID 0x1E StartResult (op=2) on 0x17332800 */
    cap.tx_n = 0;
    assert(cluster_bap_call_action(&st, "ACCEPT", 0));
    assert(cluster_bap_drain_outbox(&st, 4) == 1);
    assert(cap.tx[0].can_id == 0x17332800u);
    assert((cap.tx[0].data[1] & 0x3Fu) == 0x1Eu);

    /* Review Focus #3: reset clears active user and calls */
    cluster_bap_reset(&st, 1);
    assert(st.tel.active_user[0] == '\0');
    assert(st.platform == 1);
}

static void test_nav_and_kpb(void)
{
    Cap cap = {0};
    ClusterBapState st;
    cluster_bap_init(&st, 2, on_can, &cap, on_evt, &cap);

    /* MQB LSG 0x32 DF 4.4 Navigation: RG active + Distance 350m + TurnTo "Main St" + Maneuver right (FctID 0x17) */
    uint8_t cfg_mqb[6] = { 0x03, 0x00, 0x32, 0x00, 0x04, 0x04 };
    uint8_t rg[1] = { 0x01 };
    uint8_t dist[5] = { 0x5E, 0x01, 0x00, 0x00, 0x00 }; /* 350 m LE + unit 0=m */
    uint8_t man[3] = { 0x0D, 0x40, 0x00 }; /* right turn */
    uint8_t tt[16] = { 7, 'M','a','i','n',' ','S','t', 0 };
    feed_bap(&st, 0x17333210u, 0, 0x32, CLUSTER_BAP_OP_RESET, 0x02, cfg_mqb, 6);
    feed_bap(&st, 0x17333210u, 0, 0x32, CLUSTER_BAP_OP_STATUS, 0x11, rg, 1);
    feed_bap(&st, 0x17333210u, 0, 0x32, CLUSTER_BAP_OP_STATUS, 0x12, dist, 5);
    feed_bap(&st, 0x17333210u, 0, 0x32, CLUSTER_BAP_OP_STATUS, 0x17, man, 3);
    feed_bap(&st, 0x17333210u, 0, 0x32, CLUSTER_BAP_OP_STATUS, 0x14, tt, 9);
    assert(st.nav.rg_active);
    assert(st.nav.dist_maneuver_m == 350);
    assert(st.nav.maneuver_main == 0x0D);
    assert(strcmp(st.nav.turn_to_street, "Main St") == 0);

    /* PQ LSG 0x32 DF 3.0 on CAN 0x67D: ChangedArray on FctID 0x16 triggers segmented GetArray on 0x67C */
    cluster_bap_reset(&st, 1);
    cap.tx_n = 0;
    uint8_t cfg_pq[6] = { 0x03, 0x00, 0x32, 0x00, 0x03, 0x00 };
    uint8_t chg_arr[3] = { 0x00, 0x00, 0xFF };
    feed_bap(&st, 0x67Du, 0, 0x32, CLUSTER_BAP_OP_RESET, 0x02, cfg_pq, 6);
    feed_bap(&st, 0x67Du, 1, 0x32, CLUSTER_BAP_OP_HB_STATUS, 0x16, chg_arr, 3); /* op=3 ChangedArray */
    assert(cluster_bap_drain_outbox(&st, 8) >= 1);
    /* Verify segmented GetArray (0x80 0x03 0x1C 0x96 0x00 0x00 0x03) was sent on 0x67C */
    bool saw_get_array = false;
    for (int i = 0; i < cap.tx_n; i++) {
        if (cap.tx[i].can_id == 0x67Cu && cap.tx[i].data[0] == 0x80u &&
            cap.tx[i].data[1] == 0x03u && (cap.tx[i].data[3] & 0x3Fu) == 0x16u) {
            saw_get_array = true;
        }
    }
    assert(saw_get_array);

    /* PQ LSG 0x2B KPB FrameData (real Passat B7 layout) emits single-frame Set FrameDataAck (0x15) on 0x67C */
    cap.tx_n = 0;
    uint8_t kpb_fd[20] = { 0x01, 0x00, 0x00, 0x47, 0x00, 0x01, 0x00, 0x00, 0x80, 5, 'P','h','o','n','e' };
    feed_bap(&st, 0x66Fu, 0, 0x2B, CLUSTER_BAP_OP_STATUS, 0x14, kpb_fd, 15);
    assert(cluster_bap_drain_outbox(&st, 4) >= 1);
    assert(cap.tx[0].can_id == 0x67Cu);
    assert((cap.tx[0].data[1] & 0x3Fu) == 0x15u);
}

int main(void)
{
    test_pq_phone_hijack_and_audio();
    test_mqb_tel_interleaved_and_call_control();
    test_nav_and_kpb();
    printf("ALL CLUSTER BAP ENGINE TESTS PASSED\n");
    return 0;
}
```

- [ ] **Step 3: Run the test. Check that it fails (implementation not created yet)**

Run `cc -std=c11 -Wall -Wextra -Werror -Iqemu/include tools/tests/test_cluster_bap_engine.c qemu/hw/misc/rcd330_cluster_bap.c -o /tmp/test_cluster_bap_engine`.

**Expected result** — FAIL (`rcd330_cluster_bap.c: No such file or directory`).

- [ ] **Step 4: Implement `qemu/hw/misc/rcd330_cluster_bap.c` and register in `qemu/hw/misc/meson.build`**

Implement `qemu/hw/misc/rcd330_cluster_bap.c` with:
- Outbox ring (`enqueue_can_frame` + `enqueue_bap_tx` with explicit `bool force_segmented` flag per `docs/bap-protocol-reference.md` §1) and 16-slot `(can_id, ch)` BCL RX reassembler (`cluster_bap_on_can_tx`), handling 11-bit PQ IDs (`0x66C` LSG `0x31`, `0x67D` LSG `0x32`, `0x66F` LSG `0x2B`, `0x661` non-BAP) and 29-bit MQB IDs (`0x17332810/11` LSG `0x28`, `0x17333110` LSG `0x31`, `0x17333210` LSG `0x32`, `0x650` non-BAP).
- `BAP_Config` (`FctID 0x02`) handler: on `Reset` (`OpCode 0`), records `df_major`/`df_minor`, clears stale LSG state, and automatically enqueues `GetAll` (`OpCode 1, FctID 0x01`).
- `sanitize_copy()` helper that strips `\r`/`\n` (replacing with space) and trims cleanly at valid UTF-8 character boundaries (never splitting a multi-byte sequence).
- `LSG 0x31` decoder (PQ `DF 3.1` & MQB `DF 4.4`):
  - `FctID 0x0F` (`FSG_OperationState`), `0x10` (`Source` 4 B PQ / `ActiveSource` 6 B MQB: sets `pq_phone_hijack = (platform == 1 && (src == 0x11 || src == 0x12))`), `0x11` (`SourceText` / `ActiveSourceName`, preserving VW PUA icons like `U+F7FE`), `0x14` (`SourceState`), `0x15` (`NowPlaying` / `CurrentStationInfo`: parses `[len1, str1][len2, str2][len3, str3][3 trailing bytes]` for both PQ phone hijack and radio/media), and MQB `DF 4.4` `FctID 0x34` (`PlayPosition`).
- `LSG 0x28` decoder:
  - `FctID 0x0F`, `0x10` (`MobileServiceSupport`), `0x11` (`ActiveUser`), `0x12` (`RegisterState`), `0x14` (`NetworkProvider`), `0x15` (`SignalQuality`), `0x16` (`CallState`, first 3 slots), `0x17` (`CallInfo`, first 3 slots), `0x18` (`CallDurationSync`), `0x21` (`HandsFreeOnOff`), `0x22` (`MicroMuteOnOff`), `0x2B` (`MobileBatteryLevel`), plus `Processing` (wire op `3`) / `Result` (wire op `4`) / `Error` (wire op `7`) replies for call-control methods.
- `LSG 0x32` decoder (DF-aware PQ `DF 3.0` vs. MQB `DF 4.4`):
  - Shared: `FctID 0x0F`, `0x10` (`CompassInfo`), `0x11` (`RG_Status`), `0x12` (`DistanceToNextManeuver`), `0x13` (`CurrentPositionInfo`), `0x14` (`TurnToInfo`).
  - PQ `DF 3.0` (`df_major <= 3` or `platform == 1`): `0x15` (`DistanceTimeToDestination` combined), `0x16` (`ManeuverDescriptor` **Array**: on `ChangedArray` op `3` immediately enqueues segmented `GetArray` `80 03 1C 96 00 00 03` on `0x67C`; on `StatusArray` op `4` decodes `{A, B, C, Text}` element 0).
  - MQB `DF 4.4` (`df_major >= 4` or `platform == 2`): `0x15` (`DistanceToDestination`), `0x16` (`TimeToDestination`), `0x17` (`ManeuverDescriptor` Property).
- `LSG 0x2B` KPB decoder:
  - `FctID 0x13` (`FrameStatus`), `0x14` (`FrameData`: parses `[frameId][topElem][listOp][arrayHdr][cells...]` with `recordAddress` bitmask `1`=name, `2`=type, `4`=attr, and immediately enqueues single-frame `Set` `FctID 0x15` `FrameDataAck` on `0x67C`), `0x16` (`ScrollBar`).
- Change-detected `FIS_EVT` emitter (`FIS_EVT AUDIO ...`, `FIS_EVT TEL ...`, `FIS_EVT CALL <slot> ...`, `FIS_EVT NAV ...`, `FIS_EVT KPB ...`, `FIS_EVT RF ...`) so identical `HeartbeatStatus` frames produce zero duplicate events.
- Add `'rcd330_cluster_bap.c'` to `qemu/hw/misc/meson.build` line 185 alongside `'rcd330_mqb_bap.c'`.

- [ ] **Step 5: Run standalone C11 ASan/UBSan test suite**

Run:
```bash
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -Iqemu/include tools/tests/test_cluster_bap_engine.c \
   qemu/hw/misc/rcd330_cluster_bap.c -o /tmp/test_cluster_bap_engine && \
   /tmp/test_cluster_bap_engine
```

**Expected result** — `ALL CLUSTER BAP ENGINE TESTS PASSED` with zero ASan/UBSan errors.

- [ ] **Step 6: Commit the changes**

```bash
git -C qemu add include/hw/misc/rcd330_cluster_bap.h hw/misc/rcd330_cluster_bap.c hw/misc/meson.build
git -C qemu commit -m "rcd330_cluster_bap: add pure-C PQ/MQB FIS BAP ASG engine (LSG 0x31/0x28/0x32/0x2B)"
git add tools/tests/test_cluster_bap_engine.c
git commit -m "test: add standalone C11 unit tests for rcd330_cluster_bap"
```

---

### Task 3: Wire `ClusterBapState` into `rcd330_vip.c` (TCP `FIS_STATE`, `FIS_CMD`, `FIS_EVT`)

**Files:**
- Change: `qemu/hw/misc/rcd330_vip.c:25-30,185-196,1100-1135,1230-1240,2640-2660,3020-3060`

**Interfaces:**
- Consumes: `cluster_bap_*` from Task 2; `MqbBapState` MFA/Clock/UnitMaster state in `rcd330_vip.c`.
- Produces:
  - Control commands:
    - `FIS_STATE` → emits full current `FIS_EVT ...` snapshot followed by `OK FIS_STATE\n`
    - `FIS_HANDSHAKE` → calls `cluster_bap_start_handshakes()`, arms BAP timer, replies `OK FIS_HANDSHAKE\n`
    - `FIS_CALL <ACCEPT|HANGUP|HOLD|RESUME|SWAP|HOLD_ACCEPT|MUTE|HANDSFREE> [arg]` → calls `cluster_bap_call_action()`, replies `OK FIS_CALL\n` / `ERR FIS_CALL\n`
  - Unsolicited lines on port `4444`: `FIS_EVT <domain> <fields...>\n` (for Audio, Tel, Call, Nav, KPB, RF, and MQB MFA/Units/Clock mirror).

- [ ] **Step 1: Add `ClusterBapState cluster_bap;` to `Rcd330VipState` and wire callbacks**

Include `"hw/misc/rcd330_cluster_bap.h"`, add `ClusterBapState cluster_bap;` to `Rcd330VipState`, and add thin callbacks:

```c
static void vip_cluster_bap_can_send_cb(void *opaque, uint32_t can_id,
                                        const uint8_t *data, uint8_t dlc)
{
    Rcd330VipState *s = RCD330_VIP(opaque);
    vip_bridge_send_can_rx(s, can_id, data, dlc);
}

static void vip_cluster_bap_evt_cb(void *opaque, const char *line)
{
    Rcd330VipState *s = RCD330_VIP(opaque);
    vip_notify_host(s, "%s", line);
}
```

- [ ] **Step 2: Initialize/reset `cluster_bap`, hook into `vip_bridge_handle_can_tx()`, and drain outbox in `vip_bridge_bap_timer_cb()`**

- In `rcd330_vip_realize()` (~line 3024): call `cluster_bap_init(&s->cluster_bap, s->platform, vip_cluster_bap_can_send_cb, s, vip_cluster_bap_evt_cb, s);`.
- In `rcd330_vip_reset()` (~line 3054): call `cluster_bap_reset(&s->cluster_bap, s->platform);`.
- In `vip_bridge_handle_can_tx()`: feed `cluster_bap_on_can_tx(&s->cluster_bap, can_id, data, dlc)` for **both** PQ and MQB; arm `bridge_bap_timer` if `s->cluster_bap.outbox_count > 0`.
- In `vip_bridge_bap_timer_cb()`: drain `cluster_bap_drain_outbox(&s->cluster_bap, 8)` alongside `mqb_bap_drain_outbox(&s->mqb_bap, 8)` and re-arm if either outbox is non-empty.
- When boot completes (`bridge_boot_phase` reaches active / `mqb_bap_start_all()` runs, plus on PQ after Clamp 15 boot): call `cluster_bap_start_handshakes(&s->cluster_bap)` and arm timer.
- Whenever `mqb_bap_on_can_tx()` updates `LSG 0x0F` (MFA checkboxes/trip reset), `LSG 0x11` (Clock), or `LSG 0x13` (UnitMaster), emit `FIS_EVT MFA ...` / `FIS_EVT UNITS ...` so the cluster display mirrors headunit settings immediately.

- [ ] **Step 3: Add `FIS_STATE`, `FIS_HANDSHAKE`, and `FIS_CALL` commands in `vip_process_ctl_line()`**

```c
    } else if (!strcmp(line, "FIS_STATE")) {
        cluster_bap_dump_state(&s->cluster_bap, vip_cluster_bap_evt_cb, s);
        vip_notify_host(s, "FIS_EVT VEHICLE %u %u %u %d %u %02u:%02u\n",
                        s->platform, s->speed_kmh, s->rpm, (int)s->ext_temp_c,
                        s->doors_mask, s->can_time_hour, s->can_time_min);
        vip_notify_host(s, "OK FIS_STATE\n");
    } else if (!strcmp(line, "FIS_HANDSHAKE")) {
        cluster_bap_start_handshakes(&s->cluster_bap);
        vip_bridge_bap_arm(s);
        vip_notify_host(s, "OK FIS_HANDSHAKE\n");
    } else if (sscanf(line, "FIS_CALL %31s %d", arg1, &a) >= 1) {
        int has_arg = (sscanf(line, "FIS_CALL %31s %d", arg1, &a) == 2);
        if (cluster_bap_call_action(&s->cluster_bap, arg1,
                                    (uint8_t)(has_arg ? a : 0))) {
            vip_bridge_bap_arm(s);
            vip_notify_host(s, "OK FIS_CALL\n");
        } else {
            vip_notify_host(s, "ERR FIS_CALL\n");
        }
```

- [ ] **Step 4: Build QEMU and check**

Run `./tools/build_qemu.sh`.

**Expected result** — Compiles cleanly with zero warnings.

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/misc/rcd330_vip.c
git -C qemu commit -m "rcd330_vip: integrate ClusterBapState and FIS_STATE/FIS_HANDSHAKE/FIS_CALL"
```

---

## Phase 3: Qt6 FIS Cluster Display Window (`tools/rcd330_gui/`)

### Task 4: Parse `FIS_EVT` and `CAN_TX` in `VipClient`

**Files:**
- Change: `tools/rcd330_gui/src/vip_client.h:29-36`
- Change: `tools/rcd330_gui/src/vip_client.cpp:152-177`
- Test: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: Unsolicited `FIS_EVT ...` and `CAN_TX ...` lines from QEMU port `4444`.
- Produces: Qt signals `void fisEventReceived(const QString &payload);` and `void canTxObserved(const QString &frameLine);` on `VipClient`.

- [ ] **Step 1: Add failing Qt6 unit test in `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add a test method `testVipClientParsesFisAndCanTx()` that starts a local `QTcpServer`, connects `VipClient`, writes `FIS_EVT AUDIO 1 FM|BBC Radio 1|Drive Time|\n` and `CAN_TX 66C 8 4C 55 05 41 6C 69 63 65\n` followed by `PONG\n`, and asserts `QSignalSpy` catches both `fisEventReceived` and `canTxObserved` without breaking `m_inFlight` command replies.

- [ ] **Step 2: Run the GUI tests. Check for the expected failure**

Run `./tools/build_gui.sh --test`.

**Expected result** — FAIL (`fisEventReceived` not declared).

- [ ] **Step 3: Add signals to `VipClient` and intercept prefixes in `VipClient::onReadyRead()`**

In `tools/rcd330_gui/src/vip_client.h`:
```cpp
    void fisEventReceived(const QString &payload);
    void canTxObserved(const QString &frameLine);
```

In `tools/rcd330_gui/src/vip_client.cpp` inside `onReadyRead()` right after `AUDIO `:
```cpp
        if (line.startsWith("FIS_EVT ")) {
            emit fisEventReceived(line.mid(8).trimmed());
            continue;
        }
        if (line.startsWith("CAN_TX ")) {
            emit canTxObserved(line.mid(7).trimmed());
            continue;
        }
```

- [ ] **Step 4: Build the GUI unit tests. Run them**

Run `./tools/build_gui.sh --test`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/rcd330_gui/src/vip_client.h tools/rcd330_gui/src/vip_client.cpp tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add FIS_EVT and CAN_TX push signals to VipClient"
```

---

### Task 5: Build `FisScreenWidget` and detachable `FisClusterWindow`

**Files:**
- Create: `tools/rcd330_gui/src/fis_screen_widget.h`
- Create: `tools/rcd330_gui/src/fis_screen_widget.cpp`
- Create: `tools/rcd330_gui/src/fis_cluster_window.h`
- Create: `tools/rcd330_gui/src/fis_cluster_window.cpp`
- Change: `tools/rcd330_gui/CMakeLists.txt:10-33`
- Change: `tools/rcd330_gui/src/main_window.h:1-70`
- Change: `tools/rcd330_gui/src/main_window.cpp:95-215`
- Test: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: `VipClient::fisEventReceived`, `VipClient::canTxObserved`, `VipClient::sendCommand`, `VipClient::rebootObserved`.
- Produces:
  - `FisScreenWidget`: 260×340 styled canvas with `enum class Style { PqWhite, PqColor, MqbAid }`, `enum class Page { Mfa, Audio, Navigation, Telephone, Kpb }`, `applyFisEvent(const QString &evt)`, `setPage(Page)`, `setStyle(Style)`, `resetState()`.
  - `FisClusterWindow`: Detachable `QDialog`/`QWidget` window (toggled by `"Cluster (FIS)"` button in `MainWindow` sub-bar) with page switcher / virtual MFL buttons (`▲ ▼ ◀ ▶ OK BACK`), MQB call-control buttons (`Accept`, `Hang Up`, `Hold`, `Resume`, `Swap`, `Mute`, `Hands-Free`), style selector (`Auto / PQ White / PQ Color / MQB AID`), `"Sync Handshake"` button (`FIS_HANDSHAKE`), and collapsible live BAP/CAN Inspector (`CAN_TAP 0|1`).

- [ ] **Step 1: Add failing Qt6 unit tests in `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add `testFisClusterWindowStateAndCommands()` verifying:
1. Feeding `FIS_EVT AUDIO ...` updates the Audio page title/artist/source and auto-switches to Telephone overlay when PQ hijack `pq_phone=1` arrives.
2. Feeding `FIS_EVT NAV 1 13 350 0|Main St|A9 Munich` updates the Navigation page maneuver icon, distance (`350 m`), and street/signpost text.
3. Feeding `FIS_EVT TEL ...` + `FIS_EVT CALL 0 ...` updates MQB Telephone state and clicking the `"Accept"` button emits `FIS_CALL ACCEPT`.
4. `resetState()` clears all calls, audio track, and navigation maneuver cleanly (Review Focus #3).

- [ ] **Step 2: Implement `FisScreenWidget` (`fis_screen_widget.{h,cpp}`)**

Implement custom `QPainter` rendering for:
- **Persistent header**: Clock, exterior temp (`°C`/`°F`), gear, signal bars (0–5) + battery icon + BT/CarPlay badge, door-open indicator.
- **MFA page**: Speed, range, active trip bank, filtered by MQB `LSG 0x0F` visibility bitmask.
- **Audio / Media page**: Source badge (`FM`, `AM`, `SD`, `USB`, `BT Audio`, `CarPlay`, `Android Auto`), station/track primary line, RDS RT/artist secondary line, album/frequency tertiary line, elapsed/total progress bar, plus raw RF frequency fallback (`0x650`) when stock MQB VIP sends no `LSG 0x31`.
- **Navigation page**: Vector turn arrow renderer for `ManeuverDescriptor` (straight, left/right, slight/sharp turn, U-turn, roundabout with exit number, highway exit, destination flag), large distance readout (`350 m` / `1.2 km`), `TurnTo` street name, `Signpost` badge, current street, and ETA/distance footer.
- **Telephone page / overlay**: Renders PQ `LSG 0x31` incoming/active caller overlay OR MQB `LSG 0x28` multi-call list (up to 3 calls, carrier, ActiveUser, mute/private badges, live ticking duration timer).
- **KPB page**: Renders 12-cell `LSG 0x2B` frames with cell focus highlight (`attr & 0x02`), checkbox/radio markers, scrollbar, and maps VW PUA glyphs (`U+F7F4..U+FC0B`) to crisp drawn vector icons.

- [ ] **Step 3: Implement `FisClusterWindow` (`fis_cluster_window.{h,cpp}`) and wire into `MainWindow` & `CMakeLists.txt`**

Add the `"Cluster (FIS)"` toggle button in `MainWindow`'s sub-bar next to `m_dockToggleBtn`, connect `m_vip.fisEventReceived` / `canTxObserved` / `rebootObserved` to `m_fisWindow`, and request `FIS_STATE` when the window is opened or `m_vip` connects.

- [ ] **Step 4: Build the GUI unit tests. Run them**

Run `./tools/build_gui.sh --test`.

**Expected result** — `test_rcd330_gui` PASS (all existing + new FIS tests green).

- [ ] **Step 5: Commit the changes**

```bash
git add tools/rcd330_gui/CMakeLists.txt tools/rcd330_gui/src/fis_screen_widget.{h,cpp} \
        tools/rcd330_gui/src/fis_cluster_window.{h,cpp} tools/rcd330_gui/src/main_window.{h,cpp} \
        tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add detachable PQ/MQB FIS cluster display window and BAP inspector"
```

---

## Phase 4: End-to-End Dual-QEMU Integration Tests

### Task 6: Add `tools/tests/test_fis_cluster_sim.py` covering stock PQ, stock MQB, and extended LSGs

**Files:**
- Create: `tools/tests/test_fis_cluster_sim.py`

**Interfaces:**
- Consumes: `./tools/run_rcd330.sh --headless`, TCP port `4444` (`BT CONNECT`, `BT CALL INCOMING`, `CAN_TAP`, `FIS_STATE`, `FIS_CALL`, `CAN`).
- Produces: Automated regression test suite runnable via `RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_fis_cluster_sim.py -v`.

- [ ] **Step 1: Write `tools/tests/test_fis_cluster_sim.py`**

Implement 3 test cases (following the harness style of `tools/tests/test_mqb_car_bap.py`):
1. `test_pq_5624_stock_call_reaches_fis_lsg31`: Boot `5624_vw` headless, connect virtual BT (`BT CONNECT TestPhone 11:22:33:44:55:66`), trigger `BT CALL INCOMING +15550199 Alice`, check `FIS_STATE` reports `pq_phone=1`, caller `"Alice"`, number `"+15550199"`, and after `BT CALL HANGUP` returns to Standby.
2. `test_mqb_5532_stock_call_and_cluster_accept_hangup`: Boot `5532` (skipped if `5532` firmware not present in `original-fw/`), trigger incoming BT call, check `FIS_STATE` reports `LSG 0x28` `ActiveUser`, call slot 0 incoming, then issue `FIS_CALL ACCEPT` and `FIS_CALL HANGUP 1` and check VIP processes both BAP methods end-to-end through `opt/hmi` → `opt/bt`.
3. `test_can_tap_and_reboot_clears_fis_state`: Check `CAN_TAP 1` streams live `CAN_TX` frames on PQ (`0x661`), `CAN_TAP 0` stops the stream, and `FIS_STATE` stays clean with no malformed lines.

- [ ] **Step 2: Run standalone C11, Qt6 GUI, and QEMU tests**

Run:
```bash
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -Iqemu/include tools/tests/test_cluster_bap_engine.c \
   qemu/hw/misc/rcd330_cluster_bap.c -o /tmp/test_cluster_bap_engine && /tmp/test_cluster_bap_engine
./tools/build_gui.sh --test
RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_fis_cluster_sim.py -v
```

**Expected result** — All three suites PASS.

- [ ] **Step 3: Update docs and commit**

Update [docs/cluster-integration.md](../../cluster-integration.md) with a brief pointer to the emulator FIS simulator commands (`CAN_TAP`, `FIS_STATE`, `FIS_HANDSHAKE`, `FIS_CALL`), then commit:

```bash
git add tools/tests/test_fis_cluster_sim.py docs/cluster-integration.md
git commit -m "test: add end-to-end PQ/MQB FIS cluster simulator tests"
```
