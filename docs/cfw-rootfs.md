# PQ development rootfs

The development image uses **5624 VW PQ ROW** as its base.
It takes five specific service and library updates from the official **8.5.9.9 CR222**
package. The stock reference is the original 5624 HMI with its 5624 assets.
The same staged rootfs also runs the recreated HMI through the existing
`--hmi` overlay. Both boots use the 5624 Linux kernel and PQ RH850 firmware.

## Firmware selection

| Runtime component | Source | Reason |
|---|---|---|
| Linux kernel, kernel modules, RH850 `vipImage.bin` and ALPS C210 image | 5624 VW | Keeps the i.MX6 kernel ABI, VIP protocol, PQ coding and Bluetooth controller release together. The 5606 VIP lacks some 5624 calendar detection and tuner/audio retry behavior. |
| Stock `opt/hmi`, `opt/gresfiles`, fonts, QtCore and text assets | 5624 VW | This is the reference for the recreated HMI's generated tables and ABI. The PQ ROW HMI includes mailbox, Android Auto standby and USB audio recovery absent from 5606. It also avoids the HMI and font patches present in the 5532 and RCD 780 candidates. |
| `vmf`, `vgw`, `libvmf_*`, HAL, OSAL, `hal_init`, `pwr_agent` and startup scripts | 5624 VW | Keeps the validated supervision and VMF/IPCL paths. The 8.5.9.9 core implementations are byte-identical across this group. |
| `media`, `bt`, `lib/media`, `lib/bt` and `carplay_App` | 5624 VW | Preserves current media, Bluetooth and CarPlay interfaces for the recreated HMI. CR222 pairs iPod/A2DP arbitration and CarPlay readiness notifications across services. Its Bluetooth daemon drops 5624's mailbox support. |
| `audio_proc` | 8.5.9.9 CR222 | Adds a two-event teardown barrier for a MirrorLink-to-Bluetooth audio transition. It uses the same shared-library dependencies as 5624. |
| `md_adapter` | 8.5.9.9 CR222 | Adds device-path length validation and USB endpoint null checks. It retains the same shared-library dependencies. |
| `libmlc_iface.so`, `libaupnp.so`, `libupnp.so` | 8.5.9.9 CR222 | Takes the three changed AllGo MirrorLink libraries together. The release improves RTP silence handling, app-list handling, discovery cleanup and peer-close detection. The other files under `opt/lib/mirrorlink` and `mirrorlink` have identical payloads. |
| `AAP_Application`, `aap_service`, Android Auto libraries and `mdnsd` | 5624 VW | Retains the Android Auto framing-error disconnect path and the newer mDNS build. The CR222 Android Auto pair predates the 5624 framing fix. |
| `pss`, `diag`, `diag_eol`, `sysupdate`, `feature_config.ini`, `stdplus.ini` and default config | 5624 VW | Keeps the validated PQ PSS layout and variant feature policy. CR222 couples its expanded PSS table to different provisioning and update behavior. Android Auto remains configured by the 5624 ROW baseline. |
| Camera, screenshot, `connect_mgr`, projection daemons, system libraries and all other payloads | 5624 VW | Keeps the rest of the validated launch graph. CR222 CarLife fixes operate behind its separate GP feature policy. |
| Initramfs base and QEMU hardware support | Repository build tools | Adds the existing BusyBox/init, framebuffer EGL/GLES shim, HAL shim, Qt layout and ALSA defaults. The emulator's ASRC model supports the stock audio pipeline. |

The clean 8.5.9.9 HMI adds MQB RTA, driving profiles and climate controls,
and fixes a Bluetooth transition that left the MirrorLink setup page open.
Its assets and MQB behavior make it a useful reference for an MQB profile.
The 5532 candidate combines an earlier MQB codebase and a community HMI
overlay. The RCD 780 and RCD 360 dumps also contain local overlays or runtime
state. The official SW5515 PQ HS/LS archives share the selected baseline's
`media`, `audio_proc`, `md_adapter`, PSS and MirrorLink payloads, with
distinct HMI, Bluetooth daemon and VIP payloads. This image uses the PQ
baseline already exercised by both HMIs.

Evidence covers the [5624 vs 5606 diff](diff-5624-vs-5606.md),
[5532 diff](diff-5624-vs-5532.md), [RCD 780 diff](diff-5624-vs-rcd780.md),
[8.5.9.9 diff](diff-5624-vs-8599.md),
[RCD 360 Pro 2 diff](diff-5624-vs-rcd360-pro2.md) and
[SW5515 engineering records](r340-analysis/README.md).

## Layering, build and run

The firmware layers stay strictly separated:

1. **CFW rootfs (`build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar`)**: assembled by
   [tools/build_cfw_rootfs.py](../tools/build_cfw_rootfs.py) from the 5624 base
   archive plus the five SHA-256-verified 8.5.9.9 CR222 binaries. It contains
   **no QEMU shims** and does not touch `build/cache/`.
