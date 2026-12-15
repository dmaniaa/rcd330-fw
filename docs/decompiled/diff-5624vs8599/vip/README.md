[← 8.5.9.9 Diff Index](../README.md) · [5624 Baseline](../../5624/vip/README.md) · [5606 Baseline](../../diff-5624vs5606/vip/README.md)

# Decompiled RH850 MQB VIP Firmware (`8.5.9.9` CR222 / `vipImage.bin`)

This archive contains the complete output from Ghidra 12.2 in headless mode. The input was the Renesas RH850/F1x (`V850:LE:32:v850e3v5`) MQB Vehicle Interface Processor firmware from `extracted-fw/8599_cr222/vipImage.bin` (`1,049,344` bytes = `0x100300`, SHA-256 `9b01034106684ffab660ee2e31717f926a4d23ee893f7ca9349aa98fdcbee33e`, `VIPAP_VER=8.5.9.9`, `VIPBL_VER=2.0.6.0`, `BAP_VER=V2.26.321.143`).

- **Exported**: `3,897` functions (`3,897` decompiled, `0` failed; `BM=155`, `FL=124`, `APP=3,618`) in [functions/](functions), indexed in [functions_index.json](functions_index.json) and [strings.json](strings.json).
- **Reproducible command**:
  ```sh
  ./tools/ghidra/vip_headless.sh vip8599 -import extracted-fw/8599_cr222/vipImage.bin -overwrite \
    -loader BinaryLoader -loader-baseAddr 0 -processor V850:LE:32:v850e3v5 -scriptPath tools/ghidra \
    -preScript VipSetup.java copyTable=0x40688 bmEnd=0x20000 flBase=0x20000 flEnd=0x40000 \
      appBase=0x40000 appEnd=0xd3000 bmMain=0 appMain=0 rodataStart=0xa2b00 rodataEnd=0xcd920 \
    -postScript VipExport.java out=docs/decompiled/diff-5624vs8599/vip
  ```
