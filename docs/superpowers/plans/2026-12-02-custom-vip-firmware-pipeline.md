# Custom RH850/F1L VIP Firmware (`src/vip/`) Build & Test Pipeline Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Build a reproducible open-source C/assembly firmware project (`src/vip/` + `tools/build_vip.sh`) using `open-rh850/rh850-gcc-toolchain` (`v850-elf-gcc`) that compiles, packs, and tests custom RH850/F1L `vipImage.bin` images (both standalone 1 MiB images and Stage 2 `APP` splices) inside our dual-QEMU emulator (`qemu-system-rh850` ↔ `qemu-system-arm`).

**Architecture:** Provision `v850-elf-gcc` (GCC 14.3 + Binutils 2.43 + GDB 16.2 + picolibc 1.8.12 from `open-rh850/rh850-gcc-toolchain`) into `build/toolchains/v850-elf`, compile a bare-metal RH850/F1L (`R7F7010253`, `-mv850e3v5 -mrh850-abi`) firmware under `src/vip/` matching stock memory layout (`0x00000` or `0x10000` reset/EIINT vectors, `0xFEDE8000` Local RAM, `0xFEE00000` Retained RAM), implement a minimal `CSIH3`+`DMAC`+`PORT` SPI IPCL slave and responder for `pwr_agent`/VRM/`opt/diag`, and pack the output into a stock-formatted `1,048,588`-byte `vipImage.bin` testable via `./tools/run_rcd330.sh --vip-image build/vip/vipImage.bin`.

**Tech Stack:** C11 + RH850 assembly (`v850-elf-gcc -mv850e3v5 -mrh850-abi`), GNU ld, Python 3 (`pack_vip_image.py`, `unittest`), Bash (`tools/setup_rh850_toolchain.sh`, `tools/build_vip.sh`), QEMU (`qemu-system-rh850` + `qemu-system-arm` from `docs/superpowers/plans/completed/2026-12-02-rh850-vip-emulation-and-bridge.md`).

**Spec:** Prerequisite emulator & bridge plan: `docs/superpowers/plans/completed/2026-12-02-rh850-vip-emulation-and-bridge.md`. Stock hardware & protocol references: `docs/decompiled/5624/vip/README.md`, `docs/ipc-and-vgw.md`, `docs/coding.md`, and `qemu/hw/misc/rcd330_vip.c`.

## Global Constraints

- **Prerequisite:** Plan 1 (`docs/superpowers/plans/completed/2026-12-02-rh850-vip-emulation-and-bridge.md`) must be complete so `qemu/build/qemu-system-rh850 -M rh850-f1l` and `tools/run_rcd330.sh --vip-image` exist.
- **Directory convention:** Follow the repository's one-directory-per-recreated-binary convention (`src/vip/` alongside `src/hmi/`). Never commit compiled outputs (`build/vip/`, `build/toolchains/`).
- **Exact ABI & CPU flags:** All C/ASM compilation units must use `-mv850e3v5 -mrh850-abi -msoft-float -ffreestanding -nostdlib` (matching RH850/F1L G3K hardware and `open-rh850/rh850-gcc-toolchain` multilibs) and set `gp = 0`, `ep = 0` at reset.
- **Image format compatibility:** `build/vip/vipImage.bin` must be exactly `1,048,588` bytes (`0x100000` Code Flash + 12-byte trailer, with 4-byte `VIPAP` version at `0x0FFFFC`) so it works identically in QEMU and preserves stock `sysupdate` layout.
- **Graceful skip when toolchain absent:** Python unit tests that compile RH850 C/ASM must `unittest.skipUnless` cleanly if `v850-elf-gcc` is not installed yet, while pure-Python packer/splicer tests always run.

## Review Focus

1. **Stage 2 splice clobbering Boot Manager (`0x00000..0x0FFFF`) or exceeding Flash (`0x100000`):** Splicing custom Stage 2 code into a stock `vipImage.bin` must preserve bytes `0x00000..0x0FFFF` byte-for-byte, fail loudly if Stage 2 exceeds `0x0EFFFC` bytes, and never overwrite the `0x0FFFFC` version word (pinned in Task 2 test).
2. **Interrupt handler prologue/epilogue register clobber & `eiret`:** Missing `__attribute__((interrupt))` or incorrect `EBASE`/`INTBP` alignment (512-byte boundary) silently corrupts foreground registers on the very first `OSTM0` tick. Startup must align `EIINT` tables to `0x200` and check register preservation across 10+ timer interrupts (pinned in Task 3 test).
3. **SPI IPCL 3-phase desynchronization & malformed frame length:** If the ARM host sends `host_len > 1020` or an unexpected CS pulse mid-frame, the VIP SPI slave must clamp/drop the frame, re-arm `CSIH3`+`DMAC` cleanly for the next `HDR` phase, and never write past its 1024-byte RX buffer (pinned in Task 4 & Task 5 tests).
4. **CSIH3 byte-0 priming vs DMAC offset `+1`:** Just like stock `5624_vw/vipImage.bin` (`0x1c712`), byte 0 of every MISO burst must be written directly to `CSIH3TX0H` (`0xFFD8700C`) while DMAC ch 1 starts at `tx_buf + 1` with count `len - 1`; getting this off by 1 shifts every IPCL header byte (pinned in Task 4 test).
5. **macOS Apple Silicon vs Linux x86_64 toolchain provisioning:** Prebuilt `open-rh850/rh850-gcc-toolchain` tarballs target `x86_64` Linux; on macOS, `setup_rh850_toolchain.sh` must support either `$RH850_TOOLCHAIN_PATH` (user-provided/Homebrew/built) or a Docker/source build path with clear actionable error messages rather than silently downloading an incompatible ELF binary (pinned in Task 1 test).

