# Firmware Packaging, `opt/sysupdate` & QEMU Rootfs Staging

This specification describes Noname/Visteon `.tar` update packages. We used the complete `decompile_all` export of [`opt/sysupdate`](decompiled/5624/services/sysupdate) (`2,267` functions, `0` failed). We also examined both original tarballs in `original-fw/` and the QEMU staging pipeline in `tools/`.

---

## 1. Archive Structure (Direct Flat POSIX/GNU Tar)

Unlike older MIB2 units using signed nested containers (`Signature.Hat` + inner archives), both `std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar` (`3,749` entries) and `std_plus_pss-6.5inch_5606_SKODA_DE_CV.tar` (`3,487` entries) are **flat, unencrypted, unsigned tarballs**:

> **Scope:** The following PQ builds use unsigned packages (`5624_vw`, `5606_skoda`, `PACK_TYPE=VW_PQ_PSS` / `VW_PQ_PSS_HS`). The same applies to MQB `5532` (`280B`, `PACK_TYPE=VW_MQB_PSS`). This does **not** apply to HAB-enabled `CR222` builds (RCD 780 `8.5.9.7`, `8.5.9.9`, `*_VW_MQB_CR222_sig.tar`). On these builds, `opt/sysupdate` ([`0x1c194`](decompiled/diff-5624vs780/services/sysupdate/functions/0x1c194.c), `src/security/crypto_openssl.c`) checks the companion `.sig` RSA-2048 / SHA-256 signature. It uses the public key in the HAB-signed U-Boot on `/dev/mtd0`. The signed MQB `vipImage.bin` is `1,049,344` B (`1 MB` + `768` B signature trailer). See [diff-5624-vs-rcd780.md](diff-5624-vs-rcd780.md), [diff-5624-vs-8599.md](diff-5624-vs-8599.md), and the official Visteon `SW5515` (`7.4.8.2`) release/packaging matrix in [r340-analysis/release-and-build-system.md](r340-analysis/release-and-build-system.md) & [r340-analysis/firmware-comparison.md](r340-analysis/firmware-comparison.md). The comparison also shows that `5624_vw` is `99.74%` byte-identical to `SW5515` `7.4.8.2`, with only `9` files that differ.

```text
<update>.tar
├── config.txt                  # Flags + list of filesystem subtrees to extract
├── script/
│   ├── before_app_update.sh    # Pre-extraction shell hook
│   └── after_app_update.sh     # Post-extraction shell hook (clears /pss2/app_data & /race)
├── opt/
│   ├── stdplus.ini             # [Version] AP_VER/CUSTM_PQ & [Upgrade] PACK_TYPE
│   ├── hmi
│   └── gresfiles/...
├── etc/, usr/, mirrorlink/, lib/firmware/   # Optional rootfs directories
├── kernelImage                 # Optional Linux uImage (flashed to mtd1 if kernel_update:1)
├── u-boot.bin                  # Optional U-Boot (flashed via kobs-ng if bootloader_update:1)
├── vipImage.bin                # Optional Renesas RH850 VIP firmware (1 MB; 1 MB + 768 B when RSA-signed on CR222)
└── bt_ac_firm/...              # Optional ALPS Bluetooth firmware
```

### Example `config.txt` (from `5624_vw`)
```ini
kernel_update:1
bootloader_update:1
vip_update:1
bt_update:1
middleware_update:1
[file]:[opt]
[file]:[etc]
[file]:[usr]
[file]:[mirrorlink]
[file]:[lib/firmware]
```
For software-only or HMI/translation overlay updates, `kernel_update:0`, `bootloader_update:0`, `vip_update:0`, `bt_update:0`, `middleware_update:1`, and `[file]:[opt]` are used.

---

## 2. How `opt/sysupdate` Validates & Flashes Packages