- **Full comparison**: [diff-5624-vs-8599.md](../../../diff-5624-vs-8599.md#5-rh850-mqb-vip-firmware-vipimagebin-deep-dive)
- **Official Visteon Renesas MQB VIP linker map (`SW5515` `7.4.8.2`)**: [vip-architecture-and-memory-maps.md](../../../r340-analysis/vip-architecture-and-memory-maps.md) · [vip_symbols_mqb.tsv](../../../r340-analysis/catalogs/vip_symbols_mqb.tsv) (`8,737` symbols, `CC-RH V1.01.00`)

---

## 1. Secure-Boot Flash & RAM Layout (vs. `5624_vw` PQ VIP)

Unlike the unsigned PQ VIP image in `5624_vw` / `5606_skoda` (`0x0 / 0x8000 / 0x10000`, `1,048,588` B with 12-byte trailer), the MQB `CR222` `8.5.9.9` VIP image uses a **signed 3-stage layout (`1,049,344` B = `1 MiB + 768 B` RSA-2048 trailer)**:

| Range | Region | Version Bytes | Notes |
|---|---|---|---|
| `0x00000..0x1FFFF` (128 KiB) | Stage 0 Boot Manager (`BM`) | `02 00 06 00` (`2.0.6.0`) `@0x1FFFC` | Reset [`0x55cc`](functions/0x55cc.c), EIINT `@0x200`, RSA-2048/SHA-256 (`crypto\rsa.c`, `0x86aa`, `0x48b4`, `0x7d56`, `0x83ac`), embedded 256-byte Visteon HAB RSA modulus `@0xB860` |
| `0x20000..0x3FFFF` (128 KiB) | Stage 1 Flash Loader (`FL`) | `02 00 06 00` (`2.0.6.0`) `@0x3FFFC` | Reset [`0x24b62`](functions/0x24b62.c), EIINT `@0x20200`, mirrors RSA-2048/SHA-256 stack (`0x27c40`, `0x27942`) & same RSA modulus `@0x2B854` |
| `0x40000..0xFFFFF` (768 KiB) | Stage 2 MQB Application (`APP`) | `08 05 09 09` (`8.5.9.9`) `@0xFFFFC` | Reset [`0x83748`](functions/0x83748.c), EIINT `@0x40200`, code `0x406a0..0xa2bff`, `.rodata` `0xa2c00..0xc2b87`, `.data` ROM `0xc2b88..0xcd918` → RAM `0xFEDE8000` (`44,433` B vs. `5624` `7,826` B), FDL/cal `0xcd920..0xd2fff` |
| `0x100000..0x1000FF` (256 B) | RSA-2048 Signature #0 | — | Cryptographically verified PKCS#1 v1.5 SHA-256 signature over `0x00000..0x1FFFF` (`BM`) using the U-Boot HAB public key (`d68e73ec...`) |
| `0x100100..0x1001FF` (256 B) | RSA-2048 Signature #1 | — | Cryptographically verified PKCS#1 v1.5 SHA-256 signature over `0x20000..0x3FFFF` (`FL`) |
| `0x100200..0x1002FF` (256 B) | RSA-2048 Signature #2 | — | Cryptographically verified PKCS#1 v1.5 SHA-256 signature over `0x40000..0xFFFFF` (`APP`) |

---

## 2. Key Architectural & Behavioral Differences vs. `5624_vw` PQ VIP

1. **On-MCU RSA-2048/SHA-256 Secure Boot (`BM` & `FL`)**:
   - Both Stage 0 `BM` ([`0x48b4`](functions/0x48b4.c) → [`0x7d56`](functions/0x7d56.c) → [`0x83ac`](functions/0x83ac.c)) and Stage 1 `FL` (`0x27942`) embed a full software big-integer RSA-2048 + SHA-256 (`crypto\rsa.c`, `crypto\sysevent.c`) verifier with the **exact same 256-byte RSA-2048 public modulus (`d68e73ec...`, `e=65537`)** found in HAB U-Boot (`u-boot.bin+0x2458`) and used by `opt/sysupdate` for `.sig` verification.
   - `0x48b4` accumulates the `0x300`-byte (`768` B) signature trailer and verifies Stage 1/0 (`DAT_ram_fedf26fc & 1`) and Stage 2 APP (`DAT_ram_fedf26fc & 2`) before booting or committing a flash update.
2. **Full MQB UDS Diagnostics (`J794` / `EV_MUGlb4CGen25TPWR`) & 25-Byte Long Coding**:
   - Diagnostic banner switches from `5624` PQ's `"TP:351 DEH:130 SDS:201 KWP:300"` to MQB **UDS** (`"TP:"`, `"DEH:"`, `"SDS:"`, `"UDS:"`, ODX ASAM ID `001001EV_MUGlb4CGen25TPWR`, ECU `J794`, Visteon supplier code `4EV`).
   - UDS `0x2E WriteDataByIdentifier` ([`0x53d2c`](functions/0x53d2c.c) → [`0x53f1e`](functions/0x53f1e.c), table `@0xa43b4`) expands from **`9` DIDs (`5624` PQ)** to **`32` DIDs**, led by **`DID 0x0600` (`len = 25` B, [`0x577d4`](functions/0x577d4.c))**, which validates that the 25-byte MQB coding block is not all-`0xFF` (`sum != 0x18e7`) and commits it via `0x55ac6(3, 6, 0, 5, 0, 0x19, buf)`.
3. **Expanded MQB BAP (`V2.26.321.143`) & Park/OPS/RVC State Machine (`+1,068` APP Functions)**:
   - Version reporter [`0x52cda`](functions/0x52cda.c) returns `VIPBL` read from `0x1fffc..0x1ffff` (`2.0.6.0`), hardcoded `VIPAP = 8.5.9.9`, and `"V2.26.321.143"` (copied as 12 bytes → `"V2.26.321.14"`, matching RCD 780's `update_info.ini`).
   - Adds MQB gateway/parking/visibility state machines (`Gateway_71`, `Gateway_72`, `RflReceived,PopupOpen`, `HdReceived,PopupOpenRVC`, `HdReceived,PopupOpenOPS`, `SpeedReceived,PopupOpen`, `FSGVisOn`, `ReqParkPopup`, `setDisplaySyncCall`, `0x884de`..`0x9aef8`) and `.data` grows `5.7×` (`7,826 → 44,433` B).
4. **Retains `5624`'s AM/Tuner `0x26b` 5-Attempt Retry Handler**:
   - [`0x4a72e`](functions/0x4a72e.c) and [`0x4a8b2`](functions/0x4a8b2.c) implement the same `param_2 == 0x26b` 5-attempt retry state machine present in `5624_vw` (`0x40f9a`/`0x41160`) and absent from older `5606_skoda`.
