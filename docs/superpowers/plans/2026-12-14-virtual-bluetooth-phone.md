# Virtual Bluetooth Phone Simulator Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Upgrade the emulator's virtual ALPS C210 Bluetooth backend (`qemu/hw/misc/rcd330_alps_bt.c`) and Qt6 GUI (`tools/rcd330_gui/`) into a full interactive **Virtual Bluetooth Phone** that appears in the headunit's Bluetooth device search, performs SSP pairing, serves PBAP contacts & call history into stock `opt/bt`'s `pb.db`, handles outgoing calls dialed from the headunit dialpad/contacts, and triggers incoming/waiting calls and A2DP tracks from a dedicated GUI phone sidecar window.

**Architecture:** Extend `Rcd330AlpsBtChardev` (`qemu/hw/misc/rcd330_alps_bt.c`) with the verified ALPS C210 UART command/indication state machines from `docs/decompiled/5624/services/bt/` (Inquiry `0x0304`→`0x0404`/`0x0405`, SSP Pairing `0x0306`/`0x0307`→`0x040F`/`0x0406`/`0x0407` with service mask `0x002A` HFP+A2DP+PBAP, 2-slot HFP telephony `0x1001..0x1012` + `0x0110` status INDs, and PBAP vCard 2.1 streaming `0x5001`/`0x5002`→`0x5102`/`0x5101`). Push asynchronous phone events (`BT_EVT ...`) from `rcd330_alps_bt.c` through `rcd330_vip.c` over TCP port `4444` to a new detachable Qt6 `BtPhoneWindow` (`tools/rcd330_gui/src/bt_phone_window.{h,cpp}`) with pairing confirmation, live call controls, contacts editor, and A2DP track controls.

**Tech Stack:** C (QEMU `chardev-rcd330-alps-bt` & `rcd330-vip`), C++20 / Qt6 (`Widgets`, `Network`, `Test`), Python 3 `unittest` (QEMU end-to-end tests).

**Spec:** [docs/decompiled/5624/services/bt/README.md](../../decompiled/5624/services/bt/README.md) · [docs/decompiled/5624/services/bt/functions/0x53fc4.c](../../decompiled/5624/services/bt/functions/0x53fc4.c) (ALPS C210 wire schema) · [docs/decompiled/5624/services/bt/functions/0x4a830.c](../../decompiled/5624/services/bt/functions/0x4a830.c) (`OnGeneralInd`) · [docs/decompiled/5624/services/bt/functions/0x67ea0.c](../../decompiled/5624/services/bt/functions/0x67ea0.c) (`pimDataHandle` vCard 2.1)

## Global Constraints

- Every ALPS C210 UART frame MUST conform to the verified framing in `qemu/hw/misc/rcd330_alps_bt.c` (`ALPS_DEV_DATA = 0xD0`, `<HB` app length + subhdr `0x00`, even-length trailing `0x00` pad, reflected CRC-16 `0x8408`, and `Fifo8` TX pacing so i.MX6 UART5 never suffers FIFO overrun).
- All existing `BT STATUS`, `BT INFO`, `BT CONNECT <name> <mac>`, `BT DISCONNECT`, `BT CALL INCOMING <num> [name]`, `BT CALL ANSWER`, `BT CALL HANGUP`, and `BT A2DP <title>|<artist>|<album>` commands MUST remain 100% backward compatible so `test_emu_plan3_peripherals.py` and `test_hmi_phone.py` pass unchanged.
- `0x0407` (`BT_APPL_DEVICE_CONNECT_IND`) `function` bitmask MUST include `0x0020` (PBAP/PIM, verified in `0x674b4.c` line 33) alongside `0x0002` (HFP) and `0x0008` (A2DP/AVRCP) → `0x002A` so stock `opt/bt` automatically triggers PBAP download upon connection.
- PBAP `0x5102` vCard chunks MUST start with literal `"BEGIN:VCARD\r\n"` and end with `"END:VCARD\r\n"` (`parse_status = 0`, `objectDone = 1`, verified in `0x67ea0.c` line 99), and never exceed `opt/bt`'s requested `usBookSize` count (`0x67ea0.c` line 85).
- Unsolicited `BT_EVT` lines pushed to TCP port `4444` MUST be sanitized (no embedded `\r`/`\n`) and handled in `VipClient::onReadyRead()` without disrupting in-flight command replies.

## Review Focus