2. **Running just the HMI in the emulator (`--hmi` without `--fw` / `<package.tar>`)**:
   [tools/run_rcd330.sh](../tools/run_rcd330.sh) and
   [tools/build_rootfs.sh](../tools/build_rootfs.sh) automatically select (and
   build if missing or stale) the shim-free CFW rootfs, overlay the QEMU shims
   ([Factory Base Layer](firmware-packaging-and-update.md)) on top of it, and
   overlay `--hmi` into `build/cache/rcd330-cfw-5624_VW_PQ_ROW/rootfs_hmi.cpio.gz`.
3. **Running a full package (`<package.tar>`, `--fw <package.tar>`, or default
   `./tools/run_rcd330.sh` without `--hmi`)**: overlays the QEMU shims directly
   on top of that package (plus `--hmi` if both `--fw` and `--hmi` are given).

The [builder](../tools/build_cfw_rootfs.py) checks the 5624 base archive and
each donor SHA-256, keeps every member's metadata from the base archive, and
writes the output atomically. It reads the five 8.5.9.9 donor binaries from
`extracted-fw/8599_cr222/` if present, or directly from a local `*8.5.9.9*.tar`
archive under `original-fw/`. Keep the original 5624 archive in `original-fw/`.

```sh
# 1. Build the shim-free CFW rootfs archive (also run automatically by --hmi):
python3 tools/build_cfw_rootfs.py

# 2. Stage the stock 5624 sysroot and cross-build the recreated HMI:
./tools/build_rootfs.sh
./tools/build_hmi.sh

# 3. Run just the recreated HMI in the emulator (CFW rootfs + QEMU shims + --hmi):
./tools/run_rcd330.sh --hmi build/hmi/hmi

# 4. Run a full package in the emulator (package + QEMU shims):
./tools/run_rcd330.sh original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar
./tools/run_rcd330.sh --fw build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar
```

The standard 5624 staging step supplies the recreated HMI's link sysroot.
The installer-facing firmware files stay in local inputs. When QEMU shims are
staged on top of the CFW rootfs, `zImage`, `vipImage.bin`, and `rootfs.cpio.gz`
are cached under `build/cache/rcd330-cfw-5624_VW_PQ_ROW/`, and the recreated
HMI overlay is written to `rootfs_hmi.cpio.gz` in the same cache. Fixture runs
give each boot fresh VIP DataFlash. A persistent interactive session uses the
candidate cache's own DataFlash.

The generated input contains **3,749 archive entries**. Exactly the five
listed file payloads differ. Modes, ownership, timestamps and link targets
match the base archive. The five donor payloads also match the original
8.5.9.9 tar byte-for-byte. All five replacements retain their 5624
`DT_NEEDED` lists. The three MirrorLink libraries keep the original exports.
The new `puts@GLIBC_2.4` import in `libupnp.so` resolves against the retained
5624 libc.

The generated input archive SHA-256 is
`b96ef5b55e68b0104b38b7a79cfb66bea2376da0365954b4710461256f711227`.
The archived stock HMI SHA-256 is
`44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2`.
Both staged initramfs files share the same base. The recreated build
replaces `opt/hmi`. The [Factory Base Layer](firmware-packaging-and-update.md)
can supply the GStreamer plugin scanner and codec libraries to both builds.

## Verification

```sh
RCD330_QEMU_TESTS=1 \
RCD330_TEST_FW=build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar \
RCD330_TEST_CODING=build/coding/std_plus_pss-6.5inch_5624_VW_PQ_ROW.json \
python3 -m unittest -v tools.tests.test_hmi_boot tools.tests.test_hmi_interactive \
  tools.tests.test_hmi_media \
  tools.tests.test_hmi_tuner.HmiTunerTest.test_band_switch_frames_and_trace
```

Build and provenance checks passed, including the recreated HMI's 14 ABI
checks, 18 host tests with the asset sweep and 49 offline Python tests
(20 live-only cases skipped). Both HMIs booted and stayed up on the same
candidate. Interactive input, AM/FM band switching, USB and SD playback,
media setup and safe removal, and the empty-SD popup passed.

The initial QEMU suite passed 11 of 13 cases. The two frame-test failures
were confined to the SD root title and the USB pause timestamp. The media
command traces matched in both cases. In two browse runs the daemons
alternated between an empty volume name and `mmcblk0p1`. The two root
frames scored 99.4773% against the 99.88% static-frame gate, with every
differing pixel inside the volume-name text. The initial USB pause scored
99.7969%, with differences confined to the time text and progress control.
It scored 100% on rerun, taking the result to 12 of 13 cases across runs.
The browse frame gate still reports the two root-title differences.
Local test logs are in `build/cfw/verification/`.

The candidate is a local PQ development rootfs for QEMU. The CR222
MirrorLink transition, phone projection sessions and physical head-unit
behavior remain unverified. The donor changes in those paths have
dependency and provenance checks.