From [`FUN_000147fc`](decompiled/5624/services/sysupdate/functions/0x147fc.c) (`IsPackageValid`), [`FUN_00010fac`](decompiled/5624/services/sysupdate/functions/0x10fac.c) (`ParseConfigFile`), and [`FUN_000190fc`](decompiled/5624/services/sysupdate/functions/0x190fc.c) (`ExtractFileToDir`):
1. Runs `tar -xvf "<pkg>.tar" <member> -C /sysupdate/system/` without checking any cryptographic signature in standard upgrade mode (PQ and `5532`; `CR222` builds add the `.sig` check above).
2. Requires **`opt/stdplus.ini`**, **`config.txt`**, and **`script/`** to be present in the archive.
3. Checks `[Upgrade] PACK_TYPE` (`VW_PQ_PSS` on PQ LS, `VW_PQ_PSS_HS` on PQ HS 500 kbps, `VW_MQB_PSS` on MQB) matches the device and checks `[Version] AP_VER` differs from the currently flashed `AP_VER` ([`FUN_00011f70`](decompiled/5624/services/sysupdate/functions/0x11f70.c)).
4. Writes `FLAG_UPDATE_HOST` (or `FLAG_UPDATE_VIP`) into `/sysupdate/flag.ini` and triggers a hard reboot through VIP watchdog shutdown via VMF `(0x8F, 0x19, payload=[0x01])`.
5. On reboot, `/etc/rc.d/rcS` inspects `/sysupdate/flag.ini`:
   - When `FLAG_UPDATE_HOST`, `FLAG_UPDATE_VIP`, or `FLAG_UPDATE_HOST_ERROR` is set, `rcS` remounts `/` read-write, restores `/sysupdate/backup/*` on error, starts only `./vmf &`, `./hal_init`, `./vgw &`, and `./sysupdate &`, executes `script/before_app_update.sh`, flashes enabled images (`u-boot.bin` via `kobs-ng`, `kernelImage` to `mtd1`, `vipImage.bin` over SPI, `bt_ac_firm`), untars `[file]:[...]` trees, and executes `script/after_app_update.sh`.

---

## 3. Staging Extracted Firmware for QEMU (`-M rcd330`)

To run the unmodified retail `5624_vw` ARMv7 binaries inside our custom QEMU machine ([qemu/hw/arm/rcd330.c](../qemu/hw/arm/rcd330.c)):

1. **Kernel Extraction & Direct `.tar` Staging ([tools/build_rootfs.sh](../tools/build_rootfs.sh))**:
   - Extracts any unmodified Noname/Visteon firmware `.tar` (default `original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar`) directly into `build/cache/<fw_id>/stage/`.
   - Strips the 64-byte U-Boot `uImage` header (`0x27051956`) from `kernelImage` when present (or copies raw `zImage` verbatim) to produce `build/cache/<fw_id>/zImage` (Linux 3.0.35/3.1.15 for Freescale i.MX6 Eagle, `MACH_TYPE 4400`).
2. **ARM Guest Shims ([tools/build_shims.sh](../tools/build_shims.sh))**:
   - **[tools/arm_gl/gl_fb_shim.c](../tools/arm_gl/gl_fb_shim.c)** (`libEGL.so.1` & `libGLESv2.so.2`, Cortex-A9 NEON softfp): Implements the 11 `egl*`, 4 Vivante `fb*`, and 58 `gl*` symbols used by IGDT in `opt/hmi`, rasterizing textured/tinted quads, FBOs, scissor boxes, and fonts in software with dirty-row partial `/dev/fb0` scanout on `eglSwapBuffers`.
   - **[tools/arm_hal_shim/hal_gpio_shim.c](../tools/arm_hal_shim/hal_gpio_shim.c)** (`libhal_gpio_shim.so`, loaded via `LD_PRELOAD`):
     - Redirects `/sys/class/gpio/*` to `/tmp/gpio_emu/*` so `libHAL.so` GPIO calls succeed without `EBUSY`.
     - Bridges `SPI_IOC_MESSAGE` on `/dev/spidev0.0` (and `/dev/spidev1.0`) to `rcd330-vip` MMIO (`0x021fc000`). The SRQ worker handles SIGIO for transmit, receive and ACK processing. With MMIO available, the shim disables process-wide asynchronous notifications from `/dev/v850srq` to prevent lock reentry.
     - Provides a virtual `/dev/event0` pipe fed by `rcd330-vip` MMIO (`0x021fc020`) for physical faceplate buttons (while `TUNE` rotary steps use the hardware `GPIO3_24`/`GPIO3_25` quadrature lines to `/dev/tuner_knob`), and injects volume/mute changes (`0x021fc024`) into VMF `(0x3F, 0x00)`.
   - **[tools/arm_init/init.c](../tools/arm_init/init.c)** (`/sbin/init`): Minimal static ARM init that mounts `/proc`, `/sys`, `/dev`, `/tmp`, creates essential device nodes, sets `LD_PRELOAD=/opt/lib/libhal_gpio_shim.so`, and runs the unmodified retail `/etc/rc.d/rcS` -> `/opt/launch.sh` -> `opt/pwr_agent` chain.
