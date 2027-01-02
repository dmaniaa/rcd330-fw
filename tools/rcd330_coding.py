#!/usr/bin/env python3
"""
VW RCD 330 Headunit Coding Model, PSS Generator & Persistence Helper.

Shared by tools/rcd330_gui (native UI & live VIP sync) and
tools/build_rootfs.sh (offline /pss1 & /pss2 pre-seeding).

Reference: docs/coding.md (verified against vipImage.bin + Linux userspace).
"""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import re
import struct
import sys
import tarfile
import zlib
from typing import Any

PLATFORM_PQ = 1
PLATFORM_MQB = 2
BRAND_SKODA = 1
BRAND_VW = 2
CAN_HS = 1
CAN_LS = 2

OPS_MODES: dict[str, tuple[int, int, int, int]] = {
    "OFF": (0, 0, 0, 0),
    "4K": (0, 4, 0, 0),
    "8K": (4, 4, 0, 0),
    "360": (4, 4, 4, 4),
}

SYSTEM_LANGUAGES: dict[str, int] = {
    "en_US": 0,
    "zh_CN": 1,
    "pt_BR": 2,
    "de_DE": 2,
    "ru_RU": 3,
    "es_MX": 4,
}

PQ_VEHICLES: dict[int, str] = {
    1: "VW321",
    2: "VW310",
    3: "VW351",
    4: "VW350",
    5: "VW411",
    6: "SK350 (Skoda)",
    7: "SK316 (Skoda)",
    8: "VW351 (Alt)",
    9: "VW321 (Alt)",
    10: "VW361",
    11: "VW463",
    12: "VW320",
    13: "VW218",
    14: "VW210",
    15: "VW250",
    16: "VW251",
    17: "VW361 (Alt)",
    18: "VN417",
    19: "VW370 (Golf/Jetta)",
    20: "SK351 (Skoda Octavia)",
    21: "SK260 (Skoda)",
    22: "SK251 (Skoda)",
    23: "VW251 (Alt)",
    24: "VW230",
    25: "VW231",
    26: "VW237",
}

MQB_VEHICLES: dict[int, str] = {
    0x32: "VW313",
    0x33: "VW326",
    0x34: "VW378",
    0x35: "SK371 (Skoda)",
    0x36: "SK326 (Skoda)",
    0x37: "SK481 (Skoda)",
    0x38: "VW370 (Golf 7)",
    0x39: "VW481",
    0x3A: "VW370 (Alt)",
    0x3E: "VW372",
    0x43: "SK326 (Alt)",
    0x44: "VW270",
    0x45: "VW271",
    0x46: "VW371",
    0x47: "VW276",
    0x48: "VW331",
    0x4B: "SK372 (Skoda)",
    0x4C: "VW483",
    0x4D: "VW421",
    0x4E: "VW331 (Alt)",
    0x4F: "VW330",
    0x50: "VW316",
    0x51: "VW326 (Alt)",
    0x52: "VW216",
}

_LOGO_VARIANTS = [
    "Normal VW",
    "Twin Drive",
    "GTD",
    "GTI",
    "BlueMotion",
    "e-Golf",
    "R-Line",
    "R",
    "Alltrack",
    "GTE",
    "Beats Audio",
    "Dynaudio",
]
_LOGO_REGIONS = ["ASIA", "NAR", "EU"]
_LOGO_FILENAMES = [
    "Startscreen_Normal.png",
    "Startscreen_Twin_Drive.png",
    "Startscreen_GTD.png",
    "Startscreen_GTI.png",
    "Startscreen_Blue_Motion.png",
    "Startscreen_E_Golf.png",
    "Startscreen_R_Line.png",
    "Startscreen_R.png",
    "Startscreen_Alltrack.png",
    "Startscreen_GTE.png",
    "Startscreen_Beats_Audio.png",
    "Startscreen_Dynaudio.png",
]
BOOTLOGO_WIDTH = 800
BOOTLOGO_HEIGHT = 480
BOOTLOGO_PIXEL_BYTES = BOOTLOGO_WIDTH * BOOTLOGO_HEIGHT * 4
BOOTLOGO_BLOB_SIZE = BOOTLOGO_PIXEL_BYTES + 4
MQB_BOOTLOGOS: dict[int, str] = {
    r * 12 + v: f"{region} — {name}"
    for r, region in enumerate(_LOGO_REGIONS)
    for v, name in enumerate(_LOGO_VARIANTS)
}

# Valid under vipImage.bin 0x1f48a:
# B0=0E (MLink+CarPlay+AA), B1=00 (int amp), B2=04 (4 ch), B3=40 (BT ON, RVC ON),
# B4=04 (F+R tweeters), B5=00, B6=13 (VW370) / 14 (SK351)
DEFAULT_PQ_CODING_VW = "0E000440040013"
DEFAULT_PQ_CODING_SKODA = "0E000440040014"
DEFAULT_MQB_CODING = "027300000000000000000000000000002F0018100000000000"


def crc16_ccitt_false(data: bytes) -> int:
    """CRC-16/CCITT-FALSE (poly=0x1021, init=0xFFFF) matching opt/pss 0x10ac0."""
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def build_pss_block(
    payload: bytes,
    data_len: int = 25,
    client_tag: int = 0,
    counter: int = 1,
) -> bytes:
    """Build a valid 8-byte BE header + data_len payload .pss binary block."""
    padded = payload[:data_len].ljust(data_len, b"\x00")
    crc = crc16_ccitt_false(padded)
    header = struct.pack(">HHBHB", crc, data_len, client_tag & 0xFF, counter & 0xFFFF, 0)
    return header + padded


