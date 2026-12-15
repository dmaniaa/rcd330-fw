# MQB Car Page & Bidirectional BAP Emulation Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Make the MQB **Car** page (Driving Data & Range, Vehicle Status / Warnings / Start-Stop / TPMS, Climate / Heaters, Driving Profile / FPA, Personalization, and all interactive Car Settings submenus) work end-to-end strictly through the emulated Renesas RH850 VIP MCU (`RSCAN0` CAN TX/RX + `RLIN30` EOL) and add a `"MQB Car (BAP)"` tab to `rcd330_gui`.

**Architecture:** Add hardware-accurate `RSCAN0` TX completion (`TMCp`/`TMSTSp`/`TMTCSTS0` + EIINT ch `18`) and `VIP_BRIDGE_CAN_TX` to `qemu-system-rh850` (enlarging the RX FIFO to `256`), implement a pure-C, table-driven MQB BAP 2.x/3.x virtual car engine (`rcd330_mqb_bap.{c,h}`) plugged into `rcd330_vip.c` with full `0x0B3C`/`0x0B3D` adaptations and `CAR_*` control commands, and expose telemetry controls in a new `MqbCarTab` dock tab in `tools/rcd330_gui`. All data enters Linux (`opt/vgw`/`opt/hmi`) exclusively through the running RH850 `vipImage.bin` — zero IPCL/VMF bypasses.

**Tech Stack:** C11 (QEMU 11.1 QOM/MemoryRegion/Chardev + standalone pure-C BAP engine), Meson/Ninja, C++20 / Qt6 Widgets & Test (`rcd330_gui`), Python 3 `unittest`.

**Spec:** [docs/superpowers/specs/2026-12-06-mqb-car-bap-emulation-design.md](../../specs/2026-12-06-mqb-car-bap-emulation-design.md)

## Global Constraints

- **Zero RH850 bypass / zero hot-wiring:** Linux (`opt/vgw`/`opt/hmi`) never receives synthetic IPCL or VMF frames; all Car data and adaptations enter the RH850 via `RSCAN0` CAN RX or `RLIN30` EOL UART and exit via `CSIH3`+`DMAC` SPI IPCL.
- **Zero PQ regression:** PQ (`5624_vw`, `5606_skoda`) CAN tables, `VehicleTab`, and `test_rh850_vip_boot.py` PQ tests must continue passing identically; `CAR_*` commands are gated to MQB (`platform == 2`).
- **QEMU submodule branch discipline:** All changes under `qemu/` are developed and committed on `qemu/` branch `rcd330-rh850`.
- **Standalone testability:** `rcd330_mqb_bap.{c,h}` uses only standard C headers (`<stdint.h>`, `<stdbool.h>`, `<stddef.h>`, `<string.h>`) and a `send_can` callback so unit tests compile and run in `<1 s` without QEMU headers.
- **Public-clone & git hygiene:** Never commit `original-fw/`, `extracted-fw/`, or `build/`. Keep all committed doc links repo-relative; tests that require `extracted-fw/*` skip cleanly with `unittest.skipUnless` when firmware is absent.

## Review Focus

1. **RSCAN0 TX re-entrancy and stale `TMTCSTS0` bits:** If `TMTCSTS0` bit `p` is not cleared when firmware clears `TMSTSp` (`TMTRF`), `APP_isr_154a` (`0x414b8`) re-invokes TX completion (`0x42780`) on an already-completed buffer and corrupts the TX handle table (`DAT_ram_fedf4f74`); pinned in Task 1 test.
2. **Multi-frame BAP segmentation & reassembly bounds:** Malformed/truncated segmented CAN frames (length `0`, length `> 256`, out-of-sequence continuation nibble, or overlapping channels) from custom or noisy RH850 images must reset the RX slot cleanly without buffer overrun; pinned in Task 2 test.
3. **RX FIFO saturation during 24-LSG `GetAll` bursts:** Flooding `RSCAN0` RX FIFO with all 24 LSGs' `BAP_Config` + `FunctionList` + `GetAll` replies in one tick can drop frames or starve SPI IPCL; paced outbox draining (`<= 12` frames / 10 ms) + 256-deep RX FIFO prevents drops; pinned in Task 1 & Task 2 tests.
4. **Platform gating (`CAR_*` on PQ vs MQB):** Sending `CAR_RANGE`, `CAR_CLIM`, `CAR_FPA`, or `CAR_DRIVE 1` while running a PQ unit (`platform == 1`) must return `ERR MQB_ONLY` (or cleanly no-op) without emitting 29-bit MQB CAN frames onto the PQ bus; pinned in Task 3 test.
5. **GUI reboot & signal storm safety:** `MqbCarTab::resetForReboot()` must block widget signals so resetting sliders/combos after a headunit reboot never fires a burst of `CAR_*` commands mid-boot; pinned in Task 4 test.

