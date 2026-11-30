# Firmware & Hardware Forensics: Personal RCD 360 Pro 2 (`5606` Škoda Dump) vs. Stock `5606_skoda` & `5624_vw`

Complete byte-level forensic comparison of a live read-only NAND + filesystem dump (`rcd360-pro2-skoda_dump`, captured via our `VW_PQ` dumper script) from an aftermarket headunit sold as **"RCD 360 Pro 2" (Škoda variant)** against both the community Škoda firmware tarball [`5606_skoda`](diff-5624-vs-5606.md) (`std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar`) and stock VW [`5624_vw`](decompiled/5624/README.md) (`std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar`), plus the [RCD 780 dump](diff-5624-vs-rcd780.md).

---

## Executive Summary — How Far Is This RCD 360 Pro 2 From Original `5606_skoda`?

**On the Linux / ARM side, it is literally 0 bytes away: the seller flashed the exact unmodified community `std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar` onto a VW RCD 330/360 hardware board.**

1. **100.00% Byte-Identical Linux Firmware to `5606_skoda` (`std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar`)**:
   - **All `31` core ARMv7 ELFs** (including `opt/hmi` `10,282,460` B dated `2019-08-01` with the `DE_CV` German Slot-2 hex-patch), **all `2,638` `opt/gresfiles/` assets**, **all kernel modules (`.ko`)**, **`etc/`** (`passwd`, `group`, `shadow`, `pointercal`, `asound.conf`, `aap_system_attributes.xml`), **`lib/`**, **`mirrorlink/`**, **`usr/`**, **`u-boot.bin`** (both copies in `mtd0` @ `0x100000` & `0x280000`, unsigned `Bootloader--1.4.1-gafa5248`), and **`kernelImage`** (both copies in `mtd1` @ `0x0` & `0x600000`, `Linux-3.0.35-5.1.6-g6498a9a`) are **100% byte-identical** to `std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar` (`3,207` identical shared files, **`0` changed binaries/assets**, **`1` runtime-appended config file `opt/stdplus.ini`**).
   - Because zero core binaries differ from `5606_skoda`, **no duplicate decompilation archive is needed** — every single binary is already completely decompiled in [docs/decompiled/diff-5624vs5606/](decompiled/diff-5624vs5606/README.md) (`19` differing ARMv7 ELFs) and [docs/decompiled/5624/](decompiled/5624/README.md) (`12` unchanged ELFs).
2. **Three Forensic Artifacts Reveal the Unit's True Origin & Seller Conversion**:
   - **Artifact 1 — Dual-Brand Boot Splash (`mtd5_logo.bin`)**: Slot 0 (`0x000000`) holds the silver `"Welcome to ŠKODA"` splash logo flashed by the seller, while **Slot 1 (`0x300000`) still holds the stock `"WELCOME TO VOLKSWAGEN"` emblem — 100% byte-identical to RCD 780's `mtd5.bin` Slot 0!**
   - **Artifact 2 — 44 Leftover VW SWDL Assets (`/opt/data/sysupdate_source/`)**: The dump contains `44` extra files under `opt/data/sysupdate_source/` that are absent from `5606_skoda` and **100% byte-identical to `5624_vw`**. When the seller flashed `5606_skoda` over the unit's prior VW firmware, `5606_skoda`'s `script/before_app_update.sh` ran `rm -rf /opt/gresfiles/*` (cleanly wiping old VW UI textures) but did **not** wipe `/opt/data/sysupdate_source/`, leaving the 44 VW SWDL assets behind.
   - **Artifact 3 — Unupdated / Older PQ VIP MCU (`VIPAP_VER=5.4.6.6`, `VIPBL_VER=2.0.3.0`)**: Whereas `5606_skoda`'s bundled `vipImage.bin` is actually `VIPAP 6.5.5.1` / `VIPBL 2.0.4.0` / `BAP V2.25.337.120` (hardcoded in the version reporter `0x13e42` and trailer `06 05 05 01` @ `0xffffc`; the `VIPAP_VER=7.1.1.0` / `VIPBL_VER=3.0.1` in `[Version]` of `opt/stdplus.ini` is package metadata only), the runtime `[VIP]` block in `opt/stdplus.ini` reports:
     ```ini
     VIPAP_VER=5.4.6.6
     VIPBL_VER=2.0.3.0
     BAP_VER=V2.25.337.11
     PLAT=PQ
     BRAND=--
     CANSPEED=--
     PARTSTR=
     BT_VER=C210
     ```
     This is the **single real functional difference** between this unit and a factory-flashed `5606_skoda` / `5624_vw` Noname RCD 330: the RH850 VIP MCU is running an older/aftermarket `5.4.6.6` (`VIPBL 2.0.3.0`) firmware with unpopulated VRM identity fields (`PARTSTR` empty, `BRAND=--`, `CANSPEED=--`) — a hallmark of aftermarket RCD 360 / Pro 2 boards whose VIP MCU either blocks/skips `vip_update` or was converted without programming VRM DataFlash identity strings.
