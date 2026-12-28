[← Decompiled Firmware Archive](../README.md) · [5624 Baseline Archive](../5624/README.md) · [5532 Diff Archive](../diff-5624vs5532/README.md) · [Full Behavioral Diff Report](../../diff-5624-vs-5614.md)

# Decompiled Diff Archive: `5624_vw` vs. `5614` (`CarPlayCallSoundFixed` / `5.7.9.2` PQ Hybrid)

This index documents the **`10` differing core binaries** of `std_plus_pss-6.5inch_5614_VW_PQ_ROW_CarPlayCallSoundFixed.tar` (`extracted-fw/5614_vw/`) relative to the `32` core binaries tracked in [`docs/decompiled/5624/`](../5624/README.md).

**All `10` differing core binaries have 100% byte-identical executable code to already-decompiled archives — `0` new `.c` function dumps are required:**
- **`20` core binaries** are **100% byte-identical** to `5624_vw`:
  - The `17` unchanged core binaries (`opt/lib/libHAL.so.1.0.0`, `opt/lib/libOSAL.so.1.0.0`, `opt/hal_init`, `opt/vmf`, `opt/lib/libvmf_client.so`, `opt/lib/libvmf_trace.so`, `opt/pss`, `opt/camera`, `opt/diag_eol`, `opt/screenshot`, `opt/exlap`, `opt/connect_mgr`, `opt/carplayd`, `opt/iap2d`, `opt/mfid`, `opt/lib/libCarPlayPlatformSystem.so`, `opt/lib/mirrorlink/libmlc_iface.so`),
  - **`opt/diag`** (`70,328` B — PQ variant, 100% byte-identical to `5624_vw` & `5606_skoda`), and
  - **`opt/carplay_App`** (`116,508` B) + **`opt/lib/libCarPlayAudio.so`** (`20,160` B) — both **transplanted verbatim from `5624_vw`** (retaining `5624_vw`'s `2019-10-26 04:56:32 UTC` mtime, which is the `"CarPlayCallSoundFixed"` patch).
- **`2` CLI tools** (`opt/tools/vmf_send`, `opt/tools/vmf_rcv`) are **absent** (same as `5532`, `780`, and `8599`).
- **`8` differing core binaries** are **100% byte-identical** (exact SHA-256 match) to [`docs/decompiled/diff-5624vs5532/`](../diff-5624vs5532/README.md) (`5.7.9.2` `SOP2_GP`, May 15, 2017).
- **`2` differing core binaries** have unique SHA-256 hashes but **100% byte-identical executable code** to existing archives:
  - **`opt/hmi`** (`9,828,268` B, SHA-256 `994035d8d2c5...`): `.init`, `.text` (`0x3ba8c8` B), `.fini`, and `.ARM.exidx` (`0x11930` B) are **100% byte-identical** to [`diff-5624vs5532/hmi/`](../diff-5624vs5532/hmi/README.md). The only differences (`16,266` B in `.rodata` + `18` B in `.data`) are because `5614` ships the **unmodified stock Visteon `5.7.9.2` `opt/hmi`** (original `Apache License 2.0`, original QWERTY `.data` table, original `Português (BR)`/`Español (MEX)`/`Русский`/Chinese slots) without `5532`'s `rcd330plus.com` German translation, QWERTZ swap, or watermark patches.
  - **`vipImage.bin`** (`1,048,588` B, SHA-256 `458170d15e45...`): **`0x000000..0x0fffdf` (`1,048,544` bytes — 100% of bootloader, application code, and runtime data) is 100% byte-identical** to [`5624/vip/`](../5624/vip/README.md). Only `6` metadata/trailer bytes differ (`0x0fffe0`: `0x11 → 0x12`; `0x0fffff`: `0x01 → 0x02` bumping `5.5.6.1 → 5.5.6.2`; and `4` updated checksum bytes in the 12-byte trailer at `0x100004..0x10000b`).

---

## Deduplicated Differing Core Binary Inventory (`10` of `32` Core Binaries)

| # | Binary (`5614`) | Size (B) | SHA-256 (prefix) | Code Equivalence & Shared Decompilation Archive |
|---:|---|---:|---|---|
| 1 | `opt/hmi` | 9,828,268 | `994035d8d2c5` | 100% identical `.text`/`.ARM.exidx` to [diff-5624vs5532/hmi/README.md](../diff-5624vs5532/hmi/README.md) (unpatched stock `5.7.9.2` `.rodata`/`.data`) |
| 2 | `vipImage.bin` (RH850 PQ VIP) | 1,048,588 | `458170d15e45` | 100% identical code & data (`0x0..0xfffdf`) to [5624/vip/README.md](../5624/vip/README.md) (`5.5.6.1 → 5.5.6.2`, 6 footer/trailer bytes only) |
| 3 | `opt/vgw` | 23,594 | `9497f656266d` | 100% byte-identical to [diff-5624vs5532/vgw/README.md](../diff-5624vs5532/vgw/README.md) |
| 4 | `opt/pwr_agent` | 49,296 | `0cba03908ec6` | 100% byte-identical to [diff-5624vs5532/services/pwr_agent/README.md](../diff-5624vs5532/services/pwr_agent/README.md) |
| 5 | `opt/audio_proc` | 168,628 | `cad975df7195` | 100% byte-identical to [diff-5624vs5532/services/audio_proc/README.md](../diff-5624vs5532/services/audio_proc/README.md) |
| 6 | `opt/media` | 384,008 | `89370760e778` | 100% byte-identical to [diff-5624vs5532/services/media/README.md](../diff-5624vs5532/services/media/README.md) |
| 7 | `opt/bt` | 677,216 | `2cb6a685a0c8` | 100% byte-identical to [diff-5624vs5532/services/bt/README.md](../diff-5624vs5532/services/bt/README.md) |
| 8 | `opt/sysupdate` | 724,208 | `d2251f927d88` | 100% byte-identical to [diff-5624vs5532/services/sysupdate/README.md](../diff-5624vs5532/services/sysupdate/README.md) *(not renamed/disabled in `5614`)* |
| 9 | `opt/AndroidAuto/bin/AAP_Application` | 152,576 | `2f828b3bdb6b` | 100% byte-identical to [diff-5624vs5532/services/AAP_Application/README.md](../diff-5624vs5532/services/AAP_Application/README.md) |
| 10 | `opt/carlife_daemon` | 285,928 | `77ed5fc5ed1c` | 100% byte-identical to [diff-5624vs5532/services/carlife_daemon/README.md](../diff-5624vs5532/services/carlife_daemon/README.md) |