---

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `qemu/include/hw/misc/rcd330_vip_bridge.h` | Change | Add `VIP_BRIDGE_CAN_TX = 11` to `enum VipBridgeType`. |
| `qemu/include/hw/rh850/f1l_periph.h` | Change | Define `RH850_F1L_RSCAN_TX_IRQ = 18`, bump `RH850_F1L_RSCAN_FIFO_DEPTH` to `256`, add `rscan_tx_irq` + TX callback API. |
| `qemu/hw/rh850/f1l_periph.c` | Change | Handle `RSCAN0` TX buffers `0..15` (`TMCp`/`TMSTSp`/`TMTCSTS0`/`TMIDp..TMDF1p`), fire IRQ 18, invoke TX callback; update `vmstate`. |
| `qemu/include/hw/rh850/f1l_csih_dmac.h` | Change | Declare `rh850_f1l_csih_send_can_tx(DeviceState *dev, uint32_t can_id, const uint8_t *data, uint8_t dlc)`. |
| `qemu/hw/rh850/f1l_csih_dmac.c` | Change | Implement `rh850_f1l_csih_send_can_tx()` sending `VIP_BRIDGE_CAN_TX`. |
| `qemu/hw/rh850/f1l.c` | Change | Wire `rscan-tx` IRQ to `intc` ch 18 and register `rh850_f1l_csih_send_can_tx` as `f1l_periph` CAN TX callback. |
| `qemu/include/hw/misc/rcd330_mqb_bap.h` | Create | Pure-C public API & state struct for the MQB BAP virtual car engine (zero QEMU header dependencies). |
| `qemu/hw/misc/rcd330_mqb_bap.c` | Create | Generic BAP 2.x/3.x framing/segmentation, 24-LSG ROM-verified schema table, `(lsg,fct)` property store, special handlers (Trip Reset, TPMS SET, Factory Reset, BAP arrays, Clock, Live-Drive integrator), and paced CAN-RX outbox. |
| `qemu/hw/misc/meson.build` | Change | Add `rcd330_mqb_bap.c` to `CONFIG_RCD330_VIP` sources. |
| `qemu/hw/misc/rcd330_vip.c` | Change | Embed `Rcd330MqbBapState`, handle `VIP_BRIDGE_CAN_TX`, push full `0x0B3C`/`0x0B3D` (`0x03:0x55` + `0x03:0x57`) + `0x16A9540A`, drain BAP outbox on 10 ms timer, tick live-drive on 500 ms timer, and dispatch `CAR_*` control commands. |
| `tools/rcd330_gui/src/mqb_car_tab.h` | Create | `MqbCarTab` QWidget header for the 4th dock tab `"MQB Car (BAP)"`. |
| `tools/rcd330_gui/src/mqb_car_tab.cpp` | Create | Driving Data, Live Drive toggle, Vehicle Status/Warnings/Start-Stop/TPMS, Service Intervals, Climatronic/Heaters, and FPA Driving Profile UI controls + `resetForReboot()`. |
| `tools/rcd330_gui/src/main_window.h` & `.cpp` | Change | Mount `MqbCarTab` as 4th dock tab, wire `commandRequested` to `VipClient`, call `resetForReboot()`. |
| `tools/rcd330_gui/CMakeLists.txt` | Change | Add `src/mqb_car_tab.h` and `src/mqb_car_tab.cpp` to `rcd330_gui_core`. |
| `tools/rcd330_gui/tests/test_rcd330_gui.cpp` | Change | Add QtTest cases verifying every `MqbCarTab` widget command and `resetForReboot()` signal silence. |
| `tools/tests/test_rh850_vip_boot.py` | Change | Add RH850 `RSCAN0` TX (`VIP_BRIDGE_CAN_TX` + ch 18 IRQ + `TMTCSTS0` clear) and 256-entry RX FIFO tests. |
| `tools/tests/test_mqb_bap_engine.c` | Create | Standalone C unit test exercising BAP segmentation/reassembly, malformed frames, all 24 LSGs, `SetGet` persistence, Trip Reset, TPMS SET, Factory Reset, BAP arrays, and Live-Drive integration. |
| `tools/tests/test_mqb_car_bap.py` | Create | Automated test runner for `test_mqb_bap_engine.c`, PQ `CAR_*` gating check, and optional headless dual-QEMU MQB Car round-trip test (`RCD330_QEMU_TESTS=1`). |

---

### Task 1: RH850 `RSCAN0` TX Completion, EIINT ch 18 IRQ, Enlarged RX FIFO (`256`), and `VIP_BRIDGE_CAN_TX`

**Files:**
- Change: `qemu/include/hw/misc/rcd330_vip_bridge.h:18-30`
- Change: `qemu/include/hw/rh850/f1l_periph.h:45-175`
- Change: `qemu/hw/rh850/f1l_periph.c:401-575,1255-1435`
- Change: `qemu/include/hw/rh850/f1l_csih_dmac.h`
- Change: `qemu/hw/rh850/f1l_csih_dmac.c:295-315`
- Change: `qemu/hw/rh850/f1l.c:367-425`
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: Existing `VipBridgeHdr` (`qemu/include/hw/misc/rcd330_vip_bridge.h`) and `RH850F1LPeriphState` / `RH850F1LCsihDmacState`.
- Produces:
  - `VIP_BRIDGE_CAN_TX = 11` wire message (`LE u32 can_id` + `u8 dlc` + `u8 data[dlc]`).
  - `typedef void (*RH850F1LCanTxCb)(void *opaque, uint32_t can_id, const uint8_t *data, uint8_t dlc);`
  - `void rh850_f1l_rscan_set_tx_cb(DeviceState *dev, RH850F1LCanTxCb cb, void *opaque);`
  - `void rh850_f1l_csih_send_can_tx(DeviceState *dev, uint32_t can_id, const uint8_t *data, uint8_t dlc);`
  - `RH850_F1L_RSCAN_TX_IRQ = 18`, `RH850_F1L_RSCAN_FIFO_DEPTH = 256`.

- [ ] **Step 1: Write failing tests for RH850 `RSCAN0` CAN TX bridge emission and RX FIFO burst capacity**

Append a new test class `TestRh850RscanCanTx` to `tools/tests/test_rh850_vip_boot.py`:

```python
VIP_5532 = ROOT / "extracted-fw" / "5532_280b" / "vipImage.bin"
VIP_BRIDGE_MAGIC = 0x56495042
VIP_BRIDGE_CAN_RX = 5
VIP_BRIDGE_CAN_TX = 11


class TestRh850RscanCanTx(unittest.TestCase):
    @unittest.skipUnless(VIP_5532.is_file(), "extracted-fw/5532_280b/vipImage.bin not present")
    def test_mqb_vip_emits_can_tx_frames_over_bridge_without_stalling(self):
        import socket
        with tempfile.TemporaryDirectory(prefix="rh850_cantx_") as td:
            sock_path = os.path.join(td, "bridge.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            cmd = [
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none", "-monitor", "none",
                "-kernel", str(VIP_5532),
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
            ]
            proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            try:
                conn, _ = srv.accept()
                conn.settimeout(0.2)
                # Inject MQB NMH + CL_15 so RH850 enters active CAN TX state
                def send_can(cid, payload):
                    body = struct.pack("<IB", cid, len(payload)) + payload
                    hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, VIP_BRIDGE_CAN_RX, 0, len(body))
                    conn.sendall(hdr + body)

                # Also verify >16 frame RX burst does not fail/crash
                for _ in range(24):
                    send_can(0x1B000010, bytes([0x10, 0x40, 0, 0, 0, 0, 0, 0]))
                send_can(0x3C0, bytes([0x00, 0x00, 0x03]))
                send_can(0x585, bytes([0x00, 0x08, 0x00]))

                seen_tx = []
                buf = bytearray()
                deadline = time.monotonic() + 3.0
                while time.monotonic() < deadline and len(seen_tx) < 5:
                    send_can(0x1B000010, bytes([0x10, 0x40, 0, 0, 0, 0, 0, 0]))
                    send_can(0x3C0, bytes([0x00, 0x00, 0x03]))
                    try:
                        chunk = conn.recv(4096)
                        if not chunk:
                            break
                        buf.extend(chunk)
                    except socket.timeout:
                        continue
                    while len(buf) >= 8:
                        magic, mtype, _flags, plen = struct.unpack_from("<IBBH", buf, 0)
                        self.assertEqual(magic, VIP_BRIDGE_MAGIC)
                        if len(buf) < 8 + plen:
                            break
                        payload = bytes(buf[8:8 + plen])
                        del buf[:8 + plen]
                        if mtype == VIP_BRIDGE_CAN_TX and plen >= 5:
                            cid, dlc = struct.unpack_from("<IB", payload, 0)
                            seen_tx.append((cid, dlc, payload[5:5 + dlc]))

                conn.close()
                # Must observe >= 5 TX frames (proves TMTCSTS0 + IRQ 18 clear & drain queue!)
                self.assertGreaterEqual(len(seen_tx), 5, f"expected >=5 CAN TX frames, got {seen_tx}")
                seen_ids = {cid for cid, _, _ in seen_tx}
                self.assertTrue(
                    seen_ids & {0x1B000073, 0x17F00073, 0x650},
                    f"expected MQB NMH/KN/Radio TX ID, saw {[hex(x) for x in seen_ids]}",
                )
            finally:
                proc.terminate()
                proc.wait(timeout=5)
                srv.close()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRh850RscanCanTx -v`.

**Expected result** — FAIL (`expected >=5 CAN TX frames, got []`, because `VIP_BRIDGE_CAN_TX` is not yet emitted).

- [ ] **Step 3: Add `VIP_BRIDGE_CAN_TX` to `rcd330_vip_bridge.h` and implement `RSCAN0` TX + IRQ 18 + 256-deep RX FIFO**

1. In `qemu/include/hw/misc/rcd330_vip_bridge.h`, append to `enum VipBridgeType`:
```c
    VIP_BRIDGE_CAN_TX    = 11, /* RH850 -> Host/ARM: LE u32 can_id + u8 dlc + data */
```

2. In `qemu/include/hw/rh850/f1l_periph.h`:
- Add `#define RH850_F1L_RSCAN_TX_IRQ    18  /* INTRCAN0TRX */`
- Change `#define RH850_F1L_RSCAN_FIFO_DEPTH 256`
- Add `qemu_irq rscan_tx_irq;` and callback fields to `RH850F1LPeriphState`:
```c
typedef void (*RH850F1LCanTxCb)(void *opaque, uint32_t can_id,
                                const uint8_t *data, uint8_t dlc);
```
```c
    RH850F1LCanTxCb rscan_tx_cb;
    void *rscan_tx_opaque;
```
- Declare `void rh850_f1l_rscan_set_tx_cb(DeviceState *dev, RH850F1LCanTxCb cb, void *opaque);`

3. In `qemu/hw/rh850/f1l_periph.c`:
- Implement `rh850_f1l_rscan_set_tx_cb()`.
- In `f1l_rscan_write()`, after storing `merged` to `s->rscan_regs[word_off / 4]`:
```c
    /* TMCp (+0x0250..0x025F, ch 0 TX buffers p=0..15): bit 0 (TMTR) starts TX */
    if (addr >= 0x0250 && addr < 0x0260 && (val & 0x01u)) {
        uint32_t p = (uint32_t)(addr - 0x0250);
        uint32_t msg_base = (0x1000u + p * 0x10u) / 4;
        uint32_t tmid = s->rscan_regs[msg_base + 0];
        uint32_t tmptr = s->rscan_regs[msg_base + 1];
        uint32_t tmdf0 = s->rscan_regs[msg_base + 2];
        uint32_t tmdf1 = s->rscan_regs[msg_base + 3];
        uint32_t can_id = tmid & 0x1fffffffu;
        uint8_t dlc = (uint8_t)((tmptr >> 28) & 0x0fu);
        if (dlc > 8) {
            dlc = 8;
        }
        uint8_t data[8] = {
            (uint8_t)(tmdf0 & 0xffu),
            (uint8_t)((tmdf0 >> 8) & 0xffu),
            (uint8_t)((tmdf0 >> 16) & 0xffu),
            (uint8_t)((tmdf0 >> 24) & 0xffu),
            (uint8_t)(tmdf1 & 0xffu),
            (uint8_t)((tmdf1 >> 8) & 0xffu),
            (uint8_t)((tmdf1 >> 16) & 0xffu),
            (uint8_t)((tmdf1 >> 24) & 0xffu),
        };

        /* Clear TMTR bit 0 in TMCp */
        uint32_t tmc_shift = (addr & 3u) * 8u;
        s->rscan_regs[word_off / 4] &= ~(0x01u << tmc_shift);

        /* Mark TMSTSp (+0x02D0 + p) TMTRF = 0b10 (0x04 = TX complete) and clear busy */
        uint32_t sts_addr = 0x02d0u + p;
        uint32_t sts_shift = (sts_addr & 3u) * 8u;
        s->rscan_regs[sts_addr / 4] =
            (s->rscan_regs[sts_addr / 4] & ~(0xffu << sts_shift)) |
            (0x04u << sts_shift);

        /* Set bit p in TMTCSTS0 (+0x0370) */
        s->rscan_regs[0x0370 / 4] |= (1u << p);

        if (s->rscan_tx_cb) {
            s->rscan_tx_cb(s->rscan_tx_opaque, can_id, data, dlc);
        }
        qemu_irq_pulse(s->rscan_tx_irq);
        return;
    }

    /* TMSTSp (+0x02D0..0x02DF): firmware clears TMTRF bits [2:1] in TX ISR */
    if (addr >= 0x02d0 && addr < 0x02e0) {
        uint32_t p = (uint32_t)(addr - 0x02d0);
        if ((val & 0x06u) == 0) {
            s->rscan_regs[0x0370 / 4] &= ~(1u << p);
        }
        return;
    }
```
- Initialize `qdev_init_gpio_out_named(dev, &s->rscan_tx_irq, "rscan-tx", 1);` in `f1l_periph_realize()`.
- Bump `vmstate_rh850_f1l_periph.version_id` and `minimum_version_id` from `1` to `2` (since `rscan_fifo` array size changed `16 -> 256`).