def validate_pq_coding(raw: bytes) -> list[str]:
    """Validate 7-byte PQ coding against vipImage.bin 0x1f48a exact rules."""
    errors: list[str] = []
    if len(raw) != 7:
        return [f"PQ coding must be 7 bytes (got {len(raw)})"]
    b0, b1, b2, b3, b4, b5, b6 = raw
    if sum(raw) == 0:
        errors.append("All-zero coding is rejected by VIP (DTC 01042)")
    if b0 & 0xE0:
        errors.append(f"Byte 0 (0x{b0:02X}): bits 7:5 must be 0")
    if b1 not in (0x00, 0x02):
        errors.append(f"Byte 1 (0x{b1:02X}): must be 0x00 (internal amp) or 0x02 (external SoundSystem)")
    elif b1 == 0x02:
        if b2 != 0x00:
            errors.append(f"Byte 2 (0x{b2:02X}): must be 0x00 when Byte 1 is 0x02 (SoundSystem)")
        if b4 > 0x01:
            errors.append(f"Byte 4 (0x{b4:02X}): must be 0x00..0x01 when Byte 1 is 0x02")
    else:
        if b2 not in (0x02, 0x04):
            errors.append(f"Byte 2 (0x{b2:02X}): must be 0x02 (2 spk) or 0x04 (4 spk) when Byte 1 is 0x00")
        elif b2 == 0x02 and b4 > 0x02:
            errors.append(f"Byte 4 (0x{b4:02X}): must be 0x00..0x02 when Byte 2 is 0x02")
        elif b2 == 0x04 and b4 > 0x04:
            errors.append(f"Byte 4 (0x{b4:02X}): must be 0x00..0x04 when Byte 2 is 0x04")
    if b3 & 0x9D:
        errors.append(f"Byte 3 (0x{b3:02X}): only bits 1 (ext mic), 5 (BT disable), 6 (RVC) allowed (NRC 0x31)")
    if b5 != 0x00:
        errors.append(f"Byte 5 (0x{b5:02X}): must be 0x00 (NRC 0x31)")
    if b6 >= 0x40:
        errors.append(f"Byte 6 (0x{b6:02X}): must be 0x00..0x3F")
    return errors


def default_coding_config(fw_id: str = "") -> dict[str, Any]:
    upper = fw_id.upper()
    is_skoda = "SKODA" in upper
    is_mqb = any(
        tok in upper
        for tok in ("MQB", "CR222", "280B", "280C", "5532", "5712", "5GD035", "5814", "RCD780")
    )
    if is_mqb:
        is_280c = any(tok in upper for tok in ("280C", "CR222", "8.5.9", "5712", "5814", "RCD780"))
        return {
            "platform": "MQB",
            "brand": "SKODA" if is_skoda else "VW",
            "can_speed": "HS",
            "part_number": "5GD035280C " if is_280c else "5GD035280B ",
            "vehicle_mqb": 0x35 if is_skoda else 0x38,
            "speakers": 4,
            "ops_mode": "8K",
            "eng_mode": False,
            "language": "auto",
            "coding_hex": DEFAULT_MQB_CODING,
        }
    return {
        "platform": "PQ",
        "brand": "SKODA" if is_skoda else "VW",
        "can_speed": "HS",
        "part_number": "6RD035187B ",
        "vehicle_mqb": 0x35 if is_skoda else 0x38,
        "speakers": 4,
        "ops_mode": "8K",
        "eng_mode": False,
        "language": "auto",
        "coding_hex": DEFAULT_PQ_CODING_SKODA if is_skoda else DEFAULT_PQ_CODING_VW,
    }


def _clean_hex(hex_str: str, expected_bytes: int, fallback_hex: str) -> str:
    cleaned = re.sub(r"[^0-9A-Fa-f]", "", str(hex_str or "")).upper()
    if not cleaned or len(cleaned) % 2 != 0:
        cleaned = fallback_hex
    raw = bytes.fromhex(cleaned)
    if len(raw) < expected_bytes:
        raw = raw.ljust(expected_bytes, b"\x00")
    elif len(raw) > expected_bytes:
        raw = raw[:expected_bytes]
    return raw.hex().upper()


def normalize_coding_config(cfg: dict[str, Any] | None, fw_id: str = "") -> dict[str, Any]:
    base = default_coding_config(fw_id)
    if not isinstance(cfg, dict):
        return base

    plat = str(cfg.get("platform", base["platform"])).upper()
    if plat not in ("PQ", "MQB"):
        plat = "PQ"

    brand = str(cfg.get("brand", base["brand"])).upper()
    if brand not in ("VW", "SKODA"):
        brand = base["brand"]

    can_speed = str(cfg.get("can_speed", base["can_speed"])).upper()
    if can_speed not in ("HS", "LS"):
        can_speed = "HS"

    part_raw = str(cfg.get("part_number", base["part_number"]))
    part_ascii = "".join(ch if 32 <= ord(ch) < 127 else " " for ch in part_raw)
    part_number = part_ascii[:11].ljust(11, " ")

    try:
        vehicle_mqb = int(cfg.get("vehicle_mqb", base["vehicle_mqb"]))
    except (TypeError, ValueError):
        vehicle_mqb = base["vehicle_mqb"]
    if vehicle_mqb not in MQB_VEHICLES:
        vehicle_mqb = 0x38

    try:
        speakers = int(cfg.get("speakers", base["speakers"]))
    except (TypeError, ValueError):
        speakers = 4
    speakers = 2 if speakers == 2 else 4

    ops_mode = str(cfg.get("ops_mode", base["ops_mode"])).upper()
    if ops_mode not in OPS_MODES:
        ops_mode = "8K"

    eng_mode = bool(cfg.get("eng_mode", base["eng_mode"]))

    lang_raw = str(cfg.get("language", base["language"]))
    language = lang_raw if (lang_raw == "auto" or lang_raw in SYSTEM_LANGUAGES) else "auto"

    expected_bytes = 7 if plat == "PQ" else 25
    fallback_hex = (
        (DEFAULT_PQ_CODING_SKODA if brand == "SKODA" else DEFAULT_PQ_CODING_VW)
        if plat == "PQ"
        else DEFAULT_MQB_CODING
    )
    coding_hex = _clean_hex(cfg.get("coding_hex", fallback_hex), expected_bytes, fallback_hex)

    # On PQ, keep speakers consistent with Byte 2 if internal amp (b1 == 0)
    if plat == "PQ":
        raw = bytes.fromhex(coding_hex)
        if raw[1] == 0x00 and raw[2] in (0x02, 0x04):
            speakers = raw[2]

    return {
        "platform": plat,
        "brand": brand,
        "can_speed": can_speed,
        "part_number": part_number,
        "vehicle_mqb": vehicle_mqb,
        "speakers": speakers,
        "ops_mode": ops_mode,
        "eng_mode": eng_mode,
        "language": language,
        "coding_hex": coding_hex,
    }


