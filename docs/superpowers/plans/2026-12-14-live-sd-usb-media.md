# Live Virtual SD Card & USB Media Hot-Plug Implementation Plan

> **Instructions for agents**
>
> Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans. Complete one task at a time. Use the checkboxes (`- [ ]`) to track each step.

**Goal:** Let users pack any host folder of audio files (or built-in synthetic MP3 test libraries) into a valid FAT32 volume and hot-plug / swap / eject it live as an **SD card (`mmcblk0`)** or **USB flash drive (`usb-storage`)** directly from the Qt6 emulator GUI without rebooting the headunit.

**Architecture:** A pure-Python FAT32 builder (`tools/build_media_img.py`, extending `tools/tests/media_fixture.py` with VFAT Long File Names, nested directories, real host file ingestion, and power-of-2 SDHC/SDSC sizing) generates clean `.img` volumes under `build/media/`. QEMU exposes a hot-pluggable `sd0` slot on `uSDHC1` (`qemu/hw/arm/rcd330.c`) and a QMP Unix socket auto-wired by `tools/run_rcd330.sh` into `rcd330_gui`. A lightweight Qt6 `QmpClient` (`QLocalSocket`) drives `blockdev-add` / `blockdev-insert-medium` / `blockdev-remove-medium` (SD) and `blockdev-add` / `device_add usb-storage` / `device_del` (USB) from a new **"Media (SD / USB)"** dock tab (`MediaStorageTab`) so Linux `udev` and retail `opt/media` mount, index, and play tracks live.

**Tech Stack:** Python 3 (stdlib only — zero `mtools`/`mkfs.fat` dependency), C (QEMU `rcd330.c`), Bash (`tools/run_rcd330.sh`), C++20 / Qt6 (`Widgets`, `Network` `QLocalSocket`, `Test`).

**Spec:** [tools/tests/media_fixture.py](../../../tools/tests/media_fixture.py) · [qemu/hw/arm/rcd330.c](../../../qemu/hw/arm/rcd330.c) · [qemu/hw/sd/sd.c](../../../qemu/hw/sd/sd.c) · [tools/run_rcd330.sh](../../../tools/run_rcd330.sh)

## Global Constraints

- `tools/build_media_img.py` MUST use Python 3 standard library only (no `mkfs.fat`, `mtools`, `hdiutil`, or root privileges) so it works identically on macOS and Linux.
- Every generated SD image `<= 2 GiB` MUST have an exact **power-of-2** byte size (`64 MiB`, `128 MiB`, `256 MiB`, `512 MiB`, `1 GiB`, `2 GiB`) per QEMU `qemu/hw/sd/sd.c:3145` (`is_power_of_2(blk_size)`), and images `> 2 GiB` must be multiples of `512 KiB`.
- Existing CLI workflows (`./tools/run_rcd330.sh --sd <img.raw> --usb <img.raw> --pss-img <pss.raw>`) and `tools/tests/test_hmi_media.py` / `test_emu_plan3_peripherals.py` MUST remain 100% backward compatible.
- USB media hot-plug MUST NOT disturb `pssimg` (`usb-bot` LUN 0/1 carrying persistent `/pss1` & `/pss2`): hot-plugged USB media attaches as a separate `usb-storage` device (`id=usbmedia0`) on `usb-bus.0`.
- Packing host folders in `MediaStorageTab` MUST run asynchronously via `QProcess` so large music libraries never block the Qt6 UI event loop.

## Review Focus

