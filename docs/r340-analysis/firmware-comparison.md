# SW5515 (`7.4.8.2`) Firmware Package Comparison

This report compares the following builds.
1. The three official `SW5515` (`7.4.8.2`) USB firmware packages against each other (`VW_MQB_ROW`, `VW_PQ_ROW_HS`, `VW_PQ_ROW_LS`).
2. `SW5515` (`VW_PQ_ROW_LS`) against our primary decompiled baseline `5624_vw`, and cross-matches differing binaries against `5532_280b`, `5606_skoda`, and `8599_cr222`.

---

## 1. Comparison Across the Three `SW5515` Variants

Each USB `.tar` package is `220,569,600` bytes and contains exactly **`3,443` regular files**.

| Variant | Tarball Filename | MD5 (Matches Release Notes) |
|---|---|---|
| `vw_mqb` | `std_plus_pss-6.5inch_170421-7.4.8.2_VW_MQB_ROW.tar` | `a0f1a03658b38a676bb69ecd7a834eed` |
| `vw_pq_hs` | `std_plus_pss-6.5inch_170421-7.4.8.2_VW_PQ_ROW_HS.tar` | `6cb0d7e264d324be509dd542a7ce7589` |
| `vw_pq_ls` | `std_plus_pss-6.5inch_170421-7.4.8.2_VW_PQ_ROW_LS.tar` | `adaceace2080547f37da133e2115aab2` |

### Exact Delta Matrix (Only 11 of 3,443 Files Differ)

| File | `vw_mqb` | `vw_pq_hs` | `vw_pq_ls` | Notes |
|---|---|---|---|---|
| `kernelImage` | `2,977,500` B (`bd99d9e8`) | `2,977,500` B (`ac402c36`) | `2,977,500` B (`ac402c36`) | MQB `uImage_7.1.10` vs PQ `uImage_7.6.10` |
| `opt/asix.ko` | `25,916` B (`8eceff73`) | `25,916` B (`f979eb7e`) | `25,916` B (`f979eb7e`) | MQB vs PQ kernel vermagic |
| `opt/cdc_ncm.ko` | `17,998` B (`c20311b4`) | `17,998` B (`9780ea06`) | `17,998` B (`9780ea06`) | MQB vs PQ kernel vermagic |
| `opt/g_ether.ko` | `58,175` B (`b14404f8`) | `58,175` B (`25cabdb5`) | `58,175` B (`25cabdb5`) | MQB vs PQ kernel vermagic |
| `opt/g_file_storage.ko` | `48,584` B (`fad51eca`) | `48,584` B (`d21e0814`) | `48,584` B (`d21e0814`) | MQB vs PQ kernel vermagic |
| `opt/g_hid.ko` | `32,551` B (`3de93ffa`) | `32,551` B (`4298b43c`) | `32,551` B (`4298b43c`) | MQB vs PQ kernel vermagic |
| `opt/g_iap_ncm_audio.ko` | `58,824` B (`05dfaaa8`) | `58,824` B (`28df3023`) | `58,824` B (`28df3023`) | MQB vs PQ kernel vermagic |
| `opt/usbnet.ko` | `33,518` B (`544ad0dc`) | `33,518` B (`e3e5365a`) | `33,518` B (`e3e5365a`) | MQB vs PQ kernel vermagic |
| `opt/feature_config.ini` | `337` B (`PLATFORM=MQB`) | `336` B (`PLATFORM=PQ`) | `336` B (`PLATFORM=PQ`) | Only `PLATFORM` line differs |
| `opt/stdplus.ini` | `225` B (`VW_MQB_PSS`, `BT=1`) | `237` B (`VW_PQ_PSS_HS`, `BT=0`) | `235` B (`VW_PQ_PSS`, `BT=0`) | Package type, `UIMAGE_VER`, `[CODING]` |
| `vipImage.bin` | `1,048,588` B (`d7a257e6`) | `1,048,588` B (`9a731c3a`) | `1,048,588` B (`4068d4e8`) | Distinct RH850 VIP firmware per CAN/platform |