1. **ALPS UART5 burst overrun during PBAP multi-contact download**: Sending 10–30 vCard `0x5102` frames synchronously in one shot will overflow the `ALPS_BT_OUTBUF_SZ` (`4096` B) `Fifo8`; PBAP must stream vCards incrementally via a paced `QEMUTimer` (e.g., 1 vCard per 25 ms, or only when `fifo8_num_free(&s->outbuf) >= 512`), aborting cleanly on `REQ 0x5005` or disconnect.
2. **Pairing rejected or timed out vs. accepted**: If the user clicks **Reject** on the headunit (`RSP 0x040F accept=0`) or on the virtual phone (`BT PAIR REJECT`), the ALPS emulator MUST send `IND 0x0406` with `status != 0` (`0x01`) and NOT emit `0x0407`/`0x0417`, leaving the headunit cleanly back on the pairing screen.
3. **Headunit dials an unknown number vs. a contact in the phonebook**: On `REQ 0x1001` (Dial) from the headunit dialpad, if the number matches a virtual contact, populate `0x1116` (caller name) alongside `0x1114` (number); if unknown, emit empty/number only and still transition `3` (Dialing) → `4` (Alerting) so both Dialpad and Contacts dialing work identically to a real phone.
4. **Second call (Call Waiting / Hold / Swap) slot bookkeeping**: Holding call 1 while accepting a waiting call 2 must emit distinct slot status IDs (`0x1111..0x1117` for slot 1, `0x1121..0x1127` for slot 2, verified in `0x25188.c` line 628) and keep `0x1007` (`total_calls`) exact (`0`, `1`, or `2`) so neither `opt/bt` nor MQB BAP `LSG 0x28` gets stuck with a ghost call.
5. **Re-search / disconnect / headunit reboot lifecycle**: After `BT_RST` (`rcd330_alps_bt_set_reset(true→false)`) or `BT DISCONNECT`, any in-progress inquiry timer, pending SSP confirmation, active PBAP transfer, or call state must cancel cleanly while preserving the user's configured virtual phone name/MAC and contact list.

---

## File Structure

| File | Responsibility |
|---|---|
| `qemu/include/hw/misc/rcd330_alps_bt.h` | Add event callback registration `rcd330_alps_bt_set_evt_cb()` so `rcd330_alps_bt.c` can push `BT_EVT ...` lines to `rcd330_vip.c`. |
| `qemu/hw/misc/rcd330_alps_bt.c` | Implement discoverable phone identity, Inquiry (`0x0304`/`0x0305`), SSP Pairing (`0x0306`/`0x0307`/`0x040F`/`0x0406`/`0x0407` with `0x002A`), 2-call HFP state machine (`0x1001..0x1012` + carrier/signal/battery), paced PBAP vCard 2.1 server (`0x5001`/`0x5002` → `0x5102`/`0x5101`), and `BT PHONE` / `BT PAIR` / `BT CONTACT` / `BT CALL` control commands. |
| `qemu/hw/misc/rcd330_vip.c` | Register `rcd330_alps_bt_set_evt_cb()` to forward `BT_EVT ...` lines to TCP port `4444`. |
| `tools/rcd330_gui/src/vip_client.{h,cpp}` | Parse unsolicited `BT_EVT ...` lines and emit `btEventReceived(const QString &payload)`. |
| `tools/rcd330_gui/src/bt_phone_window.{h,cpp}` | Detachable Qt6 Virtual Phone sidecar window: Pairing/SSP dialog, Signal/Battery/Carrier controls, Incoming/Waiting/Remote-Answer/Remote-Hangup call panel, Contacts manager, and A2DP track panel. |
| `tools/rcd330_gui/src/main_window.{h,cpp}` & `CMakeLists.txt` | Add `"BT Phone"` toggle button to `MainWindow` sub-bar and compile/link `bt_phone_window.{h,cpp}`. |
| `tools/rcd330_gui/tests/test_rcd330_gui.cpp` | Qt6 offscreen unit tests for `VipClient` `BT_EVT` parsing and `BtPhoneWindow` pairing/call/contact commands. |
| `tools/tests/test_virtual_bt_phone.py` | Automated QEMU end-to-end tests: Search → SSP Pair → PBAP download into `pb.db` → Dialpad outgoing call → Incoming call → Call Waiting/Swap → Hangup. |

---

## Task 1: Virtual Phone Identity, Inquiry (`0x0304`), and SSP Pairing (`0x0306`/`0x0307`/`0x040F`)