1. **Non-ASCII / long filenames & duplicate 8.3 short-name stems**: Host music folders routinely contain `"01 - Bohemian Rhapsody (2011 Remaster).mp3"` and `"01 - Bohemian Rhapsody (Live).mp3"` or Unicode/CJK names (`"夜のドライブ.mp3"`); the FAT32 LFN writer MUST generate unique `~1`/`~2` 8.3 aliases with valid LFN checksums and UCS-2 `0x0000`/`0xFFFF` padding so Linux `vfat` mounts every file without collisions or corruption.
2. **Swap while mounted (eject → wait for `DEVICE_DELETED` → re-insert)**: Issuing `blockdev-del` immediately after `device_del` fails in QEMU with `"Node is in use"` until QEMU emits the async `DEVICE_DELETED` QMP event; `QmpClient` MUST wait for `DEVICE_DELETED` (with a fallback timeout) before calling `blockdev-del` or reusing `id=usbmedia0`.
3. **Oversized folder / unsupported or empty folder**: Selecting an empty folder, a folder with zero audio files, or a folder exceeding the 2 GiB SDSC budget (or with unreadable symlinks) MUST return a clear, non-crashing error from `build_media_img.py` displayed in the GUI status label without tearing down an already-mounted drive.
4. **SD card cold-boot with `--sd` vs. without `--sd`**: When launched *without* `--sd`, `rcd330.c` must realize an initially-empty `sd0` slot (`blk_is_inserted == false`) so Linux does not hang probing a nonexistent card, yet QMP `blockdev-insert-medium` still triggers `sdhci_set_inserted(true)` IRQ later; when launched *with* `--sd`, `sd0` boots with that image inserted and can still be ejected/swapped via QMP.
5. **macOS `sun_path` 104-byte Unix socket limit & cleanup on exit**: Auto-generated QMP socket paths in `run_rcd330.sh` MUST live in `/tmp/rcd330_qmp_$$.sock` (well under 104 bytes) and be removed in `cleanup()`, and temporary packed `.img` files under `build/media/` must overwrite fixed slot paths (`sd_live.img`, `usb_live.img`) so repeated swaps never leak gigabytes of disk space.

---

## File Structure

| File | Responsibility |
|---|---|
| `tools/build_media_img.py` | Pure-Python CLI + importable module packing host directories or built-in MP3 presets into power-of-2 FAT32 `.img` volumes with VFAT LFN support and optional embedded JPEG APIC artwork. |
| `tools/tests/test_build_media_img.py` | Fast offline Python unit tests verifying FAT32 BPB/FSInfo geometry, power-of-2 sizing, VFAT LFN checksums, 8.3 collision deduplication, nested folders, and error handling. |
| `qemu/hw/arm/rcd330.c` | Always realize `uSDHC1` `sd-card` with stable ID `sd0` (using an empty `BlockBackend` when no `--sd` drive was passed) so live QMP insert/eject triggers `sdhci` card-detect IRQs. |
| `tools/run_rcd330.sh` | Auto-provision `/tmp/rcd330_qmp_$$.sock` in GUI mode, clean it up on exit, and pass `--qmp-sock` and `--media-packer` to `rcd330_gui`. |
| `tools/rcd330_gui/src/qmp_client.{h,cpp}` | Async `QLocalSocket` QMP client with `qmp_capabilities` handshake, serialized command queue, `DEVICE_DELETED` event handling, and `insertSd` / `ejectSd` / `insertUsb` / `ejectUsb` helpers. |
| `tools/rcd330_gui/src/media_storage_tab.{h,cpp}` | Qt6 `"Media (SD / USB)"` dock tab with SD & USB slot cards, folder picker, built-in sample presets, async `QProcess` packing, and Insert/Swap/Eject controls. |
| `tools/rcd330_gui/src/main.cpp`, `main_window.{h,cpp}`, `CMakeLists.txt` | Add `--qmp-sock` / `--media-packer` CLI options, wire `QmpClient` + `MediaStorageTab` into `MainWindow`, and build/link new files. |
| `tools/rcd330_gui/tests/test_rcd330_gui.cpp` | Qt6 offscreen unit tests for `QmpClient` handshake + SD/USB QMP JSON sequences (including `DEVICE_DELETED` wait) and `MediaStorageTab` UI states. |
| `tools/tests/test_live_sd_usb_media.py` | End-to-end headless QEMU integration test verifying live QMP SD insert/eject and USB insert/eject (alongside `PSS_IMG`) with real `opt/media` detection. |

---

## Task 1: Pure-Python FAT32 LFN Media Image Packer (`tools/build_media_img.py`)

**Files:**
- Create: `tools/build_media_img.py`
- Create: `tools/tests/test_build_media_img.py`