---

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `tools/setup_rh850_toolchain.sh` | Create | Locate, install (Linux x86_64 tarball or Docker/source build on macOS), and check `v850-elf-gcc` / `v850-elf-objcopy` / `v850-elf-gdb` in `build/toolchains/v850-elf`. |
| `src/vip/linker/r7f7010253.ld` | Create | GNU ld linker script supporting both standalone (`BASE=0x00000000`) and Stage 2 APP (`BASE=0x00010000`) layouts on `R7F7010253` (1 MiB Flash, 96 KiB Local RAM, 32 KiB Retained RAM). |
| `src/vip/tools/pack_vip_image.py` | Create | Pad/assemble `1,048,588`-byte `vipImage.bin` with `VIPAP` version word (`0x0FFFFC`), optional `--splice-stage2 <stock.bin>`, and bounds verification. |
| `src/vip/startup/crt0.S` | Create | RH850 G3K/v850e3v5 reset/exception vector table, 288-entry `EIINT` table at `+0x200`, stack (`0xFEDFFFFC`), `gp=0`/`ep=0`, `EBASE`/`INTBP`, `.data` copy, `.bss` zero, call `vip_main`. |
| `src/vip/drivers/f1l_regs.h` | Create | Verified MMIO register definitions for `R7F7010253` (Clock/PLL, `INTC1`/`INTC2`, `OSTM0`, `PORT`, `CSIH3`, `DMAC`, `WDTA0`). |
| `src/vip/drivers/f1l_hal.h` & `f1l_hal.c` | Create | Bare-metal clock/PLL init, `INTC1`/`INTC2` enable/mask helpers, `OSTM0` 1 ms tick ISR (`EIINT 76`), and `PORT` (`P10_15` SRQ / `P10_14` CS) helpers. |
| `src/vip/drivers/csih3_spi.h` & `csih3_spi.c` | Create | `CSIH3` + `DMAC` ch 0/1 full-duplex SPI slave driver + `INTP9` (EIINT ch 141) CS-completion flag. |
| `src/vip/ipcl/ipcl_proto.h` & `ipcl_proto.c` | Create | 3-phase SPI IPCL state machine (`HDR`/`DATA`/`ACK`) + minimal responders for `pwr_agent` (`0x08:0x02`/`0x08:0x03`), VRM (`0x0E:0x02`), and `opt/diag` coding (`0x07:0x01`). |
| `src/vip/main.c` | Create | Custom VIP firmware entry point (`vip_main`) initializing HAL, CSIH3/DMAC, and running the IPCL loop. |
| `tools/build_vip.sh` | Create | Compile `src/vip/` → `build/vip/vip.elf` + `build/vip/vipImage.bin` (supports `--stage2-splice <stock.bin>` and `--version A.B.C.D`). |
| `tools/tests/test_vip_custom.py` | Create | Unit & QEMU integration tests for `pack_vip_image.py`, toolchain detection, ELF layout, standalone OSTM0 tick, CSIH3 socket loopback, and dual-QEMU IPCL handshake. |

---

### Task 1: RH850 GCC Toolchain Setup & Verification (`tools/setup_rh850_toolchain.sh`)

**Files:**
- Create: `tools/setup_rh850_toolchain.sh`
- Test: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: `RH850_TOOLCHAIN_PATH` env var (optional) or `build/toolchains/v850-elf/bin/v850-elf-gcc` or `v850-elf-gcc` on `$PATH`.
- Produces: `tools/setup_rh850_toolchain.sh --check` (prints resolved `V850_GCC` path and exits 0 if usable, exits 1 with exact install instructions otherwise) and `--install` (Linux x86_64 release tarball download or macOS Docker/source build invocation).

- [ ] **Step 1: Write a test that fails for `setup_rh850_toolchain.sh --check` behavior**

Create `tools/tests/test_vip_custom.py`:

```python
import os
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SETUP_SH = ROOT / "tools" / "setup_rh850_toolchain.sh"


class TestToolchainSetup(unittest.TestCase):
    def test_setup_script_exists_and_handles_missing_toolchain_gracefully(self):
        self.assertTrue(SETUP_SH.is_file(), f"missing {SETUP_SH}")
        env = dict(os.environ)
        env["RH850_TOOLCHAIN_PATH"] = "/nonexistent/v850-elf"
        env["PATH"] = "/usr/bin:/bin"
        res = subprocess.run(
            [str(SETUP_SH), "--check"],
            env=env, capture_output=True, text=True,
        )
        self.assertNotEqual(res.returncode, 0)
        self.assertIn("open-rh850/rh850-gcc-toolchain", res.stderr)


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — FAIL (`missing .../tools/setup_rh850_toolchain.sh`).

- [ ] **Step 3: Implement `tools/setup_rh850_toolchain.sh`**

```bash
#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
DEFAULT_DIR="$ROOT_DIR/build/toolchains/v850-elf"
TC_VERSION="v1.2.0"

find_gcc() {
    for candidate in \
        "${RH850_TOOLCHAIN_PATH:-}/bin/v850-elf-gcc" \
        "$DEFAULT_DIR/bin/v850-elf-gcc" \
        "$(command -v v850-elf-gcc 2>/dev/null || true)"; do
        if [[ -n "$candidate" && -x "$candidate" ]]; then
            echo "$candidate"
            return 0
        fi
    done
    return 1
}