3. **No HAB / Open Bootloader & Rootfs**:
   - Unlike the HAB-locked RCD 780 / `8.5.9.9` CR222 units, this RCD 360 Pro 2 runs the **unsigned `Bootloader--1.4.1-gafa5248`** (`u-boot.bin` identical to `5606_skoda` and `5624_vw`), **unsigned `opt/sysupdate`** (no `.sig` RSA check), and **unrestricted stock LTIB `/etc/shadow`** (`root` has an empty password).

---

## 1. Hardware & Kernel Profile (`sysinfo.txt` & `dmesg.txt`)

| Subsystem | Observed on RCD 360 Pro 2 | Comparison vs. Genuine Noname RCD 330 (`6RD 035 187 B`) |
|---|---|---|
| **SoC / Board** | Freescale i.MX6 Solo (`ARMv7 rev 10`, `processor: 0` only, `Visteon eagle Board`, Revision `61013`, `1581.05` BogoMIPS) | Matches genuine Visteon i.MX6 Solo Eagle platform |
| **RAM** | `432,800 kB` usable (`512 MiB` DDR3 minus IPU/GPU carveout) | Matches genuine 512 MiB 187B/C/E/F hardware |
| **NAND Flash** | Micron `MT29F2G08ABAEAH4` (`256 MiB`, ID `0x2c / 0xda`, `128 KiB` erasesize, `6` MTD partitions: `mtd0` 4 MiB bootloader, `mtd1` 12 MiB kernel, `mtd2` 208 MiB UBI rootfs `127.4 / 178.5 MiB` used, `mtd3` 10 MiB `pss1`, `mtd4` 10 MiB `pss2`, `mtd5` 12 MiB `logo`) | Identical 256 MiB Micron NAND layout to stock Visteon RCD 330 |
| **Touchscreen** | `atmel_mxt_ts T100` on `i2c-3` addr `0x4b`, `X799Y479` (`/dev/input/event1`), calibrated by stock `etc/pointercal` | Identical to stock RCD 330 (`atmel_mxt.c` in QEMU) |
| **Keypad** | `matrix-keypad` (`/dev/input/event0`, `KEY=7e`) | Identical to stock RCD 330 |
| **RVC Video Decoder** | `adv7182` on `i2c-3` addr `0x21` | Identical to stock RCD 330 |
| **Other I2C** | `cdrom` on `i2c-0` addr `0x2f` | Standard Eagle board device registration |
| **LTIB Base Rootfs** | `Release date = Tue Feb 26 03:33:11 2013 UTC` (`zero@ldong-desktop`, `App version = 9.1.1`) | Byte-identical `/lib` (`54/54`) and `/usr` (`2,987/2,989`, only `5606`'s `devicemanager` & `librace_iface.so` differ) vs. RCD 780 dump |

---

## 2. Partition-by-Partition & Filesystem Diff

### MTD Flash Partitions (`mtd/`)

| Partition | Size (B) | Comparison vs. `5606_skoda` / `5624_vw` / RCD 780 |
|---|---:|---|
| `mtd0_bootloader.bin` | 4,194,304 | Dual copies at `0x100000` and `0x280000` are **100% byte-identical** to `5606_skoda/u-boot.bin` & `5624_vw/u-boot.bin` (`142,576` B, `Bootloader--1.4.1-gafa5248`, unsigned, no HAB). |
| `mtd1_nand.kernel.bin` | 12,582,912 | Dual copies at `0x0` and `0x600000` are **100% byte-identical** to `5606_skoda/kernelImage` (`2,977,544` B, `Linux-3.0.35-5.1.6-g6498a9a`, `#33 SMP PREEMPT Fri Sep 23 15:13:00 CST 2016`). |
| `mtd3_pss1.bin` / `mtd4_pss2.bin` | 10,485,760 ea. | Live UBI `pss1` (`152 KiB` used) and `pss2` (`208 KiB` used) volumes (see §3). |
| `mtd5_logo.bin` | 12,582,912 | **Slot 0 (`0x000000`, `800×480` BGRA)**: `"Welcome to ŠKODA"` (silver Škoda winged arrow on dark radial rays).<br>**Slot 1 (`0x300000`, `800×480` BGRA)**: `"WELCOME TO VOLKSWAGEN"` (**100% byte-identical** to RCD 780 `mtd5.bin` Slot 0). Slots `0x600000` / `0x900000` are erased (`0xFF`). |

### Shared Subtree Diff vs. `5606_skoda` (`opt/`, `etc/`, `usr/`, `lib/`, `mirrorlink/`, `var/`)

| Category | Count | Details |
|---|---:|---|
| **Byte-identical files** | **3,207** | Every single ELF binary (all `31` core ELFs + all third-party SDK libs), all `2,638` `opt/gresfiles/*`, all `.ko` modules, `opt/launch.sh`, `opt/feature_config.ini`, `etc/pointercal`, `etc/asound.conf`, `etc/aap_system_attributes.xml`, `etc/{passwd,group,shadow}` |
| **Changed files** | **1** | `opt/stdplus.ini` (`235 → 379` B) ONLY: runtime `[VIP]` and `[CODING]` keys appended by `opt/pwr_agent` + `UBOOT_VER`/`UIMAGE_VER` updated by `opt/sysupdate` to match actual flashed `uboot_1.4.1` / `uImage_5.1.6` |
| **Only in `5606_skoda` tar** | **15** | `var/lib/rpm/*` (masked at runtime because `/var` is mounted as `tmpfs`) |
| **Only in RCD 360 Pro 2** | **2,784** | `2,740` full LTIB base OS files under `/etc`, `/lib`, `/usr` (not shipped in delta `.tar`s) + **`44` leftover VW SWDL assets in `opt/data/sysupdate_source/` (all 44 byte-identical to `5624_vw`)** |

---

## 3. Runtime `/pss1/` & `/pss2/` Configuration State

All personal device identifiers (paired phone IDs, Android Auto vehicle ID, CPU serial) are intentionally omitted below.

### `opt/stdplus.ini` vs. `5606_skoda`

| Key | `5606_skoda` (Tar) | RCD 360 Pro 2 (`/opt/stdplus.ini`) | Notes |
|---|---|---|---|
| `[Version] AP_VER` / `CUSTM_PQ` / `CUSTM_MQB` | `7.1.2.2` / `5606` / `V7071` | `7.1.2.2` / `5606` / `V7071` | Identical (`5606_skoda` GP build) |
| `[Version] UBOOT_VER` / `UIMAGE_VER` | `uboot_1.4.5` / `uImage_7.1.2` | `uboot_1.4.1` / `uImage_5.1.6` | Rewritten by `sysupdate` to match flashed bootloader/kernel (`/pss1/stdplus.ini` still shows `1.4.5` / `7.1.2`) |
| `[Version] VIPAP_VER` / `VIPBL_VER` | `7.1.1.0` / `3.0.1` | `7.1.1.0` / `3.0.1` | Package header metadata only — the bundled `vipImage.bin` itself is `VIPAP 6.5.5.1` / `VIPBL 2.0.4.0` |
| `[CODING] BT` / `CODINGS` / `RVC` | `0` / `0` / *(unset)* | **`1` / `1` / `0`** | BT enabled, RVC disabled (`CODINGS=1`) |
| `[VIP] VIPAP_VER` / `VIPBL_VER` | *(not in tar)* | **`5.4.6.6` / `2.0.3.0`** | **Older/aftermarket VIP MCU firmware** (not `5606`'s bundled `6.5.5.1`!) |
| `[VIP] BAP_VER` / `BT_VER` | *(not in tar)* | `V2.25.337.11` / `C210` | Matches PQ BAP v2.25 (`780` was `V2.25.337.12`) |
| `[VIP] PLAT` / `BRAND` / `CANSPEED` / `PARTSTR` | *(not in tar)* | **`PQ` / `--` / `--` / *(empty)*** | Unprogrammed VRM brand/CAN-speed/part-number strings on VIP MCU |

### Decoded Persistent Storage Blocks (`/pss1/` & `/pss2/`)

| PSS Block | Payload (after 8-byte BE PSS header) | Decoded Semantics (per [docs/coding.md](coding.md)) |
|---|---|---|
| `DIAG_PSS_CODING.pss` (`33` B) | `16 00 02 00 01 00 05 00 ...` (PQ 7-byte coding) | • **`B0 = 0x16`**: MirrorLink (`0x02`), CarPlay (`0x04`), CarLife (`0x10`) feature bits set<br>• **`B1 = 0x00`**: Internal amplifier<br>• **`B2 = 0x02`**: 2 front speakers (hides HMI Fader)<br>• **`B3 = 0x00`**: Internal mic (`bit1=0`), BT ON (`bit5=0`), RVC OFF (`bit6=0`)<br>• **`B4 = 0x01`**: Tweeter monitoring OFF<br>• **`B5 = 0x00`**: Required zero<br>• **`B6 = 0x05`**: Vehicle model `5` (OPS/Fader silhouette + EQ profile) |
| `FEATURE_MANAGER_PSS_BLK.pss` (`33` B) | `01 00 01 01 01 00 ...` | BT=`1`, RVC=`0`, CarPlay=`1`, CarLife=`1`, MirrorLink=`1` (all overridden `TRUE` by `5606`'s `opt/feature_config.ini`) |
| `TM_PSS_BT_FRIENDLY_NAME_PSS_BLK.pss` (`78` B) | `"Skoda Radio"` | Active Bluetooth device name |
| `HMI_ETM_AA_OPTION_PSS_BLK.pss` (`11` B) | `01 01 00` | Android Auto ETM options enabled |
| `HMI_EXLAP_SERVER_ONOFF_PSS_BLK.pss` (`9` B) | `01` | EXLAP server enabled |
| `HMI_SYSTEM_SAFECODE_ASSEMBLY_UNLOCK_PSS_BLK.pss` (`10` B) | `02 32` | SAFE Code assembly-line unlock state |
| `HMI_SYSTEM_SAFECODE_REMAINING_ATTEMPT_PSS_BLK.pss` (`9` B) | `02` | `2` SAFE Code attempts remaining |
| `pss2/app_data/bt_coding.config` (`1` B) | `0x00` | Mirrored BT coding byte (PQ mode) |

---

## 4. Relationship to `5624_vw`

Because the entire Linux filesystem, bootloader, and kernel are **100% byte-identical** to `5606_skoda`, every binary, UI, CarPlay (`CD30`), Android Auto (`5.2.2`), Bluetooth (`PhoneBook_Rel_1.0.23`), and `DE_CV` German localization difference vs. `5624_vw` is completely identical to [docs/diff-5624-vs-5606.md](diff-5624-vs-5606.md) and [docs/decompiled/diff-5624vs5606/](decompiled/diff-5624vs5606/README.md). The sole hardware-level caveat on this unit is its `VIPAP_VER=5.4.6.6` (`VIPBL 2.0.3.0`, blank `PARTSTR`) RH850 VIP MCU, which sits slightly behind `5606_skoda`'s bundled `6.5.5.1` and `5624_vw`'s `5.5.6.1` VIP images (both `VIPBL 2.0.4.0`; the `7.1.1.0` / `8.8.9.2` values in `opt/stdplus.ini` `[Version]` are package metadata, not image versions) (and notably precedes `5624`'s BAP date sync, expanded 19-entry part-number table, and AM `0x26b` retry handler).