4. In `qemu/include/hw/rh850/f1l_csih_dmac.h` and `qemu/hw/rh850/f1l_csih_dmac.c`:
```c
void rh850_f1l_csih_send_can_tx(DeviceState *dev, uint32_t can_id,
                                const uint8_t *data, uint8_t dlc)
{
    RH850F1LCsihDmacState *s = RH850_F1L_CSIH_DMAC(dev);
    uint8_t pkt[5 + 8];

    if (dlc > 8) {
        dlc = 8;
    }
    stl_le_p(pkt, can_id & 0x1fffffffu);
    pkt[4] = dlc;
    if (dlc > 0 && data) {
        memcpy(pkt + 5, data, dlc);
    }
    bridge_send(s, VIP_BRIDGE_CAN_TX, 0, pkt, (uint16_t)(5 + dlc));
}
```

5. In `qemu/hw/rh850/f1l.c`:
- Wire `rscan-tx` IRQ to `RH850_F1L_RSCAN_TX_IRQ` (ch 18) alongside `rscan-rxf`.
- Connect callback: `rh850_f1l_rscan_set_tx_cb(DEVICE(&s->periph), (RH850F1LCanTxCb)rh850_f1l_csih_send_can_tx, DEVICE(&s->csih));` (with a thin typed wrapper function `f1l_can_tx_forward(void *opaque, uint32_t id, const uint8_t *data, uint8_t dlc)` so there is no UB function-pointer cast!).

- [ ] **Step 4: Build QEMU and run RH850 tests**

Run `./tools/build_qemu.sh && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (all existing PQ tests + new `TestRh850RscanCanTx` pass).

- [ ] **Step 5: Commit Task 1**

```bash
git -C qemu add include/hw/misc/rcd330_vip_bridge.h include/hw/rh850/f1l_periph.h hw/rh850/f1l_periph.c include/hw/rh850/f1l_csih_dmac.h hw/rh850/f1l_csih_dmac.c hw/rh850/f1l.c
git -C qemu commit -m "hw/rh850: add RSCAN0 TX completion (IRQ 18), 256-entry RX FIFO, and VIP_BRIDGE_CAN_TX"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: verify RH850 RSCAN0 CAN TX bridge emission and RX burst handling"
```

---

### Task 2: Pure-C Table-Driven MQB BAP Virtual Car Engine (`rcd330_mqb_bap.{c,h}`)

**Files:**
- Create: `qemu/include/hw/misc/rcd330_mqb_bap.h`
- Create: `qemu/hw/misc/rcd330_mqb_bap.c`
- Change: `qemu/hw/misc/meson.build:185`
- Test: `tools/tests/test_mqb_bap_engine.c`

**Interfaces:**
- Consumes: Standard C11 headers only (`<stdint.h>`, `<stdbool.h>`, `<stddef.h>`, `<string.h>`).
- Produces (`qemu/include/hw/misc/rcd330_mqb_bap.h`):
```c
#define MQB_BAP_OUTBOX_CAP   512
#define MQB_BAP_MAX_PROP_LEN 68
#define MQB_BAP_MAX_PROPS    256

typedef void (*MqbBapCanSendFn)(void *opaque, uint32_t can_id,
                                const uint8_t *data, uint8_t dlc);
typedef void (*MqbBapClockSyncFn)(void *opaque, uint8_t year_2k, uint8_t month,
                                  uint8_t day, uint8_t hour, uint8_t min, uint8_t sec);

typedef struct MqbBapState { ... } MqbBapState;

void mqb_bap_init(MqbBapState *st, MqbBapCanSendFn send_cb, void *opaque);
void mqb_bap_set_clock_cb(MqbBapState *st, MqbBapClockSyncFn cb, void *opaque);
void mqb_bap_reset(MqbBapState *st);

/* Build full MQB diagnostic adaptation payloads (for RLIN30 EOL) */
void mqb_bap_fill_0b3d(bool ops_enabled, uint8_t out_lo[32], uint8_t out_hi[32]);
void mqb_bap_fill_0b3c(bool ops_enabled, uint8_t out[60]);

/* Kick off initial FSG startup handshakes (BAP_Config + FunctionList + HB + Setup + OpState) */
void mqb_bap_start_all(MqbBapState *st);

/* Handle incoming CAN TX frame from RH850 (returns true if consumed as MQB BAP 0x1733xx00) */
bool mqb_bap_on_can_tx(MqbBapState *st, uint32_t can_id, const uint8_t *data, uint8_t dlc);

/* Drain up to max_frames from paced CAN-RX outbox (called on 10 ms timer) */
int mqb_bap_drain_outbox(MqbBapState *st, int max_frames);

/* Live-drive 500 ms integrator tick (called from 500 ms CAN keepalive timer) */
void mqb_bap_tick_500ms(MqbBapState *st, uint16_t speed_kmh, uint16_t rpm, int8_t ext_temp_c);

/* High-level simulated-car setters (called from CAR_* VIP control commands) */
void mqb_bap_set_range(MqbBapState *st, uint16_t range_km);
void mqb_bap_set_trip(MqbBapState *st, uint8_t bank, uint32_t dist_km10,
                      uint32_t time_min, uint16_t avg_spd_kmh10, uint16_t cons_10);