**Key takeaway:**
- **`vw_pq_hs` vs `vw_pq_ls`**: Identical in `3,441 / 3,443` files — ONLY `vipImage.bin` and `opt/stdplus.ini` differ.
- **All three variants**: **100% of user-space ELF binaries and shared libraries** (`opt/hmi`, `opt/vgw`, `opt/bt`, `opt/media`, `opt/audio_proc`, `opt/diag`, `opt/pwr_agent`, `opt/exlap`, `opt/pss`, `opt/connect_mgr`, `opt/sysupdate`, `opt/vmf`, etc.) and all `opt/gresfiles/` assets are **100% byte-identical**. Platform behavior (MQB vs PQ, BAP vs non-BAP, UDS vs KWP2000) on the AP side is controlled strictly at runtime via `opt/feature_config.ini`, `opt/stdplus.ini`, and VIP VRM/coding notifications.

---

## 2. Comparison: `SW5515` (`VW_PQ_ROW_LS`) vs `5624_vw`

Out of `3,443` regular files in `SW5515 (vw_pq_ls)`:
- **`3,434` files are 100% byte-identical** to `5624_vw` (including `opt/vgw`, `opt/media`, `opt/audio_proc`, `opt/pwr_agent`, `opt/diag`, `opt/diag_eol`, `opt/pss`, `opt/connect_mgr`, `opt/camera`, `opt/exlap`, `opt/sysupdate`, `opt/vmf`, `opt/hal_init`, `libHAL.so`, `libOSAL.so`, `libvmf_*.so`, `CarPlay_App`, and `bt_ac_firm/20161124_UGZZC-X501A_C210_bt_ac_firm.bin`).
- **0 files** exist only in `5515`.
- **47 files** exist only in `5624_vw` — all 47 are inside `opt/gresfiles/` (`42` `vw216_0cs_k`/`kl` vehicle silhouette, climate, OPS, and balance-fader sprites + `5` driving-assistant brightness icons `1_d, 3_d, 5_d, 7_d, 9_d`).
- **9 files** differ in content:

| File | `SW5515` Size | `5624_vw` Size | Delta | Cross-Build Match | Behavioral Difference |
|---|---:|---:|---:|---|---|
| `kernelImage` | `2,977,500` | `2,977,572` | `-72` | — | `3.0.35-7.6.10-gd7a715a` (`2017-03-03`) vs `3.0.35-5.1.10-g3847f9f` (`2017-03-14`) |
| `opt/hmi` | `9,821,044` | `9,832,364` | `-11,320` | — | Tiny diff: `.text` `-3,024` B (`-0.077%`), `.rodata` `-8,144` B, `.ARM.exidx` `-8` B (1 function). `5624_vw` adds `VW216` (`VHCL_VW2160CS_KL`) graphics/entries, MirrorLink handle log, and sliding-region width log |
| `opt/bt` | `680,420` | `680,932` | `-512` | — | Tiny diff: `.text` `-392` B, `.rodata` `-120` B, `.ARM.exidx` `0` B. `5624_vw` adds `LOCAL`/`SIM` phonebook `slRemainNum` bounds/logging fix |
| `opt/AndroidAuto/bin/AAP_Application` | `154,648` | `154,596` | `+52` | **`== 8599_cr222`** | `.text` `+52` B, `.rodata` `0` B, zero string diff |
| `opt/AndroidAuto/bin/aap_service` | `1,741,480` | `1,741,800` | `-320` | **`== 8599_cr222`** | `.text` `-256` B, `.rodata` `-40` B; `5624_vw` adds `"Request stop due to Framing error"` |
| `opt/lib/libCarPlayAudio.so` | `20,240` | `20,160` | `+80` | **`== 5532_280b`** | `.text` `+48` B, `.rodata` `+30` B (`Audio_Lib_CD34_org` extra `"open device: %s"` log) |
| `opt/feature_config.ini` | `336` | `327` | `+9` | — | Stock `5515` sets all `*_ATTR=FALSE` (coding/SWaP-gated, except `EXLAP_ATTR=TRUE`); `5624_vw` flips all to `TRUE` |
| `opt/stdplus.ini` | `235` | `235` | `0` | — | Stock `AP_VER=7.4.8.2`, `CUSTM_PQ=5515`, `VIPAP_VER=7.4.8.2`, `VIPBL_VER=2.0.5` vs `5624_vw` (`8.8.9.1` / `5624` / `8.8.9.2` / `2.1.5`) |
| `vipImage.bin` | `1,048,588` | `1,048,588` | `0` | — | Bootloader `0x0000..0x7fff` nearly identical (`102/178` exact addr+size matches); App `.text` follows identical `.obj` order shifted by `-0x0c` at start (`0x10694` vs `0x106a0`) |

