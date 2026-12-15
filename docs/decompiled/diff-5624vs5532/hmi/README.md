[← 5532 Diff Index](../README.md) · [5624 Baseline](../../5624/hmi/README.md) · [RCD 780 Baseline](../../diff-5624vs780/hmi/README.md)

# `opt/hmi` — Main Headunit UI Application (`5532` / `5.7.9.2` MQB + `rcd330plus.com` DE Patch)

- **Target binary**: `opt/hmi` (`9,828,268` B vs. `5624` `9,832,364` B, `−4,096` B; `.text +1,784` B, `.rodata −7,992` B; ARMv7-A ELF, SHA-256 `b376e4b3325543978b8896b43a4f8c5ca275c3d7773802a3e9e4e12f84f89d29`)
- **Decompilation results**. Ghidra wrote `9,579` functions out of `10,064` total. The total includes `484` external functions. Failures: `1` (`_INIT_3` @ `0x11658`).
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))
- **Full comparison**: [diff-5624-vs-5532.md](../../../diff-5624-vs-5532.md#5-opthmi--rcd330pluscom-vendor-mod-deep-dive)

## Behavioral Differences vs. `5624_vw` & RCD 780 (`8.5.9.7`)

### Official `5.7.9.2` (`SOP2_GP`, May 2017) Baseline
- This version contains the same C++ `.cpp` source module set as `5624_vw` (including SAFE Code, multi-language speller, and Steering/Window Heater), sitting chronologically between `5606` (Nov 2016) and `5624`/`780` (2018–2019).
- This version splits App-Connect info artwork into `img_appconnect_view_info_pic_{gp_vw,row}_ovg.bin` (matching `780`/`8599`) and exposes `uc_shutoff_bt_bonding` at [`0x385f58`](functions/0x385f58.c) (rather than `5624`'s `uc_aa_limit_speed`).
- Compressed string decoder [`0x23650`](functions/0x23650.c) reads table base `VA 0x3cbd78` with bounds `0x2cf < id < 0x20edc` (`2,764` unique `_ovg.bin` references vs. `2,806` in `5624_vw`; omits `5624`'s `VW216_0CS` car silhouettes and `OnBTSetMailBoxCmd`, and omits all Nov 2018 `CR222` features such as `"Signature Error"`, RTA, FPA Snow, and touchscreen Climate temps).

### `www.rcd330plus.com` In-Place `.rodata` German & Watermark Patch
- **Qt slot reroute (`VSystemSetupLanguageSelectPage` [`0x169a08`](functions/0x169a08.c))**: Overwrites `Português (BR)` at `VA 0x3cbf5c` with `Deutsch (DE)  ` and hex-patches `1OnBtnLangBRAZILClicked(...)` to `1OnBtnLangChineseClicked(...)` (`VA 0x4206f0` & `0x4207cc`), routing the German button to Slot 1 (`zh_CN`) like RCD 780 — but without RCD 780's 41 custom `U+FFxx` whole-word glyphs (`0` `U+FFxx` occurrences; `FZHT_GB18030.ttf` was re-saved in the same `FontCreator 11.5.0.2427 64-bit` on `March 27, 2020`).
- **Speller texture string edits**: Renames `_ovg.bin` speller keys in `.rodata` (`img_togglelanguage_{de,mer,rr}_ovg.bin`, `img_txt_speller_togglelanguage_{de,er,mer,rr}_ovg.bin`).
- **License-page vendor watermark (`VA 0x42fec0..0x42ff20`)**: Overwrites the Apache 2.0 license header right before `"1. Definitions."` with `"www.rcd330plus.com"`, `"German version was made by"`, `"WWW.RCD330PLUS.COM"`.
