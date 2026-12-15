[← 5532 Diff Index](../README.md) · [5624 PQ VIP Baseline](../../5624/vip/README.md) · [8.5.9.9 Signed MQB VIP](../../diff-5624vs8599/vip/README.md)

# Decompiled RH850 Unsigned MQB VIP Firmware (`5532` / `vipImage.bin`)

This archive contains the complete output from Ghidra 12.2 in headless mode. The input was the Renesas RH850/F1x (`V850:LE:32:v850e3v5`) **unsigned MQB** Vehicle Interface Processor firmware from `extracted-fw/5532_280b/vipImage.bin` (`1,048,588` bytes, SHA-256 `0662b8de4f56b1215a367ae526d3ab55b408068f0b00eb551e2786c8e2b71ee9`, trailer version bytes `05 05 06 02` = `5.5.6.2` @ `0xffffc`, `stdplus.ini` `VIPAP_VER=5.7.9.2` / `VIPBL_VER=2.0.4`, `BAP_VER=V2.25.321.123`).

- **Exported**: `3,796` functions (`3,796` decompiled, `0` failed; `BM=169`, `FL=105`, `APP=3,522`) in [functions/](functions), indexed in [functions_index.json](functions_index.json) and [strings.json](strings.json).
- **Reproducible command**:
  ```sh
  ./tools/ghidra/vip_headless.sh vip5532 -import extracted-fw/5532_280b/vipImage.bin -overwrite \
    -loader BinaryLoader -loader-baseAddr 0 -processor V850:LE:32:v850e3v5 -scriptPath tools/ghidra \
    -preScript VipSetup.java copyTable=0x10688 bmEnd=0x8000 flBase=0x8000 flEnd=0x10000 \
      appBase=0x10000 appEnd=0xa0000 bmMain=0x3096 appMain=0 rodataStart=0x70b00 rodataEnd=0x9b2c0 \
    -postScript VipExport.java out=docs/decompiled/diff-5624vs5532/vip
  ```
- **Full comparison**: [diff-5624-vs-5532.md](../../../diff-5624-vs-5532.md#4-rh850-unsigned-mqb-vip-firmware-vipimagebin)
- **Official Visteon Renesas MQB VIP linker map (`SW5515` `7.4.8.2`)**: [vip-architecture-and-memory-maps.md](../../../r340-analysis/vip-architecture-and-memory-maps.md) · [vip_symbols_mqb.tsv](../../../r340-analysis/catalogs/vip_symbols_mqb.tsv) (`8,737` symbols, `CC-RH V1.01.00`)

## Architectural & Behavioral Summary (Bridging `5624` PQ and `8.5.9.9` Signed MQB)

- **Stage 0 BM (`0x00000..0x07FFF`, `169` funcs) & Stage 1 FL (`0x08000..0x0FFFF`, `105` funcs)**: **100% byte-identical to `5624_vw` and `5606_skoda`** — unsigned `VIPBL 2.0.4` with no RSA-2048 verifier (`0x0..0xffff`).
- **Stage 2 MQB Application (`0x10000..0x9FFFF`, `3,522` funcs)**:
  - Copy table `@0x10688` copies `ROM 0x90614..0x9b2b8 → RAM 0xfede8000` (`44,196` B `.data` vs. `5624` PQ `7,826` B and `8.5.9.9` MQB `44,433` B).
  - Version reporter [`0x22ce6`](functions/0x22ce6.c) reads `VIPBL` from `0x7ffc..0x7fff`, hardcodes **`VIPAP = 5.5.6.2`** (`5, 5, 6, 2`; RCD 780's runtime `[VIP]` also reports `VIPAP_VER=5.5.6.2`, but with `BAP_VER=V2.25.337.12` — the PQ `337` sibling build, not this MQB `321` image), and copies `"V2.25.321.123"` (12 bytes → `"V2.25.321.12"`).
  - Implements the same **`32` UDS `0x2E` WriteDIDs** (`@0x723c4`, led by 25-byte MQB coding `DID 0x0600` @ [`0x277d8`](functions/0x277d8.c)), `EV_MUGlb4CGen25TPWR` / `J794` UDS identity, MQB Park/OPS/RVC BAP state machines (`0x58200`..`0x695fc`), and `0x26b` 5-attempt AM/tuner retry (`0x1a6a6`/`0x1a86c`) seen in `8.5.9.9` MQB VIP (with `96` fewer APP functions than `8.5.9.9`; the `8.5.9.9`-only code includes CarIf `LSG 0x2D` External SoundSystem Amplifier (9 props), 2 extra `LSG 0x1A` RTA props (`0x1FA`/`0x1FC`), and `IPCL 0x0C:0x01` cases `0xB8`/`0xB9`/`0xBA` for RTA and Climate temperatures — see [docs/cluster-integration.md](../../../cluster-integration.md) §4.2).