def decode_coding_fields(cfg: dict[str, Any]) -> dict[str, Any]:
    norm = normalize_coding_config(cfg)
    raw = bytes.fromhex(norm["coding_hex"])
    if norm["platform"] == "PQ":
        b0, b1, b2, b3, b4, _b5, b6 = raw
        return {
            "bt_enabled": (b3 & 0x20) == 0,
            "rvc_enabled": (b3 & 0x40) != 0,
            "ext_mic_enabled": (b3 & 0x02) != 0,
            "ext_amp_enabled": b1 == 0x02,
            "treble_mon": b4,
            "mirrorlink_enabled": (b0 & 0x02) != 0,
            "carplay_enabled": (b0 & 0x04) != 0,
            "android_auto_enabled": (b0 & 0x08) != 0,
            "carlife_enabled": (b0 & 0x10) != 0,
            "vehicle_pq": b6 & 0x3F,
            "am_disabled": False,
            "bt_coding_byte": 0x2F if (b3 & 0x20) == 0 else 0x00,
            "bootlogo_id": 0x18,
            "driving_lock": False,
            "driving_lock_handbrake": False,
            "validation_warnings": validate_pq_coding(raw),
        }
    b14 = raw[14]
    b16 = raw[16]
    b18 = raw[18]
    b19 = raw[19]
    b23 = raw[23]
    return {
        "bt_enabled": (b16 & 0x01) != 0,
        "rvc_enabled": (b19 & 0x10) != 0,
        "ext_mic_enabled": False,
        "ext_amp_enabled": False,
        "treble_mon": 0,
        "mirrorlink_enabled": True,
        "carplay_enabled": True,
        "android_auto_enabled": True,
        "carlife_enabled": False,
        "vehicle_pq": raw[6] & 0x3F,
        "am_disabled": (b14 & 0x02) != 0,
        "bt_coding_byte": b16,
        "bootlogo_id": b18,
        "driving_lock": (b23 & 0x01) != 0,
        "driving_lock_handbrake": (b23 & 0x04) != 0,
        "validation_warnings": [],
    }