3. **Factory Base Layer & Initramfs Packaging ([tools/build_rootfs.sh](../tools/build_rootfs.sh))**:
   - Caches the Factory Base Layer (`build/factory_base.cpio.gz` / `build/factory_base_stage/`) with static `busybox-armv5l` applets, UBI no-op wrappers, safe `/bin/mount` wrapper, guest shims, and `libQtCore.so.4`, overlaid symlink-safely (`tar -Uxf -`) onto the firmware `.tar` payload.
   - Place optional ARM soft-float codec libraries `lib_WMV789_dec_arm11_elinux.so.0.1.3` and `lib_mp3_enc_arm12_elinux.so.2` under `original-fw/guest-codecs/usr/lib/`. The builder copies each available library into the factory cpio under `/usr/lib/` and preserves any copy already supplied by the firmware. Adding, replacing, or removing a local library refreshes cached boot images on the next launch.
   - For the MP3 encoder, the Freescale `libfslcodec-3.0.11` package contains `release/lib/lib_mp3_enc_arm12_elinux.so` with SONAME `lib_mp3_enc_arm12_elinux.so.2`. Copy it under the SONAME. Its SHA-256 is `7ec2c8032372b2f6567deef699a0a609a232cfa5905034b65bbc4e7e60f8f981`. [NXP codec package](https://www.nxp.com/lgfiles/NMG/MAD/YOCTO/libfslcodec-3.0.11.bin)
   - The 5624 update archive omits `usr/libexec/gstreamer-0.10/gst-plugin-scanner`. The builder imports it from `extracted-fw/rcd360_pro2_skoda/rootfs/` and sets mode `0755`. It accepts a manually supplied copy at the same relative path under `original-fw/guest-codecs/`. The 5538 archive and RCD 780 dump have the same scanner payload, SHA-256 `c62fa7ea3ba9d8f2c0434bba37b4ca6bb5f555f6fc46cee495bf7aa623a824a9`. Firmware images that carry their own scanner keep it.
   - Preserves factory `/etc/pointercal`, `/lib/firmware/maxtouch.cfg`, `/etc/rc.d/rcS`, and `/opt/launch.sh` unmodified, seeds `/pss1` from `/opt/{stdplus.ini,config,hmi_autotest.ini}`, strips installer-only files (`u-boot.bin`, `vipImage.bin`, `config.txt`, `script/`), and generates `build/cache/<fw_id>/rootfs.cpio.gz`.
4. **Launching the Emulator & Native Control Panel ([tools/run_rcd330.sh](../tools/run_rcd330.sh) & [tools/rcd330_gui/](../tools/rcd330_gui/CMakeLists.txt))**:
   ```sh
   ./tools/run_rcd330.sh [path/to/firmware.tar]
   ```
   Builds `build/gui/rcd330_gui` if needed, boots `qemu/build/qemu-system-arm -M rcd330` headlessly with localhost VNC (`127.0.0.1:5900`) and the `rcd330-vip` chardev socket (`127.0.0.1:4444`), and launches the unified native Qt6 RCD 330 faceplate/display/CAN/coding window in the foreground (shutting QEMU down cleanly on window close).
