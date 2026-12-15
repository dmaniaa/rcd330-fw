# RH850/F1L Full VIP Emulation & Dual-QEMU SPI IPCL Bridge Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Boot unmodified stock `5624_vw/vipImage.bin` (Renesas RH850/F1L `R7F7010253`) past Stage 0/2 initialization into its main OS scheduler loop inside `qemu-system-rh850`, and bridge its `CSIH3`+`DMAC`+`PORT` SPI IPCL link over a Unix socket to `qemu-system-arm`'s `rcd330-vip` device so stock or custom `vipImage.bin` firmware talks live to Linux `opt/vgw` and `opt/hmi`.

**Architecture:** Merge `open-rh850/qemu`'s upstream-style QEMU 11.1 `target/rh850` commits into our `qemu/` submodule so `./tools/build_qemu.sh` builds both `qemu-system-arm` and `qemu-system-rh850` from one tree. Model the minimal RH850/F1L peripheral set required by `5624_vw/vipImage.bin` (`INTC1`/`INTC2` with F1L `IMR` offset `0x400`, `FACI` DataFlash, `PORT` GPIO, `TAUD0`/`TAUB0`/`TAUJ0`, `WDTA0`, `ADCA0`, `RIIC0` SAF775x ACK stub, `RSCAN0`, and `CSIH3`+`DMAC`), then connect `qemu-system-rh850` and `qemu-system-arm` via a framing-preserving binary Unix-socket bridge (`VipBridgeMsg`) with an opt-in `--vip-image <path>` flag on `tools/run_rcd330.sh` (keeping the existing HLE VIP untouched as the default).

**Tech Stack:** C (QEMU 11.1 QOM/MemoryRegion/Chardev/SysBus/SSI), Meson/Ninja, Bash (`tools/build_qemu.sh`, `tools/run_rcd330.sh`), Python 3 (`unittest` verification harness).

**Spec:** Derived from verified hardware & decompilation evidence in `docs/decompiled/5624/vip/README.md`, `docs/ipc-and-vgw.md`, `qemu/hw/misc/rcd330_vip.c`, `qemu/hw/arm/rcd330.c`, and the `open-rh850/qemu` RH850 target (`rh850` branch).

## Global Constraints

- **QEMU submodule branch discipline:** Develop all QEMU changes inside `qemu/` on branch `rcd330-rh850` until verified, then fast-forward/merge to `rcd330` and push `qemu/` before updating the superproject pointer.
- **Zero regression on HLE default:** When `rcd330-vip.bridge-chr` is unset (and `--vip-image` is not passed to `tools/run_rcd330.sh`), `qemu-system-arm -M rcd330` must behave identically to today's HLE VIP.
- **No regression on upstream U2x RH850 machines:** Any change to shared `hw/intc/rh850_intc.c` must preserve U2A/U2B/U2C defaults (`intc2-imr-offset = 0x1000`).
- **Offline / cached-venv build support:** `tools/build_qemu.sh` must continue to work on both macOS (Apple Silicon / Intel) and Linux x86_64 without breaking existing `qemu/build` incremental builds.
- **Public-clone & git hygiene:** Never commit `original-fw/`, `extracted-fw/`, or `build/`. Keep all committed doc links repo-relative; tests that require `extracted-fw/5624_vw/vipImage.bin` must `unittest.skipUnless` cleanly if firmware is absent.

## Review Focus

1. **Raw `vipImage.bin` 12-byte trailer & oversized/undersized images:** Stock `vipImage.bin` is `1,048,588` bytes (`1 MiB + 12B` trailer), whereas custom images may be smaller raw binaries or ELF files. Loading must truncate cleanly at `1 MiB` for stock `.bin`, zero-pad/0xFF-fill shorter raw images without OOB reads, and reject corrupt ELFs clearly (pinned in Task 1 test).
2. **INTC2 register layout mismatch between F1L and U2C:** F1L writes `INTC2` `IMR1..8` at `+0x404..+0x41B` (`0xFFFFA404`) and `INTC2` ends at `0xFFFFBFFF` (`0x2000` bytes), whereas U2C maps `IMR` at `+0x1000` over `0x8000` bytes. Both layouts must work via qdev property without 32-bit address wrap (pinned in Task 2 test).
3. **FACI protected command sequences & erased DataFlash recovery:** On first boot with blank (`0xFF`) 32 KiB DataFlash, Renesas FDL/EEL runs blank-check, erase, and write sequences through `FACI` (`0xFFA10084` key `0xAA`, `0xFFA10080` `FRDY` bit `0x8000`, `0xFFA20000`/`0xFFA00000` command issue). Polling loops must never deadlock and writes must persist to the backing buffer/file (pinned in Task 3 test).
4. **Bridge socket partial reads, disconnects, and peer restart:** Unix stream sockets deliver arbitrary byte splits and `EOF` on peer exit. Both `f1l_csih_dmac.c` and `rcd330_vip.c` must reassemble `VipBridgeMsg` frames across partial `chr_read` chunks, reject oversized `len > IPCL_MAX_FRAME`, and never hang `qemu-system-arm` if `qemu-system-rh850` disconnects (pinned in Task 5 and Task 6 tests).
5. **SPI CS framing & SRQ active-low polarity across the bridge:** `5624_vw/vipImage.bin` asserts SRQ active-LOW on `P10_15` (`0xFFC10028` bit 15), receives CS on `P10_14` (`0xFFC10228` bit 14) with rising-edge `INTP9` (EIINT ch 141), and primes byte 0 via `CSIH3TX0H` (`0xFFD8700C`) + remaining `0x3FF` bytes via `DMAC` ch 1 (`0xFFFF8344`) while draining `0x400` RX bytes via `DMAC` ch 0 (`0xFFFF8314`). A single full-duplex CS burst must align byte 0 and trigger `INTP9` on CS deassert without losing the trailing byte (pinned in Task 5 and Task 7 tests).