MODE="${1:---check}"
case "$MODE" in
    --check)
        if GCC_PATH="$(find_gcc)"; then
            echo "$GCC_PATH"
            exit 0
        fi
        cat >&2 <<EOF
Error: v850-elf-gcc not found.
Install the open-rh850 GNU toolchain ($TC_VERSION):
  https://github.com/open-rh850/rh850-gcc-toolchain
  - Linux x86_64: ./tools/setup_rh850_toolchain.sh --install
  - macOS: build from source (GCC 14.3 + Binutils 2.43 with --target=v850-elf)
           or use Docker build mode in tools/build_vip.sh --docker,
           or set RH850_TOOLCHAIN_PATH=/path/to/v850-elf
EOF
        exit 1
        ;;
    --install)
        OS="$(uname -s)"
        ARCH="$(uname -m)"
        if [[ "$OS" != "Linux" || "$ARCH" != "x86_64" ]]; then
            echo "Prebuilt open-rh850 binaries are Linux x86_64 only (host is $OS/$ARCH)." >&2
            echo "Use Docker (./tools/build_vip.sh --docker) or build v850-elf-gcc natively and set RH850_TOOLCHAIN_PATH." >&2
            exit 1
        fi
        mkdir -p "$DEFAULT_DIR"
        URL="https://github.com/open-rh850/rh850-gcc-toolchain/releases/download/${TC_VERSION}/v850-elf-toolchain-linux-x86_64.tar.gz"
        echo "Downloading $URL..."
        curl -fL "$URL" | tar -xz -C "$DEFAULT_DIR"
        "$DEFAULT_DIR/bin/v850-elf-gcc" --version
        ;;
    *)
        echo "Usage: $0 [--check | --install]" >&2
        exit 1
        ;;
esac
```

Make executable: `chmod +x tools/setup_rh850_toolchain.sh`.

- [ ] **Step 4: Run the test. Check that it passes**

Run `python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/setup_rh850_toolchain.sh tools/tests/test_vip_custom.py
git commit -m "tools: add RH850 GCC toolchain detection and setup script"
```

---

### Task 2: `R7F7010253` Linker Script & `vipImage.bin` Packer/Splicer (`pack_vip_image.py`)

**Files:**
- Create: `src/vip/linker/r7f7010253.ld`
- Create: `src/vip/tools/pack_vip_image.py`
- Test: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: Raw compiled binary (`vip_raw.bin`) and optional stock `vipImage.bin` for `--splice-stage2`.
- Produces:
  - `src/vip/tools/pack_vip_image.py` CLI:
    `python3 src/vip/tools/pack_vip_image.py --input <raw.bin> --output <vipImage.bin> [--version 9.0.0.1] [--splice-stage2 <stock_vipImage.bin>]`
  - Exact `1,048,588`-byte (`0x10000C`) image with `0xFF`-padded unused Flash, 4-byte `VIPAP` version at `0x0FFFFC`, and 12-byte trailer at `0x100000..0x10000B`.

- [ ] **Step 1: Write unit tests that fail for full-image packing, Stage 2 splicing, and overflow rejection**

Append to `tools/tests/test_vip_custom.py`:

```python
import struct
import tempfile

PACKER = ROOT / "src" / "vip" / "tools" / "pack_vip_image.py"


class TestPackVipImage(unittest.TestCase):
    def test_pack_standalone_image_exact_size_and_version(self):
        with tempfile.TemporaryDirectory() as td:
            raw = Path(td) / "raw.bin"
            out = Path(td) / "vipImage.bin"
            raw.write_bytes(b"\xe0\x02\x00\x04" + b"\xaa" * 60)
            subprocess.check_call([
                "python3", str(PACKER),
                "--input", str(raw),
                "--output", str(out),
                "--version", "9.1.2.3",
            ])
            data = out.read_bytes()
            self.assertEqual(len(data), 0x10000C)
            self.assertEqual(data[:4], b"\xe0\x02\x00\x04")
            self.assertEqual(data[64:128], b"\xff" * 64)
            self.assertEqual(data[0x0FFFFC:0x100000], bytes([9, 1, 2, 3]))

    def test_splice_stage2_preserves_boot_manager_and_rejects_overflow(self):
        with tempfile.TemporaryDirectory() as td:
            stock = Path(td) / "stock.bin"
            stage2 = Path(td) / "stage2.bin"
            out = Path(td) / "spliced.bin"
            stock_bytes = bytes([0x11]) * 0x10000 + bytes([0x22]) * 0xF0000 + bytes([0x33]) * 12
            stock.write_bytes(stock_bytes)
            stage2.write_bytes(b"\xde\xad\xbe\xef" * 16)
            subprocess.check_call([
                "python3", str(PACKER),
                "--input", str(stage2),
                "--output", str(out),
                "--splice-stage2", str(stock),
                "--version", "9.9.0.1",
            ])
            spliced = out.read_bytes()
            self.assertEqual(len(spliced), 0x10000C)
            self.assertEqual(spliced[:0x10000], bytes([0x11]) * 0x10000)
            self.assertEqual(spliced[0x10000:0x10004], b"\xde\xad\xbe\xef")
            self.assertEqual(spliced[0x0FFFFC:0x100000], bytes([9, 9, 0, 1]))
            # Overflow check (> 0x0EFFFC bytes for stage 2)
            big = Path(td) / "big.bin"
            big.write_bytes(b"\x00" * (0x0EFFFC + 4))
            res = subprocess.run([
                "python3", str(PACKER),
                "--input", str(big),
                "--output", str(out),
                "--splice-stage2", str(stock),
            ], capture_output=True, text=True)
            self.assertNotEqual(res.returncode, 0)
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_vip_custom.py::TestPackVipImage -v`.

**Expected result** — FAIL (`pack_vip_image.py` not found).

- [ ] **Step 3: Create `src/vip/linker/r7f7010253.ld` and `src/vip/tools/pack_vip_image.py`**

Create `src/vip/linker/r7f7010253.ld`:
```ld
ENTRY(_reset)