void mqb_bap_set_live_drive(MqbBapState *st, bool enable);
void mqb_bap_set_warning_preset(MqbBapState *st, const char *preset);
void mqb_bap_set_start_stop(MqbBapState *st, uint8_t state, uint8_t reason);
void mqb_bap_set_tpms(MqbBapState *st, uint8_t status);
void mqb_bap_set_service(MqbBapState *st, uint16_t oil_km, uint16_t oil_days,
                         uint16_t insp_km, uint16_t insp_days);
void mqb_bap_set_climate(MqbBapState *st, uint8_t fl_c2, uint8_t fr_c2,
                         uint8_t fan, uint8_t flags, uint8_t seat_l, uint8_t seat_r);
void mqb_bap_set_fpa(MqbBapState *st, uint8_t mode);
```

- [ ] **Step 1: Write standalone failing C unit test `tools/tests/test_mqb_bap_engine.c`**

Create `tools/tests/test_mqb_bap_engine.c` covering:
1. `mqb_bap_fill_0b3d` & `mqb_bap_fill_0b3c` exact bytes (all 24 Car LSGs enabled in `0x0B3D` lo+hi; `0x0A` and `0x0B3C[2]` gated by `ops_enabled`; `0x2D` stays `0xFC`; all 26 `0x0B3C` bytes set to `0x07`).
2. `mqb_bap_on_can_tx` for `Get(0x02)` on `0x17330F00` emits exact ROM `BAP_Config` `03 00 0f 00 06 04` + segmented 8-byte `FunctionList` + `HeartbeatConfig` + `FSG_Setup` + `FSG_OperationState=0` on `0x17330F10`.
3. `mqb_bap_set_range(640)` emits `0x17330F10` `Status(0x16)` with LE16 `640` (`0x80, 0x02`) + unit `0x00`; `mqb_bap_set_trip(0, 1250, 95, 780, 64)` emits multi-frame segmented `Status(0x18)` (18-byte payload across 1 start frame + 2 continuation frames) with exact verified offsets from `5532 0x5e806`.
4. Generic `SetGet` persistence: sending single-frame `SetGet(0x09, 0x10, [0x01, 0x1E])` (Exterior Light) stores and echoes `Status(0x09, 0x10, [0x01, 0x1E])`, and a subsequent `Get(0x09, 0x10)` returns `[0x01, 0x1E]`.
5. Multi-frame `SetGet` reassembly (`LSG 0x0F FctID 0x10`, 7-byte MFA checkboxes across 2 CAN frames) stores and echoes segmented `Status(0x0F, 0x10)`.
6. Malformed segmented RX safety (Review Focus #2): truncated start frame, oversized length `0x0FFF`, bad continuation sequence nibble, and channel collisions reset the reassembly slot cleanly without crash or bogus `Status`.
7. Special handlers: `StartResult(0x0F, 0x11, [0x01])` zeroes Since Start trip bank and sends `Result(0x0F, 0x11)` + updated `Status(0x0F, 0x18)`; `SetGet(0x0E, 0x10)` clears TPMS warning; `GetArray` on `0x27:0x10` and `0x0D:0x24` returns valid `StatusArray` header matching `TAID`; Factory Reset restores defaults.
8. Live-drive integrator: `mqb_bap_set_live_drive(true)` + 4 ticks at `speed_kmh=100, rpm=2500` increments Since Start/Long-Term/Refueling distance and decrements range; `drain_outbox(st, 12)` respects the 12-frame pacing limit (Review Focus #3).

- [ ] **Step 2: Run compiler to check test fails**

Run `cc -std=c11 -Wall -Wextra -Iqemu/include tools/tests/test_mqb_bap_engine.c qemu/hw/misc/rcd330_mqb_bap.c -o /tmp/test_mqb_bap_engine`.

**Expected result** — FAIL (`rcd330_mqb_bap.h` / `rcd330_mqb_bap.c` not found).

- [ ] **Step 3: Implement `qemu/include/hw/misc/rcd330_mqb_bap.h` and `qemu/hw/misc/rcd330_mqb_bap.c`, and register in `qemu/hw/misc/meson.build`**

Key implementation details (all verified directly from `5532` & `8.5.9.9` ROM):
- **24-LSG static descriptor table** (`kMqbLsgs[]`, excluding `0x0A` which stays in `rcd330_vip.c` or delegates cleanly, and excluding `0x28` FSG & `0x2D` amp):
  - Exact 6-byte `cfg` and 8-byte `flist` copied verbatim from our ROM dump (`0x8b794` and `0xfedf2224` in `5532` / identical in `8.5.9.9`).
  - Default property table (`kDefaultProps[]`) with exact ROM wire byte lengths (`rx_wire_size`) for every Car/Setup/Status/Climate FctID (`0x0E` FSG_Setup, `0x0F` FSG_OperationState=`0x00`, plus realistic defaults: Range `520 km`, Since Start `42.5 km / 48 min / 53.0 km/h / 6.4 L/100km`, Long-Term `1284.0 km / 1410 min / 54.6 km/h / 6.8 L/100km`, Refueling `268.0 km / 295 min / 54.5 km/h / 6.5 L/100km`, Oil service `15000 km / 365 days`, Inspection `30000 km / 730 days`, Units metric/km/°C/L/100km/bar, Climate `21.5 °C / 21.5 °C / fan 3 / AUTO+AC`, FPA `Normal`, Start-Stop `Available`, TPMS `OK`, Personalization 3 profiles `"Driver 1"`, `"Driver 2"`, `"Guest"`, MFA all 11 checkboxes enabled, Exterior/Interior lights & Mirrors & Locks & Assists sensible factory defaults).
- **BAP framing**:
  - `mqb_bap_enqueue_msg(st, lsg, op, fct, data, len)`:
    - BAP 3-bit wire OpCodes (verified against `0x42 0x82` in `rcd330_vip.c` and `0x5e278`): `0=Reset/Start`, `1=Get/Abort`, `2=SetGet/StartResult`, `3=HeartbeatStatus/Processing`, `4=Status/Result`, `5=StatusAck/ChangedArray`, `6=Ack`, `7=Error`. Trip Reset (`0x0F:0x11` `StartResult` `op=2`) replies `Result` (`op=4`) echoing the reset bitmask (`bit 1 = 0x02` Since Start, `bit 2 = 0x04` Long-Term) plus updated `Status` (`op=4`) for the zeroed trip bank.
    - Single frame when `len <= 6`: `[ (op<<4)|(lsg>>2), ((lsg&3)<<6)|(fct&0x3f), data[0..len-1], 0.. ]`.
    - Segmented when `len > 6`: start frame `[ 0x80|(ch<<4)|((tot>>8)&0xf), tot&0xff, hdr0, hdr1, data[0..3] ]` (`tot = len + 2`), followed by `0xC0|(ch<<4)|(seq&0xf)` continuation frames (7 payload bytes each), pushed into circular `outbox[MQB_BAP_OUTBOX_CAP]`.
- **Segmented RX reassembler**: 4 slots keyed by `(lsg, ch)` storing expected `total_len <= MQB_BAP_MAX_PROP_LEN + 2`, received count, expected `seq` (`0..15` wrapping). Any bounds/sequence mismatch resets the slot immediately.
- **Meson registration**: In `qemu/hw/misc/meson.build` line 185:
  ```meson
  system_ss.add(when: 'CONFIG_RCD330_VIP', if_true: files('rcd330_vip.c', 'rcd330_mqb_bap.c', 'rcd330_alps_bt.c'))
  ```

- [ ] **Step 4: Compile and run standalone C unit tests**

Run `cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Iqemu/include tools/tests/test_mqb_bap_engine.c qemu/hw/misc/rcd330_mqb_bap.c -o /tmp/test_mqb_bap_engine && /tmp/test_mqb_bap_engine`.

**Expected result** — PASS (0 ASan/UBSan errors, all assertions pass).

- [ ] **Step 5: Commit Task 2**

```bash
git -C qemu add include/hw/misc/rcd330_mqb_bap.h hw/misc/rcd330_mqb_bap.c hw/misc/meson.build
git -C qemu commit -m "hw/misc: add table-driven MQB BAP virtual car engine (rcd330_mqb_bap)"
git add tools/tests/test_mqb_bap_engine.c
git commit -m "tests: add standalone C unit tests for MQB BAP virtual car engine"
```

---

### Task 3: Integrate `rcd330_mqb_bap` into `rcd330_vip.c` (Adaptations, `VIP_BRIDGE_CAN_TX`, Outbox Timer & `CAR_*` Commands)

**Files:**
- Change: `qemu/hw/misc/rcd330_vip.c:106-212,517-657,1054-1220,1472-1588,2372-2445,2700-2855`
- Create: `tools/tests/test_mqb_car_bap.py`

**Interfaces:**
- Consumes: `MqbBapState` API from Task 2 (`qemu/include/hw/misc/rcd330_mqb_bap.h`) and `VIP_BRIDGE_CAN_TX` from Task 1.
- Produces: Control socket commands `CAR_RANGE`, `CAR_TRIP`, `CAR_DRIVE`, `CAR_WARN`, `CAR_SS`, `CAR_TPMS`, `CAR_SVC`, `CAR_CLIM`, `CAR_FPA` (MQB-only; return `ERR MQB_ONLY\n` on PQ).

- [ ] **Step 1: Write `tools/tests/test_mqb_car_bap.py` with failing tests for standalone C runner, PQ `CAR_*` gating, and MQB dual-QEMU Car BAP flow**

Create `tools/tests/test_mqb_car_bap.py`:
1. `test_mqb_bap_c_unit_suite`: compiles & runs `tools/tests/test_mqb_bap_engine.c` with `cc -std=c11 -Wall -Wextra -Werror`.
2. `test_car_commands_rejected_on_pq`: boots `qemu-system-arm -M rcd330` with default PQ (`platform=1`) + dummy bridge socket, sends `CAR_RANGE 500`, `CAR_CLIM ...`, `CAR_FPA 2`, `CAR_DRIVE 1` over VIP control socket, asserts each returns `ERR MQB_ONLY` (Review Focus #4).
3. `test_mqb_car_bap_end_to_end` (guarded by `RCD330_QEMU_TESTS=1` and `VIP_5532.is_file()`): launches `qemu-system-rh850` (`5532/vipImage.bin`) + `qemu-system-arm` (`platform=2`) over a Unix bridge socket, waits for MQB boot phases + `0x0B3C`/`0x0B3D` EOL + BAP handshakes, sends `CAR_RANGE 640`, `CAR_TRIP 0 1250 95 780 64`, `CAR_WARN WASHER`, `CAR_SVC 12000 300 24000 600`, `CAR_CLIM 44 42 4 3 2 1`, `CAR_FPA 2` and verifies `OK CAR_*` replies and that `rcd330-vip` queues genuine RH850 SPI IPCL `0x0C:0x02` updates (`0x70` 0B3C adaptation, `0x53` Range = `640`, `0x56` Since Start trip, `0x1B..0x1E` Service, `0x49` FPA)!

- [ ] **Step 2: Run the new non-slow tests to check they fail**

Run `python3 -m unittest tools/tests/test_mqb_car_bap.py -v`.

**Expected result** — `test_mqb_bap_c_unit_suite` PASSES, `test_car_commands_rejected_on_pq` FAILS (`ERR unknown command` instead of `ERR MQB_ONLY`).

- [ ] **Step 3: Wire `rcd330_mqb_bap` into `qemu/hw/misc/rcd330_vip.c`**

1. Include `"hw/misc/rcd330_mqb_bap.h"` and add `MqbBapState mqb_bap;` + `QEMUTimer *bridge_bap_timer;` to `Rcd330VipState`.
2. Update `vip_bridge_push_mqb_bap_adp()` to call `mqb_bap_fill_0b3d(vip_is_ops_enabled(s), lo, hi)` and send BOTH `vip_bridge_send_eol(s, 0x03, 0x55, lo, 32)` AND `vip_bridge_send_eol(s, 0x03, 0x57, hi, 32)`.
3. Update `vip_bridge_push_mqb_carmenu_adp()` to call `mqb_bap_fill_0b3c(vip_is_ops_enabled(s), adp_0b3b)` and send `vip_bridge_send_eol(s, 0x03, 0x53, adp_0b3b, 60)`.
4. In `vip_bridge_send_can_ign()` (MQB branch), also send Personalization gate CAN `0x16A9540A` (8 B, `b0 = 0x08`).
5. Add `vip_bridge_bap_timer_cb()` (10 ms periodic timer while outbox non-empty, draining `mqb_bap_drain_outbox(&s->mqb_bap, 12)` via `vip_bridge_send_can_rx`).
6. In `vip_bridge_feed_bytes()`, add `case VIP_BRIDGE_CAN_TX:` unpacking `(can_id, dlc, data)` and calling `vip_bridge_handle_can_tx(s, can_id, data, dlc)` (which routes `s->platform == 2` frames to `mqb_bap_on_can_tx(&s->mqb_bap, ...)` and arms `bridge_bap_timer` if outbox has frames).
7. In `vip_bridge_can_timer_cb()`:
   - In MQB phase `6` (after `0x0B3D` + UDS ClearDTC restart), call `mqb_bap_start_all(&s->mqb_bap)` and arm `bridge_bap_timer`.
   - In steady-state 500 ms loop (MQB only), call `mqb_bap_tick_500ms(&s->mqb_bap, s->speed_kmh, s->rpm, s->ext_temp_c)` and arm `bridge_bap_timer` if frames queued.
8. Add `CAR_RANGE`, `CAR_TRIP`, `CAR_DRIVE`, `CAR_WARN`, `CAR_SS`, `CAR_TPMS`, `CAR_SVC`, `CAR_CLIM`, `CAR_FPA` handlers to `vip_process_cmd()` — each checking `vip_require_bridge(s)` and `if (s->platform != 2) { vip_notify_host(s, "ERR MQB_ONLY\n"); return; }`, calling the corresponding `mqb_bap_set_*()`, arming `bridge_bap_timer`, and replying `OK CAR_*\n`.
9. Wire `mqb_bap_init()` in `vip_realize()`, `mqb_bap_reset()` + timer cleanup in `vip_reset_hold()` and `vip_bridge_event()`.

- [ ] **Step 4: Build QEMU and run both MQB and PQ test suites**

Run `./tools/build_qemu.sh && python3 -m unittest tools/tests/test_mqb_car_bap.py tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS.
Also run slow end-to-end test:
Run `RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_mqb_car_bap.py -v`.