def apply_coding_update(current_cfg: dict[str, Any], update: dict[str, Any], fw_id: str = "") -> dict[str, Any]:
    """Merge a UI/API update (either raw coding_hex or structured fields) into a normalized config."""
    prev = normalize_coding_config(current_cfg, fw_id)
    merged = dict(prev)

    for key in ("platform", "brand", "can_speed", "part_number", "vehicle_mqb", "speakers", "ops_mode", "eng_mode", "language"):
        if key in update:
            merged[key] = update[key]

    new_plat = str(merged.get("platform", "PQ")).upper()
    if new_plat not in ("PQ", "MQB"):
        new_plat = "PQ"
    merged["platform"] = new_plat

    if "coding_hex" in update and update["coding_hex"] is not None:
        merged["coding_hex"] = update["coding_hex"]
    elif new_plat != prev["platform"]:
        old_fields = decode_coding_fields(prev)
        merged["coding_hex"] = (
            (DEFAULT_PQ_CODING_SKODA if merged["brand"] == "SKODA" else DEFAULT_PQ_CODING_VW)
            if new_plat == "PQ"
            else DEFAULT_MQB_CODING
        )
        update = dict(update)
        update.setdefault("bt_enabled", old_fields["bt_enabled"])
        update.setdefault("rvc_enabled", old_fields["rvc_enabled"])

    norm = normalize_coding_config(merged, fw_id)
    buf = bytearray(bytes.fromhex(norm["coding_hex"]))

    if norm["platform"] == "PQ":
        if "mirrorlink_enabled" in update:
            buf[0] = (buf[0] | 0x02) if update["mirrorlink_enabled"] else (buf[0] & ~0x02)
        if "carplay_enabled" in update:
            buf[0] = (buf[0] | 0x04) if update["carplay_enabled"] else (buf[0] & ~0x04)
        if "android_auto_enabled" in update:
            buf[0] = (buf[0] | 0x08) if update["android_auto_enabled"] else (buf[0] & ~0x08)
        if "carlife_enabled" in update:
            buf[0] = (buf[0] | 0x10) if update["carlife_enabled"] else (buf[0] & ~0x10)
        if "ext_amp_enabled" in update:
            if update["ext_amp_enabled"]:
                buf[1] = 0x02
                buf[2] = 0x00
                if buf[4] > 0x01:
                    buf[4] = 0x01
            else:
                buf[1] = 0x00
                spk = 2 if int(update.get("speakers", norm["speakers"])) == 2 else 4
                buf[2] = spk
                if buf[4] > spk:
                    buf[4] = spk
        elif "speakers" in update and buf[1] == 0x00:
            spk = 2 if int(update["speakers"]) == 2 else 4
            buf[2] = spk
            if buf[4] > spk:
                buf[4] = spk
        if "treble_mon" in update:
            max_tr = 1 if buf[1] == 0x02 else (2 if buf[2] == 0x02 else 4)
            buf[4] = max(0, min(max_tr, int(update["treble_mon"])))
        if "ext_mic_enabled" in update:
            buf[3] = (buf[3] | 0x02) if update["ext_mic_enabled"] else (buf[3] & ~0x02)
        if "bt_enabled" in update:
            # PQ Byte 3 bit 5 is INVERTED: 0 = BT enabled, 1 = BT disabled
            buf[3] = (buf[3] & ~0x20) if update["bt_enabled"] else (buf[3] | 0x20)
        if "rvc_enabled" in update:
            buf[3] = (buf[3] | 0x40) if update["rvc_enabled"] else (buf[3] & ~0x40)
        if "vehicle_pq" in update:
            veh = max(0, min(26, int(update["vehicle_pq"])))
            buf[6] = (buf[6] & 0xC0) | (veh & 0x3F)
        # Re-sync speaker count from B2 when internal amp
        if buf[1] == 0x00 and buf[2] in (0x02, 0x04):
            norm["speakers"] = buf[2]
    else:
        if "am_disabled" in update:
            buf[14] = (buf[14] | 0x02) if update["am_disabled"] else (buf[14] & ~0x02)
        if "bt_coding_byte" in update:
            buf[16] = int(update["bt_coding_byte"]) & 0xFF
        if "bt_enabled" in update:
            if update["bt_enabled"]:
                buf[16] = (buf[16] | 0x0F) if (buf[16] & 0x0F) == 0 else (buf[16] | 0x01)
            else:
                buf[16] &= ~0x01
        if "bootlogo_id" in update:
            buf[18] = max(0, min(0x23, int(update["bootlogo_id"])))
        if "rvc_enabled" in update:
            buf[19] = (buf[19] | 0x10) if update["rvc_enabled"] else (buf[19] & ~0x10)
        if "driving_lock" in update:
            buf[23] = (buf[23] | 0x01) if update["driving_lock"] else (buf[23] & ~0x01)
        if "driving_lock_handbrake" in update:
            buf[23] = (buf[23] | 0x04) if update["driving_lock_handbrake"] else (buf[23] & ~0x04)

    norm["coding_hex"] = bytes(buf).hex().upper()
    return norm


def load_coding_config(path: str | pathlib.Path | None, fw_id: str = "") -> dict[str, Any]:
    if not path:
        return default_coding_config(fw_id)
    p = pathlib.Path(path)
    if not p.is_file():
        return default_coding_config(fw_id)
    try:
        data = json.loads(p.read_text(encoding="utf-8"))
        return normalize_coding_config(data, fw_id)
    except (OSError, json.JSONDecodeError):
        return default_coding_config(fw_id)


def save_coding_config(path: str | pathlib.Path, cfg: dict[str, Any], fw_id: str = "") -> dict[str, Any]:
    norm = normalize_coding_config(cfg, fw_id)
    p = pathlib.Path(path)
    p.parent.mkdir(parents=True, exist_ok=True)
    tmp = p.with_suffix(p.suffix + ".tmp")
    tmp.write_text(json.dumps(norm, indent=2) + "\n", encoding="utf-8")
    os.replace(tmp, p)
    return norm


def vip_commands_for_coding(cfg: dict[str, Any], apply_live: bool = True) -> list[str]:
    norm = normalize_coding_config(cfg)
    plat_id = PLATFORM_PQ if norm["platform"] == "PQ" else PLATFORM_MQB
    brand_id = BRAND_SKODA if norm["brand"] == "SKODA" else BRAND_VW
    can_id = CAN_HS if norm["can_speed"] == "HS" else CAN_LS
    veh_byte = (bytes.fromhex(norm["coding_hex"])[6] & 0x3F) if plat_id == PLATFORM_PQ else norm["vehicle_mqb"]
    part_token = norm["part_number"].strip() or "6RD035187B"
    nf, nr, nright, nleft = OPS_MODES[norm["ops_mode"]]
    coding_verb = "CODING" if apply_live else "CODING_SYNC"
    eng_val = 1 if norm.get("eng_mode") else 0
    return [
        f"VRM {plat_id} {brand_id} {veh_byte} {can_id} {part_token}",
        f"OPS_CFG {nf} {nr} {nright} {nleft}",
        f"SPEAKERS {norm['speakers']}",
        f"ENGMODE {eng_val}",
        f"{coding_verb} {norm['coding_hex']}",
    ]