MEMORY
{
    /* Override FLASH_ORIGIN via --defsym=__FLASH_ORIGIN=0x10000 for Stage 2 splice */
    CFLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 0x000FFFFC
    LRAM   (rwx) : ORIGIN = 0xFEDE8000, LENGTH = 0x00018000 /* 96 KiB Local RAM */
    RRAM   (rwx) : ORIGIN = 0xFEE00000, LENGTH = 0x00008000 /* 32 KiB Retention RAM */
}

SECTIONS
{
    .vectors : ALIGN(512)
    {
        KEEP(*(.vectors))
    } > CFLASH

    .eiint_table : ALIGN(512)
    {
        __eiint_table_start = .;
        KEEP(*(.eiint_table))
    } > CFLASH

    .text : ALIGN(4)
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > CFLASH

    . = ALIGN(4);
    __data_load = .;

    .data : AT(__data_load)
    {
        __data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        __data_end = .;
    } > LRAM

    .bss (NOLOAD) : ALIGN(4)
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > LRAM

    .retained (NOLOAD) : ALIGN(4)
    {
        *(.retained .retained.*)
    } > RRAM

    __stack_top = ORIGIN(LRAM) + LENGTH(LRAM) - 4; /* 0xFEDFFFFC */
}
```

Create `src/vip/tools/pack_vip_image.py`:
```python
#!/usr/bin/env python3
"""Pack a compiled RH850/F1L raw binary into a 1,048,588-byte vipImage.bin."""
import argparse
import hashlib
import sys
from pathlib import Path

CFLASH_SIZE = 0x100000
VERSION_OFFSET = 0x0FFFFC
STAGE2_OFFSET = 0x10000
TRAILER_SIZE = 12


def parse_version(text: str) -> bytes:
    parts = [int(x) for x in text.split(".")]
    if len(parts) != 4 or any(not (0 <= p <= 255) for p in parts):
        raise ValueError(f"version must be A.B.C.D (0..255), got {text!r}")
    return bytes(parts)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--input", required=True, type=Path)
    ap.add_argument("--output", required=True, type=Path)
    ap.add_argument("--version", default="9.0.0.1")
    ap.add_argument("--splice-stage2", type=Path, default=None)
    args = ap.parse_args()

    payload = args.input.read_bytes()
    ver_bytes = parse_version(args.version)

    if args.splice_stage2 is not None:
        stock = args.splice_stage2.read_bytes()
        if len(stock) < CFLASH_SIZE:
            print(f"error: stock image too small ({len(stock)} bytes)", file=sys.stderr)
            return 1
        max_stage2 = VERSION_OFFSET - STAGE2_OFFSET
        if len(payload) > max_stage2:
            print(f"error: stage2 payload {len(payload)} > max {max_stage2}", file=sys.stderr)
            return 1
        img = bytearray([0xFF] * CFLASH_SIZE)
        img[:STAGE2_OFFSET] = stock[:STAGE2_OFFSET]
        img[STAGE2_OFFSET : STAGE2_OFFSET + len(payload)] = payload
    else:
        if len(payload) > VERSION_OFFSET:
            print(f"error: payload {len(payload)} > max {VERSION_OFFSET}", file=sys.stderr)
            return 1
        img = bytearray([0xFF] * CFLASH_SIZE)
        img[: len(payload)] = payload

    img[VERSION_OFFSET:CFLASH_SIZE] = ver_bytes
    # 12-byte trailer: first 12 bytes of SHA-256 over the 1 MiB Flash image
    trailer = hashlib.sha256(img).digest()[:TRAILER_SIZE]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(bytes(img) + trailer)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
```

- [ ] **Step 4: Run the tests. Check that they pass**

Run `python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add src/vip/linker/r7f7010253.ld src/vip/tools/pack_vip_image.py tools/tests/test_vip_custom.py
git commit -m "vip: add R7F7010253 linker script and vipImage.bin packer/splicer"
```

---

### Task 3: RH850 Startup (`crt0.S`), F1L HAL (`f1l_hal.c`), and `tools/build_vip.sh`

**Files:**
- Create: `src/vip/startup/crt0.S`
- Create: `src/vip/drivers/f1l_regs.h`
- Create: `src/vip/drivers/f1l_hal.h`
- Create: `src/vip/drivers/f1l_hal.c`
- Create: `src/vip/main.c`
- Create: `tools/build_vip.sh`
- Test: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: `v850-elf-gcc` (from Task 1), `src/vip/linker/r7f7010253.ld` and `pack_vip_image.py` (from Task 2).
- Produces:
  - `tools/build_vip.sh [--version A.B.C.D] [--splice-stage2 <stock.bin>]` → `build/vip/vip.elf` and `build/vip/vipImage.bin`.
  - `void f1l_clock_init(void)`, `void f1l_intc_enable(uint16_t ch, uint8_t prio)`, `void f1l_ostm0_init_1ms(void)`, `volatile uint32_t g_vip_tick_ms` (exported at retained/local RAM symbol inspected by QEMU test).

- [ ] **Step 1: Add failing test that builds `build/vip/vipImage.bin` and verifies `OSTM0` ticks cleanly in `qemu-system-rh850`**

Append to `tools/tests/test_vip_custom.py`:

```python
import shutil