**Expected result** — PASS (live `5532/vipImage.bin` receives `0x0B3C`/`0x0B3D` + BAP handshakes + `CAR_*` updates and produces genuine SPI IPCL `0x0C:0x02` notifications!).

- [ ] **Step 5: Commit Task 3**

```bash
git -C qemu add hw/misc/rcd330_vip.c
git -C qemu commit -m "rcd330-vip: wire MQB BAP virtual car engine, full 0B3C/0B3D adaptations, and CAR_* commands"
git add tools/tests/test_mqb_car_bap.py
git commit -m "tests: add MQB Car BAP engine, PQ gating, and dual-QEMU round-trip tests"
```

---

### Task 4: Qt6 GUI `"MQB Car (BAP)"` Tab (`MqbCarTab`) & Unit Tests

**Files:**
- Create: `tools/rcd330_gui/src/mqb_car_tab.h`
- Create: `tools/rcd330_gui/src/mqb_car_tab.cpp`
- Change: `tools/rcd330_gui/src/main_window.h:1-60`
- Change: `tools/rcd330_gui/src/main_window.cpp:146-190`
- Change: `tools/rcd330_gui/CMakeLists.txt:10-31`
- Change: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: `VipClient::sendCommand(const QString &)` in `MainWindow`; `CAR_*` VIP commands from Task 3.
- Produces:
  - `class MqbCarTab : public QWidget` with signal `void commandRequested(const QString &cmd);` and slot `void resetForReboot();`.
  - Dock tab index `3` (`"MQB Car (BAP)"`) in `MainWindow`.