---

## 3. Kernel `uImage` & Module `vermagic` Details

| Build | `uImage` Name | Build Timestamp | `uImage` Payload Size | `usbnet.ko` `vermagic` |
|---|---|---|---|---|
| `5515_MQB` | `Linux-3.0.35-7.1.10-ga2d881b` | `2017-03-03 08:55:05 UTC` | `2,977,436` B | `3.0.35-7.1.7-ga09efa5 SMP preempt mod_unload modversions ARMv7 p2v8` |
| `5515_PQ_HS` / `PQ_LS` | `Linux-3.0.35-7.6.10-gd7a715a` | `2017-03-03 09:20:35 UTC` | `2,977,436` B | `3.0.35-7.6.7-g258ba5b SMP preempt mod_unload modversions ARMv7 p2v8` |
| `5624_vw` | `Linux-3.0.35-5.1.10-g3847f9f` | `2017-03-14 09:22:29 UTC` | `2,977,508` B | `3.0.35-7.6.7-g258ba5b SMP preempt mod_unload modversions ARMv7 p2v8` (byte-identical `.ko`s to `5515_PQ`) |

---

## 4. ELF Section Deltas & Decompilation Decision

| Binary | `.text` Delta (`5624 - 5515`) | `.rodata` Delta | `.ARM.exidx` Delta | `.data` Delta | `.bss` Delta |
|---|---:|---:|---:|---:|---:|
| `opt/hmi` | `+3,024` B (`3,905,024` → `3,908,048`) | `+8,144` B | `+8` B (1 fn) | `0` | `+892` B |
| `opt/bt` | `+392` B (`517,784` → `518,176`) | `+120` B | `0` | `0` | `0` |
| `AAP_Application` | `-52` B (`48,392` → `48,340`) | `0` | `0` | `0` | `0` |
| `aap_service` | `+256` B (`1,422,948` → `1,423,204`) | `+40` B | `+8` B | `0` | `0` |
| `libCarPlayAudio.so` | `-48` B (`9,768` → `9,720`) | `-30` B | `0` | `0` | `0` |

### Why No Full Binary Re-Decompilation Was Needed
1. All **29 other core HOST ELF binaries** in `SW5515` are **100% byte-identical** to `5624_vw` (already fully decompiled in `docs/decompiled/5624/`).
2. `opt/hmi` (`-0.077%` `.text`) and `opt/bt` (`-0.076%` `.text`) are merely slightly earlier revisions of `5624_vw` before the `VW216` graphics patch and `slRemainNum` phonebook fix, with identical dynamic symbol tables (`.dynsym`/`.dynstr`).
3. `AAP_Application`, `aap_service`, and `libCarPlayAudio.so` are byte-identical to builds already archived (`8599_cr222` and `5532_280b`).
4. For the three `vipImage.bin` binaries (`PQ_LS`, `PQ_HS`, `MQB`), the package provides the **complete Renesas Optimizing Linker symbol maps** (`18,323` symbols across Bootloader + all 3 variants) exported to [catalogs/](catalogs/) and analyzed in [vip-architecture-and-memory-maps.md](vip-architecture-and-memory-maps.md).
