[← Decompiled Firmware Archive](../README.md) · [5624 Baseline Archive](../5624/README.md) · [RCD 780 Diff Archive](../diff-5624vs780/README.md) · [Full Behavioral Diff Report](../../diff-5624-vs-8599.md)

# Decompiled Diff Archive: `5624_vw` vs. `8.5.9.9` CR222 (`5GD035280C` / `5712`)

This Ghidra 12.2 archive contains the complete decompilation of the **newly differing core binaries** of the official RSA-2048-signed Visteon VW MQB `CR222` GP update `std_plus_pss-6.5inch_190410-8.5.9.9_VW_MQB_CR222_sig.tar` (`AP_VER=8.5.9.9`, `CUSTM_MQB=5712`, `VIPAP_VER=8.5.9.9`, `VIPBL_VER=2.0.6.0`) — **`13,501` newly archived `.c` function files** across `2` unique differing core binaries (`opt/hmi` + RH850 `vipImage.bin`), with the remaining `11` differing core binaries deduplicated against [`docs/decompiled/diff-5624vs780/`](../diff-5624vs780/README.md) (100% byte-identical).

Of the `32` core binaries tracked in [`docs/decompiled/5624/`](../5624/README.md):
- **`17` core binaries** (`opt/vgw`, `opt/lib/libHAL.so.1.0.0`, `opt/lib/libOSAL.so.1.0.0`, `opt/hal_init`, `opt/vmf`, `opt/lib/libvmf_client.so`, `opt/lib/libvmf_trace.so`, `opt/pwr_agent`, `opt/camera`, `opt/diag`, `opt/screenshot`, `opt/connect_mgr`, `opt/carplayd`, `opt/iap2d`, `opt/mfid`, `opt/lib/libCarPlayAudio.so`, `opt/lib/libCarPlayPlatformSystem.so`) are **100% byte-identical** to `5624_vw`.
- **`2` CLI tools** (`opt/tools/vmf_send`, `opt/tools/vmf_rcv`) are **absent** (same as RCD 780).
- **`11` differing core binaries** are **100% byte-identical** to [`docs/decompiled/diff-5624vs780/`](../diff-5624vs780/README.md) (`8.5.9.7` CR222) and are deduplicated below without duplicating `functions/*.c`.
- **`2` core binaries** (`opt/hmi` and `vipImage.bin`) are **unique to `8.5.9.9`** and fully decompiled here.

> **Public repository note:** Raw Ghidra pseudocode (`functions/*.c`) and raw export logs (`decompile-index.json`, `decompile-journal.jsonl`) are intentionally excluded from the public GitHub mirror (`github-main`). All per-binary `README.md` summaries and [docs/diff-5624-vs-8599.md](../../diff-5624-vs-8599.md) are included.

---

## Newly Decompiled Core Binaries (`2` Unique to `8.5.9.9`)

| # | Binary (`8.5.9.9` CR222) | Size (B) | Overview | Functions | Written / Total / External (Failed) |
|---:|---|---:|---|---|---:|
| 1 | `opt/hmi` | 9,874,300 | [hmi/README.md](hmi/README.md) | [hmi/functions/](hmi/functions) | 9,604 / 10,089 / 484 (1: `_INIT_3` @ `0x11658`) |
| 2 | `vipImage.bin` (RH850 MQB VIP) | 1,049,344 | [vip/README.md](vip/README.md) | [vip/functions/](vip/functions) | 3,897 / 3,897 / 0 (0) |
| **Total** | **2 Unique Core Binaries** | **10,923,644** | — | `docs/decompiled/diff-5624vs8599/` | **13,501 / 13,986 / 484 (1)** |

---

## Deduplicated Differing Core Binaries (`11` Byte-Identical to `diff-5624vs780/`)

Every binary below has an identical SHA-256 hash to [`docs/decompiled/diff-5624vs780/`](../diff-5624vs780/README.md) (`8.5.9.7` CR222). See the linked summaries and function archives there rather than duplicating `.c` dumps:

| # | Binary | Size (B) | Shared Decompilation Archive |
|---:|---|---:|---|
| 3 | `opt/sysupdate` | 728,396 | [diff-5624vs780/services/sysupdate/README.md](../diff-5624vs780/services/sysupdate/README.md) |
| 4 | `opt/diag_eol` | 24,956 | [diff-5624vs780/services/diag_eol/README.md](../diff-5624vs780/services/diag_eol/README.md) |
| 5 | `opt/pss` | 54,156 | [diff-5624vs780/services/pss/README.md](../diff-5624vs780/services/pss/README.md) |
| 6 | `opt/carplay_App` | 120,060 | [diff-5624vs780/services/carplay_App/README.md](../diff-5624vs780/services/carplay_App/README.md) |
| 7 | `opt/bt` | 678,596 | [diff-5624vs780/services/bt/README.md](../diff-5624vs780/services/bt/README.md) |
| 8 | `opt/media` | 384,008 | [diff-5624vs780/services/media/README.md](../diff-5624vs780/services/media/README.md) |
| 9 | `opt/audio_proc` | 168,940 | [diff-5624vs780/services/audio_proc/README.md](../diff-5624vs780/services/audio_proc/README.md) |
| 10 | `opt/carlife_daemon` | 286,236 | [diff-5624vs780/services/carlife_daemon/README.md](../diff-5624vs780/services/carlife_daemon/README.md) |
| 11 | `opt/exlap` | 751,740 | [diff-5624vs780/services/exlap/README.md](../diff-5624vs780/services/exlap/README.md) |
| 12 | `opt/AndroidAuto/bin/AAP_Application` | 154,648 | [diff-5624vs780/services/AAP_Application/README.md](../diff-5624vs780/services/AAP_Application/README.md) |
| 13 | `opt/lib/mirrorlink/libmlc_iface.so` | 1,307,116 | [diff-5624vs780/services/libmlc_iface/README.md](../diff-5624vs780/services/libmlc_iface/README.md) |