**Interfaces:**
- Consumes: `tools/tests/media_fixture.py` ID3/MPEG frame format (or self-contained MP3/ID3v2 + minimal 16×16 JPEG APIC generator inside `build_media_img.py`).
- Produces:
  - Importable Python API:
    - `pack_directory(src_dir: Path, out_img: Path, label: str = "RCD330MEDIA", max_bytes: int = 2 * 1024**3) -> dict` (returns `{"image": str, "bytes": int, "files": int, "dirs": int}`)
    - `build_preset(preset: str, out_img: Path) -> dict` (`preset ∈ {"sample", "unicode", "empty"}`)
  - CLI:
    - `python3 tools/build_media_img.py --output <out.img> (--dir <host_folder> | --preset <sample|unicode|empty>) [--label RCD330MEDIA] [--json]`

- [ ] **Step 1: Write failing unit tests in `tools/tests/test_build_media_img.py`**

```python
import json
import pathlib
import struct
import tempfile
import unittest

import sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import build_media_img


class TestBuildMediaImg(unittest.TestCase):
    def test_sample_preset_is_power_of_two_and_valid_fat32(self):
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td) / "sd.img"
            info = build_media_img.build_preset("sample", out)
            size = out.stat().st_size
            self.assertGreaterEqual(size, 64 * 1024 * 1024)
            self.assertEqual(size & (size - 1), 0, "SD image size must be power of 2")
            self.assertGreaterEqual(info["files"], 4)
            data = out.read_bytes()
            self.assertEqual(data[510:512], b"\x55\xaa")
            self.assertEqual(data[2048 * 512 + 82:2048 * 512 + 90], b"FAT32   ")

    def test_lfn_collision_and_unicode_filenames(self):
        """Review Focus #1: colliding 8.3 stems & CJK/accented LFNs get unique aliases + valid checksums."""
        with tempfile.TemporaryDirectory() as td:
            src = pathlib.Path(td) / "music"
            (src / "Rock Classics").mkdir(parents=True)
            (src / "Rock Classics" / "01 - Bohemian Rhapsody (2011 Remaster).mp3").write_bytes(b"ID3" + b"\x00" * 64)
            (src / "Rock Classics" / "01 - Bohemian Rhapsody (Live).mp3").write_bytes(b"ID3" + b"\x00" * 64)
            (src / "夜のドライブ.mp3").write_bytes(b"ID3" + b"\x00" * 64)
            out = pathlib.Path(td) / "usb.img"
            info = build_media_img.pack_directory(src, out)
            self.assertEqual(info["files"], 3)
            self.assertEqual(info["dirs"], 1)
            raw = out.read_bytes()
            # Verify LFN UCS-2 fragment for 夜のドライブ appears in root directory
            self.assertIn("夜の".encode("utf-16le"), raw)
            # Verify deduplicated 8.3 short aliases ~1 and ~2 exist
            self.assertIn(b"~1MP3", raw)
            self.assertIn(b"~2MP3", raw)

    def test_missing_or_empty_dir_raises_clean_error(self):
        """Review Focus #3: missing directory raises ValueError rather than writing corrupt image."""
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td) / "bad.img"
            with self.assertRaises(ValueError):
                build_media_img.pack_directory(pathlib.Path(td) / "does_not_exist", out)
            self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run the test. Check that it fails**

Run `python3 -m unittest tools/tests/test_build_media_img.py -v`.

**Expected result** — FAIL (`ModuleNotFoundError: No module named 'build_media_img'`).

- [ ] **Step 3: Implement `tools/build_media_img.py`**

Implement:
- Dynamic power-of-2 geometry selection (`64 MiB` with `1` sector/cluster up to `256 MiB`/`512 MiB`/`1 GiB`/`2 GiB` with `8` sectors/cluster = `4 KiB` clusters so FAT tables stay small and fast while cluster count always stays `>= 65525` for valid FAT32!).
- VFAT LFN encoder (`_make_lfn_entries(long_name, short_83)`): computes standard FAT 8.3 checksum (`((s & 1) << 7) + (s >> 1) + b`), splits UCS-2 name into 13-char LFN dirents in reverse order with `0x40` last-entry flag, `0x0F` attribute, `0x0000` NUL + `0xFFFF` padding.
- 8.3 alias generator with per-directory collision set (`BASE~1EXT`, `BASE~2EXT`, …).
- Multi-cluster directory allocation (not capped to 1 sector like `media_fixture.py`, so directories with >15 LFN files work seamlessly!).
- Recursive host directory walker skipping hidden dot-files (`.DS_Store`, `._*`) and broken symlinks; enforces `max_bytes` before writing.
- Built-in presets (`sample`: 2 albums + root track with ID3v2.3 + valid 16×16 JPEG `APIC` cover art; `unicode`: CJK/Cyrillic/accented ID3v2.4 UTF-8 tracks; `empty`: blank formatted FAT32).
- CLI printing JSON summary when `--json` is passed.

- [ ] **Step 4: Run unit tests**

Run `python3 -m unittest tools/tests/test_build_media_img.py -v`.

**Expected result** — PASS (3/3 tests green).

- [ ] **Step 5: Commit the changes**

```bash
git add tools/build_media_img.py tools/tests/test_build_media_img.py
git commit -m "tools: add pure-Python FAT32 LFN media image packer for SD/USB"
```

---

## Task 2: Hot-Pluggable QEMU `sd0` Slot & QMP Auto-Wiring (`rcd330.c` + `run_rcd330.sh`)

**Files:**
- Change: `qemu/hw/arm/rcd330.c:235-246,392-397`
- Change: `tools/run_rcd330.sh:545-625`

**Interfaces:**
- Consumes: QEMU `TYPE_SD_CARD`, `blk_new()` (empty `BlockBackend` when no `--sd` drive was supplied), `qdev_set_id()` / `object_property_add_child()`.
- Produces:
  - Stable QOM device ID `sd0` on `uSDHC1`'s `sd-bus` in `-M rcd330` (populated if `--sd` given, empty removable slot otherwise) so QMP `blockdev-insert-medium` / `blockdev-remove-medium` works at any time.
  - `run_rcd330.sh` auto-creates `QMP_SOCK="/tmp/rcd330_qmp_$$.sock"` when `HEADLESS == 0` and `--qmp` was not explicitly passed, removes it in `cleanup()`, and passes `--qmp-sock "$QMP_SOCK"` and `--media-packer "$ROOT_DIR/tools/build_media_img.py"` to `GUI_CMD`.

- [ ] **Step 1: Update `rcd330_attach_sd_card()` in `qemu/hw/arm/rcd330.c` to support an always-present removable `sd0` slot**

In `qemu/hw/arm/rcd330.c`:
```c
#include "sysemu/block-backend.h"