---

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `tools/build_qemu.sh` | Change | Configure `--target-list=arm-softmmu,rh850-softmmu` and build both `qemu-system-arm` and `qemu-system-rh850` (with `--arm-only` / `--rh850-only` convenience flags). |
| `qemu/include/hw/intc/rh850_intc.h` | Change | Add `uint32_t intc2_imr_offset` field to `RH850INTCState`. |
| `qemu/hw/intc/rh850_intc.c` | Change | Parameterize `INTC2_IMR` via `"intc2-imr-offset"` qdev property (default `0x1000`). |
| `qemu/include/hw/rh850/f1l_faci.h` | Create | Public state & type declarations for `TYPE_RH850_F1L_FACI`. |
| `qemu/hw/rh850/f1l_faci.c` | Create | RH850/F1L FACI DataFlash controller (`0xFFA00000`, `0xFFA10000`, `0xFFA20000`) operating on the `32 KiB` DataFlash RAM/file buffer. |
| `qemu/include/hw/rh850/f1l_periph.h` | Create | Public types & GPIO/IRQ indices for `PORT`, `TAUD/TAUB/TAUJ`, `WDTA0`, `ADCA0`, `RIIC0`, and `RSCAN0`. |
| `qemu/hw/rh850/f1l_periph.c` | Create | Minimal F1L peripheral implementations sufficient for `5624_vw/vipImage.bin` startup and runtime loop. |
| `qemu/include/hw/misc/rcd330_vip_bridge.h` | Create | Shared binary framing protocol (`VipBridgeHeader`, message types, max frame size) shared by RH850 and ARM QEMU builds. |
| `qemu/include/hw/rh850/f1l_csih_dmac.h` | Create | Public state & type declarations for `TYPE_RH850_F1L_CSIH_DMAC`. |
| `qemu/hw/rh850/f1l_csih_dmac.c` | Create | `CSIH3` (`0xFFD86000`/`0xFFD87000`) + `DMAC` (`0xFFFF8300`/`0xFFFF8B00`) + `Chardev` socket bridge for full-duplex SPI bursts and SRQ/CS GPIO edges. |
| `qemu/hw/rh850/f1l.c` | Change | Assemble full `-M rh850-f1l` board with `f1l_faci`, `f1l_periph`, `f1l_csih_dmac`, `intc2-imr-offset=0x400`, `dflash-file`, and `bridge-chr` machine properties. |
| `qemu/hw/rh850/Kconfig` & `meson.build` | Change | Register `f1l_faci.c`, `f1l_periph.c`, and `f1l_csih_dmac.c` under `CONFIG_RH850_F1L`. |
| `qemu/hw/misc/rcd330_vip.c` | Change | Add `bridge-chr` property + pass-through SPI/GPIO bridge handler alongside existing HLE implementation. |
| `tools/run_rcd330.sh` | Change | Add `--vip-image <path>`, `--vip-dflash <path>`, `--vip-gdb <port>` flags to co-launch `qemu-system-rh850` and `qemu-system-arm` over a Unix socket. |
| `tools/tests/test_rh850_vip_boot.py` | Create | Automated unit & integration tests covering image loading, INTC2 F1L IMR, FACI/FDL init, OS tick & SPI arming, socket bridge loopback, launcher `--dry-run`, and optional dual-QEMU handshake (`RCD330_QEMU_TESTS=1`). |

---

### Task 1: Unify QEMU Build for `arm-softmmu` + `rh850-softmmu` and Pin F1L Machine Loader

**Files:**
- Change: `tools/build_qemu.sh:1-97`
- Change: `qemu/hw/rh850/f1l.c` (verify/clean minimal loader & clock stub already on `rcd330-rh850`)
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `open-rh850/qemu` merged into `qemu/` branch `rcd330-rh850`.
- Produces: `qemu/build/qemu-system-arm`, `qemu/build/qemu-system-rh850`, and machine `-M rh850-f1l` accepting raw `vipImage.bin` (<= 1 MiB or 1 MiB + 12B trailer) or ELF via `-kernel`.

- [ ] **Step 1: Write the failing test for dual-target binary presence and F1L image loading**

Create `tools/tests/test_rh850_vip_boot.py`:

```python
import os
import struct
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
QEMU_RH850 = ROOT / "qemu" / "build" / "qemu-system-rh850"
QEMU_ARM = ROOT / "qemu" / "build" / "qemu-system-arm"
VIP_5624 = ROOT / "extracted-fw" / "5624_vw" / "vipImage.bin"


def run_rh850_probe(kernel_path, extra_args=(), wait_s=0.25, monitor_cmds="info registers\n"):
    with tempfile.NamedTemporaryFile(prefix="rh850_probe_", suffix=".log", delete=False) as tf:
        log_path = tf.name
    try:
        cmd = [
            str(QEMU_RH850),
            "-M", "rh850-f1l",
            "-display", "none",
            "-serial", "none",
            "-monitor", "stdio",
            "-kernel", str(kernel_path),
            "-d", "unimp,guest_errors,int",
            "-D", log_path,
            *extra_args,
        ]
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE, text=True)
        time.sleep(wait_s)
        out, err = p.communicate(monitor_cmds + "quit\n", timeout=5)
        log = Path(log_path).read_text(errors="replace")
        return p.returncode, out, err, log
    finally:
        if os.path.exists(log_path):
            os.unlink(log_path)


class TestRh850BuildAndLoader(unittest.TestCase):
    def test_both_qemu_binaries_exist_in_unified_build_dir(self):
        self.assertTrue(QEMU_ARM.is_file(), f"missing {QEMU_ARM}")
        self.assertTrue(QEMU_RH850.is_file(), f"missing {QEMU_RH850}")
        out = subprocess.check_output([str(QEMU_RH850), "-M", "help"], text=True)
        self.assertIn("rh850-f1l", out)

    def test_short_raw_binary_loads_and_executes_without_error(self):
        # 4-byte self-branch (jr 0 = 0x00000780 in RH850 32-bit format V: 0x0780 0x0000)
        with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as tf:
            tf.write(struct.pack("<HH", 0x0780, 0x0000))
            short_bin = tf.name
        try:
            rc, out, err, _ = run_rh850_probe(short_bin, wait_s=0.1,
                                              monitor_cmds="xp/1wx 0x0\ninfo registers\n")
            self.assertEqual(rc, 0, err)
            self.assertIn("00000000: 0x00000780", out)
            self.assertIn("pc=0x00000000", out)
        finally:
            os.unlink(short_bin)

    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_5624_vip_truncates_trailer_and_enters_app(self):
        rc, out, err, _ = run_rh850_probe(VIP_5624, wait_s=0.25)
        self.assertEqual(rc, 0, err)
        # Must have passed Stage 0 BM (0x00000..0x07FFF) and entered Stage 2 APP (>= 0x10000)
        self.assertNotIn("pc=0x0000", out)
        self.assertIn("r3 =0xfedfff", out)


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — FAIL with `missing .../qemu/build/qemu-system-rh850` (because `tools/build_qemu.sh` only configures `arm-softmmu`).

- [ ] **Step 3: Update `tools/build_qemu.sh` to build both `arm-softmmu` and `rh850-softmmu`**

Change `tools/build_qemu.sh`:
- Change `TARGET_LIST="arm-softmmu,rh850-softmmu"` (always configure both targets in `qemu/build`, reuse `qemu/build/pyvenv/bin/python3` if present so reconfigures work offline).
- Build both targets at step 5: `ninja -C "$BUILD_DIR" qemu-system-arm qemu-system-rh850` and print both paths.
- Remove the temporary prototype directory `qemu/build-rh850` once `qemu/build/qemu-system-rh850` succeeds.

```bash
# In tools/build_qemu.sh (replacing lines 7, 73-97):
QEMU_ARM_BIN="$BUILD_DIR/qemu-system-arm"
QEMU_RH850_BIN="$BUILD_DIR/qemu-system-rh850"
...
if [[ $RECONFIGURE -eq 1 ]] || [[ ! -f "$BUILD_DIR/build.ninja" ]] || [[ ! -f "$BUILD_DIR/rh850-softmmu-config-target.h" ]]; then
    mkdir -p "$BUILD_DIR"
    CFG_ARGS=(
        --target-list=arm-softmmu,rh850-softmmu
        --disable-werror
        --disable-docs
    )
    if [[ -x "$BUILD_DIR/pyvenv/bin/python3" ]]; then
        CFG_ARGS+=(--disable-download "--python=$BUILD_DIR/pyvenv/bin/python3")
    fi
    if [[ "$(uname -s)" == "Darwin" ]]; then
        CFG_ARGS+=(--enable-cocoa)
    elif [[ $HEADLESS -eq 1 ]]; then
        CFG_ARGS+=(--disable-gtk --disable-sdl)
    fi
    if [[ ${#EXTRA_ARGS[@]} -gt 0 ]]; then
        CFG_ARGS+=("${EXTRA_ARGS[@]}")
    fi
    (cd "$BUILD_DIR" && ../configure "${CFG_ARGS[@]}")
fi

echo "Building qemu-system-arm and qemu-system-rh850..."
ninja -C "$BUILD_DIR" qemu-system-arm qemu-system-rh850
echo "Ready: $QEMU_ARM_BIN"
echo "Ready: $QEMU_RH850_BIN"
```

- [ ] **Step 4: Build QEMU and run the test suite**

Run `./tools/build_qemu.sh --reconfigure && rm -rf qemu/build-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (3 tests pass: both binaries exist, short raw binary runs, `5624_vw/vipImage.bin` enters Stage 2 APP).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/rh850/f1l.c hw/rh850/Kconfig hw/rh850/meson.build
git -C qemu commit -m "hw/rh850: add minimal rh850-f1l machine model (R7F7010253)"
git add tools/build_qemu.sh tools/tests/test_rh850_vip_boot.py
git commit -m "tools: build qemu-system-rh850 alongside qemu-system-arm and add F1L boot test"
```

---

### Task 2: Support RH850/F1L `INTC2` Mask Register Offset (`0x400`) in `rh850-intc`

**Files:**
- Change: `qemu/include/hw/intc/rh850_intc.h:43-60`
- Change: `qemu/hw/intc/rh850_intc.c:17-24,196-230,515-520`
- Change: `qemu/hw/rh850/f1l.c` (set `intc2-imr-offset = 0x400`)
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `TYPE_RH850_INTC` from `qemu/hw/intc/rh850_intc.c`.
- Produces: qdev property `uint32 "intc2-imr-offset"` (default `0x1000` for U2x; `0x400` for F1L) so `INTC2` `IMR1..IMR8` decode cleanly at `0xFFFFA404..0xFFFFA423` with zero `reserved INTC2 offset` errors.

- [ ] **Step 1: Add failing test asserting zero `reserved INTC2 offset` warnings on `5624_vw/vipImage.bin`**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
class TestRh850F1lIntc(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_f1l_intc2_imr_writes_are_accepted(self):
        rc, _, err, log = run_rh850_probe(VIP_5624, wait_s=0.25)
        self.assertEqual(rc, 0, err)
        self.assertNotIn("rh850_intc: write of reserved INTC2 offset 0x404", log)
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRh850F1lIntc -v`.

**Expected result** — FAIL (`rh850_intc: write of reserved INTC2 offset 0x404` appears in log).

- [ ] **Step 3: Parameterize `intc2_imr_offset` in `rh850_intc` and wire it in `f1l.c`**

In `qemu/include/hw/intc/rh850_intc.h`, add `uint32_t intc2_imr_offset;` to `struct RH850INTCState`.

In `qemu/hw/intc/rh850_intc.c`:
```c
/* In rh850_intc_decode(): replace INTC2_IMR with s->intc2_imr_offset */
    if (intc2 && addr >= s->intc2_imr_offset + 4 &&
        addr < s->intc2_imr_offset + 4 * DIV_ROUND_UP(s->nch, 32)) {
        *idx = (addr - s->intc2_imr_offset) / 4;
        return R_IMR;
    }

/* In rh850_intc_properties[]: */
    DEFINE_PROP_UINT32("intc2-imr-offset", RH850INTCState, intc2_imr_offset,
                       INTC2_IMR),
```

In `qemu/hw/rh850/f1l.c`, right after `qdev_prop_set_bit(DEVICE(&s->intc), "u2c-level-table", false);`:
```c
    qdev_prop_set_uint32(DEVICE(&s->intc), "intc2-imr-offset", 0x400);
```

- [ ] **Step 4: Rebuild and run tests**

Run `ninja -C qemu/build qemu-system-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (zero `reserved INTC2 offset` messages; U2C default remains `0x1000`).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add include/hw/intc/rh850_intc.h hw/intc/rh850_intc.c hw/rh850/f1l.c
git -C qemu commit -m "hw/intc/rh850_intc: add intc2-imr-offset property for RH850/F1L (0x400)"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: verify RH850/F1L INTC2 IMR1..8 decoding"
```

---

### Task 3: Implement RH850/F1L FACI DataFlash Controller (`f1l_faci`)

**Files:**
- Create: `qemu/include/hw/rh850/f1l_faci.h`
- Create: `qemu/hw/rh850/f1l_faci.c`
- Change: `qemu/hw/rh850/f1l.c`, `qemu/hw/rh850/Kconfig`, `qemu/hw/rh850/meson.build`
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `MemoryRegion *dflash` (`32 KiB` RAM pointer at `0xFF200000`, passed via `rh850_f1l_faci_set_dflash(DeviceState *, uint8_t *buf, size_t len)`).
- Produces: `TYPE_RH850_F1L_FACI` SysBus device with 3 MMIO regions:
  - MMIO 0 (`0xFFA10000`, `0x100`): FACI control/status registers (`FASTAT` `+0x10`, `FSADDR` `+0x30`, `FEADDR` `+0x34`, `FPCKAR` `+0x54`, `FSTATR` `+0x80` with `FRDY=0x8000`, `FENTRYR` `+0x84` key `0xAA`, `FBCSTAT` `+0xD4`, `FPSADDR` `+0xD8`).
  - MMIO 1 (`0xFFA20000`, `0x1000`): FACI command issue area (blank-check `0x71`, block erase `0x20`, program `0xE8`, confirm `0xD0`, status clear `0x50`, forced stop `0xB3`).
  - MMIO 2 (`0xFFA00000`, `0x100`): Flash mode/ECC status stub (`DFERSTR` `+0x04` = `0`, `DFERINT` `+0x14`).
  - Machine property `dflash-file=<path>` on `rh850-f1l` loads/flushes the 32 KiB DataFlash image across runs.

- [ ] **Step 1: Add failing test verifying `5624_vw/vipImage.bin` passes FDL/FACI init (`pc` leaves `0x61a00..0x66fff`)**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
class TestRh850F1lFaci(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_vip_completes_fdl_faci_init(self):
        rc, out, err, log = run_rh850_probe(VIP_5624, wait_s=0.4)
        self.assertEqual(rc, 0, err)
        # Must no longer be stuck in FDL/FACI poll loop at 0x00061aac
        self.assertNotIn("pc=0x00061aa", out)
        self.assertNotIn("offset 0xa10084", log)
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRh850F1lFaci -v`.

**Expected result** — FAIL (`pc=0x00061aac` stuck polling `FENTRYR` `0xFFA10084`).

- [ ] **Step 3: Implement `f1l_faci.h` and `f1l_faci.c`, and wire into `f1l.c`**

Create `qemu/include/hw/rh850/f1l_faci.h`:
```c
#ifndef HW_RH850_F1L_FACI_H
#define HW_RH850_F1L_FACI_H

#include "hw/core/sysbus.h"
#include "qom/object.h"

#define TYPE_RH850_F1L_FACI "rh850-f1l-faci"
OBJECT_DECLARE_SIMPLE_TYPE(RH850F1LFaciState, RH850_F1L_FACI)

struct RH850F1LFaciState {
    SysBusDevice parent_obj;

    MemoryRegion mmio_ctrl;   /* 0xFFA10000 (0x100) */
    MemoryRegion mmio_cmd;    /* 0xFFA20000 (0x1000) */
    MemoryRegion mmio_ecc;    /* 0xFFA00000 (0x100) */

    uint8_t *dflash_buf;
    size_t dflash_size;
    char *dflash_path;

    uint8_t fastat;
    uint32_t fsaddr;
    uint32_t feaddr;
    uint16_t fpckar;
    uint32_t fstatr;
    uint16_t fentryr;
    uint32_t fbcstat;
    uint32_t fpsaddr;

    /* Command sequencer state */
    uint8_t pending_cmd;
    uint16_t prog_words_left;
    uint16_t prog_words_idx;
    uint16_t prog_buf[16];
};

void rh850_f1l_faci_set_dflash(DeviceState *dev, uint8_t *buf, size_t size,
                               const char *backing_path);

#endif
```

Create `qemu/hw/rh850/f1l_faci.c` implementing:
- `FENTRYR` (`+0x84`): accepts 16-bit writes whose high byte is `0xAA`, latching low byte (`0x00` read mode, `0x80` DataFlash P/E mode, `0x01` CodeFlash P/E mode).
- `FSTATR` (`+0x80`): always sets `FRDY` (`1u << 15`) when idle; reflects zero error bits unless an invalid command occurs.
- `FACI` command sequencer at `0xFFA20000`:
  - `0x71` + `0xD0` (Blank Check `[fsaddr..feaddr]`): scans `dflash_buf` for any byte `!= 0xFF`; sets `fbcstat = 0` if blank else `1` and sets `fpsaddr` to first non-blank offset.
  - `0x20` + `0xD0` (Block Erase): fills `[fsaddr..feaddr]` (clamped to `dflash_size`, 64-byte F1L DataFlash block granularity) with `0xFF`, flushes to `dflash_path` if configured.
  - `0xE8`, `count`, `count` halfwords, `0xD0` (Program): writes `count * 2` bytes at `fsaddr & (dflash_size - 1)` into `dflash_buf`, flushes to `dflash_path` if configured.
  - `0x50` (Status Clear): clears `fastat` and error bits in `fstatr`.
  - `0xB3` (Forced Stop): resets sequencer state and sets `FRDY`.
- Wire `f1l_faci.c` in `qemu/hw/rh850/meson.build` and map all 3 regions at `0xFFA10000`, `0xFFA20000`, `0xFFA00000` (priority 1) in `qemu/hw/rh850/f1l.c`, plus add a `"dflash-file"` string property on `rh850-f1l`.

- [ ] **Step 4: Rebuild and run tests**

Run `ninja -C qemu/build qemu-system-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (`5624_vw/vipImage.bin` exits `0x61aac` FDL init and advances into peripheral initialization).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add include/hw/rh850/f1l_faci.h hw/rh850/f1l_faci.c hw/rh850/f1l.c hw/rh850/meson.build
git -C qemu commit -m "hw/rh850: add RH850/F1L FACI DataFlash controller"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: verify 5624 vipImage completes FDL/FACI DataFlash init"
```

---

### Task 4: Implement Minimal F1L Board Peripherals (`PORT`, `TAU`, `WDTA0`, `ADCA0`, `RIIC0`, `RSCAN0`)

**Files:**
- Create: `qemu/include/hw/rh850/f1l_periph.h`
- Create: `qemu/hw/rh850/f1l_periph.c`
- Change: `qemu/hw/rh850/f1l.c`, `qemu/hw/rh850/meson.build`
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `RH850INTCState` IRQ lines (`ch 6/7` TAUD0, `ch 14/15/16/18/29` RSCAN0, `ch 68..71` RIIC0, `ch 141` INTP9).
- Produces:
  - `TYPE_RH850_F1L_PORT` (`0xFFC10000`, `0x5000` bytes): 16-bit read/write shadow for `Pn` (`+0x0000 + 4*n`), `PPRn` (`+0x0200 + 4*n`), `PMn` (`+0x0300 + 4*n`), `PMCn` (`+0x0400 + 4*n`); exposes `qemu_irq` outputs for `P10_15` (SRQ) and `rh850_f1l_port_set_input(DeviceState *port, int group, int bit, bool level)` which updates `PPRn` and pulses `INTP9` (IRQ 141) on `P10_14` rising edge.
  - `TYPE_RH850_F1L_PERIPH`: maps `WDTA0` (`0xFFED0000`, ignores watchdog kicks cleanly), `TAUD0`/`TAUB0`/`TAUJ0` (`0xFFE20000`/`0xFFE30000`/`0xFFE50000`, writable timer registers + optional tick), `ADCA0` (`0xFFF20000`, returns nominal 12.6V battery & mic ADC counts immediately when triggered), `RIIC0` (`0xFFCA0000`, immediately ACKs I2C master START/TX/RX/STOP for SAF775x DSP/tuner and raises RIIC0 IRQs `68..71`), and `RSCAN0` (`0xFFD00000`, handles Global Reset → Operating mode transitions `GSTS`/`C0STS` so `0x28876`/`0x28a8c` CAN init never hangs, plus a helper `rh850_f1l_rscan_inject_frame()` for Task 5/7).

- [ ] **Step 1: Add failing test verifying `5624_vw/vipImage.bin` reaches its main OS loop (`OSTM0` tick counter `0xFEDE9F78 > 0` and `CSIH3`/`DMAC` armed)**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
class TestRh850F1lMainLoop(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_stock_vip_reaches_main_loop_and_ticks_ostm0(self):
        # 0xFEDE9F78 = OSTM0 tick byte incremented by APP_isr_9c0e (EIINT ch 76)
        # 0xFEDEA1F0 = APP_main init-complete flag set to 1 before main loop (0x13de2)
        rc, out, err, _ = run_rh850_probe(
            VIP_5624,
            wait_s=0.6,
            monitor_cmds="xp/1wb 0xfedea1f0\nxp/1wb 0xfede9f78\ninfo registers\n",
        )
        self.assertEqual(rc, 0, err)
        self.assertIn("fedea1f0: 0x01", out.lower())
        # OSTM0 tick counter must be non-zero after 0.6s
        self.assertNotIn("fede9f78: 0x00", out.lower())
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRh850F1lMainLoop -v`.

**Expected result** — FAIL (`fedea1f0: 0x00` or `fede9f78: 0x00` because `RSCAN0`/`RIIC0`/`ADCA0`/`PORT` poll loops stall before `APP_main` completes).

- [ ] **Step 3: Implement `f1l_periph.h` and `f1l_periph.c` and wire them in `f1l.c`**

Create `qemu/include/hw/rh850/f1l_periph.h` and `qemu/hw/rh850/f1l_periph.c`:
- **PORT (`0xFFC10000`, `0x5000` bytes):** Maintain `uint16_t regs[0x2800]`. On writes to `P10` (`0x0028`), detect changes to bit 15 (`0x8000`) and drive `qemu_set_irq(s->srq_out, (val >> 15) & 1)`. On `rh850_f1l_port_set_input(dev, 10, 14, level)`, update `PPR10` (`0x0228`) bit 14 (`0x4000`) and if `0 -> 1`, pulse `s->intp9_irq` (wired to INTC ch `141`). Default `PPR10` bit 14 = `1` (SPI CS idle HIGH).
- **RSCAN0 (`0xFFD00000`, `0x1000` bytes):** Model `GCTR` (`+0x88`) → `GSTS` (`+0x8C`, clear `GRAMINIT` bit 3 immediately, mirror `GMDC[1:0]` mode bits into `GSTS[1:0]`), and `C0CTR` (`+0x00`) → `C0STS` (`+0x04`, mirror `CHMDC[1:0]` into `C0STS[1:0]`), plus a 16-entry RX FIFO 0 (`RFCC0` `+0xB8`, `RFSTS0` `+0xD8`, `RFID0`/`RFPTR0`/`RFDF00`/`RFDF10`) raising EIINT ch `15` when non-empty.
- **RIIC0 (`0xFFCA0000`, `0x100` bytes):** Model `ICCR1`/`ICCR2`/`ICMR1..3`/`ICIER`/`ICSR1`/`ICSR2` (`+0x24`)/`ICDRT` (`+0x3C`)/`ICDRR` (`+0x40`): set `TDRE` (`0x80`) + `TEND` (`0x40`) on TX write, `RDRF` (`0x20`) on RX read (returning `0x00`), `STOP` (`0x08`) on stop request, firing RIIC0 IRQs `68..71` when enabled in `ICIER`.
- **ADCA0 (`0xFFF20000`, `0x500` bytes):** On scan-group trigger writes (`SGSTCR1..3`), populate `DIR0..15` with nominal 12-bit values (`0x0A00` ~ 12.6V on battery channel, `0x0200` on mic channels) and clear busy flag in `SGSTR`.
- **TAUD0/TAUB0/TAUJ0 (`0xFFE20000`/`0xFFE30000`/`0xFFE50000`) & WDTA0 (`0xFFED0000`):** Writable register arrays so init succeeds cleanly (plus optional `QEMUTimer` on `TAUD0` ch 12/14 if `vipImage.bin` waits on EIINT ch 6/7).
- Add `f1l_periph.c` to `qemu/hw/rh850/meson.build` and instantiate in `qemu/hw/rh850/f1l.c`.

- [ ] **Step 4: Rebuild, run probe, inspect any remaining polled registers in `-d unimp`, and check test passes**

Run `ninja -C qemu/build qemu-system-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (`fedea1f0: 0x01`, `fede9f78 != 0x00`, `5624_vw/vipImage.bin` is live in its main loop!).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add include/hw/rh850/f1l_periph.h hw/rh850/f1l_periph.c hw/rh850/f1l.c hw/rh850/meson.build
git -C qemu commit -m "hw/rh850: add minimal F1L PORT/RSCAN0/RIIC0/ADCA0/TAU/WDT peripherals"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: verify 5624 vipImage reaches APP_main loop with OSTM0 ticks"
```

---

### Task 5: Define `VipBridgeMsg` Wire Protocol and Implement RH850 `CSIH3` + `DMAC` Socket Bridge

**Files:**
- Create: `qemu/include/hw/misc/rcd330_vip_bridge.h`
- Create: `qemu/include/hw/rh850/f1l_csih_dmac.h`
- Create: `qemu/hw/rh850/f1l_csih_dmac.c`
- Change: `qemu/hw/rh850/f1l.c`, `qemu/hw/rh850/meson.build`
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `TYPE_RH850_F1L_PORT` (`srq` output IRQ from `P10_15`, `rh850_f1l_port_set_input()` for `P10_14` CS), `AddressSpace *` (RAM access for DMAC ch 0/1).
- Produces:
  - `qemu/include/hw/misc/rcd330_vip_bridge.h`:
    ```c
    #define VIP_BRIDGE_MAGIC        0x56495042u /* "VIPB" */
    #define VIP_BRIDGE_MAX_PAYLOAD  1024u

    enum VipBridgeType {
        VIP_BRIDGE_SPI_REQ   = 1, /* ARM -> RH850: full-duplex CS burst (MOSI bytes) */
        VIP_BRIDGE_SPI_RESP  = 2, /* RH850 -> ARM: full-duplex CS burst (MISO bytes) */
        VIP_BRIDGE_GPIO_SRQ  = 3, /* RH850 -> ARM: payload[0] = P10_15 level (0=active, 1=idle) */
        VIP_BRIDGE_GPIO_REV  = 4, /* RH850 -> ARM: payload[0] = REV level (0=rev, 1=fwd) */
        VIP_BRIDGE_CAN_RX    = 5, /* Host/ARM -> RH850: inject CAN frame into RSCAN0 */
    };

    typedef struct QEMU_PACKED {
        uint32_t magic;   /* LE VIP_BRIDGE_MAGIC */
        uint8_t  type;    /* enum VipBridgeType */
        uint8_t  flags;
        uint16_t len;     /* LE payload length (0..VIP_BRIDGE_MAX_PAYLOAD) */
    } VipBridgeHdr;
    ```
  - `TYPE_RH850_F1L_CSIH_DMAC` mapped at `0xFFD86000` (`CSIH3` CTL, `0x100`), `0xFFD87000` (`CSIH3` TX0H `+0x0C` / RX0H `+0x14`, `0x100`), `0xFFFF8300` (`DMAC` ch regs, `0x200`), and `0xFFFF8B00` (`DTFR` / `DMACTL`, `0x100`), with `chardev` property `"chardev"`.

- [ ] **Step 1: Add failing Python Unix-socket loopback test verifying SRQ assertion and full-duplex SPI IPCL burst exchange with `5624_vw/vipImage.bin`**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
import socket

VIP_BRIDGE_MAGIC = 0x56495042
VIP_BRIDGE_SPI_REQ = 1
VIP_BRIDGE_SPI_RESP = 2
VIP_BRIDGE_GPIO_SRQ = 3


def recv_exact(sock, n):
    buf = bytearray()
    while len(buf) < n:
        chunk = sock.recv(n - len(buf))
        if not chunk:
            raise EOFError("bridge closed")
        buf.extend(chunk)
    return bytes(buf)


def recv_bridge_msg(sock):
    magic, mtype, flags, length = struct.unpack("<IBBH", recv_exact(sock, 8))
    assert magic == VIP_BRIDGE_MAGIC, f"bad magic 0x{magic:08x}"
    payload = recv_exact(sock, length) if length else b""
    return mtype, flags, payload


def send_bridge_msg(sock, mtype, payload=b"", flags=0):
    hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, mtype, flags, len(payload))
    # Deliberately split header across two writes to test partial-read reassembly
    sock.sendall(hdr[:3])
    sock.sendall(hdr[3:] + payload)


class TestRh850BridgeLoopback(unittest.TestCase):
    @unittest.skipUnless(VIP_5624.is_file(), "extracted-fw/5624_vw/vipImage.bin not present")
    def test_csih3_dmac_handles_srq_and_spi_header_burst(self):
        with tempfile.TemporaryDirectory() as td:
            sock_path = os.path.join(td, "vip.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            p = subprocess.Popen([
                str(QEMU_RH850),
                "-M", "rh850-f1l",
                "-display", "none",
                "-serial", "none",
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                "-kernel", str(VIP_5624),
            ], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            try:
                conn, _ = srv.accept()
                conn.settimeout(3.0)
                # Send a 2-byte SPI IPCL header poll (host_len=0) and expect a 2-byte MISO reply
                send_bridge_msg(conn, VIP_BRIDGE_SPI_REQ, b"\x00\x00")
                got_resp = False
                for _ in range(16):
                    mtype, _, payload = recv_bridge_msg(conn)
                    if mtype == VIP_BRIDGE_SPI_RESP:
                        self.assertEqual(len(payload), 2)
                        got_resp = True
                        break
                self.assertTrue(got_resp, "expected VIP_BRIDGE_SPI_RESP from CSIH3+DMAC")
                conn.close()
            finally:
                p.terminate()
                p.wait(timeout=5)
                srv.close()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRh850BridgeLoopback -v`.

**Expected result** — FAIL (`rh850-f1l-csih-dmac` device does not exist yet).

- [ ] **Step 3: Create `rcd330_vip_bridge.h`, `f1l_csih_dmac.h`, and `f1l_csih_dmac.c`, and wire into `f1l.c`**

Key mechanics in `f1l_csih_dmac.c`:
1. **DMAC channel state (`0xFFFF8314` ch 0, `0xFFFF8344` ch 1, stride `0x30`):**
   - Offset `+0x00`: `DSA` (source address)
   - Offset `+0x10`: `DDA` (dest address)
   - Offset `+0x1E` (16-bit): `DTC` (transfer count)
   - Offset `+0x24` (16-bit): `DTCT` (transfer control)
   - Offset `+0x26` (8-bit): `DCEN` (bit 0 = enable; bit 7 = transfer complete)
   - `DTFRn` at `0xFFFF8B00 + 2*n` (`0x802A` = CSIH3 RX, `0x8029` = CSIH3 TX).
2. **CSIH3 byte 0 priming (`0xFFD8700C`):**
   - Latch write to `CSIH3TX0H` (`0xFFD8700C`) as `tx_byte0`, `tx_byte0_valid = true`.
3. **Handling `VIP_BRIDGE_SPI_REQ` (N MOSI bytes):**
   - Assert CS LOW: `rh850_f1l_port_set_input(s->port, 10, 14, false)`.
   - For byte `i = 0..N-1`:
     - **MISO byte `i`**: if `i == 0 && s->tx_byte0_valid`, use `s->tx_byte0` (`tx_byte0_valid = false`); else if DMAC TX ch (`dtfr == 0x8029 && dcen & 1 && dtc > 0`), read 1 byte via `address_space_read(&address_space_memory, ch->dsa++, ...)` and decrement `ch->dtc`; else `0x00`.
     - **MOSI byte `i`**: store in `rx0h`; if DMAC RX ch (`dtfr == 0x802A && dcen & 1 && dtc > 0`), write 1 byte via `address_space_write(&address_space_memory, ch->dda++, ...)` and decrement `ch->dtc`.
   - Deassert CS HIGH: `rh850_f1l_port_set_input(s->port, 10, 14, true)` (which pulses `INTP9` EIINT ch `141` → `0x1cfe4` sets `DAT_ram_fedea518 = 1`!).
   - Send `VIP_BRIDGE_SPI_RESP` with the `N` MISO bytes over `s->chr`.
4. **Stream framing:** Reassemble incoming bytes into a fixed `sizeof(VipBridgeHdr) + VIP_BRIDGE_MAX_PAYLOAD` buffer; validate `magic == VIP_BRIDGE_MAGIC` and `len <= VIP_BRIDGE_MAX_PAYLOAD` (reset stream buffer on invalid header).
5. **SRQ forwarding:** Connect `PORT`'s `P10_15` output IRQ to `f1l_csih_dmac`, which emits `VIP_BRIDGE_GPIO_SRQ` (`payload = { level }`) whenever `P10_15` changes and `qemu_chr_fe_backend_connected(&s->chr)` is true.

- [ ] **Step 4: Rebuild and run loopback test**

Run `ninja -C qemu/build qemu-system-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (socket connects, partial header reassembles, 2-byte SPI burst returns 2-byte MISO response from real `5624_vw/vipImage.bin`).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add include/hw/misc/rcd330_vip_bridge.h include/hw/rh850/f1l_csih_dmac.h hw/rh850/f1l_csih_dmac.c hw/rh850/f1l.c hw/rh850/meson.build
git -C qemu commit -m "hw/rh850: add CSIH3+DMAC SPI slave and VipBridgeMsg socket bridge"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: add RH850 CSIH3+DMAC VipBridgeMsg socket loopback test"
```

---

### Task 6: Add Pass-Through `bridge-chr` Mode to ARM-Side `rcd330_vip.c`

**Files:**
- Change: `qemu/hw/misc/rcd330_vip.c:1-160,2600-2802` (and `vip_ssi_transfer` / `vip_ssi_cs`)
- Test: `tools/tests/test_rh850_vip_boot.py`

**Interfaces:**
- Consumes: `qemu/include/hw/misc/rcd330_vip_bridge.h` (`VipBridgeHdr`, `VIP_BRIDGE_SPI_REQ`/`RESP`, `VIP_BRIDGE_GPIO_SRQ`/`REV`).
- Produces: qdev property `DEFINE_PROP_CHR("bridge-chr", Rcd330VipState, bridge_chr)` on `TYPE_RCD330_VIP`.
  - When `bridge_chr` has no backend configured: 100% existing HLE behavior.
  - When `bridge_chr` has a backend configured:
    - During a CS-low SPI burst from i.MX6 eCSPI2, buffer MOSI bytes in `bridge_tx_buf` and return pre-fetched MISO bytes (or perform synchronous request/reply on CS/transaction boundary — note: Linux `libHAL.so` does 3 separate `spidev` ioctls per IPCL frame: 2-byte HDR, N-byte DATA, 2-byte ACK; each CS-low transaction in QEMU's `imx_spi` transfers N bytes inside a single `cs=0 .. transfer*N .. cs=1` window, or byte-by-byte with `cs=0`). Wait carefully on `imx_spi` CS timing: in `rcd330_vip.c`, `vip_ssi_transfer()` is called inside `imx_spi` per byte! Check `vip_ssi_transfer` lines in `rcd330_vip.c`: Linux transfers a fixed-length SPI buffer (2 bytes for HDR, `max(host_len, vip_len)` for DATA, 2 bytes for ACK) per `SPI_IOC_MESSAGE`. Send the phase-sized burst as one `VIP_BRIDGE_SPI_REQ` and synchronously wait (with a bounded 200 ms timeout via `qemu_chr_fe_read_all`) for `VIP_BRIDGE_SPI_RESP` so full-duplex MISO bytes are returned on the exact same `vip_ssi_transfer()` calls without hanging ARM if the peer dies!
    - Forward `VIP_BRIDGE_GPIO_SRQ` directly to `qemu_set_irq(s->srq_irq, level)` and `VIP_BRIDGE_GPIO_REV` to `qemu_set_irq(s->rev_gpio_irq, level)`.

- [ ] **Step 1: Add failing test verifying ARM `rcd330-vip` exposes `bridge-chr` property and cleanly handles disconnect**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
class TestArmVipBridgeProperty(unittest.TestCase):
    def test_arm_rcd330_vip_exposes_bridge_chr_property(self):
        out = subprocess.check_output(
            [str(QEMU_ARM), "-device", "rcd330-vip,help"], text=True
        )
        self.assertIn("bridge-chr=<str>", out)
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestArmVipBridgeProperty -v`.

**Expected result** — FAIL (`bridge-chr=<str>` not listed).

- [ ] **Step 3: Implement `bridge-chr` pass-through mode in `qemu/hw/misc/rcd330_vip.c`**

In `qemu/hw/misc/rcd330_vip.c`:
1. `#include "hw/misc/rcd330_vip_bridge.h"`
2. Add fields to `Rcd330VipState`:
   ```c
   CharFrontend bridge_chr;
   bool bridge_enabled;
   uint8_t bridge_rx_accum[sizeof(VipBridgeHdr) + VIP_BRIDGE_MAX_PAYLOAD];
   size_t bridge_rx_len;
   uint8_t bridge_miso[VIP_BRIDGE_MAX_PAYLOAD];
   uint16_t bridge_miso_len;
   uint16_t bridge_miso_pos;
   ```
3. In `vip_realize`: set `s->bridge_enabled = qemu_chr_fe_backend_connected(&s->bridge_chr);` and register async `bridge_chr` handlers (`vip_bridge_can_receive`, `vip_bridge_receive`, `vip_bridge_event`) for `VIP_BRIDGE_GPIO_SRQ` and `VIP_BRIDGE_GPIO_REV`.
4. Add `vip_bridge_exchange(Rcd330VipState *s, const uint8_t *mosi, uint8_t *miso, uint16_t len)`:
   - Sends `VIP_BRIDGE_SPI_REQ` + `mosi[0..len-1]`.
   - Polls `bridge_chr` (draining any interleaved `GPIO_SRQ`/`GPIO_REV` messages) up to 200 ms until `VIP_BRIDGE_SPI_RESP` arrives; on disconnect or timeout, fills `miso` with `0x00` and returns cleanly without blocking ARM.
5. In `vip_ssi_transfer`: when `s->bridge_enabled`, collect each IPCL phase's bytes (2-byte HDR → exchange 2 bytes to learn `max(host_len, vip_len)` → DATA phase → exchange `data_len` bytes → 2-byte ACK → exchange 2 bytes). When `!s->bridge_enabled`, fall straight through to existing HLE code unchanged.
6. Add `DEFINE_PROP_CHR("bridge-chr", Rcd330VipState, bridge_chr),` to `vip_properties[]`.

- [ ] **Step 4: Rebuild both QEMU targets and run tests**

Run `ninja -C qemu/build qemu-system-arm qemu-system-rh850 && python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS (plus existing HLE tests stay green).

- [ ] **Step 5: Commit the changes**

```bash
git -C qemu add hw/misc/rcd330_vip.c
git -C qemu commit -m "hw/misc/rcd330_vip: add bridge-chr pass-through mode for RH850 co-simulation"
git add tools/tests/test_rh850_vip_boot.py
git commit -m "tests: verify ARM rcd330-vip exposes bridge-chr property"
```

---

### Task 7: Wire `--vip-image` Co-Simulation into `tools/run_rcd330.sh` + Dual-QEMU End-to-End Test

**Files:**
- Change: `tools/run_rcd330.sh:1-155,248-356`
- Change: `tools/tests/test_rh850_vip_boot.py`
- Change: `AGENTS.md` (document `--vip-image` workflow once merged)

**Interfaces:**
- Consumes: `qemu/build/qemu-system-arm` (`rcd330-vip.bridge-chr`), `qemu/build/qemu-system-rh850` (`-M rh850-f1l`, `rh850-f1l-csih-dmac.chardev`).
- Produces: CLI flags on `tools/run_rcd330.sh`:
  - `--vip-image <path>`: launches `qemu-system-rh850 -M rh850-f1l -kernel <path>` bridged over a per-run Unix socket `<tmp>/vip_bridge.sock` to `qemu-system-arm -M rcd330` (`-chardev socket,id=vipbr,path=...,server=on,wait=off -global rcd330-vip.bridge-chr=vipbr`).
  - `--vip-dflash <path>`: optional 32 KiB DataFlash backing file passed via `-M rh850-f1l,dflash-file=<path>`.
  - `--vip-gdb <port>`: optional GDB server port on `qemu-system-rh850` (`-gdb tcp::PORT -S`).

- [ ] **Step 1: Add failing `--dry-run` launcher test and optional dual-QEMU integration test (`RCD330_QEMU_TESTS=1`)**

Append to `tools/tests/test_rh850_vip_boot.py`:

```python
class TestRunRcd330VipCoSim(unittest.TestCase):
    def test_run_rcd330_dry_run_with_vip_image_emits_both_qemu_cmds(self):
        fw = ROOT / "original-fw" / "std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if not fw.is_file() or not VIP_5624.is_file():
            self.skipTest("local firmware tarball or vipImage.bin not present")
        out = subprocess.check_output([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--dry-run", "--headless",
            "--vip-image", str(VIP_5624),
            "--vip-gdb", "1234",
        ], text=True)
        self.assertIn("qemu-system-rh850", out)
        self.assertIn("rh850-f1l", out)
        self.assertIn("rcd330-vip.bridge-chr=vipbr", out)
        self.assertIn("tcp::1234", out)

    @unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "slow QEMU test")
    def test_dual_qemu_boot_exchanges_ipcl_with_stock_5624_vip(self):
        if not VIP_5624.is_file():
            self.skipTest("extracted-fw/5624_vw/vipImage.bin not present")
        p = subprocess.Popen([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--headless",
            "--vip-image", str(VIP_5624),
        ], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        buf = []
        deadline = time.time() + 25.0
        try:
            while time.time() < deadline:
                line = p.stdout.readline()
                if not line:
                    break
                buf.append(line)
                if "vgw" in line and ("IPCL" in line or "VRM" in line or "PWR" in line):
                    break
        finally:
            p.terminate()
            p.wait(timeout=5)
        joined = "".join(buf)
        self.assertIn("Linux version", joined, "ARM Linux failed to boot in co-sim mode")
```

- [ ] **Step 2: Run dry-run test to check it fails**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py::TestRunRcd330VipCoSim::test_run_rcd330_dry_run_with_vip_image_emits_both_qemu_cmds -v`.

**Expected result** — FAIL (`Unknown option: --vip-image`).

- [ ] **Step 3: Add `--vip-image`, `--vip-dflash`, and `--vip-gdb` support to `tools/run_rcd330.sh`**

In `tools/run_rcd330.sh`:
1. Parse `--vip-image`, `--vip-dflash`, and `--vip-gdb` options alongside existing CLI flags.
2. When `VIP_IMAGE` is set:
   - Validate `[[ -f "$VIP_IMAGE" ]]` and make sure `qemu/build/qemu-system-rh850` is built.
   - Create `VIP_BRIDGE_SOCK="${TMPDIR:-/tmp}/rcd330_vip_bridge_$$.sock"` (cleaned up in `cleanup()` trap alongside `VIP_QEMU_PID`).
   - Add `-chardev "socket,id=vipbr,path=${VIP_BRIDGE_SOCK},server=on,wait=off" -global rcd330-vip.bridge-chr=vipbr` to `QEMU_CMD`.
   - Build `VIP_QEMU_CMD=("$QEMU_RH850_BIN" -M "rh850-f1l${VIP_DFLASH:+,dflash-file=$VIP_DFLASH}" -display none -serial none -chardev "socket,id=vipbr,path=${VIP_BRIDGE_SOCK},reconnect-ms=100" -global rh850-f1l-csih-dmac.chardev=vipbr -kernel "$VIP_IMAGE")`, appending `-gdb "tcp::${VIP_GDB}" -S` if `VIP_GDB` is set.
   - In `--dry-run`, print both `QEMU_CMD` and `VIP_QEMU_CMD`.
   - In headless/GUI launch, start `QEMU_CMD` (creates listening socket) and `VIP_QEMU_CMD`, and tear down both cleanly on exit.

- [ ] **Step 4: Run all automated tests (fast suite + optional `RCD330_QEMU_TESTS=1`)**

Run `python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`.
Run (if local firmware staged): `RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_rh850_vip_boot.py -v`

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/run_rcd330.sh tools/tests/test_rh850_vip_boot.py
git commit -m "tools: add --vip-image dual-QEMU RH850 co-simulation to run_rcd330.sh"
```
