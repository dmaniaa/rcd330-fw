#!/usr/bin/env python3
"""Create a 33 MiB FAT32 superfloppy image for persistent /pss storage."""

import argparse
import os
import pathlib
import struct
import sys

BYTES_PER_SEC = 512
SEC_PER_CLUS = 1
RESERVED_SEC = 32
NUM_FATS = 2
TOTAL_SEC = 67584  # 33 MiB (66496 data clusters >= 65525 FAT32 minimum)
FAT_SZ = 528
ROOT_CLUS = 2
FSINFO_SEC = 1
BK_BOOT_SEC = 6
VOL_LABEL = b"RCD330_PSS "
FS_TYPE = b"FAT32   "


def build_boot_sector() -> bytes:
    sec = bytearray(BYTES_PER_SEC)
    sec[0:3] = b"\xeb\x58\x90"
    sec[3:11] = b"MSWIN4.1"
    struct.pack_into(
        "<HBHBHHBHHHIII",
        sec,
        0x0B,
        BYTES_PER_SEC,
        SEC_PER_CLUS,
        RESERVED_SEC,
        NUM_FATS,
        0,          # BPB_RootEntCnt (0 for FAT32)
        0,          # BPB_TotSec16 (0 for FAT32)
        0xF8,       # BPB_Media
        0,          # BPB_FATSz16 (0 for FAT32)
        32,         # BPB_SecPerTrk
        64,         # BPB_NumHeads
        0,          # BPB_HiddSec (0 for superfloppy)
        TOTAL_SEC,  # BPB_TotSec32
        FAT_SZ,     # BPB_FATSz32
    )
    struct.pack_into(
        "<HHIHH",
        sec,
        0x28,
        0,            # BPB_ExtFlags
        0,            # BPB_FSVer
        ROOT_CLUS,    # BPB_RootClus
        FSINFO_SEC,   # BPB_FSInfo
        BK_BOOT_SEC,  # BPB_BkBootSec
    )
    struct.pack_into("<BBB I", sec, 0x40, 0x80, 0, 0x29, 0x52434433)
    sec[0x47:0x52] = VOL_LABEL
    sec[0x52:0x5A] = FS_TYPE
    sec[510:512] = b"\x55\xaa"
    return bytes(sec)


def build_fsinfo_sector() -> bytes:
    data_sec = TOTAL_SEC - RESERVED_SEC - NUM_FATS * FAT_SZ
    sec = bytearray(BYTES_PER_SEC)
    struct.pack_into("<I", sec, 0x000, 0x41615252)
    struct.pack_into("<III", sec, 0x1E4, 0x61417272, data_sec - 1, 3)
    struct.pack_into("<I", sec, 0x1FC, 0xAA550000)
    return bytes(sec)


def create_pss_fat32(dst_path: pathlib.Path) -> None:
    if dst_path.exists():
        raise FileExistsError(f"Refusing to overwrite existing image: {dst_path}")
    dst_path.parent.mkdir(parents=True, exist_ok=True)

    boot = build_boot_sector()
    fsinfo = build_fsinfo_sector()
    fat_header = struct.pack("<3I", 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF)
    root_vol_entry = VOL_LABEL + b"\x08" + b"\x00" * 20

    total_bytes = TOTAL_SEC * BYTES_PER_SEC
    fat1_off = RESERVED_SEC * BYTES_PER_SEC
    fat2_off = (RESERVED_SEC + FAT_SZ) * BYTES_PER_SEC
    root_off = (RESERVED_SEC + NUM_FATS * FAT_SZ) * BYTES_PER_SEC

    tmp_path = dst_path.with_name(f".{dst_path.name}.tmp.{os.getpid()}")
    try:
        with open(tmp_path, "wb") as f:
            f.truncate(total_bytes)
            f.seek(0)
            f.write(boot)
            f.seek(FSINFO_SEC * BYTES_PER_SEC)
            f.write(fsinfo)
            f.seek(BK_BOOT_SEC * BYTES_PER_SEC)
            f.write(boot)
            f.seek((BK_BOOT_SEC + 1) * BYTES_PER_SEC)
            f.write(fsinfo)
            f.seek(fat1_off)
            f.write(fat_header)
            f.seek(fat2_off)
            f.write(fat_header)
            f.seek(root_off)
            f.write(root_vol_entry)
            f.flush()
            os.fsync(f.fileno())
        if dst_path.exists():
            raise FileExistsError(f"Refusing to overwrite existing image: {dst_path}")
        os.replace(tmp_path, dst_path)
    except Exception:
        try:
            if tmp_path.exists():
                tmp_path.unlink()
        except OSError:
            pass
        raise


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", help="Destination FAT32 image path")
    args = parser.parse_args(argv)
    create_pss_fat32(pathlib.Path(args.path))
    return 0


if __name__ == "__main__":
    sys.exit(main())