static void rcd330_attach_sd_card(DriveInfo *dinfo, DeviceState *usdhc_dev,
                                  const char *card_id, bool create_empty)
{
    BlockBackend *blk = NULL;
    if (dinfo) {
        blk = blk_by_legacy_dinfo(dinfo);
    } else if (create_empty) {
        blk = blk_new(qemu_get_aio_context(), 0, BLK_PERM_ALL);
    } else {
        return;
    }
    DeviceState *card = qdev_new(TYPE_SD_CARD);
    if (card_id) {
        card->id = g_strdup(card_id);
    }
    qdev_prop_set_drive_err(card, "drive", blk, &error_fatal);
    qdev_realize_and_unref(card, qdev_get_child_bus(usdhc_dev, "sd-bus"),
                           &error_fatal);
}
```
And at lines 392–396:
```c
    /* Always attach removable sd0 on uSDHC1 (mmcblk0) for live QMP insert/eject */
    rcd330_attach_sd_card(drive_get(IF_SD, 0, 0), DEVICE(&s->soc.usdhc[0]),
                          "sd0", true);

    /* Attach optional second SD drive (index=1) to uSDHC2 (mmcblk1) for persistent /pss */
    rcd330_attach_sd_card(drive_get(IF_SD, 0, 1), DEVICE(&s->soc.usdhc[1]),
                          "sd1", false);
```
*(Check on build & boot that `sd_realize()` registers `&sd_block_ops` when `blk` is empty and `sdbus_set_inserted(sdbus, false)` leaves `PRNSTS.CINS = 0` until QMP inserts a medium — Review Focus #4.)*

- [ ] **Step 2: Auto-provision QMP socket in `tools/run_rcd330.sh` for GUI launches**

Before building `QEMU_CMD` `-qmp` (~line 548):
```bash
AUTO_QMP_SOCK=""
if [[ "$HEADLESS" -eq 0 && -z "$QMP_SOCK" ]]; then
    QMP_SOCK="/tmp/rcd330_qmp_$$.sock"
    AUTO_QMP_SOCK="$QMP_SOCK"