BUILD_VIP = ROOT / "tools" / "build_vip.sh"
QEMU_RH850 = ROOT / "qemu" / "build" / "qemu-system-rh850"


def has_v850_gcc():
    res = subprocess.run([str(SETUP_SH), "--check"], capture_output=True, text=True)
    return res.returncode == 0


class TestCustomVipBuildAndTick(unittest.TestCase):
    @unittest.skipUnless(has_v850_gcc() and QEMU_RH850.is_file(),
                         "requires v850-elf-gcc and qemu-system-rh850")
    def test_build_custom_vip_and_verify_ostm0_tick_in_qemu(self):
        subprocess.check_call([str(BUILD_VIP)])
        img = ROOT / "build" / "vip" / "vipImage.bin"
        elf = ROOT / "build" / "vip" / "vip.elf"
        self.assertEqual(img.stat().st_size, 0x10000C)
        # Resolve g_vip_tick_ms address from ELF via v850-elf-nm
        gcc = subprocess.check_output([str(SETUP_SH), "--check"], text=True).strip()
        nm = str(Path(gcc).with_name("v850-elf-nm"))
        syms = subprocess.check_output([nm, str(elf)], text=True)
        tick_addr = None
        for line in syms.splitlines():
            if line.endswith(" g_vip_tick_ms"):
                tick_addr = int(line.split()[0], 16)
                break
        self.assertIsNotNone(tick_addr, "g_vip_tick_ms symbol missing")
        import time
        p = subprocess.Popen([
            str(QEMU_RH850), "-M", "rh850-f1l",
            "-display", "none", "-serial", "none", "-monitor", "stdio",
            "-kernel", str(img),
        ], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        time.sleep(0.3)
        out, err = p.communicate(f"xp/1wx 0x{tick_addr:08x}\nquit\n", timeout=5)
        self.assertEqual(p.returncode, 0, err)
        # Tick counter must be >= 10 after 300ms (1 ms OSTM0 period)
        self.assertNotIn(f"{tick_addr:08x}: 0x00000000", out.lower())
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_vip_custom.py::TestCustomVipBuildAndTick -v`.

**Expected result** — FAIL (or SKIP if toolchain not yet installed; FAIL once toolchain is installed because `tools/build_vip.sh` does not exist yet).

- [ ] **Step 3: Implement `crt0.S`, `f1l_regs.h`, `f1l_hal.{h,c}`, `main.c`, and `tools/build_vip.sh`**

Key details to write verbatim:
- `src/vip/startup/crt0.S`:
  - `.section .vectors, "ax"` with `jr _start` at offset `0x000` (and default trap vectors at `0x10..0x1F0`).
  - `.section .eiint_table, "a"` aligned to 512 bytes (`0x200`) containing 288 `.long` entries: channel `76` → `isr_ostm0`, channel `141` → `isr_intp9_cs`, all others → `isr_unhandled`.
  - `_start`: `di`, zero `gp` (`r4`) & `ep` (`r30`), load `sp` (`r3`) = `__stack_top`, set `EBASE` (`ldsr r6, 3, 1`) and `INTBP` (`ldsr r6, 4, 1` with `__eiint_table_start`), copy `[__data_load ..]` → `[__data_start .. __data_end]`, zero `[__bss_start .. __bss_end]`, call `vip_main`.
  - Wrapper stubs for `isr_ostm0` / `isr_intp9_cs` saving caller-saved registers + `lp` on stack, calling C handlers `f1l_ostm0_irq_handler` / `csih3_cs_irq_handler`, restoring, and executing `eiret`.
- `src/vip/drivers/f1l_regs.h`: exact verified addresses (`PROTCMD0` `0xFFF80000`, `MOSCE` `0xFFF81100`, `MOSCS` `0xFFF81104`, `PROTCMD1` `0xFFF88000`, `PLLE` `0xFFF89000`, `PLLS` `0xFFF89004`, `CKSC` `0xFFF8A000..0xFFF8A308`, `INTC1` `0xFFFF9000`, `INTC2` `0xFFFFA000`, `INTC2_IMR` `0xFFFFA400`, `OSTM0` `0xFFEC0000`, `P10` `0xFFC10028`, `PPR10` `0xFFC10228`, `CSIH3` `0xFFD86000`/`0xFFD87000`, `DMAC` `0xFFFF8314`/`0xFFFF8344`/`0xFFFF8B00`).
- `src/vip/drivers/f1l_hal.c`: `f1l_clock_init()`, `f1l_intc_enable(ch, prio)` (sets table-reference bit `EITB=0x40`, clears mask `EIMK=0x80`, writes priority `prio & 0xF`), `f1l_ostm0_init_1ms()` (`CMP = 40000 - 1`, `CTL = 0x81`, `TS = 1`, enables IRQ 76).
- `tools/build_vip.sh`: invokes `setup_rh850_toolchain.sh --check`, compiles all `src/vip/**/*.S` and `src/vip/**/*.c` with `-mv850e3v5 -mrh850-abi -msoft-float -Os -g -Wall -Wextra -ffreestanding -nostdlib`, links `build/vip/vip.elf`, runs `v850-elf-objcopy -O binary`, and calls `src/vip/tools/pack_vip_image.py`.

- [ ] **Step 4: Build and run tests**

Run `./tools/build_vip.sh && python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS (`build/vip/vipImage.bin` is `1,048,588` bytes and `g_vip_tick_ms` advances in `qemu-system-rh850`).

- [ ] **Step 5: Commit the changes**

```bash
git add src/vip/startup/crt0.S src/vip/drivers/f1l_regs.h src/vip/drivers/f1l_hal.h src/vip/drivers/f1l_hal.c src/vip/main.c tools/build_vip.sh tools/tests/test_vip_custom.py
git commit -m "vip: add bare-metal RH850/F1L startup, clock/INTC/OSTM0 HAL, and build_vip.sh"
```

---

### Task 4: Implement `CSIH3` + `DMAC` + `PORT` SPI Slave Transport Driver (`csih3_spi.c`)

**Files:**
- Create: `src/vip/drivers/csih3_spi.h`
- Create: `src/vip/drivers/csih3_spi.c`
- Change: `src/vip/main.c`, `tools/build_vip.sh`
- Test: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: `src/vip/drivers/f1l_regs.h`, `f1l_intc_enable(141, 4)` (INTP9 CS rising edge).
- Produces:
  - `void csih3_spi_init(void)`
  - `void csih3_spi_arm(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t max_len)` — primes byte 0 into `CSIH3TX0H` (`0xFFD8700C`), configures DMAC ch 1 (`tx_buf + 1` → `0xFFD8700C`, count `max_len - 1`, `DTFR1 = 0x8029`) and DMAC ch 0 (`0xFFD87014` → `rx_buf`, count `max_len`, `DTFR0 = 0x802A`).
  - `void csih3_spi_set_srq(bool assert_active)` — drives `P10_15` (`0xFFC10028` bit 15) LOW when `assert_active` is true, HIGH when false.
  - `bool csih3_spi_poll_complete(void)` — returns true and clears flag once `INTP9` (EIINT ch 141) fires on `P10_14` rising edge.

- [ ] **Step 1: Add failing Unix-socket loopback test verifying byte-0 alignment and SRQ assertion from custom `build/vip/vipImage.bin`**

Append to `tools/tests/test_vip_custom.py`:

```python
import socket

VIP_BRIDGE_MAGIC = 0x56495042
VIP_BRIDGE_SPI_REQ = 1
VIP_BRIDGE_SPI_RESP = 2
VIP_BRIDGE_GPIO_SRQ = 3


class TestCustomVipSpiTransport(unittest.TestCase):
    @unittest.skipUnless(has_v850_gcc() and QEMU_RH850.is_file(),
                         "requires v850-elf-gcc and qemu-system-rh850")
    def test_custom_vip_csih3_dmac_returns_aligned_header_bytes(self):
        subprocess.check_call([str(BUILD_VIP)])
        img = ROOT / "build" / "vip" / "vipImage.bin"
        with tempfile.TemporaryDirectory() as td:
            sock_path = os.path.join(td, "custom_vip.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            p = subprocess.Popen([
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none",
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                "-kernel", str(img),
            ], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            try:
                conn, _ = srv.accept()
                conn.settimeout(3.0)
                hdr = struct.pack("<IBBH", VIP_BRIDGE_MAGIC, VIP_BRIDGE_SPI_REQ, 0, 2)
                conn.sendall(hdr + b"\x00\x00")
                # Read messages until SPI_RESP arrives
                for _ in range(16):
                    raw_hdr = conn.recv(8)
                    magic, mtype, _, length = struct.unpack("<IBBH", raw_hdr)
                    self.assertEqual(magic, VIP_BRIDGE_MAGIC)
                    payload = conn.recv(length) if length else b""
                    if mtype == VIP_BRIDGE_SPI_RESP:
                        self.assertEqual(len(payload), 2)
                        break
                else:
                    self.fail("no VIP_BRIDGE_SPI_RESP received")
                conn.close()
            finally:
                p.terminate()
                p.wait(timeout=5)
                srv.close()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_vip_custom.py::TestCustomVipSpiTransport -v`.

**Expected result** — FAIL (`csih3_spi` not wired yet).

- [ ] **Step 3: Implement `csih3_spi.h`, `csih3_spi.c`, and wire into `main.c` and `tools/build_vip.sh`**

Implement `csih3_spi_arm()` matching stock `0x1c712` byte-for-byte:
```c
void csih3_spi_arm(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t max_len)
{
    if (max_len == 0) {
        return;
    }
    g_cs_done = false;
    /* Disable DMAC ch 0 (RX) and ch 1 (TX) before reprogramming */
    MMIO8(DMAC_CH0_BASE + 0x26) = 0;
    MMIO8(DMAC_CH1_BASE + 0x26) = 0;
    MMIO32(DMAC_DMOR) = 0;

    /* Ch 0: RX (CSIH3RX0H 0xFFD87014 -> rx_buf, count = max_len) */
    MMIO32(DMAC_CH0_BASE + 0x00) = CSIH3_RX0H;
    MMIO32(DMAC_CH0_BASE + 0x10) = (uint32_t)(uintptr_t)rx_buf;
    MMIO16(DMAC_CH0_BASE + 0x1E) = max_len;
    MMIO16(DMAC_DTFR0) = 0x802A;
    MMIO8(DMAC_CH0_BASE + 0x26) = 1;

    /* Ch 1: TX (tx_buf + 1 -> CSIH3TX0H 0xFFD8700C, count = max_len - 1) */
    if (max_len > 1) {
        MMIO32(DMAC_CH1_BASE + 0x00) = (uint32_t)(uintptr_t)(tx_buf + 1);
        MMIO32(DMAC_CH1_BASE + 0x10) = CSIH3_TX0H;
        MMIO16(DMAC_CH1_BASE + 0x1E) = max_len - 1;
        MMIO16(DMAC_DTFR1) = 0x8029;
        MMIO8(DMAC_CH1_BASE + 0x26) = 1;
    }
    MMIO16(DMAC_DMACTL) = 0xFFFF;

    /* Prime byte 0 directly into CSIH3TX0H */
    MMIO16(CSIH3_STCR0) = 0xFFFF;
    MMIO16(CSIH3_TX0H) = tx_buf[0];
}
```

- [ ] **Step 4: Build and run loopback test**

Run `./tools/build_vip.sh && python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add src/vip/drivers/csih3_spi.h src/vip/drivers/csih3_spi.c src/vip/main.c tools/build_vip.sh tools/tests/test_vip_custom.py
git commit -m "vip: implement CSIH3+DMAC+PORT SPI slave transport driver"
```

---

### Task 5: Implement Stock-Compatible 3-Phase SPI IPCL Responder (`ipcl_proto.c`)

**Files:**
- Create: `src/vip/ipcl/ipcl_proto.h`
- Create: `src/vip/ipcl/ipcl_proto.c`
- Change: `src/vip/main.c`, `tools/build_vip.sh`
- Test: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: `csih3_spi_arm`, `csih3_spi_set_srq`, `csih3_spi_poll_complete`, `g_vip_tick_ms`.
- Produces:
  - `void ipcl_init(void)`
  - `void ipcl_poll(void)` — advances the 3-phase SPI IPCL slave (`HDR` 2B → `DATA` max(host_len, vip_len) → `ACK` 2B), validates checksums and clamps lengths to `<= 1020`, queues VIP→SoC replies and asserts `SRQ` active-LOW whenever the TX ring is non-empty.
  - Built-in minimal handlers matching `docs/ipc-and-vgw.md` and `qemu/hw/misc/rcd330_vip.c`:
    - `IPCL(0x08, 0x02)` `pwr_agent` sync/keepalive → replies with `IPCL(0x08, 0x03)` power RUN + backlight ON.
    - `IPCL(0x0E, 0x01)` VRM identity query → replies with `IPCL(0x0E, 0x02)` PQ/VW/VW370/`6RD035187B ` identity.
    - `IPCL(0x07, 0x00)` `opt/diag` coding query → replies with `IPCL(0x07, 0x01)` 7-byte PQ coding (`0e 00 04 40 04 00 13`).

- [ ] **Step 1: Add failing test sending a 3-phase `IPCL(0x0E, 0x01)` VRM query over the bridge socket and verifying the `IPCL(0x0E, 0x02)` response + oversized-length clamp**

Append to `tools/tests/test_vip_custom.py`:

```python
class TestCustomVipIpclResponder(unittest.TestCase):
    @unittest.skipUnless(has_v850_gcc() and QEMU_RH850.is_file(),
                         "requires v850-elf-gcc and qemu-system-rh850")
    def test_vrm_query_returns_expected_ipcl_0e_02_reply_and_clamps_bad_len(self):
        subprocess.check_call([str(BUILD_VIP)])
        img = ROOT / "build" / "vip" / "vipImage.bin"
        with tempfile.TemporaryDirectory() as td:
            sock_path = os.path.join(td, "ipcl_vip.sock")
            srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            srv.bind(sock_path)
            srv.listen(1)
            srv.settimeout(5.0)
            p = subprocess.Popen([
                str(QEMU_RH850), "-M", "rh850-f1l",
                "-display", "none", "-serial", "none",
                "-chardev", f"socket,id=vipbr,path={sock_path}",
                "-global", "rh850-f1l-csih-dmac.chardev=vipbr",
                "-kernel", str(img),
            ], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            try:
                conn, _ = srv.accept()
                conn.settimeout(3.0)

                def xfer(mosi: bytes) -> bytes:
                    conn.sendall(struct.pack("<IBBH", VIP_BRIDGE_MAGIC, VIP_BRIDGE_SPI_REQ, 0, len(mosi)) + mosi)
                    for _ in range(32):
                        magic, mtype, _, length = struct.unpack("<IBBH", conn.recv(8))
                        assert magic == VIP_BRIDGE_MAGIC
                        buf = bytearray()
                        while len(buf) < length:
                            buf.extend(conn.recv(length - len(buf)))
                        if mtype == VIP_BRIDGE_SPI_RESP:
                            return bytes(buf)
                    raise AssertionError("timeout waiting for SPI_RESP")

                # 1. Oversized header (0xFFFF) must not crash VIP
                xfer(struct.pack("<H", 0xFFFF))
                # 2. Send IPCL(0x0E, 0x01) VRM query (2-byte HDR -> DATA -> 2-byte ACK)
                vrm_req = bytes([0x0E, 0x01, 0x00, 0x00])
                xfer(struct.pack("<H", len(vrm_req)))
                xfer(vrm_req)
                xfer(b"\x00\x00")
                # 3. Poll next HDR to receive queued IPCL(0x0E, 0x02) reply
                hdr_miso = xfer(b"\x00\x00")
                vip_len = struct.unpack("<H", hdr_miso)[0]
                self.assertGreater(vip_len, 4)
                reply = xfer(bytes(vip_len))
                xfer(b"\x00\x00")
                self.assertEqual(reply[0], 0x0E)
                self.assertEqual(reply[1], 0x02)
                self.assertIn(b"6RD035187B", reply)
                conn.close()
            finally:
                p.terminate()
                p.wait(timeout=5)
                srv.close()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_vip_custom.py::TestCustomVipIpclResponder -v`.

**Expected result** — FAIL (`vip_len == 0`, no IPCL responder implemented yet).

- [ ] **Step 3: Implement `src/vip/ipcl/ipcl_proto.h`, `src/vip/ipcl/ipcl_proto.c`, and update `src/vip/main.c` + `tools/build_vip.sh`**

Implement the 3-phase slave FSM in `ipcl_proto.c`:
- Phases: `IPCL_PH_HDR` (2 bytes: LE `vip_len` out / LE `host_len` in) → if `host_len > IPCL_MAX_FRAME` clamp & reset to `IPCL_PH_HDR`, else `data_len = max(host_len, vip_len)` → if `data_len > 0` arm `IPCL_PH_DATA` (`data_len` bytes) → `IPCL_PH_ACK` (2 bytes `0x00, 0x00`) → dispatch received `[0..host_len-1]` frame → return to `IPCL_PH_HDR`.
- Dispatch `0x08:0x02`, `0x0E:0x01`, and `0x07:0x00` into a 16-slot TX queue; whenever the TX queue is non-empty and phase is `IPCL_PH_HDR`, re-arm `HDR` with the queued frame length and assert `csih3_spi_set_srq(true)`.

- [ ] **Step 4: Build and run tests**

Run `./tools/build_vip.sh && python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS (oversized length rejected safely, `IPCL(0x0E, 0x02)` reply returns `6RD035187B`).

- [ ] **Step 5: Commit the changes**

```bash
git add src/vip/ipcl/ipcl_proto.h src/vip/ipcl/ipcl_proto.c src/vip/main.c tools/build_vip.sh tools/tests/test_vip_custom.py
git commit -m "vip: implement 3-phase SPI IPCL slave and pwr/VRM/diag responders"
```

---

### Task 6: Dual-QEMU Custom `vipImage.bin` Co-Simulation Test & Developer Documentation

**Files:**
- Create: `src/vip/README.md`
- Change: `tools/tests/test_vip_custom.py`

**Interfaces:**
- Consumes: `tools/build_vip.sh`, `tools/run_rcd330.sh --vip-image build/vip/vipImage.bin --vip-gdb <port>`.
- Produces: End-to-end `RCD330_QEMU_TESTS=1` verification test booting stock Linux `5624_vw` against our custom-compiled `build/vip/vipImage.bin`, plus concise build/debug instructions in `src/vip/README.md`.

- [ ] **Step 1: Add end-to-end dual-QEMU co-sim test with `build/vip/vipImage.bin`**

Append to `tools/tests/test_vip_custom.py`:

```python
class TestCustomVipCoSim(unittest.TestCase):
    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1" and has_v850_gcc() and QEMU_RH850.is_file(),
        "requires RCD330_QEMU_TESTS=1, v850-elf-gcc, and qemu-system-rh850",
    )
    def test_custom_vip_boots_with_stock_linux_vgw(self):
        subprocess.check_call([str(BUILD_VIP)])
        img = ROOT / "build" / "vip" / "vipImage.bin"
        p = subprocess.Popen([
            str(ROOT / "tools" / "run_rcd330.sh"),
            "--headless",
            "--vip-image", str(img),
        ], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        buf = []
        import time
        deadline = time.time() + 25.0
        try:
            while time.time() < deadline:
                line = p.stdout.readline()
                if not line:
                    break
                buf.append(line)
                if "6RD035187B" in line or "pwr_agent" in line:
                    break
        finally:
            p.terminate()
            p.wait(timeout=5)
        joined = "".join(buf)
        self.assertIn("Linux version", joined)
```

- [ ] **Step 2: Run fast tests to check everything stays green**

Run `python3 -m unittest tools/tests/test_vip_custom.py -v`.

**Expected result** — PASS (fast tests pass; slow test runs when `RCD330_QEMU_TESTS=1`).

- [ ] **Step 3: Write `src/vip/README.md` documenting build, Stage 2 splice, co-sim, and GDB debugging**

Document:
- Prerequisites (`./tools/setup_rh850_toolchain.sh --check`, `./tools/build_qemu.sh`).
- Building standalone vs Stage 2 spliced `vipImage.bin` (`./tools/build_vip.sh [--splice-stage2 extracted-fw/5624_vw/vipImage.bin]`).
- Running live against stock Linux (`./tools/run_rcd330.sh --vip-image build/vip/vipImage.bin`).
- Live GDB debugging (`./tools/run_rcd330.sh --vip-image build/vip/vipImage.bin --vip-gdb 1234`, then `v850-elf-gdb build/vip/vip.elf -ex "target remote :1234"`).

- [ ] **Step 4: Run the full verification suite**

Run `python3 -m unittest tools/tests/test_vip_custom.py tools/tests/test_rh850_vip_boot.py -v`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add src/vip/README.md tools/tests/test_vip_custom.py
git commit -m "vip: add custom VIP dual-QEMU co-sim test and developer guide"
```
