[← Decompiled Firmware Archive](../README.md) · [5624 Baseline Archive](../5624/README.md) · [Full Behavioral Diff Report](../../diff-5624-vs-5532.md)

# Decompiled Diff Archive: `5624_vw` vs. `5532` (`280B` / `5.7.9.2` MQB `SOP2_GP` + `rcd330plus.com` Mod)

This Ghidra 12.2 archive contains the complete decompilation of **all `13` differing core binaries** (`12` ARMv7-A ELFs + Renesas RH850 unsigned MQB `vipImage.bin` — a strict subset of the `32` core binaries tracked in [`docs/decompiled/5624/`](../5624/README.md)) from `std_plus_pss-6.5inch_280B_5532_rcd330pluscom(1).tar` (`extracted-fw/5532_280b/`) — **`21,183` decompiled `.c` function files total** (`1` failure: `_INIT_3` @ `0x11658` in `opt/hmi`, matching `5624_vw`).

Of the `32` core binaries tracked in `5624/`:
- **`17` core binaries** (`opt/lib/libHAL.so.1.0.0`, `opt/lib/libOSAL.so.1.0.0`, `opt/hal_init`, `opt/vmf`, `opt/lib/libvmf_client.so`, `opt/lib/libvmf_trace.so`, `opt/pss`, `opt/camera`, `opt/diag_eol`, `opt/screenshot`, `opt/exlap`, `opt/connect_mgr`, `opt/carplayd`, `opt/iap2d`, `opt/mfid`, `opt/lib/libCarPlayPlatformSystem.so`, `opt/lib/mirrorlink/libmlc_iface.so`) are **100% byte-identical** to `5624_vw`.
- **`2` CLI tools** (`opt/tools/vmf_send`, `opt/tools/vmf_rcv`) are **absent**.
- **`13` core binaries** are unique to `5532` (`opt/sysupdate` was deliberately renamed to `opt/sysupdat` by `rcd330plus.com` to disable USB/SD updates; archived under `services/sysupdate/`) and fully decompiled below. Non-core binaries (`aap_service`, `libaap_vdplayer.so`, `md_adapter`, `mdnsd`) are documented in [docs/diff-5624-vs-5532.md](../../diff-5624-vs-5532.md).

> **Public repository note:** Raw Ghidra pseudocode (`functions/*.c`) and raw export logs (`decompile-index.json`, `decompile-journal.jsonl`) are intentionally excluded from the public GitHub mirror (`github-main`). All per-binary `README.md` summaries and [docs/diff-5624-vs-5532.md](../../diff-5624-vs-5532.md) are included.

---

## Differing Core Binary Inventory (`13` of `32` Core Binaries)

| # | Binary (`5532` / `280B`) | Size (B) | Overview | Functions | Written / Total / External (Failed) |
|---:|---|---:|---|---|---:|
| 1 | `opt/hmi` | 9,828,268 | [hmi/README.md](hmi/README.md) | [hmi/functions/](hmi/functions) | 9,579 / 10,064 / 484 (1: `_INIT_3` @ `0x11658`) |
| 2 | `vipImage.bin` (RH850 MQB VIP) | 1,048,588 | [vip/README.md](vip/README.md) | [vip/functions/](vip/functions) | 3,796 / 3,796 / 0 (0) |
| 3 | `opt/vgw` | 23,594 | [vgw/README.md](vgw/README.md) | [vgw/pseudocode/functions/](vgw/pseudocode/functions) | 117 / 146 / 29 (0) |
| 4 | `opt/pwr_agent` | 49,296 | [services/pwr_agent/README.md](services/pwr_agent/README.md) | [services/pwr_agent/functions/](services/pwr_agent/functions) | 227 / 303 / 76 (0) |
| 5 | `opt/audio_proc` | 168,628 | [services/audio_proc/README.md](services/audio_proc/README.md) | [services/audio_proc/functions/](services/audio_proc/functions) | 693 / 833 / 140 (0) |
| 6 | `opt/media` | 384,008 | [services/media/README.md](services/media/README.md) | [services/media/functions/](services/media/functions) | 1,157 / 1,305 / 148 (0) |
| 7 | `opt/bt` | 677,216 | [services/bt/README.md](services/bt/README.md) | [services/bt/functions/](services/bt/functions) | 1,526 / 1,682 / 156 (0) |
| 8 | `opt/diag` | 70,328 | [services/diag/README.md](services/diag/README.md) | [services/diag/functions/](services/diag/functions) | 148 / 177 / 29 (0) |
| 9 | `opt/sysupdat` *(renamed `sysupdate`)* | 724,208 | [services/sysupdate/README.md](services/sysupdate/README.md) | [services/sysupdate/functions/](services/sysupdate/functions) | 2,265 / 2,635 / 370 (0) |
| 10 | `opt/carplay_App` | 120,060 | [services/carplay_App/README.md](services/carplay_App/README.md) | [services/carplay_App/functions/](services/carplay_App/functions) | 228 / 305 / 77 (0) |
| 11 | `opt/lib/libCarPlayAudio.so` | 20,240 | [services/libCarPlayAudio/README.md](services/libCarPlayAudio/README.md) | [services/libCarPlayAudio/functions/](services/libCarPlayAudio/functions) | 150 / 212 / 62 (0) |
| 12 | `opt/AndroidAuto/bin/AAP_Application` | 152,576 | [services/AAP_Application/README.md](services/AAP_Application/README.md) | [services/AAP_Application/functions/](services/AAP_Application/functions) | 199 / 266 / 67 (0) |
| 13 | `opt/carlife_daemon` | 285,928 | [services/carlife_daemon/README.md](services/carlife_daemon/README.md) | [services/carlife_daemon/functions/](services/carlife_daemon/functions) | 1,098 / 1,295 / 197 (0) |
| **Total** | **13 Core Binaries** | **13,552,938** | — | `docs/decompiled/diff-5624vs5532/` | **21,183 / 23,019 / 1,835 (1)** |