**Files:**
- Change: `qemu/include/hw/misc/rcd330_alps_bt.h:1-20`
- Change: `qemu/hw/misc/rcd330_alps_bt.c:42-100,535-625,825-950,1045-1150`
- Change: `qemu/hw/misc/rcd330_vip.c` (where `rcd330_vip_set_alps_bt()` binds `s->alps_bt`)
- Test: `tools/tests/test_emu_plan3_peripherals.py` (regression) + `tools/tests/test_virtual_bt_phone.py` (new)

**Interfaces:**
- Consumes: Existing `alps_queue_app_msg()`, `alps_queue_status_ind()`, `parse_mac_str()` in `rcd330_alps_bt.c`.
- Produces:
  - `typedef void (*Rcd330AlpsBtEvtFn)(void *opaque, const char *line);`
  - `void rcd330_alps_bt_set_evt_cb(Chardev *chr, Rcd330AlpsBtEvtFn cb, void *opaque);`
  - ALPS UART handlers:
    - `REQ 0x0304` (Inquiry start) → `CFM 0x0304 (0x00)`, then via 150 ms `inquiry_timer`: if `discoverable`, emit `IND 0x0404` (`6B mac, 3B cod 0x5A020C, 1B nlen, name, 2B service 0x002A, 1B rssi 0xC8, 1B sdp_status 0x00`), then `IND 0x0405 (0x00)`.
    - `REQ 0x0305` (Inquiry cancel) → cancel `inquiry_timer`, emit `CFM 0x0305 (0x00)` + `IND 0x0405 (0x00)`.
    - `REQ 0x0306 (6B mac)` (Pair) & `REQ 0x0307 (1B inst, 6B mac, 2B func, 1B lk_len, lk)` (Connect):
      - If target MAC matches `phone_mac` and not yet paired: set `pair_pending = true`, generate passkey `123456`, emit `IND 0x040F (6B mac, 4B BE 123456)` + `BT_EVT PAIR_REQ <mac> 123456 <name>\n`.
      - On `RSP 0x040F (6B mac, 1B accept)` from `opt/bt`: store `headunit_pair_accept`. If rejected (`accept == 0`), emit `IND 0x0406 (status=1, 6B mac, 0)` + `BT_EVT PAIR_FAIL\n`. If accepted and (`auto_accept_pair` or phone already accepted via `BT PAIR ACCEPT`), complete pairing: emit `IND 0x0406 (status=0, 6B mac, 16, <16B linkkey>)`, mark `paired = true`, and complete connection (`0x0417` + `0x0407` with `func=0x002A` + `0x0408` connect complete + initial HFP carrier/signal/battery INDs).
      - On `REQ 0x0307` when already paired (or valid linkkey): immediately emit `0x0417` + `0x0407` (`func=0x002A`) + `0x0408` + HFP status INDs.
      - On `REQ 0x0309` (Disconnect) / `REQ 0x030E` (Unpair): emit `0x0409`/`0x040A`/`0x0417` (`con_status=0`), clear `connected` (and `paired` on `0x030E`), push `BT_EVT DISCONNECTED\n`.
  - Control commands: `BT PHONE SET <name> <mac>`, `BT PHONE DISCOVERABLE <0|1>`, `BT PHONE AUTO_PAIR <0|1>`, `BT PAIR ACCEPT`, `BT PAIR REJECT`, `BT PHONE STATE`.

- [ ] **Step 1: Add `Rcd330AlpsBtEvtFn` to `qemu/include/hw/misc/rcd330_alps_bt.h` and bind in `rcd330_vip.c`**

```c
typedef void (*Rcd330AlpsBtEvtFn)(void *opaque, const char *line);
void rcd330_alps_bt_set_evt_cb(Chardev *chr, Rcd330AlpsBtEvtFn cb, void *opaque);
```

In `rcd330_vip.c` inside `rcd330_vip_set_alps_bt()`, register a callback forwarding to `vip_notify_host(s, "%s", line)`.

- [ ] **Step 2: Add virtual phone state fields, `inquiry_timer`, and `alps_complete_connect()` helper in `rcd330_alps_bt.c`**