- [ ] **Step 1: Add failing QtTest cases for `MqbCarTab` to `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add tests checking:
- `MqbCarTab` exists as 4th tab (`"MQB Car (BAP)"`) in `MainWindow`.
- Range slider (`carRangeSlider`) emits `CAR_RANGE <km>`.
- Trip Apply button (`carTripApplyBtn`) emits `CAR_TRIP <bank> <dist10> <time> <avgSpd10> <cons10>`.
- Live Drive toggle (`carLiveDriveBtn`) emits `CAR_DRIVE 1` / `CAR_DRIVE 0`.
- Warning preset buttons emit `CAR_WARN NONE` / `CAR_WARN WASHER` / `CAR_WARN TPMS` / `CAR_WARN BULB` / `CAR_WARN OIL`.
- Start-Stop combo (`carSsCombo`) emits `CAR_SS <state> <reason>` and TPMS combo (`carTpmsCombo`) emits `CAR_TPMS <0|1|2>`.
- Service preset buttons emit `CAR_SVC 15000 365 30000 730`, `CAR_SVC 500 14 500 14`, `CAR_SVC 0 0 0 0`.
- Climate controls (`carClimFlSlider`, `carClimFrSlider`, `carClimFanSlider`, `carClimAutoBtn`, `carClimAcBtn`, `carClimSyncBtn`, `carClimAuxBtn`, `carSeatLCombo`, `carSeatRCombo`) emit `CAR_CLIM <fl_c2> <fr_c2> <fan> <flags> <seat_l> <seat_r>`.
- FPA mode buttons (`Eco`, `Normal`, `Sport`, `Comfort`, `Individual`) emit `CAR_FPA 3` / `1` / `2` / `0` / `4`.
- `resetForReboot()` restores all default visual states while emitting **zero** `commandRequested` signals (Review Focus #5).

- [ ] **Step 2: Run GUI build & tests to check failure**

Run `./tools/build_gui.sh --test`.

**Expected result** — FAIL (`mqb_car_tab.h: No such file or directory`).

- [ ] **Step 3: Implement `MqbCarTab`, mount in `MainWindow`, and update `CMakeLists.txt`**

1. Create `tools/rcd330_gui/src/mqb_car_tab.h` and `mqb_car_tab.cpp` with two clean columns matching `VehicleTab`'s styling and `395 px` dock height budget:
   - **Left column**:
     - `QGroupBox("Driving Data (BCmE / LSG 0x0F)")`: Range slider (`0..1200 km`, default `520`), Consumption slider (`20..250` = `2.0..25.0 L/100km`, default `64`), Bank combo (`Since Start`/`Long-Term`/`Since Refueling`) + Distance (`km`), Time (`min`), Avg Speed (`km/h`) spinboxes + `"Apply Trip"` button, plus checkable `"Live Drive Sim: OFF"` button.
     - `QGroupBox("Vehicle Status, Start-Stop & TPMS (LSG 0x07/0x0E/0x27)")`: Warning preset buttons (`Clear`, `Washer`, `TPMS`, `Bulb`, `Oil`), Start-Stop combo (`Available`, `Engine Stopped`, `Temp Too Low`, `Battery Low`, `OFF`), TPMS combo (`OK`, `Pressure Loss`, `System Fault`).
   - **Right column**:
     - `QGroupBox("Service Intervals (SIA / LSG 0x12)")`: 3 quick preset buttons (`Fresh 15k/365d`, `Due Soon 500km/14d`, `Overdue`).
     - `QGroupBox("Climatronic & Heaters (LSG 0x01/0x02)")`: Driver & Passenger temp sliders (`32..59` = `16.0..29.5 °C`, default `43` = `21.5 °C`), Fan slider (`0..7`, default `3`), toggle buttons (`AUTO`, `A/C`, `SYNC`, `Aux Heat`), Seat Heater combos (`L`/`R`: `Off`/`1`/`2`/`3`).
     - `QGroupBox("Driving Profile (FPA / LSG 0x17)")`: 5 checkable exclusive buttons (`Eco`, `Normal`, `Sport`, `Comfort`, `Indiv`) + subtle hint label `"Car Settings submenus are interactive directly on the touchscreen."`.
   - `resetForReboot()` uses `QSignalBlocker` on every widget before restoring default values and visual labels.
2. Mount `m_mqbCarTab = new MqbCarTab(m_dock);` in `MainWindow` (`m_dock->addTab(m_mqbCarTab, "MQB Car (BAP)");`), connect `commandRequested` to `m_vip.sendCommand()`, and call `m_mqbCarTab->resetForReboot()` in `rebootObserved`.
3. Add `src/mqb_car_tab.h` and `src/mqb_car_tab.cpp` to `tools/rcd330_gui/CMakeLists.txt`.

- [ ] **Step 4: Build GUI and run Qt6 unit tests**

Run `./tools/build_gui.sh --test`.

**Expected result** — PASS (all existing `test_rcd330_gui` tests + all new `MqbCarTab` tests pass).

- [ ] **Step 5: Commit Task 4**

```bash
git add tools/rcd330_gui/CMakeLists.txt tools/rcd330_gui/src/mqb_car_tab.h tools/rcd330_gui/src/mqb_car_tab.cpp tools/rcd330_gui/src/main_window.h tools/rcd330_gui/src/main_window.cpp tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add MQB Car (BAP) dock tab with Driving Data, Status, Service, Climate, and FPA controls"
```

---

### Task 5: Full End-to-End Verification & Documentation Sync

**Files:**
- Change: `tools/tests/test_mqb_car_bap.py` (add `8.5.9.9` VIP test coverage alongside `5532` if extracted)
- Change: `docs/cluster-integration.md` (document verified `INTRCAN0TRX` EIINT ch `18` and ROM `BAP_Config` table addresses if not yet noted)

**Interfaces:**
- Consumes: Built `qemu-system-arm`, `qemu-system-rh850`, and `build/gui/rcd330_gui` from Tasks 1–4.
- Produces: Verified green test run across QEMU (both PQ & MQB) and GUI, plus clean repo state.

- [ ] **Step 1: Add `8.5.9.9` signed MQB VIP end-to-end check to `tools/tests/test_mqb_car_bap.py`**

Extend `test_mqb_car_bap.py` so the end-to-end test runs against both `extracted-fw/5532_280b/vipImage.bin` and `extracted-fw/8599_cr222/vipImage.bin` (skipping cleanly if either is absent), verifying:
- `0x0B3C` & `0x0B3D` adaptations accepted by RH850.
- `CAR_RANGE 640` → RH850 emits IPCL `0x0C:0x02` sub `0x53` with `0x02 0x80` (`640`).
- Touchscreen `SetGet` simulation (`HOSTCMD 0c 01 ...` e.g. changing UnitMaster Distance unit or MFA checkbox) → RH850 transmits BAP `SetGet` on `0x1733xx00` → `rcd330_mqb_bap` stores & replies `Status` on `0x1733xx10` → RH850 emits updated IPCL `0x0C:0x02` back to Linux!

- [ ] **Step 2: Run the full verification suite**

Run:
```bash
./tools/build_qemu.sh
./tools/build_gui.sh --test
python3 -m unittest tools/tests/test_rh850_vip_boot.py tools/tests/test_mqb_car_bap.py -v
RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_mqb_car_bap.py -v
```

**Expected result** — 100% PASS with zero regressions on PQ (`5624_vw`) and full green MQB Car BAP round-trip on both `5532` and `8.5.9.9`.

- [ ] **Step 3: Sync documentation & check repo hygiene**

- Check no `file://` or machine-specific paths in `docs/superpowers/specs/2026-12-06-mqb-car-bap-emulation-design.md` or `docs/superpowers/plans/2026-12-06-mqb-car-bap-emulation.md`.
- Run `python3 src/hmi/tools/gen_trace.py --check` to confirm nothing in `src/hmi` was touched or regressed.
- Commit final test/doc updates:
```bash
git add tools/tests/test_mqb_car_bap.py docs/superpowers/specs/2026-12-06-mqb-car-bap-emulation-design.md docs/superpowers/plans/2026-12-06-mqb-car-bap-emulation.md
git commit -m "docs,tests: finalize MQB Car BAP emulation spec, plan, and 8599/5532 E2E tests"
```