fi
```
In `GUI_CMD` (~line 586):
```bash
    --qmp-sock "$QMP_SOCK"
    --media-packer "$ROOT_DIR/tools/build_media_img.py"
```
In `cleanup()` (~line 622):
```bash
    if [[ -n "$AUTO_QMP_SOCK" && -e "$AUTO_QMP_SOCK" ]]; then
        rm -f "$AUTO_QMP_SOCK"
    fi
```

- [ ] **Step 3: Build QEMU and check dry-run + existing media test**

Run:
```bash
./tools/build_qemu.sh
./tools/run_rcd330.sh --dry-run
RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_plan1_tar_runner.py -v
```

**Expected result** — QEMU builds cleanly; `--dry-run` shows `-qmp unix:/tmp/rcd330_qmp_<pid>.sock,server,nowait` and `--qmp-sock` in `GUI_CMD`; existing tests pass.

- [ ] **Step 4: Commit the changes**

```bash
git -C qemu add hw/arm/rcd330.c
git -C qemu commit -m "rcd330: keep uSDHC1 sd0 slot realized for live QMP SD card hot-plug"
git add tools/run_rcd330.sh
git commit -m "tools: auto-wire QMP Unix socket and media packer path to rcd330_gui"
```

---

## Task 3: Qt6 `QmpClient` (`tools/rcd330_gui/src/qmp_client.{h,cpp}`)

**Files:**
- Create: `tools/rcd330_gui/src/qmp_client.h`
- Create: `tools/rcd330_gui/src/qmp_client.cpp`
- Change: `tools/rcd330_gui/CMakeLists.txt:10-33`
- Test: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: `QLocalSocket` (from `Qt6::Network`), `QJsonDocument` / `QJsonObject`.
- Produces:
  - `class QmpClient : public QObject`
    - `void connectToSocket(const QString &socketPath);`
    - `void disconnectFromSocket();`
    - `bool isReady() const;`
    - `void execute(const QString &command, const QJsonObject &args, std::function<void(bool ok, const QJsonObject &reply, const QString &err)> cb);`
    - `void insertSdImage(const QString &imagePath, std::function<void(bool ok, const QString &err)> cb);`
    - `void ejectSd(std::function<void(bool ok, const QString &err)> cb);`
    - `void insertUsbImage(const QString &imagePath, std::function<void(bool ok, const QString &err)> cb);`
    - `void ejectUsb(std::function<void(bool ok, const QString &err)> cb);`
    - Signals: `void readyChanged(bool ready);`, `void qmpEvent(const QString &eventName, const QJsonObject &data);`

- [ ] **Step 1: Add failing Qt6 unit tests in `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add `testQmpClientHandshakeAndHotplug()` using a local `QLocalServer`:
1. Server sends `{"QMP":{"version":{"qemu":{"major":10}},"capabilities":[]}}\n`.
2. Check `QmpClient` sends `{"execute":"qmp_capabilities"}` and emits `readyChanged(true)` upon `{"return":{}}\n`.
3. Call `insertSdImage("/tmp/test_sd.img")`: check QMP receives `blockdev-add` (`node-name: "sdmedia0"`, `driver: "raw"`, `file.driver: "file"`, `file.filename: "/tmp/test_sd.img"`) followed by `blockdev-insert-medium` (`id: "sd0"`, `node-name: "sdmedia0"`).
4. Call `ejectUsb()` after `insertUsbImage(...)`: check QMP sends `device_del` (`id: "usbmedia0"`), **waits** until the mock server emits `{"event":"DEVICE_DELETED","data":{"device":"usbmedia0"}}\n`, and **only then** sends `blockdev-del` (`node-name: "usbmedia0_blk"`) (Review Focus #2).

- [ ] **Step 2: Run the GUI tests. Check for the expected failure**

Run `./tools/build_gui.sh --test`.

**Expected result** — FAIL (`qmp_client.h: No such file or directory`).

- [ ] **Step 3: Implement `QmpClient` (`qmp_client.{h,cpp}`) and add to `CMakeLists.txt`**

Key QMP sequences:
- **Insert SD** (if a previous `sdmedia` node is active, auto-eject first via `blockdev-remove-medium` + `blockdev-del`, then `blockdev-add` with monotonic node-name `sdmedia_<n>` + `blockdev-insert-medium` with `id: "sd0"`).
- **Eject SD**: `blockdev-remove-medium` (`id: "sd0"`) → `blockdev-del` (`node-name: <active_sd_node>`).
- **Insert USB** (if active, auto-eject first): `blockdev-add` (`node-name: usbmedia_<n>`, `driver: "raw"`, `file: {"driver":"file","filename": imagePath}`) → `device_add` (`driver: "usb-storage"`, `id: "usbmedia0"`, `drive: usbmedia_<n>`, `bus: "usb-bus.0"`).
- **Eject USB**: `device_del` (`id: "usbmedia0"`) → wait for `{"event":"DEVICE_DELETED","data":{"device":"usbmedia0"}}` (with a 3 s safety timer) → `blockdev-del` (`node-name: <active_usb_node>`).
- Reconnect timer (500 ms) so if QEMU starts slightly after the GUI, `QmpClient` connects automatically.

- [ ] **Step 4: Build the GUI unit tests. Run them**

Run `./tools/build_gui.sh --test`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/rcd330_gui/CMakeLists.txt tools/rcd330_gui/src/qmp_client.{h,cpp} \
        tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add async QmpClient for live SD card and USB drive hot-plug"
```

---

## Task 4: Qt6 `MediaStorageTab` (`tools/rcd330_gui/src/media_storage_tab.{h,cpp}`)

**Files:**
- Create: `tools/rcd330_gui/src/media_storage_tab.h`
- Create: `tools/rcd330_gui/src/media_storage_tab.cpp`
- Change: `tools/rcd330_gui/CMakeLists.txt:10-33`
- Change: `tools/rcd330_gui/src/main.cpp:130-168`
- Change: `tools/rcd330_gui/src/main_window.h:1-70`
- Change: `tools/rcd330_gui/src/main_window.cpp:145-215`
- Test: `tools/rcd330_gui/tests/test_rcd330_gui.cpp`

**Interfaces:**
- Consumes: `QmpClient` (`insertSdImage`, `ejectSd`, `insertUsbImage`, `ejectUsb`, `readyChanged`), `GuiConfig::qmpSock`, `GuiConfig::mediaPackerScript`, `tools/build_media_img.py`.
- Produces:
  - `MediaStorageTab` docked as `"Media (SD / USB)"` tab in `MainWindow` with two side-by-side slot cards:
    - **SD Card (`mmcblk0` / `sd0`)**: Folder path + **Browse...** (`QFileDialog::getExistingDirectory`), **Preset** combo (`Sample MP3 Library`, `Unicode & CJK Tags`, `Empty FAT32`), **Insert / Swap SD** button, **Eject SD** button, status label (`"Ejected"` / `"Packing..."` / `"Inserted: 64 MiB (5 files)"`).
    - **USB Drive (`usb-storage`)**: Same controls for `usb_live.img` under `build/media/` (Review Focus #5: fixed slot filenames so swaps reuse disk space).
  - Runs `python3 <mediaPackerScript> --json --output <slot_img> (--dir <folder> | --preset <preset>)` via `QProcess`; on non-zero exit, displays stderr cleanly without touching any currently-inserted drive (Review Focus #3).

- [ ] **Step 1: Add failing Qt6 unit test in `tools/rcd330_gui/tests/test_rcd330_gui.cpp`**

Add `testMediaStorageTabPackAndInsert()` that instantiates `MediaStorageTab` against a mock `QLocalServer` QMP endpoint and real `tools/build_media_img.py`, triggers **Insert SD** with preset `"sample"` into a temp output dir, verifies `QProcess` packs a valid power-of-2 `.img` and `QmpClient` sends `blockdev-add` + `blockdev-insert-medium`, then clicks **Eject SD** and verifies `blockdev-remove-medium` + `blockdev-del`.

- [ ] **Step 2: Run the GUI tests. Check for the expected failure**

Run `./tools/build_gui.sh --test`.

**Expected result** — FAIL (`media_storage_tab.h` not found).

- [ ] **Step 3: Implement `MediaStorageTab`, add `--qmp-sock`/`--media-packer` to `main.cpp`, and wire into `MainWindow`**

- Add `QString qmpSock;` and `QString mediaPackerScript;` to `GuiConfig` in `main_window.h`.
- Parse `--qmp-sock` and `--media-packer` in `main.cpp` (defaulting `mediaPackerScript` to `../../tools/build_media_img.py` relative to binary, matching `codingScript`).
- Own `QmpClient m_qmp;` in `MainWindow`, connect `m_qmp.connectToSocket(m_cfg.qmpSock)` when non-empty, and add `m_mediaTab = new MediaStorageTab(&m_qmp, m_cfg.mediaPackerScript, m_dock); m_dock->addTab(m_mediaTab, "Media (SD / USB)");`.

- [ ] **Step 4: Build the GUI unit tests. Run them**

Run `./tools/build_gui.sh --test`.

**Expected result** — PASS.

- [ ] **Step 5: Commit the changes**

```bash
git add tools/rcd330_gui/CMakeLists.txt tools/rcd330_gui/src/media_storage_tab.{h,cpp} \
        tools/rcd330_gui/src/main.cpp tools/rcd330_gui/src/main_window.{h,cpp} \
        tools/rcd330_gui/tests/test_rcd330_gui.cpp
git commit -m "gui: add Media (SD / USB) tab with async folder-to-FAT32 packer and live QMP hot-plug"
```

---

## Task 5: End-to-End Live SD & USB Hot-Plug QEMU Tests (`tools/tests/test_live_sd_usb_media.py`)

**Files:**
- Create: `tools/tests/test_live_sd_usb_media.py`

**Interfaces:**
- Consumes: `tools/build_media_img.py`, `./tools/run_rcd330.sh --headless --qmp <sock> --cmd-sock <sock>` (with and without `--pss-img`).
- Produces: Automated regression test suite verifying live kernel + `opt/media` detection of hot-plugged SD and USB volumes.

- [ ] **Step 1: Write `tools/tests/test_live_sd_usb_media.py`**

Implement 3 test cases:
1. `test_live_sd_insert_swap_and_eject`: Boot `5624_vw` headless with `--qmp` and **no** `--sd` flag. Check boot completes cleanly with no `/dev/mmcblk0p1` (Review Focus #4). Pack `sample` preset via `build_media_img.py`, send QMP `blockdev-add` + `blockdev-insert-medium(id="sd0")`, wait for Linux `mmcblk0p1` mount and `opt/media` SD detection; then eject via `blockdev-remove-medium` + `blockdev-del`, check unmount, and insert `unicode` preset to check live swap!
2. `test_live_usb_insert_and_eject_alongside_pss`: Boot `5624_vw` headless with `--pss-img` + `--qmp` and **no** `--usb` flag; hot-plug a packed host folder with LFN/Unicode MP3s via QMP `blockdev-add` + `device_add(usb-storage, id="usbmedia0", bus="usb-bus.0")`, check `/pss1`/`/pss2` remain untouched while the new USB drive mounts and exposes all LFN filenames cleanly; then `device_del` → wait for `DEVICE_DELETED` → `blockdev-del` and check clean removal.
3. `test_cold_boot_with_sd_flag_still_ejectable`: Boot with `--sd <sample.img>` + `--qmp`, check immediate mount at boot and clean live eject via `blockdev-remove-medium(id="sd0")`.

- [ ] **Step 2: Run the full verification suite**

Run:
```bash
python3 -m unittest tools/tests/test_build_media_img.py -v
./tools/build_qemu.sh
./tools/build_gui.sh --test
RCD330_QEMU_TESTS=1 python3 -m unittest tools/tests/test_live_sd_usb_media.py tools/tests/test_hmi_media.py -v
```

**Expected result** — All unit, GUI, and QEMU tests PASS.

- [ ] **Step 3: Commit the changes**

```bash
git add tools/tests/test_live_sd_usb_media.py
git commit -m "test: add end-to-end live QMP SD and USB media hot-plug tests"
```