Add to `Rcd330AlpsBtChardev`:
```c
    Rcd330AlpsBtEvtFn evt_cb;
    void *evt_opaque;
    QEMUTimer *inquiry_timer;

    /* Virtual smartphone identity & pairing state (preserved across BT_RST) */
    uint8_t phone_mac[6];        /* default 11:22:33:44:55:66 */
    char    phone_name[128];     /* default "Virtual Phone" */
    bool    phone_discoverable;  /* default true */
    bool    phone_auto_pair;     /* default true */
    bool    phone_paired;
    bool    pair_pending;
    bool    hu_pair_accepted;
    bool    phone_pair_accepted;
    uint32_t pair_passkey;

    /* Simulated cellular/HFP telemetry */
    uint8_t hfp_service;         /* 1 = registered */
    uint8_t hfp_signal;          /* 0..5, default 4 */
    uint8_t hfp_roaming;         /* 0 */
    uint8_t hfp_battery;         /* 0..5, default 5 */
    char    hfp_carrier[33];     /* default "VW Virtual" */
```

Write helper `alps_emit_hfp_telemetry(s)` emitting `0x0110` status INDs for `0x1001` (`hfp_service`), `0x1002` (`1B len + hfp_carrier` per `0x25188.c:437`), `0x1003` (`hfp_signal`), `0x1004` (`hfp_roaming`), `0x1005` (`hfp_battery`), and update `alps_complete_connect(s)` so `0x0407` advertises `function = 0x002A` (`0x00, 0x2A`: HFP `0x02` + A2DP/AVRCP `0x08` + PBAP `0x20`).

- [ ] **Step 3: Implement `0x0304`, `0x0305`, `0x0306`, `0x0307`, `0x0309`, `0x030E`, and `RSP 0x040F` in `alps_handle_app_cmd()`**