def _update_stdplus_ini(ini_path: pathlib.Path, cfg: dict[str, Any]) -> None:
    fields = decode_coding_fields(cfg)
    bt_val = 1 if fields["bt_enabled"] else 0
    rvc_val = 1 if fields["rvc_enabled"] else 0
    codings_mask = bt_val | (rvc_val << 1)

    sections: dict[str, list[tuple[str, str]]] = {}
    section_order: list[str] = []
    cur_sec = ""

    if ini_path.is_file():
        raw_lines = ini_path.read_text(encoding="latin-1").splitlines()
    else:
        raw_lines = []

    for line in raw_lines:
        s = line.strip()
        if s.startswith("[") and s.endswith("]"):
            cur_sec = s[1:-1].strip()
            if cur_sec not in sections:
                sections[cur_sec] = []
                section_order.append(cur_sec)
        elif "=" in line and cur_sec:
            k, v = line.split("=", 1)
            sections[cur_sec].append((k.strip(), v.strip()))

    def set_kv(sec: str, key: str, value: str) -> None:
        if sec not in sections:
            sections[sec] = []
            section_order.append(sec)
        entries = sections[sec]
        for idx, (ek, _) in enumerate(entries):
            if ek == key:
                entries[idx] = (key, value)
                return
        entries.append((key, value))

    set_kv("CODING", "BT", str(bt_val))
    set_kv("CODING", "RVC", str(rvc_val))
    set_kv("CODING", "CODINGS", str(codings_mask))
    set_kv("VIP", "PLAT", cfg["platform"])
    set_kv("VIP", "BRAND", cfg["brand"])
    set_kv("VIP", "CANSPEED", cfg["can_speed"])
    set_kv("VIP", "PARTSTR", cfg["part_number"])

    out_lines: list[str] = []
    for sec in section_order:
        out_lines.append(f"[{sec}]")
        for k, v in sections[sec]:
            out_lines.append(f"{k}={v}")
    ini_path.parent.mkdir(parents=True, exist_ok=True)
    ini_path.write_text("\n".join(out_lines) + "\n", encoding="latin-1")


def _decode_png_to_bgra(png_bytes: bytes) -> tuple[int, int, bytes]:
    """Decode an 8-bit non-interlaced RGB/RGBA PNG into top-down 32bpp BGRA bytes."""
    if len(png_bytes) < 33 or png_bytes[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("Invalid PNG header")
    pos = 8
    idat = bytearray()
    width = height = bit_depth = color_type = interlace = 0
    while pos + 12 <= len(png_bytes):
        length, ctype = struct.unpack(">I4s", png_bytes[pos:pos + 8])
        data_end = pos + 8 + length
        if data_end + 4 > len(png_bytes):
            raise ValueError("Truncated PNG chunk")
        chunk = png_bytes[pos + 8:data_end]
        pos = data_end + 4
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _comp, _flt, interlace = struct.unpack(
                ">IIBBBBB", chunk[:13]
            )
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break
    if bit_depth != 8 or color_type not in (2, 6) or interlace != 0:
        raise ValueError(
            f"Unsupported PNG format: {width}x{height} bd={bit_depth} ct={color_type} interlace={interlace}"
        )
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    if len(raw) < height * (stride + 1):
        raise ValueError("Truncated PNG image data")

    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    alpha_row = b"\xff" * width
    for y in range(height):
        off = y * (stride + 1)
        ftype = raw[off]
        row = bytearray(raw[off + 1:off + 1 + stride])
        if ftype == 1:
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(bpp):
                row[i] = (row[i] + (prev[i] >> 1)) & 0xFF
            for i in range(bpp, stride):
                row[i] = (row[i] + ((row[i - bpp] + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa = abs(p - a)
                pb = abs(p - b)
                pc = abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        elif ftype != 0:
            raise ValueError(f"Unknown PNG filter type: {ftype}")

        dst = y * width * 4
        dst_end = dst + width * 4
        if bpp == 3:
            out[dst:dst_end:4] = row[2::3]
            out[dst + 1:dst_end:4] = row[1::3]
            out[dst + 2:dst_end:4] = row[0::3]
            out[dst + 3:dst_end:4] = alpha_row
        else:
            out[dst:dst_end:4] = row[2::4]
            out[dst + 1:dst_end:4] = row[1::4]
            out[dst + 2:dst_end:4] = row[0::4]
            out[dst + 3:dst_end:4] = row[3::4]
        prev = row
    return width, height, bytes(out)


def bootlogo_xor_checksum(pixel_bytes: bytes) -> int:
    """Compute stock opt/hmi 0x1fb9b8 / U-Boot XOR checksum over 32-bit BGRA pixels."""
    xor_val = 0
    for (word,) in struct.iter_unpack("<I", pixel_bytes):
        xor_val ^= word
    return xor_val & 0xFFFFFFFF


def is_valid_bootlogo_blob(blob: bytes) -> bool:
    if len(blob) != BOOTLOGO_BLOB_SIZE:
        return False
    stored, = struct.unpack("<I", blob[BOOTLOGO_PIXEL_BYTES:])
    return bootlogo_xor_checksum(blob[:BOOTLOGO_PIXEL_BYTES]) == stored


def build_mtd5_logo_blob_from_png(png_path: str | pathlib.Path) -> bytes:
    """Convert an 800x480 Startscreen PNG into the stock 1,536,004-byte mtd5 slot blob."""
    width, height, bgra = _decode_png_to_bgra(pathlib.Path(png_path).read_bytes())
    if width != BOOTLOGO_WIDTH or height != BOOTLOGO_HEIGHT:
        raise ValueError(f"Expected {BOOTLOGO_WIDTH}x{BOOTLOGO_HEIGHT} startscreen, got {width}x{height}")
    checksum = bootlogo_xor_checksum(bgra)
    return bgra + struct.pack("<I", checksum)


def _select_bootlogo_source(stage: pathlib.Path, cfg: dict[str, Any]) -> pathlib.Path | None:
    """Select the stock Startscreen PNG or script/logo.bin matching coding config."""
    fields = decode_coding_fields(cfg)
    platform = cfg["platform"]
    logo_id = int(fields.get("bootlogo_id", 0))
    script_logo = stage / "script" / "logo.bin"

    # Packages like 5532/5614 ship a custom script/logo.bin; use it for default
    # logo selections while still honoring explicit MQB Byte 18 overrides.
    use_script_logo = script_logo.is_file() and (
        platform == "PQ" or logo_id in (0x00, 0x18)
    )
    if use_script_logo:
        try:
            if is_valid_bootlogo_blob(script_logo.read_bytes()):
                return script_logo
        except OSError:
            pass

    gres = stage / "opt" / "gresfiles"
    if not gres.is_dir():
        return None

    candidates: list[pathlib.Path] = []
    if platform == "MQB" and 0 <= logo_id < len(_LOGO_REGIONS) * len(_LOGO_FILENAMES):
        region = _LOGO_REGIONS[logo_id // len(_LOGO_FILENAMES)]
        filename = _LOGO_FILENAMES[logo_id % len(_LOGO_FILENAMES)]
        candidates.append(gres / f"Startscreens_{region}" / filename)
        candidates.append(gres / "Startscreens_ASIA" / filename)
        candidates.append(gres / filename)

    # Stock PQ (0x1fb9b8 iVar7 != 2) and fallback for packages without EU/NAR dirs (e.g. 5606 Skoda)
    candidates.append(gres / "Startscreens_ASIA" / "Startscreen_Normal.png")
    candidates.append(gres / "Startscreen_Normal.png")

    for cand in candidates:
        if cand.is_file():
            return cand
    return None


def seed_bootlogo_mtd5(stage_dir: str | pathlib.Path, cfg: dict[str, Any]) -> pathlib.Path | None:
    """Pre-seed /pss2/mtd5.bin with the coded 800x480 BGRA+XOR boot logo slot."""
    stage = pathlib.Path(stage_dir)
    src = _select_bootlogo_source(stage, normalize_coding_config(cfg))
    if src is None:
        return None
    if src.suffix.lower() == ".bin":
        blob = src.read_bytes()
    else:
        blob = build_mtd5_logo_blob_from_png(src)
    dst = stage / "pss2" / "mtd5.bin"
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(blob)
    return dst


def seed_rootfs_coding(stage_dir: str | pathlib.Path, cfg: dict[str, Any]) -> None:
    """Pre-seed /pss1, /pss2, stdplus.ini, and bt_coding.config in a staged rootfs."""
    norm = normalize_coding_config(cfg)
    stage = pathlib.Path(stage_dir)
    pss1 = stage / "pss1"
    pss2 = stage / "pss2"
    pss1.mkdir(parents=True, exist_ok=True)
    (pss2 / "app_data").mkdir(parents=True, exist_ok=True)

    coding_raw = bytes.fromhex(norm["coding_hex"])
    pss_blob = build_pss_block(coding_raw, data_len=25, client_tag=0, counter=1)
    (pss1 / "DIAG_PSS_CODING.pss").write_bytes(pss_blob)
    (pss2 / "DIAG_PSS_CODING.pss").write_bytes(pss_blob)

    _update_stdplus_ini(pss1 / "stdplus.ini", norm)

    fields = decode_coding_fields(norm)
    bt_byte = int(fields["bt_coding_byte"]) & 0xFF
    (pss2 / "app_data" / "bt_coding.config").write_bytes(bytes([bt_byte]))

    # Pre-seed FEATURE_MANAGER_PSS_BLK.pss (block 0x54, 25 B data -> 33 B total):
    # On MQB firmwares, /opt/feature_config.ini sets *_ATTR=FALSE so opt/pss
    # defers to this block + 22AD adaptation (INVALID keys stay hard-disabled).
    # Byte layout verified from opt/pss 0xdb34 / 0x9e18:
    #   0=BT, 1=RVC, 2=CarPlay, 3=CarLife, 4=MirrorLink, 5=NewBAP,
    #   6=EXLAP, 7=ETM, 8=OPS, 9=Climate, 10=AndroidAuto
    feat_payload = bytearray(25)
    feat_payload[0] = 1 if fields["bt_enabled"] else 0
    feat_payload[1] = 1 if fields["rvc_enabled"] else 0
    feat_payload[2] = 1 if fields["carplay_enabled"] else 0
    feat_payload[3] = 1 if (norm["platform"] == "MQB" or fields["carlife_enabled"]) else 0
    feat_payload[4] = 1 if fields["mirrorlink_enabled"] else 0
    feat_payload[5] = 1
    feat_payload[6] = 1
    feat_payload[7] = 1
    feat_payload[8] = 1 if norm.get("ops_mode", "8K") != "OFF" else 0
    feat_payload[9] = 1
    feat_payload[10] = 1 if fields["android_auto_enabled"] else 0
    feat_blob = build_pss_block(bytes(feat_payload), data_len=25, client_tag=0, counter=1)
    (pss1 / "FEATURE_MANAGER_PSS_BLK.pss").write_bytes(feat_blob)
    (pss2 / "FEATURE_MANAGER_PSS_BLK.pss").write_bytes(feat_blob)

    # Pre-seed HMI_SYSTEM_SAFECODE_LOCK_STATE_PSS_BLK.pss (block 0x5a, 1 B data -> 9 B total):
    # Unlocked (0x00) so PQ/MQB HMI reads unlocked state natively from PSS on boot
    # without any synthetic HLE IPCL frame.
    safecode_blob = build_pss_block(b"\x00", data_len=1, client_tag=0, counter=1)
    (pss1 / "HMI_SYSTEM_SAFECODE_LOCK_STATE_PSS_BLK.pss").write_bytes(safecode_blob)
    (pss2 / "HMI_SYSTEM_SAFECODE_LOCK_STATE_PSS_BLK.pss").write_bytes(safecode_blob)

    lang_name = norm.get("language", "auto")
    pss1_setup = pss1 / "HMI_SYSTEM_SETUP_PSS_NEWBLK.pss"
    pss2_setup = pss2 / "HMI_SYSTEM_SETUP_PSS_NEWBLK.pss"
    # An absent setup block races AppConnect region detection on PQ (0x1c5a90).
    # Start in English until the cluster supplies a language.
    if lang_name == "auto" and norm["platform"] == "PQ":
        lang_name = "en_US"
    if lang_name in SYSTEM_LANGUAGES:
        setup_payload = bytearray(20)
        setup_payload[0x03] = 0x01  # valid init marker matching real 5814 dump
        # opt/pss 0x9a78 prepends a 7-byte read-reply header before the 20-byte payload,
        # so opt/hmi 0x1c5a90 (param_4[0xb]) / 0x1c3b18 write-back read/write setup_payload[0x04].
        setup_payload[0x04] = SYSTEM_LANGUAGES[lang_name]
        setup_payload[0x05] = 0x01
        setup_payload[0x06] = 0x01
        setup_blob = build_pss_block(bytes(setup_payload), data_len=20, client_tag=0, counter=1)
        pss1_setup.write_bytes(setup_blob)
        pss2_setup.write_bytes(setup_blob)
    else:
        pss1_setup.unlink(missing_ok=True)
        pss2_setup.unlink(missing_ok=True)

    # Pre-seed /pss2/mtd5.bin with the coded 800x480 boot splash logo so /sbin/init
    # can render it onto /dev/fb0 during boot (matching U-Boot's mtd5 splash handoff).
    seed_bootlogo_mtd5(stage, norm)


def build_coding_payload(
    cfg: dict[str, Any],
    coding_file: str | pathlib.Path = "",
    apply_live: bool = False,
) -> dict[str, Any]:
    norm = normalize_coding_config(cfg)
    return {
        "config": norm,
        "decoded": decode_coding_fields(norm),
        "vip_cmds": vip_commands_for_coding(norm, apply_live=apply_live),
        "coding_file": str(coding_file),
        "pq_vehicles": {str(k): v for k, v in PQ_VEHICLES.items()},
        "mqb_vehicles": {str(k): v for k, v in MQB_VEHICLES.items()},
        "mqb_bootlogos": {str(k): v for k, v in MQB_BOOTLOGOS.items()},
    }


def detect_vip_platform_bytes(data: bytes) -> str:
    """Identify whether an RH850 vipImage.bin payload is PQ or MQB."""
    if b"EV_MUGlb4CGen25TPWR" in data or b"V2.25.321." in data:
        return "MQB"
    if b"6RD035187" in data or b"V2.25.337." in data:
        return "PQ"
    return "UNKNOWN"


def detect_vip_platform(path: str | pathlib.Path) -> str:
    p = pathlib.Path(path)
    if not p.is_file():
        return ""
    try:
        return detect_vip_platform_bytes(p.read_bytes())
    except OSError:
        return ""


def _read_tar_vip_bytes(tar_path: pathlib.Path) -> bytes | None:
    if not tar_path.is_file():
        return None
    try:
        with tarfile.open(tar_path, "r") as tf:
            for member in tf.getmembers():
                if not member.isfile():
                    continue
                norm_name = member.name.lstrip("./")
                if norm_name == "vipImage.bin":
                    f = tf.extractfile(member)
                    return f.read() if f is not None else None
    except (OSError, tarfile.TarError):
        return None
    return None


def detect_tar_vip_platform(tar_path: str | pathlib.Path) -> str:
    data = _read_tar_vip_bytes(pathlib.Path(tar_path))
    if data is None:
        return ""
    return detect_vip_platform_bytes(data)


def resolve_vip_image(
    target_platform: str,
    default_vip_path: str | pathlib.Path,
    fw_tar_path: str | pathlib.Path,
    repo_root: str | pathlib.Path,
    dry_run: bool = False,
) -> dict[str, Any]:
    """Ensure the RH850 vipImage.bin matches target_platform ('PQ' or 'MQB').

    PQ and MQB RH850 firmwares are separate builds (PQ VIP always reports
    platform=1 via IPCL 0x0E:0x02 regardless of Linux coding). When the
    firmware tar bundles the other platform's VIP, auto-locate (and if needed
    extract from original-fw/*.tar) a matching-platform vipImage.bin.
    """
    want = str(target_platform).upper()
    if want not in ("PQ", "MQB"):
        want = "PQ"

    default_vip = pathlib.Path(default_vip_path)
    fw_tar = pathlib.Path(fw_tar_path)
    root = pathlib.Path(repo_root)

    default_plat = detect_vip_platform(default_vip)
    if not default_plat:
        default_plat = detect_tar_vip_platform(fw_tar)

    if default_plat in ("", "UNKNOWN") or default_plat == want:
        return {
            "vip_image": str(default_vip),
            "platform": default_plat or want,
            "default_platform": default_plat or want,
            "overridden": False,
        }

    # 1. Check already-extracted / cached vipImage.bin files.
    cache_vip = root / "build" / "cache" / f"vip_{want.lower()}.bin"
    candidates: list[pathlib.Path] = []
    if want == "MQB":
        candidates.append(root / "extracted-fw" / "5532_280b" / "vipImage.bin")
        candidates.append(cache_vip)
    else:
        candidates.append(root / "extracted-fw" / "5624_vw" / "vipImage.bin")
        candidates.append(cache_vip)

    extracted_dir = root / "extracted-fw"
    if extracted_dir.is_dir():
        candidates.extend(sorted(extracted_dir.glob("*/vipImage.bin")))
    cache_dir = root / "build" / "cache"
    if cache_dir.is_dir():
        candidates.extend(sorted(cache_dir.glob("*/vipImage.bin")))

    seen: set[pathlib.Path] = set()
    for cand in candidates:
        try:
            rcand = cand.resolve()
        except OSError:
            rcand = cand
        if rcand in seen or not cand.is_file():
            continue
        seen.add(rcand)
        if detect_vip_platform(cand) == want:
            return {
                "vip_image": str(cand),
                "platform": want,
                "default_platform": default_plat,
                "overridden": True,
            }

    # 2. Scan original-fw/*.tar for a tarball bundling the requested platform's VIP.
    orig_dir = root / "original-fw"
    tars = sorted(orig_dir.glob("*.tar")) if orig_dir.is_dir() else []

    def _tar_priority(p: pathlib.Path) -> tuple[int, str]:
        u = p.name.upper()
        if want == "MQB":
            if "5532" in u:
                return (0, u)
            if "MQB" in u or "280B" in u or "280C" in u:
                return (1, u)
        else:
            if "5624" in u:
                return (0, u)
            if "PQ" in u or "5606" in u:
                return (1, u)
        return (2, u)

    for tar_path in sorted(tars, key=_tar_priority):
        data = _read_tar_vip_bytes(tar_path)
        if data is None or detect_vip_platform_bytes(data) != want:
            continue
        if not dry_run:
            cache_vip.parent.mkdir(parents=True, exist_ok=True)
            tmp = cache_vip.with_suffix(f".bin.tmp.{os.getpid()}")
            tmp.write_bytes(data)
            os.replace(tmp, cache_vip)
        return {
            "vip_image": str(cache_vip),
            "platform": want,
            "default_platform": default_plat,
            "overridden": True,
            "source_tar": str(tar_path),
        }

    return {
        "vip_image": "",
        "platform": want,
        "default_platform": default_plat,
        "overridden": True,
        "error": (
            f"Coding selects {want}, but {fw_tar.name} bundles a {default_plat} RH850 vipImage.bin "
            f"and no {want} vipImage.bin was found in extracted-fw/, build/cache/, or original-fw/*.tar. "
            f"Pass --vip-image <path/to/{want.lower()}_vipImage.bin> or place a {want} firmware .tar in original-fw/."
        ),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="RCD 330 Headunit Coding Utility")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_seed = sub.add_parser("seed", help="Pre-seed /pss1 & /pss2 coding files in a staged rootfs")
    p_seed.add_argument("--stage-dir", required=True)
    p_seed.add_argument("--coding-file", default="")
    p_seed.add_argument("--fw-id", default="")

    p_load = sub.add_parser("load", help="Load coding JSON and emit structured payload")
    p_load.add_argument("--coding-file", default="")
    p_load.add_argument("--fw-id", default="")

    p_apply = sub.add_parser("apply", help="Apply JSON update from stdin, persist, and emit payload")
    p_apply.add_argument("--coding-file", required=True)
    p_apply.add_argument("--fw-id", default="")
    p_apply.add_argument("--live", action="store_true")

    p_reset = sub.add_parser("reset", help="Reset coding to firmware defaults, persist, and emit payload")
    p_reset.add_argument("--coding-file", required=True)
    p_reset.add_argument("--fw-id", default="")
    p_reset.add_argument("--live", action="store_true")

    p_rvip = sub.add_parser("resolve-vip", help="Resolve an RH850 vipImage.bin matching the requested platform")
    p_rvip.add_argument("--platform", required=True)
    p_rvip.add_argument("--default-vip", required=True)
    p_rvip.add_argument("--fw-tar", required=True)
    p_rvip.add_argument("--repo-root", required=True)
    p_rvip.add_argument("--dry-run", action="store_true")

    args = ap.parse_args()
    if args.cmd == "resolve-vip":
        res = resolve_vip_image(
            args.platform, args.default_vip, args.fw_tar, args.repo_root, dry_run=args.dry_run
        )
        if res.get("error"):
            print(f"Error: {res['error']}", file=sys.stderr)
            return 1
        print(json.dumps(res))
        return 0
    if args.cmd == "seed":
        cfg = load_coding_config(args.coding_file or None, args.fw_id)
        seed_rootfs_coding(args.stage_dir, cfg)
        return 0
    if args.cmd == "load":
        cfg = load_coding_config(args.coding_file or None, args.fw_id)
        print(json.dumps(build_coding_payload(cfg, args.coding_file, apply_live=False)))
        return 0
    if args.cmd == "apply":
        raw_in = sys.stdin.read().strip()
        try:
            update = json.loads(raw_in) if raw_in else {}
        except json.JSONDecodeError as exc:
            print(f"Invalid JSON input: {exc}", file=sys.stderr)
            return 2
        if not isinstance(update, dict):
            print("JSON object expected", file=sys.stderr)
            return 2
        cur = load_coding_config(args.coding_file, args.fw_id)
        updated = apply_coding_update(cur, update, args.fw_id)
        saved = save_coding_config(args.coding_file, updated, args.fw_id)
        print(json.dumps(build_coding_payload(saved, args.coding_file, apply_live=args.live)))
        return 0
    if args.cmd == "reset":
        cfg = default_coding_config(args.fw_id)
        saved = save_coding_config(args.coding_file, cfg, args.fw_id)
        print(json.dumps(build_coding_payload(saved, args.coding_file, apply_live=args.live)))
        return 0
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