Check `0x4a830.c:152-160` for exact `IND 0x0404` layout:
```c
/* IND 0x0404: (6 address, 3 cod, 10,7 name [1B len + name], 2 service BE, 1 rssi, 1 sdp_status) */
uint8_t dev[6 + 3 + 1 + 120 + 2 + 1 + 1];
size_t nlen = MIN(strlen(s->phone_name), (size_t)120);
size_t p = 0;
memcpy(dev + p, s->phone_mac, 6); p += 6;
dev[p++] = 0x5A; dev[p++] = 0x02; dev[p++] = 0x0C; /* Smartphone COD */
dev[p++] = (uint8_t)nlen;
memcpy(dev + p, s->phone_name, nlen); p += nlen;
dev[p++] = 0x00; dev[p++] = 0x2A; /* HFP + A2DP + PBAP */
dev[p++] = 0xC8; /* RSSI -56 dBm */
dev[p++] = 0x00; /* SDP OK */
alps_queue_app_msg(s, 0x0404, dev, (uint16_t)p);
```
Handle `RSP 0x040F (6B mac, 1B accept)` for both `accept == 1` and `accept == 0` (Review Focus #2). Cancel `inquiry_timer` and reset transient `pair_pending` inside `alps_bt_reset()` while preserving `phone_name`, `phone_mac`, `phone_discoverable`, and `phone_auto_pair` (Review Focus #5).

- [ ] **Step 4: Add `BT PHONE ...` and `BT PAIR ACCEPT|REJECT` control commands in `rcd330_alps_bt_process_ctl()`**

Implement `BT PHONE SET`, `BT PHONE DISCOVERABLE`, `BT PHONE AUTO_PAIR`, `BT PAIR ACCEPT`, `BT PAIR REJECT`, `BT PHONE STATE`, `BT SIGNAL <0-5>`, `BT BATTERY <0-5>`, `BT CARRIER <text>`.

- [ ] **Step 5: Build QEMU and check existing BT peripheral tests stay 100% green**

Run `./tools/build_qemu.sh && RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_emu_plan3_peripherals.py -v`.

**Expected result** — PASS (zero regressions on existing `BT CONNECT`, `BT CALL`, `BT A2DP`, and `BtConfigInitSM` tests).

- [ ] **Step 6: Commit the changes**

```bash
git -C qemu add include/hw/misc/rcd330_alps_bt.h hw/misc/rcd330_alps_bt.c hw/misc/rcd330_vip.c
git -C qemu commit -m "rcd330_alps_bt: add inquiry (0x0304/0x0404), SSP pairing (0x0306/0x040F), and BT_EVT pushes"
```

---

## Task 2: 2-Slot HFP Telephony State Machine (Outgoing Dialpad, Hold/Swap, DTMF, Remote Answer)

**Files:**
- Change: `qemu/hw/misc/rcd330_alps_bt.c:42-105,588-610,945-1010`

**Interfaces:**
- Consumes: `alps_queue_status_ind()`, `s->evt_cb`, and contact lookup helper `alps_lookup_contact_name(s, number)` (implemented in Task 3; returns `""` before Task 3 is added, or add contact table header struct in Task 2).
- Produces:
  - Full 2-call slot table `AlpsCallSlot calls[2]` (`state`: `0=idle, 1=active, 2=held, 3=dialing, 4=alerting, 5=incoming, 6=waiting`; `dir`: `0=outgoing, 1=incoming`; `handle`: `1` or `2`; `number[49]`, `name[65]`).
  - Handles headunit commands:
    - `REQ 0x1001 (1B inst, 2B BE len, number)` → **Outgoing dial**! Populates free call slot in state `3` (Dialing) → via 400 ms `call_timer` transitions to `4` (Alerting), pushes `BT_EVT CALL_OUT <slot> <number> <name>\n`. If `auto_answer_outgoing` is enabled, transitions to `1` (Active) + `0x1006 = 1` (HF audio) after 1.5 s; otherwise waits for `BT CALL REMOTE_ANSWER`.
    - `REQ 0x1002` (Redial last outgoing number).
    - `REQ 0x1004` (Answer incoming/waiting call → transitions slot to `1` Active, holds other active call if present, sets `0x1006 = 1`).
    - `REQ 0x1005` / `REQ 0x1006` (Reject/Hangup active or incoming call; emits slot state `0`, updates `0x1007` total calls, emits `0x100a = 0` when total calls reaches `0`).
    - `REQ 0x1007` / `0x1008` / `0x100C` / `0x100D` / `0x1012` (Hold active call, Resume held call, Swap active↔held, Hold active & accept waiting, Audio Transfer HF↔Phone toggling `0x1006`).
    - `REQ 0x1009 (1B inst, 1B dtmf_char)` → emits `BT_EVT DTMF <char>\n`.
  - New control commands: `BT CALL WAITING <num> [name]`, `BT CALL REMOTE_ANSWER`, `BT CALL REMOTE_HANGUP [slot]`, `BT CALL AUTO_ANSWER <0|1>`.

- [ ] **Step 1: Replace single-call fields with `AlpsCallSlot calls[2]` and `alps_emit_call_slot(s, idx)`**

Emit exact `0x0110` status IDs per `0x25188.c:628-730`:
- Slot 0 (`idx == 0`) uses base `0x1110`: `0x1117` handle=`1`, `0x1111` dir, `0x1114` number, `0x1116` name (when non-empty), `0x1112` state.
- Slot 1 (`idx == 1`) uses base `0x1120`: `0x1127` handle=`2`, `0x1121` dir, `0x1124` number, `0x1126` name (when non-empty), `0x1122` state.
- Always follow slot state changes with exact `0x1007` (`total_calls` count of non-idle slots) and, if `total_calls == 0`, `0x100a = 0` + `0x1006 = 0` (Review Focus #4).
- Maintain `s->call_state` summary (`ALPS_CALL_IDLE` / `ALPS_CALL_INCOMING` / `ALPS_CALL_ACTIVE`) so existing `BT STATUS` output stays 100% backward compatible.

- [ ] **Step 2: Wire `0x1001..0x1015` HFP handlers in `alps_handle_app_cmd()` and record call history entries**

- On `0x1001`, parse `2B BE len` (`plen >= 3`) + ASCII/UTF-8 number, save to `last_dialed`, start outgoing call in a free slot (`dir=0`, `state=3` → `4`), emit `BT_EVT CALL_STATE ...`.
- On `0x1004`, `0x1005`, `0x1006`, `0x1007`, `0x1008`, `0x1009`, `0x100C`, `0x100D`, `0x1012`, update `calls[0..1]`, emit updated `0x0110` status INDs + `BT_EVT CALL_STATE ...` (and `BT_EVT DTMF <ch>` on `0x1009`).

- [ ] **Step 3: Implement `BT CALL WAITING`, `BT CALL REMOTE_ANSWER`, `BT CALL REMOTE_HANGUP`, `BT CALL AUTO_ANSWER` in `rcd330_alps_bt_process_ctl()`**

Keep existing `BT CALL INCOMING <num> [name]`, `BT CALL ANSWER`, and `BT CALL HANGUP` working identically on top of `calls[0..1]`.

- [ ] **Step 4: Build QEMU and check existing BT tests pass**

Run `./tools/build_qemu.sh && RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_emu_plan3_peripherals.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/misc/rcd330_alps_bt.c
git -C qemu commit -m "rcd330_alps_bt: implement 2-slot HFP telephony (dialpad 0x1001, hold/swap, DTMF, call waiting)"
```

---

## Task 3: Paced PBAP Phonebook & Call History Server (`0x5001`/`0x5002` → `0x5102`/`0x5101`)

**Files:**
- Change: `qemu/hw/misc/rcd330_alps_bt.c`

**Interfaces:**
- Consumes: `REQ 0x5001 (1B repo, 1B phonebook)`, `REQ 0x5002 (1B db, 1B storage, 4B filter, 1B format, 2B start_list, 2B num)`, `REQ 0x5005 (1B action)` (pause/abort), `REQ 0x5006` (cancel).
- Produces:
  - In-memory contact book (`AlpsContact contacts[64]`, pre-seeded at object init with 8 realistic contacts including mobile/home/work types and accented/UTF-8 names) plus ring-buffered call logs (`ich`, `och`, `mch`, `cch`) auto-populated by Task 2 calls.
  - `CFM 0x5001 (0x00)` and `CFM 0x5002 (1B status=0, 2B BE book_size, 1B new_missed, 4B BE total_length)` (verified against `0x53fc4.c:311` and `0x66b14.c:25-40`).
  - Paced `QEMUTimer *pbap_timer` (25 ms tick, only sends when `fifo8_num_free(&s->outbuf) >= 512`, Review Focus #1) emitting one vCard 2.1 per `IND 0x5102 (1B parse_status=0, 1B objectDone=1, 2B BE len, vcard_bytes)` and terminating with `IND 0x5101 (1B status=0)`.
  - Control commands: `BT CONTACT LIST`, `BT CONTACT ADD <name>|<number>|<CELL|HOME|WORK>`, `BT CONTACT DEL <index>`, `BT CONTACT CLEAR`, `BT CONTACT SYNC` (pushes `BT_EVT PBAP_UPDATED\n` and lets the user re-trigger sync).

- [ ] **Step 1: Add contact/call-log structs and default seed list in `rcd330_alps_bt.c`**

```c
#define ALPS_MAX_CONTACTS 64
#define ALPS_MAX_CALLLOG  20

typedef struct AlpsContact {
    char name[65];
    char number[33];
    char type[12]; /* "CELL", "HOME", "WORK" */
} AlpsContact;

typedef struct AlpsCallLogEntry {
    uint8_t dir;       /* 1=ich(incoming), 2=och(outgoing), 3=mch(missed) */
    char name[65];
    char number[33];
    char timestamp[20]; /* YYYYMMDDTHHMMSS */
} AlpsCallLogEntry;
```

Seed 8 default contacts in `alps_bt_instance_init()` (e.g., `Alice Meyer|+15550101|CELL`, `Bob Schmidt|+15550102|WORK`, `Claire Dupont|+15550103|HOME`, `David Müller|+15550104|CELL`, `Emergency Test|112|WORK`, `Home|+15550199|HOME`, `Office|+15550200|WORK`, `Voicemail|*86|CELL`). Wire `alps_lookup_contact_name()` so Task 2 resolves contact names for outgoing and incoming calls (Review Focus #3).

- [ ] **Step 2: Implement vCard 2.1 formatter and paced `pbap_timer` emitter**

Format each entry cleanly for `VCardParser.c` (`0x59d68.c` / `0x67ea0.c`):
```c
static int format_contact_vcard(const AlpsContact *c, char *out, size_t cap)
{
    /* Split "First Last" into N:Last;First;;; for proper sorting in pb.db */
    const char *sp = strrchr(c->name, ' ');
    if (sp && sp > c->name) {
        return snprintf(out, cap,
                        "BEGIN:VCARD\r\n"
                        "VERSION:2.1\r\n"
                        "N:%s;%.*s;;;\r\n"
                        "FN:%s\r\n"
                        "TEL;%s:%s\r\n"
                        "END:VCARD\r\n",
                        sp + 1, (int)(sp - c->name), c->name,
                        c->name, c->type[0] ? c->type : "CELL", c->number);
    }
    return snprintf(out, cap,
                    "BEGIN:VCARD\r\n"
                    "VERSION:2.1\r\n"
                    "N:%s;;;;\r\n"
                    "FN:%s\r\n"
                    "TEL;%s:%s\r\n"
                    "END:VCARD\r\n",
                    c->name, c->name, c->type[0] ? c->type : "CELL", c->number);
}
```
On `REQ 0x5002`, parse `db` (`params[0]`: `0`=pb, `1`=ich, `2`=och, `3`=mch, `4`=cch — check exact enum from `0x6575c.c` against `opt/bt` logs during test), `start_list` (BE u16 at `+7`), and `num` (BE u16 at `+9`). Clamp `count` to `min(available - start_list, num)`. Compute exact `total_length`, send `CFM 0x5002 (0, count_hi, count_lo, missed, total_len_be32)`, and start `pbap_timer` to send `count` `IND 0x5102` frames followed by `IND 0x5101 (0x00)`.
Note: if `num == 0` (size-only query used by `bt_pim_pbdl.c` `StateGettingSize`), reply `CFM 0x5002` with `book_size = available` and send `IND 0x5101 (0x00)` (or `IND 0x510B`) without streaming vCards!

- [ ] **Step 3: Add `BT CONTACT LIST|ADD|DEL|CLEAR` commands and cancel `pbap_timer` on reset/disconnect/abort (`0x5005`/`0x5006`)**

- [ ] **Step 4: Build QEMU and check**

Run `./tools/build_qemu.sh && RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_emu_plan3_peripherals.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/misc/rcd330_alps_bt.c
git -C qemu commit -m "rcd330_alps_bt: add paced PBAP vCard 2.1 phonebook and call history server"
```

---

## Task 4: Qt6 Virtual Bluetooth Phone Sidecar Window (`tools/rcd330_gui/`)

**Files:**
- Change: `tools/rcd330_gui/src/vip_client.h:29-36`
- Change: `tools/rcd330_gui/src/vip_client.cpp:152-180`
- Create: `tools/rcd330_gui/src/bt_phone_window.h`
- Create: `tools/rcd330_gui/src/bt_phone_window.cpp`
- Change: `tools/rcd330_gui/CMakeLists.txt:10-33`
- Change: `tools/rcd330_gui/src/main_window.h:1-70`
- Change: `tools/rcd330_gui/src/main_window.cpp:95-215`
- Test: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: `VipClient::btEventReceived(const QString &payload)`, `VipClient::sendCommand`, `VipClient::rebootObserved`.
- Produces:
  - `VipClient` signal `void btEventReceived(const QString &payload);` for unsolicited `BT_EVT ...` lines.
  - `BtPhoneWindow`: Detachable smartphone-style sidecar window toggled via `"BT Phone"` button on `MainWindow`'s sub-bar:
    - **Connection & Pairing box**: Phone Name + MAC inputs, `Discoverable` checkbox (`BT PHONE DISCOVERABLE`), `Auto-Accept SSP` checkbox (`BT PHONE AUTO_PAIR`), live SSP Passkey banner (`"Pairing Request: 123456"` with **Accept** / **Reject** buttons when `BT_EVT PAIR_REQ` arrives), quick **Connect** / **Disconnect**, plus **Carrier**, **Signal (0–5)**, and **Battery (0–5)** controls.
    - **Calls box**: Live status banner showing Slot 1 & Slot 2 state (including outgoing calls dialed from the headunit + received DTMF digits!), Contact/Number picker + **"Ring Headunit (Incoming)"** + **"Send Call Waiting"**, **"Remote Answer"** (answers an outgoing call dialed on the headunit!), and **"Remote Hangup"**.
    - **Contacts tab**: List of contacts populated via `BT CONTACT LIST`, with inline **Add** (`Name`, `Number`, `CELL/HOME/WORK`), **Delete**, and **"Call From Selected"** button.
    - **Media (A2DP) tab**: Title / Artist / Album fields + **"Send Track"** (`BT A2DP title|artist|album`) + live AVRCP play/pause/skip indicator.

- [ ] **Step 1: Add failing Qt6 unit tests in `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add `testBtPhoneWindowPairingAndCalls()` verifying:
1. `VipClient` emits `btEventReceived("PAIR_REQ 11:22:33:44:55:66 123456 Virtual Phone")` without breaking pending `PING`/`PONG`.
2. Feeding `PAIR_REQ` into `BtPhoneWindow` reveals the SSP banner with passkey `123456`, and clicking **Accept** emits `BT PAIR ACCEPT` while clicking **Reject** emits `BT PAIR REJECT`.
3. Entering `+15550101` / `Alice` and clicking **Ring Headunit** emits `BT CALL INCOMING +15550101 Alice`; clicking **Remote Answer** emits `BT CALL REMOTE_ANSWER`.
4. Adding a contact emits `BT CONTACT ADD ...`.

- [ ] **Step 2: Run the GUI tests. Check for the expected failure**

Run `./tools/build_gui.sh --test`.

**Expected result** — FAIL (`BtPhoneWindow` / `btEventReceived` not declared).

- [ ] **Step 3: Add `BT_EVT` parsing to `VipClient`, implement `BtPhoneWindow`, and wire into `MainWindow` & `CMakeLists.txt`**

- Intercept `if (line.startsWith("BT_EVT ")) { emit btEventReceived(line.mid(7).trimmed()); continue; }` in `VipClient::onReadyRead()`.
- Implement `BtPhoneWindow` with the 4 clean sections above and connect `"BT Phone"` button in `MainWindow` sub-bar.

- [ ] **Step 4: Build the GUI unit tests. Run them**

Run `./tools/build_gui.sh --test`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/rcd330_gui/CMakeLists.txt tools/rcd330_gui/src/vip_client.{h,cpp} \
        tools/rcd330_gui/src/bt_phone_window.{h,cpp} tools/rcd330_gui/src/main_window.{h,cpp} \
        tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add detachable Virtual Bluetooth Phone sidecar window"
```

---

## Task 5: End-to-End Live Validation Tests (`tools/tests/test_virtual_bt_phone.py`)

**Files:**
- Create: `tools/tests/test_virtual_bt_phone.py`

**Interfaces:**
- Consumes: `./tools/run_rcd330.sh --headless`, TCP port `4444` (`BT PHONE ...`, `BT PAIR ...`, `BT CONTACT ...`, `BT CALL ...`), and `cmd-sock` / serial log verification.
- Produces: Automated end-to-end QEMU test suite verifying full pairing, PBAP download into `opt/bt`'s `/pss2/app_data/pb.db`, dialpad outgoing calls, and incoming/waiting calls on stock `5624_vw`.

- [ ] **Step 1: Write `tools/tests/test_virtual_bt_phone.py`**

Implement 4 test cases:
1. `test_inquiry_and_ssp_pairing_flow`: Boot `5624_vw` headless, configure `BT PHONE SET TestiPhone 11:22:33:44:55:66`, `BT PHONE AUTO_PAIR 0`, trigger `Phone → Search` (or `VMF 0x22:0x02` search), check `opt/bt` logs `BT_APPL_DEVICE_IND` for `TestiPhone` and `BT_APPL_DEVICE_SEARCH_COMP_IND`, initiate pairing, check `BT_EVT PAIR_REQ` arrives, send `BT PAIR ACCEPT`, and check `BT STATUS` reaches `CONNECTED=1`.
2. `test_ssp_pairing_reject_stays_disconnected`: Same setup, send `BT PAIR REJECT` (Review Focus #2), check `BT STATUS` stays `CONNECTED=0`.
3. `test_pbap_downloads_contacts_to_pb_db`: After connection (`function=0x002A`), wait for `opt/bt` to log `both contacts pbdl end & contacts commit are complete` (`0x5fa98.c`), query `/pss2/app_data/pb.db` (or `BT` VMF contact list response) and assert all 8 default contacts (including `Alice Meyer` and `David Müller`) are present.
4. `test_dialpad_outgoing_and_call_waiting_swap`: Trigger an outgoing call from headunit (`VMF 0x22:0x10` / dialpad `+15550101`), assert `BT_EVT CALL_OUT` resolves `"Alice Meyer"`, send `BT CALL REMOTE_ANSWER`, assert `CALL=ACTIVE`, send `BT CALL WAITING +15550102 Bob`, assert 2 active/waiting slots without ghost calls, then hang up both and assert `CALL=IDLE`.

- [ ] **Step 2: Run the full verification suite**

Run:
```bash
./tools/build_qemu.sh
./tools/build_gui.sh --test
RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_virtual_bt_phone.py tools/tests/test_emu_plan3_peripherals.py -v
```

**Expected result** — All tests PASS.

- [ ] **Step 3: Commit the changes**

```bash
git add tools/tests/test_virtual_bt_phone.py
git commit -m "test: add end-to-end Virtual Bluetooth Phone inquiry, SSP, PBAP, and call tests"
```
