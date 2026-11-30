#!/usr/bin/env python3
"""Tests for native QEMU ALPS C210 Bluetooth chardev on UART5 and shim gate."""

import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_emu_plan1_vip_pss_and_shims import QEMU_BIN, QemuVipHarness  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
OPT_BT_BIN = ROOT / "extracted-fw/5624_vw/opt/bt"
HAL_SHIM_C = ROOT / "tools/arm_hal_shim/hal_gpio_shim.c"
ALPS_BT_C = ROOT / "qemu/hw/misc/rcd330_alps_bt.c"
ALPS_BT_H = ROOT / "qemu/include/hw/misc/rcd330_alps_bt.h"

# i.MX6 UART5 MMIO (/dev/ttymxc4)
UART5_BASE = 0x021F4000
UART5_URXD = UART5_BASE + 0x00
UART5_UTXD = UART5_BASE + 0x40
UART5_UCR1 = UART5_BASE + 0x80
UART5_UCR2 = UART5_BASE + 0x84
UART5_USR1 = UART5_BASE + 0x94
UART5_USR2 = UART5_BASE + 0x98
UART5_UTS1 = UART5_BASE + 0xB4

URXD_CHARRDY = 1 << 15
URXD_ERR = 1 << 14
URXD_OVRRUN = 1 << 13
UCR2_SRST = 1 << 0
UCR2_RXEN = 1 << 1
UCR2_TXEN = 1 << 2
USR2_ORE = 1 << 1
USR2_RDR = 1 << 0
UTS1_RXEMPTY = 1 << 5

# ALPS start nibbles verified against opt/bt FUN_000583cc & FUN_00058d10:
# Host -> ALPS uses 0xA0 (DAT_000b5dec); ALPS -> Host uses 0xD0 (DAT_000b5ded).
ALPS_HOST_DATA = 0xA0
ALPS_HOST_ACK = 0xA1
ALPS_HOST_NACK = 0xA2
ALPS_DEV_DATA = 0xD0
ALPS_DEV_ACK = 0xD1
ALPS_DEV_NACK = 0xD2


def alps_crc16(data: bytes) -> int:
    """Reflected CRC-16 polynomial 0x8408, init 0xFFFF, no final XOR (opt/bt 0x57ce4)."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0x8408
            else:
                crc >>= 1
    return crc & 0xFFFF


def build_alps_raw_frame(
    hdr0: int,
    seq: int,
    body: bytes = b"",
    *,
    has_crc: bool = True,
    asip_reset: bool = False,
) -> bytes:
    len11 = len(body)
    hdr1 = len11 & 0xFF
    hdr2 = (
        ((len11 >> 8) & 0x07)
        | (0x08 if has_crc else 0x00)
        | ((seq & 0x07) << 4)
        | (0x80 if asip_reset else 0x00)
    )
    hdr3 = (hdr0 + hdr1 + hdr2) & 0xFF
    frame = bytes([hdr0, hdr1, hdr2, hdr3]) + body
    if has_crc:
        frame += struct.pack("<H", alps_crc16(frame))
    return frame


def build_alps_app_frame(
    opcode: int,
    params: bytes = b"",
    *,
    seq: int = 0,
    hdr0: int = ALPS_HOST_DATA,
    subhdr: int = 0x00,
) -> bytes:
    app_msg = struct.pack("<HH", opcode, len(params)) + params
    app_len = len(app_msg)
    body = struct.pack("<HB", app_len, subhdr) + app_msg
    if (app_len & 1) == 0:
        body += b"\x00"
    return build_alps_raw_frame(hdr0, seq, body, has_crc=True, asip_reset=False)


def parse_alps_frames(buf: bytes) -> tuple[list[dict], bytes]:
    """Parse as many complete ALPS frames as possible from buf; return (frames, remainder)."""
    out: list[dict] = []
    pos = 0
    while pos + 4 <= len(buf):
        hdr0, hdr1, hdr2, hdr3 = buf[pos : pos + 4]
        expected_csum = (hdr0 + hdr1 + hdr2) & 0xFF
        if hdr3 != expected_csum:
            raise AssertionError(
                f"Header checksum mismatch at {pos}: got=0x{hdr3:02x} exp=0x{expected_csum:02x} hdr={buf[pos:pos+4].hex()}"
            )
        len11 = hdr1 | ((hdr2 & 0x07) << 8)
        has_crc = bool(hdr2 & 0x08)
        seq = (hdr2 >> 4) & 0x07
        asip_reset = bool(hdr2 & 0x80)
        total = 4 + len11 + (2 if has_crc else 0)
        if pos + total > len(buf):
            break
        raw = buf[pos : pos + total]
        if has_crc:
            residue = alps_crc16(raw)
            if residue != 0:
                raise AssertionError(
                    f"CRC-16 residue != 0 (0x{residue:04x}) on frame {raw.hex()}"
                )
        body = raw[4 : 4 + len11]
        info: dict = {
            "hdr0": hdr0,
            "seq": seq,
            "has_crc": has_crc,
            "asip_reset": asip_reset,
            "len11": len11,
            "body": body,
            "raw": raw,
            "opcode": None,
            "params": b"",
            "subhdr": None,
        }
        if len11 >= 3:
            app_len, subhdr = struct.unpack_from("<HB", body, 0)
            info["subhdr"] = subhdr
            expected_pad = 1 if (app_len & 1) == 0 else 0
            if 3 + app_len + expected_pad != len11:
                raise AssertionError(
                    f"Length/pad mismatch: app_len={app_len} len11={len11} body={body.hex()}"
                )
            if expected_pad and body[-1] != 0:
                raise AssertionError(f"Expected 0x00 trailing pad on even app_len, got 0x{body[-1]:02x}")
            app_msg = body[3 : 3 + app_len]
            if subhdr == 0x00 and len(app_msg) >= 4:
                opcode, plen = struct.unpack_from("<HH", app_msg, 0)
                if 4 + plen != len(app_msg):
                    raise AssertionError(
                        f"App param length mismatch: plen={plen} app_msg={app_msg.hex()}"
                    )
                info["opcode"] = opcode
                info["params"] = app_msg[4:]
        out.append(info)
        pos += total
    return out, buf[pos:]


class Uart5AlpsHelper:
    """Drives i.MX6 UART5 MMIO via QemuVipHarness GDB RSP."""

    def __init__(self, qemu: QemuVipHarness) -> None:
        self.qemu = qemu
        self.tx_seq = 0
        self.rx_buf = bytearray()

    def enable_rx(self) -> None:
        self.qemu.write_u32(UART5_UCR2, UCR2_SRST | UCR2_RXEN | UCR2_TXEN)

    def write_bytes(self, data: bytes) -> None:
        for b in data:
            self.qemu.write_u32(UART5_UTXD, b)

    def read_rx_bytes(self, timeout: float = 0.25, settle_polls: int = 2) -> bytes:
        out = bytearray()
        deadline = time.monotonic() + timeout
        empty_polls = 0
        while True:
            uts1 = self.qemu.read_u32(UART5_UTS1)
            if not (uts1 & UTS1_RXEMPTY):
                empty_polls = 0
                val = self.qemu.read_u32(UART5_URXD)
                if not (val & URXD_CHARRDY):
                    raise AssertionError(f"URXD without CHARRDY: 0x{val:08x}")
                if val & (URXD_ERR | URXD_OVRRUN):
                    raise AssertionError(f"URXD error/overrun flag set: 0x{val:08x}")
                usr2 = self.qemu.read_u32(UART5_USR2)
                if usr2 & USR2_ORE:
                    raise AssertionError(f"USR2_ORE overrun flag set: 0x{usr2:08x}")
                out.append(val & 0xFF)
                continue
            empty_polls += 1
            if out and empty_polls >= settle_polls:
                break
            if time.monotonic() >= deadline:
                break
            time.sleep(0.005)
        return bytes(out)

    def drain_frames(self, timeout: float = 0.35) -> list[dict]:
        chunk = self.read_rx_bytes(timeout=timeout)
        if chunk:
            self.rx_buf.extend(chunk)
        frames, rem = parse_alps_frames(bytes(self.rx_buf))
        self.rx_buf = bytearray(rem)
        # Like opt/bt (0x58d10), ACK ASIP_INIT right away: the module holds
        # BT_APPL_APP_INIT_IND (0x0401) until ASIP_INIT is acknowledged.
        for f in frames:
            if f["hdr0"] == ALPS_DEV_DATA and f["asip_reset"]:
                self.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, f["seq"], b""))
        return frames

    def wait_for_frames(self, min_count: int = 1, timeout: float = 1.5) -> list[dict]:
        collected: list[dict] = []
        deadline = time.monotonic() + timeout
        while len(collected) < min_count:
            rem_time = deadline - time.monotonic()
            if rem_time <= 0:
                raise AssertionError(
                    f"Timed out waiting for {min_count} ALPS frames; got {collected}, leftover={self.rx_buf.hex()}"
                )
            collected.extend(self.drain_frames(timeout=min(rem_time, 0.1)))
        # Collect any immediately following frames in the burst.
        collected.extend(self.drain_frames(timeout=0.05))
        return collected

    def send_asip_reset(self) -> list[dict]:
        pkt = build_alps_raw_frame(ALPS_HOST_DATA, 0, b"", has_crc=True, asip_reset=True)
        self.tx_seq = 0
        self.write_bytes(pkt)
        return self.wait_for_frames(min_count=2)

    def send_app_cmd(self, opcode: int, params: bytes = b"") -> list[dict]:
        seq = self.tx_seq
        pkt = build_alps_app_frame(opcode, params, seq=seq)
        self.write_bytes(pkt)
        frames = self.wait_for_frames(min_count=1)
        acks = [f for f in frames if f["hdr0"] == ALPS_DEV_ACK]
        if not acks:
            raise AssertionError(f"Expected ALPS ACK (0x{ALPS_DEV_ACK:02x}) for cmd 0x{opcode:04x}, got {frames}")
        if acks[0]["seq"] != seq:
            raise AssertionError(
                f"ACK seq mismatch for cmd 0x{opcode:04x}: expected {seq}, got {acks[0]['seq']}"
            )
        self.tx_seq = (self.tx_seq + 1) & 0x07
        data_frames = [f for f in frames if f["hdr0"] == ALPS_DEV_DATA]
        for df in data_frames:
            self.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))
        return data_frames


class TestEmuPlan3Peripherals(unittest.TestCase):
    def test_alps_crc16_table_matches_opt_bt_and_uart5_framing_validation(self):
        # 1. Verify CRC-16 polynomial 0x8408 table matches retail opt/bt VA 0x9f2e8 (file 0x972e8).
        if OPT_BT_BIN.exists():
            bt_bytes = OPT_BT_BIN.read_bytes()
            stock_table = struct.unpack_from("<256H", bt_bytes, 0x972E8)
            for idx in range(256):
                c = idx
                for _ in range(8):
                    c = ((c >> 1) ^ 0x8408) if (c & 1) else (c >> 1)
                self.assertEqual(c & 0xFFFF, stock_table[idx])

            def table_crc16(payload: bytes) -> int:
                crc = 0xFFFF
                for b in payload:
                    crc = stock_table[(crc ^ b) & 0xFF] ^ (crc >> 8)
                return crc & 0xFFFF

            for sample in (b"", b"\xa0\x00\x88\x28", b"\xd0\x08\x08\xe0\x05\x00\x00\x31\x03\x01\x00\x00"):
                self.assertEqual(alps_crc16(sample), table_crc16(sample))

        # 2. Verify live QEMU ALPS framing, bad-CRC NACK, bad-checksum NACK, and seq 0..7 wrap.
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            uart = Uart5AlpsHelper(qemu)
            uart.enable_rx()
            startup = uart.wait_for_frames(min_count=2)
            self.assertTrue(startup[0]["asip_reset"])
            init_ind = [f for f in startup if f["opcode"] == 0x0401]
            self.assertEqual(len(init_ind), 1)
            for df in startup:
                uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            # Reset sequence cleanly to 0 for seq 0..7 wrap test
            reset_frames = uart.send_asip_reset()
            self.assertTrue(any(f["asip_reset"] for f in reset_frames))
            for df in reset_frames:
                if df["hdr0"] == ALPS_DEV_DATA:
                    uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            # Send ECNR=0 with corrupted CRC-16 -> must NACK and preserve ECNR=1
            bad_crc = bytearray(build_alps_app_frame(0x0331, b"\x00", seq=0))
            bad_crc[-1] ^= 0xFF
            uart.write_bytes(bytes(bad_crc))
            nacks = uart.wait_for_frames(min_count=1)
            self.assertEqual(nacks[0]["hdr0"], ALPS_DEV_NACK)
            self.assertEqual(nacks[0]["seq"], 0)
            self.assertIn("ECNR=1 ", qemu.send_vip_cmd("BT STATUS"))

            # Send ECNR=0 with corrupted header checksum -> must NACK and preserve ECNR=1
            bad_csum = bytearray(build_alps_app_frame(0x0331, b"\x00", seq=0))
            bad_csum[3] ^= 0x01
            uart.write_bytes(bytes(bad_csum))
            nacks2 = uart.wait_for_frames(min_count=1)
            self.assertEqual(nacks2[0]["hdr0"], ALPS_DEV_NACK)
            self.assertIn("ECNR=1 ", qemu.send_vip_cmd("BT STATUS"))

            # Verify 10 valid frames wrap 3-bit tx_seq cleanly 0..7 -> 0, 1
            observed_seqs = []
            for i in range(10):
                mode = i & 1
                expected_seq = i & 7
                observed_seqs.append(expected_seq)
                cfms = uart.send_app_cmd(0x0331, bytes([mode]))
                self.assertTrue(any(f["opcode"] == 0x0331 and f["params"] == b"\x00" for f in cfms))
            self.assertEqual(observed_seqs, [0, 1, 2, 3, 4, 5, 6, 7, 0, 1])

    def test_alps_bt_config_init_sm_handshake_and_fifo8_no_overrun(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            uart = Uart5AlpsHelper(qemu)
            uart.enable_rx()
            startup = uart.wait_for_frames(min_count=2)
            for df in startup:
                uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            init_frames = [f for f in startup if f["opcode"] == 0x0401]
            self.assertEqual(len(init_frames), 1)
            # (1 status, 2 code, 2 version, 6 address, 2 function)
            p401 = init_frames[0]["params"]
            self.assertEqual(len(p401), 13)
            status, code, version = struct.unpack_from(">BHH", p401, 0)
            self.assertEqual(status, 0)
            self.assertEqual(version, 0xC210)
            for df in uart.send_asip_reset():
                if df["hdr0"] == ALPS_DEV_DATA:
                    uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            # 0x030C (1 discovery, 1 pairing, 1 connectable) -> CFM 0x030C + 0x0110/0x0305
            res = uart.send_app_cmd(0x030C, b"\x00\x00\x00")
            self.assertIn((0x030C, b"\x00"), [(f["opcode"], f["params"]) for f in res])
            self.assertIn((0x0110, b"\x00\x03\x05\x00\x01\x00"), [(f["opcode"], f["params"]) for f in res])

            # 0x030B (11,7 name) -> CFM 0x030B + 0x0110/0x0302 (tests >32B name burst via Fifo8!)
            long_name = b"VW RCD330 BT Fifo8 MultiByte Name Check"
            res = uart.send_app_cmd(0x030B, struct.pack(">H", len(long_name)) + long_name)
            self.assertIn((0x030B, b"\x00"), [(f["opcode"], f["params"]) for f in res])
            self.assertIn(
                (0x0110, struct.pack(">BHH", 0, 0x0302, len(long_name)) + long_name),
                [(f["opcode"], f["params"]) for f in res],
            )

            # 0x0200 sub-configs: 0x0306, 0x0308, 0x5007, 0x2001, 0x2002, 0x0352, 0x5001, 0x5002
            for cfg_id, cfg_val in (
                (0x0306, b"\x1e"),
                (0x0308, b"\x00"),
                (0x5007, b"\x01"),
                (0x2001, b"\x05"),
                (0x2002, b"\x01"),
                (0x0352, b"\x00\x3c"),
                (0x5001, b"\x01"),
                (0x5002, b"\x02"),
            ):
                pl = struct.pack(">BHH", 0, cfg_id, len(cfg_val)) + cfg_val
                cfms = uart.send_app_cmd(0x0200, pl)
                # CFM 0x0200: (1 inst, 1 status, 2 cfg_id) => param_len=4 => even app_len=8 (+ 0x00 pad)
                self.assertEqual(cfms[0]["opcode"], 0x0200)
                self.assertEqual(cfms[0]["params"], struct.pack(">BBH", 0, 0, cfg_id))

            # 0x030F (1 inst, 2 service) -> CFM 0x030F + 0x0110/0x0304
            res = uart.send_app_cmd(0x030F, struct.pack(">BH", 0, 0x193F))
            self.assertIn((0x030F, struct.pack(">BBH", 0, 0, 0x193F)), [(f["opcode"], f["params"]) for f in res])
            self.assertIn((0x0110, struct.pack(">BHHH", 0, 0x0304, 2, 0x193F)), [(f["opcode"], f["params"]) for f in res])

            # Remaining BtConfigInitSM steps: 0x0331, 0x0351, 0x0332, 0x0352, 0x2012, 0x0363, 0x0345, 0x0337
            for opcode, params in (
                (0x0331, b"\x01"),
                (0x0351, b"\x01"),
                (0x0332, struct.pack(">BBH", 0, 6, 4) + b"\x01\x02\x03\x04"),
                (0x0352, struct.pack(">BBBH", 0, 0, 1, 2) + b"\x00\x01"),
                (0x2012, b"\x01"),
                (0x0363, b"\x01"),
                (0x0345, struct.pack(">BH", 0xFF, 4) + b"\x11\x22\x33\x44"),
                (0x0337, b"\x00"),
            ):
                res = uart.send_app_cmd(opcode, params)
                opcodes = [f["opcode"] for f in res]
                self.assertIn(opcode, opcodes)
                if opcode == 0x0363:
                    self.assertIn(0x0433, opcodes)

    def test_alps_aa_vr_mode5_ecnr_sequence_and_status(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            self.assertEqual(
                qemu.send_vip_cmd("BT STATUS"),
                "ECNR=1 PATH=0 CODEC=0 CONNECTED=0 CALL=IDLE\n",
            )
            uart = Uart5AlpsHelper(qemu)
            uart.enable_rx()
            for df in uart.wait_for_frames(min_count=2):
                uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))
            for df in uart.send_asip_reset():
                if df["hdr0"] == ALPS_DEV_DATA:
                    uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            # Android Auto VR mode=5 sequence (0x285e8 & 0x2adb8):
            # 0x0331 01 -> 0x0388 02 -> 0x0343 00 -> 0x0331 00 -> 0x0343 01
            r1 = uart.send_app_cmd(0x0331, b"\x01")
            self.assertEqual(r1[0]["opcode"], 0x0331)
            self.assertEqual(r1[0]["params"], b"\x00")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=0 CALL=IDLE\n")

            r2 = uart.send_app_cmd(0x0388, b"\x02")
            self.assertEqual(r2[0]["opcode"], 0x0388)
            self.assertEqual(r2[0]["params"], b"\x00")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=2 CONNECTED=0 CALL=IDLE\n")

            r3 = uart.send_app_cmd(0x0343, b"\x00")
            self.assertEqual(r3[0]["opcode"], 0x0343)
            self.assertEqual(r3[0]["params"], b"\x00")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=2 CONNECTED=0 CALL=IDLE\n")

            r4 = uart.send_app_cmd(0x0331, b"\x00")
            self.assertEqual(r4[0]["opcode"], 0x0331)
            self.assertEqual(r4[0]["params"], b"\x00")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=0 PATH=0 CODEC=2 CONNECTED=0 CALL=IDLE\n")

            r5 = uart.send_app_cmd(0x0343, b"\x01")
            self.assertEqual(r5[0]["opcode"], 0x0343)
            self.assertEqual(r5[0]["params"], b"\x00")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=0 PATH=1 CODEC=2 CONNECTED=0 CALL=IDLE\n")

    def test_vip_bt_ctl_commands_and_qmp_system_reset(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            uart = Uart5AlpsHelper(qemu)
            uart.enable_rx()
            for df in uart.wait_for_frames(min_count=2):
                uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, df["seq"], b""))

            # 1. BT CONNECT (>32B total multi-frame burst tests Fifo8 draining without ORE)
            self.assertEqual(qemu.send_vip_cmd("BT CONNECT Pixel8Pro 11:22:33:44:55:66"), "OK BT CONNECT\n")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=1 CALL=IDLE\n")
            frames = uart.wait_for_frames(min_count=2)
            ops = {f["opcode"]: f["params"] for f in frames}
            self.assertIn(0x0417, ops)
            self.assertEqual(ops[0x0417], b"\x00\x11\x22\x33\x44\x55\x66\x01")
            self.assertIn(0x0407, ops)
            self.assertIn(b"Pixel8Pro", ops[0x0407])
            self.assertEqual(ops[0x0407][2:8], b"\x11\x22\x33\x44\x55\x66")

            # 2. BT CALL INCOMING -> ANSWER -> HANGUP
            self.assertEqual(qemu.send_vip_cmd("BT CALL INCOMING +15550199 Alice"), "OK BT CALL\n")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=1 CALL=INCOMING\n")
            c_in = uart.wait_for_frames(min_count=3)
            in_statuses = {
                struct.unpack_from(">H", f["params"], 1)[0]: f["params"][5:]
                for f in c_in
                if f["opcode"] == 0x0110
            }
            self.assertEqual(in_statuses[0x1007], b"\x01")
            self.assertEqual(in_statuses[0x1112], b"\x05")
            self.assertEqual(in_statuses[0x1114], b"+15550199")
            self.assertEqual(in_statuses[0x1116], b"Alice")

            self.assertEqual(qemu.send_vip_cmd("BT CALL ANSWER"), "OK BT CALL\n")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=1 CALL=ACTIVE\n")
            c_act = uart.wait_for_frames(min_count=1)
            act_statuses = {
                struct.unpack_from(">H", f["params"], 1)[0]: f["params"][5:]
                for f in c_act
                if f["opcode"] == 0x0110
            }
            self.assertEqual(act_statuses[0x1112], b"\x01")

            self.assertEqual(qemu.send_vip_cmd("BT CALL HANGUP"), "OK BT CALL\n")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=1 CALL=IDLE\n")
            c_end = uart.wait_for_frames(min_count=2)
            end_statuses = {
                struct.unpack_from(">H", f["params"], 1)[0]: f["params"][5:]
                for f in c_end
                if f["opcode"] == 0x0110
            }
            self.assertEqual(end_statuses[0x1112], b"\x00")
            self.assertEqual(end_statuses[0x1007], b"\x00")

            # 3. BT A2DP <title>|<artist>|<album>
            self.assertEqual(
                qemu.send_vip_cmd("BT A2DP Bohemian Rhapsody|Queen|A Night at the Opera"),
                "OK BT A2DP\n",
            )
            av_frames = uart.wait_for_frames(min_count=4)
            av_statuses = {
                struct.unpack_from(">H", f["params"], 1)[0]: f["params"][5:]
                for f in av_frames
                if f["opcode"] == 0x0110
            }
            self.assertEqual(av_statuses[0x2050][2:], b"Bohemian Rhapsody")
            self.assertEqual(av_statuses[0x2051][2:], b"Queen")
            self.assertEqual(av_statuses[0x2052][2:], b"A Night at the Opera")

            # 4. BT DISCONNECT
            self.assertEqual(qemu.send_vip_cmd("BT DISCONNECT"), "OK BT DISCONNECT\n")
            self.assertEqual(qemu.send_vip_cmd("BT STATUS"), "ECNR=1 PATH=0 CODEC=0 CONNECTED=0 CALL=IDLE\n")
            disc = uart.wait_for_frames(min_count=2)
            disc_ops = {f["opcode"]: f["params"] for f in disc}
            self.assertIn(0x0409, disc_ops)
            self.assertEqual(disc_ops[0x0409][2:8], b"\x11\x22\x33\x44\x55\x66")
            self.assertEqual(disc_ops[0x0417], b"\x00\x11\x22\x33\x44\x55\x66\x00")

            # 5. Mutate state + QMP system_reset restores defaults & cleanly re-emits startup
            uart.send_app_cmd(0x0331, b"\x00")
            uart.send_app_cmd(0x0388, b"\x02")
            uart.send_app_cmd(0x0343, b"\x01")
            qemu.send_vip_cmd("BT CONNECT TestDev AA:BB:CC:DD:EE:FF")
            qemu.send_vip_cmd("BT CALL INCOMING 10086 Test")
            self.assertEqual(
                qemu.send_vip_cmd("BT STATUS"),
                "ECNR=0 PATH=1 CODEC=2 CONNECTED=1 CALL=INCOMING\n",
            )
            reset_resp = qemu.qmp_cmd("system_reset")
            self.assertIn("return", reset_resp)
            self.assertEqual(
                qemu.send_vip_cmd("BT STATUS"),
                "ECNR=1 PATH=0 CODEC=0 CONNECTED=0 CALL=IDLE\n",
            )
            uart.rx_buf.clear()
            uart.enable_rx()
            post_reset = uart.wait_for_frames(min_count=2)
            self.assertTrue(post_reset[0]["asip_reset"])
            self.assertTrue(any(f["opcode"] == 0x0401 for f in post_reset))

    def test_alps_bt_rst_reboot_and_asip_init_ack_gating(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        vip_bt_rst = 0x021FC000 + 0x28
        with QemuVipHarness() as qemu:
            uart = Uart5AlpsHelper(qemu)
            uart.enable_rx()
            uart.wait_for_frames(min_count=2)  # power-on startup (auto-ACKed)
            self.assertEqual(qemu.send_vip_cmd("BT INFO").split(" CMD_COUNT=")[0],
                             "ECNR=1 PATH=0 CODEC=0 CONNECTED=0 CALL=IDLE")

            # bt_hw_init: BT_RST low -> module silent, host bytes ignored
            qemu.write_u32(vip_bt_rst, 0)
            uart.write_bytes(build_alps_app_frame(0x0331, b"\x00", seq=0))
            self.assertEqual(uart.read_rx_bytes(timeout=0.3), b"")
            self.assertIn("ECNR=1 ", qemu.send_vip_cmd("BT STATUS"))

            # BT_RST high -> silent during the 500 ms (virtual clock) boot,
            # then ASIP_INIT only. The harness VM is paused (-S), so let the
            # virtual clock run briefly for the boot timer.
            qemu.write_u32(vip_bt_rst, 1)
            self.assertEqual(uart.read_rx_bytes(timeout=0.2), b"")
            self.assertIn("return", qemu.qmp_cmd("cont"))
            time.sleep(1.0)
            self.assertIn("return", qemu.qmp_cmd("stop"))
            buf = uart.read_rx_bytes(timeout=1.0)
            frames, rem = parse_alps_frames(buf)
            self.assertEqual(rem, b"")
            self.assertEqual(len(frames), 1, frames)
            self.assertTrue(frames[0]["asip_reset"])
            # 0x0401 is held until the host ACKs ASIP_INIT
            self.assertEqual(uart.read_rx_bytes(timeout=0.3), b"")
            uart.write_bytes(build_alps_raw_frame(ALPS_HOST_ACK, 0, b""))
            init_ind = uart.wait_for_frames(min_count=1)
            self.assertEqual([f["opcode"] for f in init_ind], [0x0401])

    def test_hal_gpio_shim_ttymxc4_passthrough_gate_and_compile(self):
        shim_src = HAL_SHIM_C.read_text()
        self.assertIn("QEMU_ALPS_UART", shim_src)
        self.assertIn("alps_uart_passthrough_enabled", shim_src)
        self.assertIn("open_virtual_bt_uart", shim_src)
        self.assertIn("BT_VER", shim_src)
        # opt/bt bt_hw_init BT_RST (gpio176) writes are mirrored to rcd330-vip +0x28
        self.assertIn("gpio176_value", shim_src)
        self.assertIn("mmio[0x28 / 4]", shim_src)
        vip_src = (ROOT / "qemu/hw/misc/rcd330_vip.c").read_text()
        self.assertIn("rcd330_alps_bt_set_reset", vip_src)

        harness = r"""
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "hal_gpio_shim.c"

int main(int argc, char **argv) {
    assert(argc == 2);
    if (strcmp(argv[1], "legacy") == 0) {
        assert(alps_uart_passthrough_enabled() == 0);
        int fd = open("/dev/ttymxc4", O_RDWR);
        assert(fd >= 0);
        close(fd);
    } else if (strcmp(argv[1], "passthrough") == 0) {
        assert(alps_uart_passthrough_enabled() == 1);
        errno = 0;
        int fd = open("/dev/ttymxc4", O_RDWR);
        assert(fd < 0 && errno == ENOENT);
    } else {
        return 2;
    }
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            src = tp / "test_uart_gate.c"
            bin_path = tp / "test_uart_gate"
            src.write_text(harness)
            comp = subprocess.run(
                [
                    "cc",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    f"-I{ROOT / 'tools/arm_hal_shim'}",
                    str(src),
                    "-o",
                    str(bin_path),
                    "-ldl",
                    "-lpthread",
                ],
                capture_output=True,
                text=True,
            )
            self.assertEqual(comp.returncode, 0, f"Compile failed:\n{comp.stderr}")
            self.assertEqual(comp.stderr.strip(), "", f"Unexpected compiler warnings:\n{comp.stderr}")

            env_legacy = {k: v for k, v in os.environ.items() if k != "QEMU_ALPS_UART"}
            r_leg = subprocess.run([str(bin_path), "legacy"], env=env_legacy, capture_output=True, text=True)
            self.assertEqual(r_leg.returncode, 0, r_leg.stderr)

            env_pass = dict(env_legacy, QEMU_ALPS_UART="1")
            r_pass = subprocess.run([str(bin_path), "passthrough"], env=env_pass, capture_output=True, text=True)
            self.assertEqual(r_pass.returncode, 0, r_pass.stderr)

    def test_vip_implements_phase3_dsp_aux_ecall_safecode_diag_and_pq_validation(self):
        vip_c = (ROOT / "qemu/hw/misc/rcd330_vip.c").read_text()
        for tok in (
            "vip_validate_pq_coding",
            "ERR CODING_INVALID\\n",
            'sscanf(line, "AUX %d"',
            'sscanf(line, "ECALL %d"',
            'sscanf(line, "SAFECODE %d"',
            'sscanf(line, "ODO %d"',
            "BACKLIGHT ",
            "REBOOT SYSUPDATE\\n",
            "grp == 0x0b && sub == 0x02",
            "case 0x07:",  # DSP bal
            "case 0x08:",  # DSP fad
            "case 0x0a:",  # DSP bass
            "pl[3] == 0x09",  # Diag Ch 36
            "pl[3] == 0x0a",  # Diag Ch 47
        ):
            self.assertIn(tok, vip_c, f"Missing {tok} in rcd330_vip.c")

    def test_vip_pq_coding_validation_0x1f48a_runtime(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            qemu.drain_vip_ctl(wait=0.02)
            qemu.drain_ipcl()

            # Valid PQ codings from vipImage.bin 0x1f48a (docs/coding.md §3.1)
            for hex_str in ("16020040010005", "16000440040005", "0E:00:02:42:02:00:14"):
                with self.subTest(valid_coding=hex_str):
                    self.assertEqual(qemu.send_vip_cmd(f"CODING {hex_str}"), "OK CODING\n")
                    expected_raw = bytes.fromhex(hex_str.replace(":", ""))
                    self.assertEqual(
                        qemu.drain_ipcl(),
                        [(0x07, 0x01, b"\x0a\x06\x00\x05" + expected_raw)],
                    )

            # Confirm valid 0E000242020014 updated vehicle=0x14 and speakers=2
            qemu.send_ipcl(0x0E, 0x01, b"\x01")
            vrm_frames = qemu.drain_ipcl()
            self.assertEqual(vrm_frames[0][0:2], (0x0E, 0x02))
            self.assertEqual(vrm_frames[0][2][3], 0x14)
            qemu.send_ipcl(0x07, 0x00, b"\x03\x06\x00\x01")
            self.assertEqual(qemu.drain_ipcl(), [(0x07, 0x01, b"\x04\x06\x00\x01\x02")])
            qemu.drain_vip_ctl(wait=0.05)

            # Invalid PQ codings rejected with ERR CODING_INVALID\n and zero side-effects
            invalid_pq = [
                ("all_zero", "00000000000000"),
                ("b0_high_bits", "2E000440040013"),
                ("b1_invalid_1", "0E010440040013"),
                ("b1_2_b2_nonzero", "0E020440010013"),
                ("b1_2_b4_gt_1", "0E020040020013"),
                ("b1_0_b2_0", "0E000040010013"),
                ("b1_0_b2_3", "0E000340010013"),
                ("b1_0_b2_2_b4_3", "0E000240030013"),
                ("b1_0_b2_4_b4_5", "0E000440050013"),
                ("b3_bit0_rejected", "0E000441040013"),
                ("b3_bit7_rejected", "0E000480040013"),
                ("b5_nonzero", "0E000440040113"),
                ("b6_ge_0x40", "0E000440040040"),
            ]
            for label, hex_str in invalid_pq:
                with self.subTest(invalid_pq=label):
                    self.assertEqual(qemu.send_vip_cmd(f"CODING {hex_str}"), "ERR CODING_INVALID\n")
                    self.assertEqual(qemu.drain_ipcl(), [])

            # Malformed hex / wrong byte length still returns ERR CODING\n
            for bad_fmt in ("ZZZZZZZZZZZZZZ", "0E00044004001", "0E0004", "0E000440040013AA"):
                with self.subTest(bad_fmt=bad_fmt):
                    self.assertEqual(qemu.send_vip_cmd(f"CODING {bad_fmt}"), "ERR CODING\n")
                    self.assertEqual(qemu.drain_ipcl(), [])

            # Coding state remained untouched (vehicle=0x14, speakers=2)
            qemu.send_ipcl(0x0E, 0x01, b"\x01")
            self.assertEqual(qemu.drain_ipcl()[0][2][3], 0x14)
            qemu.send_ipcl(0x07, 0x00, b"\x03\x06\x00\x01")
            self.assertEqual(qemu.drain_ipcl(), [(0x07, 0x01, b"\x04\x06\x00\x01\x02")])
            qemu.drain_vip_ctl(wait=0.05)

            # CODING_SYNC remains compatible with initial sync
            self.assertEqual(qemu.send_vip_cmd("CODING_SYNC 00000000000000"), "OK CODING_SYNC\n")
            self.assertEqual(qemu.drain_ipcl(), [])

            # Live CODING enforces the platform byte length: a 25-byte MQB
            # string on PQ (platform == 1) is rejected without side effects.
            mqb_hex = "027300000000000000000000000000002F0018100000000000"
            qemu.send_ipcl(0x0E, 0x01, b"\x01")
            vrm_before = qemu.drain_ipcl()
            qemu.drain_vip_ctl(wait=0.05)
            self.assertEqual(qemu.send_vip_cmd(f"CODING {mqb_hex}"), "ERR CODING_INVALID\n")
            self.assertEqual(qemu.drain_ipcl(), [])
            qemu.send_ipcl(0x0E, 0x01, b"\x01")
            self.assertEqual(qemu.drain_ipcl(), vrm_before)
            qemu.drain_vip_ctl(wait=0.05)

            # MQB 25-byte live coding accepted when platform == 2
            self.assertEqual(qemu.send_vip_cmd("VRM 2 2 56 1 5GD035187B"), "OK VRM\n")
            qemu.drain_ipcl()
            # ...and a 7-byte PQ string is rejected on MQB.
            self.assertEqual(qemu.send_vip_cmd("CODING 16020040010005"), "ERR CODING_INVALID\n")
            self.assertEqual(qemu.drain_ipcl(), [])
            self.assertEqual(qemu.send_vip_cmd(f"CODING {mqb_hex}"), "OK CODING\n")
            self.assertEqual(
                qemu.drain_ipcl(),
                [(0x07, 0x01, b"\x1c\x06\x00\x05" + bytes.fromhex(mqb_hex))],
            )

    def test_vip_phase3_dsp_0x03_runtime(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            qemu.drain_vip_ctl(wait=0.02)
            qemu.drain_ipcl()

            # Mute + volume + bal/fad/EQ update host AUDIO notifications
            qemu.send_ipcl(0x03, 0x00, b"\x01\x00\x01")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x41\x00\x01\x00\x00")])
            ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("AUDIO VOL=10 MUTE=1 BAL=9 FAD=9", ctl)

            qemu.send_ipcl(0x03, 0x00, b"\x02\x00\x12")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x42\x00\x12\x00")])
            ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("AUDIO VOL=18 MUTE=1 BAL=9 FAD=9", ctl)

            qemu.send_ipcl(0x03, 0x00, b"\x07\x00\x0c")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x47\x00\x0c\x00")])
            ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("AUDIO VOL=18 MUTE=1 BAL=12 FAD=9", ctl)

            qemu.send_ipcl(0x03, 0x00, b"\x08\x00\x06")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x48\x00\x06\x00")])
            ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("AUDIO VOL=18 MUTE=1 BAL=12 FAD=6", ctl)

            for cmd_id, expected_eq in (
                (0x0A, "BASS=11 MID=9 TREB=9"),
                (0x0B, "BASS=11 MID=7 TREB=9"),
                (0x0C, "BASS=11 MID=7 TREB=14"),
            ):
                val = {"B": 11, "M": 7, "T": 14}[{0x0A: "B", 0x0B: "M", 0x0C: "T"}[cmd_id]]
                qemu.send_ipcl(0x03, 0x00, bytes([cmd_id, 0x00, val]))
                self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, bytes([cmd_id | 0x40, 0x00, val, 0x00]))])
                ctl = qemu.drain_vip_ctl(wait=0.1)
                self.assertIn("AUDIO VOL=18 MUTE=1 BAL=12 FAD=6", ctl)
                self.assertIn(expected_eq, ctl)

            # GEQ preset (0x09): [0x09, ch, preset, bass, mid, treb]
            qemu.send_ipcl(0x03, 0x00, b"\x09\x00\x02\x0a\x0b\x0c")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x49\x00\x02\x00")])
            ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("BASS=10 MID=11 TREB=12", ctl)

            # Generic ACKs for 0x03..0x06 and 0x0d..0x13 (including 2-byte short form)
            for cmd_id in (0x03, 0x04, 0x05, 0x06, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13):
                with self.subTest(dsp_cmd=f"0x{cmd_id:02x}"):
                    qemu.send_ipcl(0x03, 0x00, bytes([cmd_id, 0x01, 0x05]))
                    self.assertEqual(
                        qemu.drain_ipcl(),
                        [(0x03, 0x02, bytes([cmd_id | 0x40, 0x01, 0x05, 0x00]))],
                    )
            qemu.send_ipcl(0x03, 0x00, b"\x12\x01")
            self.assertEqual(qemu.drain_ipcl(), [(0x03, 0x02, b"\x52\x01\x00\x00")])

    def test_vip_aux_ecall_safecode_odo_mfa_diag_backlight_pwr_sysupdate_runtime(self):
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with QemuVipHarness() as qemu:
            qemu.drain_vip_ctl(wait=0.02)
            qemu.drain_ipcl()

            # 1. AUX 1/0 + IPCL 0x08:0x03 [0x03]
            self.assertEqual(qemu.send_vip_cmd("AUX 1"), "OK AUX\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x82\x01")])
            qemu.send_ipcl(0x08, 0x03, b"\x03")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x82\x01")])
            qemu.drain_vip_ctl(wait=0.05)
            self.assertEqual(qemu.send_vip_cmd("AUX 0"), "OK AUX\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x82\x00")])
            qemu.send_ipcl(0x08, 0x03, b"\x03")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x82\x00")])
            qemu.drain_vip_ctl(wait=0.05)

            # 2. ECALL 1/0 + IPCL 0x08:0x03 [0x19]
            self.assertEqual(qemu.send_vip_cmd("ECALL 1"), "OK ECALL\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x90\x01")])
            qemu.send_ipcl(0x08, 0x03, b"\x19")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x90\x01")])
            qemu.drain_vip_ctl(wait=0.05)
            self.assertEqual(qemu.send_vip_cmd("ECALL 0"), "OK ECALL\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x90\x00")])
            qemu.send_ipcl(0x08, 0x03, b"\x19")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x90\x00")])
            qemu.drain_vip_ctl(wait=0.05)

            # 3. SAFECODE / DELIVERY / ODO / MFA
            self.assertEqual(qemu.send_vip_cmd("SAFECODE 1"), "OK SAFECODE\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x06, 0x0C, b"\x01\x01")])
            self.assertEqual(qemu.send_vip_cmd("DELIVERY 1"), "OK DELIVERY\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x06, 0x0C, b"\x02\x01")])
            # BAP startup reflects live safe_code_locked and delivery_mode
            qemu.send_ipcl(0x0C, 0x01, b"\x57")
            bap_frames = qemu.drain_ipcl()
            bap_net2hmi = [pl for grp, sub, pl in bap_frames if (grp, sub) == (0x06, 0x0C)]
            self.assertIn(b"\x01\x01", bap_net2hmi)
            self.assertIn(b"\x02\x01", bap_net2hmi)
            qemu.drain_vip_ctl(wait=0.05)

            self.assertEqual(qemu.send_vip_cmd("SAFECODE 0"), "OK SAFECODE\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x06, 0x0C, b"\x01\x00")])
            self.assertEqual(qemu.send_vip_cmd("DELIVERY 0"), "OK DELIVERY\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x06, 0x0C, b"\x02\x00")])

            self.assertEqual(qemu.send_vip_cmd("ODO 123456"), "OK ODO\n")
            self.assertEqual(qemu.drain_ipcl(), [(0x06, 0x0C, b"\x03\x01\xe2\x40")])

            self.assertEqual(qemu.send_vip_cmd("MFA 60 7 450 120"), "OK MFA\n")
            mfa_frames = qemu.drain_ipcl()
            self.assertEqual(len(mfa_frames), 2)
            self.assertEqual(mfa_frames[0], (0x0C, 0x02, struct.pack(">BHHBB", 0x53, 450, 0xFFFF, 0, 0)))
            self.assertEqual(
                mfa_frames[1],
                (0x0C, 0x02, struct.pack(">BHHBBIIHBB", 0x56, 70, 0, 0, 0, 1200, 120, 600, 0, 0)),
            )

            # 4. Backlight 0x08:0x03 [0x04]/[0x05] notifies host without resetting power state
            qemu.drain_vip_ctl(wait=0.05)
            qemu.send_ipcl(0x08, 0x03, b"\x05")
            self.assertEqual(qemu.drain_ipcl(), [])
            ctl0 = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("BACKLIGHT 0\n", ctl0)

            qemu.send_ipcl(0x08, 0x03, b"\x04")
            self.assertEqual(qemu.drain_ipcl(), [])
            ctl1 = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("BACKLIGHT 1\n", ctl1)

            # 5. Diag Ch 36 (actionId=9) & Ch 47 (actionId=10)
            qemu.send_ipcl(0x07, 0x00, b"\x03\x06\x00\x09")
            self.assertEqual(qemu.drain_ipcl(), [(0x07, 0x01, b"\x04\x06\x00\x09\x05")])
            qemu.send_ipcl(0x07, 0x00, b"\x03\x06\x00\x0a")
            self.assertEqual(qemu.drain_ipcl(), [(0x07, 0x01, b"\x04\x06\x00\x0a\x00")])

            # 6. IPCL 0x01:0x0C logs USB_PWR / DISP_PWR cleanly without ERR
            qemu.drain_vip_ctl(wait=0.05)
            qemu.send_ipcl(0x01, 0x0C, b"\x02")
            usb_ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("USB_PWR", usb_ctl)
            self.assertNotIn("ERR", usb_ctl)

            qemu.send_ipcl(0x01, 0x0C, b"\x04\x00")
            disp_ctl = qemu.drain_vip_ctl(wait=0.1)
            self.assertIn("DISP_PWR", disp_ctl)
            self.assertNotIn("ERR", disp_ctl)

            # 7. IPCL 0x0B:0x02 [0x01] emits REBOOT SYSUPDATE\n and triggers system_reset
            self.assertEqual(qemu.send_vip_cmd("AUX 1"), "OK AUX\n")
            self.assertEqual(qemu.send_vip_cmd("ECALL 1"), "OK ECALL\n")
            qemu.drain_ipcl()
            qemu.drain_vip_ctl(wait=0.05)

            qemu.send_ipcl(0x0B, 0x02, b"\x01")
            reboot_ctl = qemu.drain_vip_ctl(wait=0.2)
            self.assertIn("REBOOT SYSUPDATE\n", reboot_ctl)

            # Wait briefly for QEMU main loop to execute reset and emit QMP RESET event
            reset_events = []
            deadline = time.monotonic() + 2.0
            while time.monotonic() < deadline:
                msg = qemu._read_qmp_json(timeout=0.3)
                if msg.get("event") == "RESET":
                    reset_events.append(msg)
                    break
            self.assertTrue(reset_events, "Expected QMP RESET event from IPCL 0x0B:0x02 [0x01]")
            # Verify vip_reset_hold cleared non-NV Phase 3 fields
            qemu.drain_ipcl()
            qemu.send_ipcl(0x08, 0x03, b"\x03")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x82\x00")])
            qemu.send_ipcl(0x08, 0x03, b"\x19")
            self.assertEqual(qemu.drain_ipcl(), [(0x08, 0x02, b"\x90\x00")])

    def test_rvc_gpio44_wiring_and_ipu_fg_overlay_channel27(self):
        rcd330_c = (ROOT / "qemu/hw/arm/rcd330.c").read_text()
        vip_c = (ROOT / "qemu/hw/misc/rcd330_vip.c").read_text()
        ipu_c = (ROOT / "qemu/hw/display/imx6_ipu.c").read_text()
        self.assertIn('"rev-gpio"', rcd330_c)
        self.assertIn("s->soc.gpio[1]), 12", rcd330_c)
        self.assertIn("rev_gpio_irq", vip_c)
        self.assertIn("IPU_DP_BASE", ipu_c)
        self.assertIn("27 * 0x40", ipu_c)

    def test_rvc_gpio44_polarity_mmio_and_hal_shim_sync(self):
        # 1. Runtime QEMU check: active-low GPIO2_12 (PSR 0x020a0008 bit 12) + VIP MMIO 0x18 bit 2
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        gpio2_psr = 0x020A0008
        vip_status_mmio = 0x021FC018
        with QemuVipHarness() as qemu:
            # At boot/reset: idle/forward -> gpio44 = HIGH (1)
            self.assertEqual(qemu.read_u32(vip_status_mmio) & 4, 4)
            self.assertEqual(qemu.read_u32(gpio2_psr) & (1 << 12), 1 << 12)

            # REV 1 -> reverse engaged -> gpio44 = LOW (0)
            self.assertEqual(qemu.send_vip_cmd("REV 1"), "OK REV\n")
            self.assertEqual(qemu.read_u32(vip_status_mmio) & 4, 0)
            self.assertEqual(qemu.read_u32(gpio2_psr) & (1 << 12), 0)

            # REV 0 -> idle -> gpio44 = HIGH (1)
            self.assertEqual(qemu.send_vip_cmd("REV 0"), "OK REV\n")
            self.assertEqual(qemu.read_u32(vip_status_mmio) & 4, 4)
            self.assertEqual(qemu.read_u32(gpio2_psr) & (1 << 12), 1 << 12)

            # Assert REV 1, then QMP system_reset -> gpio44 restored HIGH in exit phase
            self.assertEqual(qemu.send_vip_cmd("REV 1"), "OK REV\n")
            self.assertEqual(qemu.read_u32(gpio2_psr) & (1 << 12), 0)
            reset_resp = qemu.qmp_cmd("system_reset")
            self.assertIn("return", reset_resp)
            self.assertEqual(qemu.read_u32(vip_status_mmio) & 4, 4)
            self.assertEqual(qemu.read_u32(gpio2_psr) & (1 << 12), 1 << 12)

        # 2. Host C compile + runtime check for hal_gpio_shim.c open_gpio_emu live sync
        harness = r"""
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "hal_gpio_shim.c"

static void read_gpio44(char out[8]) {
    int fd = open("/sys/class/gpio/gpio44/value", O_RDONLY);
    assert(fd >= 0);
    memset(out, 0, 8);
    ssize_t n = read(fd, out, 7);
    assert(n == 2);
    close(fd);
}

int main(void) {
    char buf[8];
    unlink("/tmp/gpio_emu/gpio44_value");

    /* NULL MMIO fallback -> defaults to "1\n" (idle, never reverse at boot) */
    g_vip_mmio = NULL;
    read_gpio44(buf);
    assert(strcmp(buf, "1\n") == 0);

    /* Live MMIO bit 2 toggling: 0 -> "0\n" (REV 1), 4 -> "1\n" (REV 0) */
    volatile uint32_t fake_mmio[16] = {0};
    g_vip_mmio = fake_mmio;
    fake_mmio[0x18 / 4] = 0u;
    read_gpio44(buf);
    assert(strcmp(buf, "0\n") == 0);

    fake_mmio[0x18 / 4] = 4u;
    read_gpio44(buf);
    assert(strcmp(buf, "1\n") == 0);

    fake_mmio[0x18 / 4] = 0u;
    read_gpio44(buf);
    assert(strcmp(buf, "0\n") == 0);

    /* Ensure stale trailing bytes are truncated cleanly when NULL fallback runs */
    g_vip_mmio = NULL;
    int raw = open("/tmp/gpio_emu/gpio44_value", O_RDWR);
    assert(raw >= 0);
    assert(write(raw, "0\nextra", 7) == 7);
    close(raw);
    read_gpio44(buf);
    assert(strcmp(buf, "1\n") == 0);
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            src = tp / "test_gpio44_shim.c"
            bin_path = tp / "test_gpio44_shim"
            src.write_text(harness)
            comp = subprocess.run(
                [
                    "cc",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    f"-I{ROOT / 'tools/arm_hal_shim'}",
                    str(src),
                    "-o",
                    str(bin_path),
                    "-ldl",
                    "-lpthread",
                ],
                capture_output=True,
                text=True,
            )
            self.assertEqual(comp.returncode, 0, f"Compile failed:\n{comp.stderr}")
            self.assertEqual(comp.stderr.strip(), "", f"Unexpected warnings:\n{comp.stderr}")
            run_res = subprocess.run([str(bin_path)], capture_output=True, text=True)
            self.assertEqual(run_res.returncode, 0, run_res.stderr)

    def test_ipu_channel27_fg_overlay_alpha_colorkey_pos_and_teardown(self):
        import json as _json

        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        ipu_base = 0x02400000
        ipu_idmac_ch_en_1 = ipu_base + 0x00208004
        ipu_dp_com_conf_sync = ipu_base + 0x00218000
        ipu_dp_graph_wind_ctrl_sync = ipu_base + 0x00218004
        ipu_dp_fg_pos_sync = ipu_base + 0x00218008
        cpmem_ch23_w1 = ipu_base + 0x00300000 + 23 * 0x40 + 0x20
        cpmem_ch27_w1 = ipu_base + 0x00300000 + 27 * 0x40 + 0x20
        bg_phys = 0x2C000000
        fg_phys = 0x2D000000

        def qmp_exec(qemu: QemuVipHarness, execute: str, arguments: dict) -> dict:
            payload = _json.dumps({"execute": execute, "arguments": arguments}).encode("utf-8") + b"\n"
            qemu.qmp_fifo.write(payload)
            deadline = time.monotonic() + 5.0
            while True:
                rem = deadline - time.monotonic()
                if rem <= 0:
                    raise TimeoutError(f"Timed out waiting for QMP {execute}")
                msg = qemu._read_qmp_json(timeout=rem)
                if "event" in msg:
                    continue
                return msg

        def write_mem(qemu: QemuVipHarness, addr: int, data: bytes) -> None:
            chunk = 1024
            for off in range(0, len(data), chunk):
                part = data[off : off + chunk]
                reply = qemu._gdb_packet(f"M{addr + off:08x},{len(part):x}:{part.hex()}")
                if reply != "OK":
                    raise AssertionError(f"GDB write failed at 0x{addr + off:08x}: {reply!r}")

        def read_ppm_pixel(ppm_path: pathlib.Path, x: int, y: int) -> tuple[int, int, int]:
            blob = ppm_path.read_bytes()
            # Parse P6 header: P6\n800 480\n255\n
            nl1 = blob.find(b"\n")
            nl2 = blob.find(b"\n", nl1 + 1)
            nl3 = blob.find(b"\n", nl2 + 1)
            hdr = blob[:nl3].decode("ascii").split()
            self.assertEqual(hdr, ["P6", "800", "480", "255"])
            pix_off = nl3 + 1 + (y * 800 + x) * 3
            return blob[pix_off], blob[pix_off + 1], blob[pix_off + 2]

        def fill_rows(qemu: QemuVipHarness, phys: int, row_bytes: bytes, rows: list[int]) -> None:
            for r in rows:
                write_mem(qemu, phys + r * len(row_bytes), row_bytes)

        with tempfile.TemporaryDirectory() as tmp:
            ppm = pathlib.Path(tmp) / "screen.ppm"
            with QemuVipHarness() as qemu:
                # 1. Ch 27 disabled -> Ch 23 fast path only (solid blue BG, red FG ignored)
                blue_row32 = struct.pack("<I", 0xFF0000FF) * 800
                red_row32 = struct.pack("<I", 0xFFFF0000) * 800
                fill_rows(qemu, bg_phys, blue_row32, [0, 10, 49, 50, 100])
                fill_rows(qemu, fg_phys, red_row32, [0, 10, 49, 50, 100])
                qemu.write_u32(cpmem_ch23_w1, bg_phys >> 3)  # bpp_code=0 -> 32bpp
                qemu.write_u32(cpmem_ch27_w1, fg_phys >> 3)  # bpp_code=0 -> 32bpp
                qemu.write_u32(ipu_dp_com_conf_sync, 0x07)   # FG_EN | GWSEL | GWAM
                qemu.write_u32(ipu_dp_graph_wind_ctrl_sync, 0xFF000000)
                qemu.write_u32(ipu_idmac_ch_en_1, 1 << 23)   # Ch 27 OFF
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 100), (0, 0, 255))

                # 2. Ch 27 enabled + global alpha 128, GWSEL=1 (FG on top)
                qemu.write_u32(ipu_dp_com_conf_sync, 0x07)  # FG_EN | GWSEL | GWAM
                qemu.write_u32(ipu_dp_graph_wind_ctrl_sync, 128 << 24)
                qemu.write_u32(ipu_idmac_ch_en_1, (1 << 23) | (1 << 27))
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                r, g, b = read_ppm_pixel(ppm, 100, 100)
                self.assertIn(r, (127, 128))
                self.assertEqual(g, 0)
                self.assertIn(b, (126, 127))

                # 3. 16bpp RGB565 BG (pure green 0x07e0) + 32bpp FG local per-pixel alpha (GWAM=0, GWSEL=1)
                green_row16 = struct.pack("<H", 0x07E0) * 800
                fill_rows(qemu, bg_phys, green_row16, [10, 50])
                qemu.write_u32(cpmem_ch23_w1, (bg_phys >> 3) | (3 << 29))  # 16bpp
                fg_row = bytearray(red_row32)
                struct.pack_into("<I", fg_row, 10 * 4, 0x00FF0000)  # alpha=0 at x=10
                struct.pack_into("<I", fg_row, 20 * 4, 0xFFFF0000)  # alpha=255 at x=20
                write_mem(qemu, fg_phys + 10 * 3200, bytes(fg_row))
                qemu.write_u32(ipu_dp_com_conf_sync, 0x03)  # FG_EN | GWSEL (GWAM=0)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 10, 10), (0, 255, 0))
                self.assertEqual(read_ppm_pixel(ppm, 20, 10), (255, 0, 0))

                # 4. Color key (GWCKE=bit 3 = 0x08) with GWSEL=1, GWAM=1, GWAV=255, GWCK=0xFF00FF
                struct.pack_into("<I", fg_row, 10 * 4, 0xFFFF00FF)  # magenta key at x=10
                struct.pack_into("<I", fg_row, 12 * 4, 0xFFFFFF00)  # yellow non-key at x=12
                write_mem(qemu, fg_phys + 10 * 3200, bytes(fg_row))
                qemu.write_u32(ipu_dp_com_conf_sync, 0x01 | 0x02 | 0x04 | 0x08)
                qemu.write_u32(ipu_dp_graph_wind_ctrl_sync, (0xFF << 24) | 0xFF00FF)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 10, 10), (0, 255, 0))
                self.assertEqual(read_ppm_pixel(ppm, 12, 10), (255, 255, 0))

                # 5. GWSEL=0 (BG on top, local alpha) matching stock opt/hmi + opt/camera
                bg_row32 = bytearray(blue_row32)
                struct.pack_into("<I", bg_row32, 50 * 4, 0x000000FF)  # alpha=0 -> FG shows through
                struct.pack_into("<I", bg_row32, 51 * 4, 0xFF0000FF)  # alpha=255 -> BG stays
                write_mem(qemu, bg_phys + 50 * 3200, bytes(bg_row32))
                qemu.write_u32(cpmem_ch23_w1, bg_phys >> 3)  # 32bpp BG
                qemu.write_u32(ipu_dp_com_conf_sync, 0x01)   # FG_EN only (GWSEL=0, GWAM=0)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 50, 50), (255, 0, 0))
                self.assertEqual(read_ppm_pixel(ppm, 51, 50), (0, 0, 255))

                # 6. 24bpp FG + DP_FG_POS_SYNC (FGXP=100, FGYP=50), then out-of-bounds clamp check
                cyan_row24 = b"\xff\xff\x00" * 800  # BGR24 -> R=0, G=255, B=255
                write_mem(qemu, fg_phys + 0 * 2400, cyan_row24)
                qemu.write_u32(cpmem_ch27_w1, (fg_phys >> 3) | (2 << 29))  # 24bpp
                qemu.write_u32(ipu_dp_com_conf_sync, 0x07)  # FG_EN | GWSEL | GWAM
                qemu.write_u32(ipu_dp_graph_wind_ctrl_sync, 0xFF000000)
                qemu.write_u32(ipu_dp_fg_pos_sync, (100 << 16) | 50)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 99, 50), (0, 0, 255))
                self.assertEqual(read_ppm_pixel(ppm, 100, 49), (0, 0, 255))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 255, 255))

                # Out-of-bounds DP_FG_POS_SYNC must clamp cleanly and show BG
                qemu.write_u32(ipu_dp_fg_pos_sync, (900 << 16) | 600)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 0, 255))

                # Restore valid pos, composite again, then disable Ch 27 -> clean teardown to BG
                qemu.write_u32(ipu_dp_fg_pos_sync, (100 << 16) | 50)
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 255, 255))

                # DP_COM_CONF_FG_EN=0 blanks the overlay even with IDMAC Ch 27 still on
                qemu.write_u32(ipu_dp_com_conf_sync, 0x06)  # GWSEL | GWAM, FG_EN cleared
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 0, 255))
                qemu.write_u32(ipu_dp_com_conf_sync, 0x07)  # FG_EN back on -> overlay returns
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 255, 255))

                qemu.write_u32(ipu_idmac_ch_en_1, 1 << 23)  # Ch 27 OFF
                self.assertIn("return", qmp_exec(qemu, "screendump", {"filename": str(ppm)}))
                self.assertEqual(read_ppm_pixel(ppm, 100, 50), (0, 0, 255))

    def test_run_rcd330_usb_storage_flag(self):
        import shlex

        out = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", "--usb", "/tmp/music.img"],
            text=True,
        )
        tokens = shlex.split(out.strip().splitlines()[-1])
        self.assertIn("if=none,id=usbstick,file=/tmp/music.img,format=raw", tokens)
        self.assertIn("usb-storage,drive=usbstick,bus=usb-bus.0", tokens)
        self.assertEqual(tokens[tokens.index("-serial") + 1], "stdio")
        self.assertNotIn("null", [tokens[i + 1] for i, t in enumerate(tokens) if t == "-serial" and i + 1 < len(tokens)])

        out_eq = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", "--usb=/tmp/usb2.img"],
            text=True,
        )
        tokens_eq = shlex.split(out_eq.strip().splitlines()[-1])
        self.assertIn("if=none,id=usbstick,file=/tmp/usb2.img,format=raw", tokens_eq)
        self.assertIn("usb-storage,drive=usbstick,bus=usb-bus.0", tokens_eq)

        # Verify qemu-system-arm -M rcd330 realizes usb-storage on usb-bus.0
        # (the fsl-ehci.0 OTG controller, the only one the 3.0.35 kernel probes)
        self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
        with tempfile.NamedTemporaryFile(suffix=".img") as img:
            img.truncate(1024 * 1024)
            with QemuVipHarness(
                extra_args=[
                    "-drive", f"if=none,id=usbstick,file={img.name},format=raw",
                    "-device", "usb-storage,drive=usbstick,bus=usb-bus.0",
                ]
            ) as qemu:
                status = qemu.qmp_cmd("query-status")
                self.assertIn("return", status)

    def test_hmi_qemu_forwards_sd_and_usb_flags(self):
        from unittest import mock

        sys.path.insert(0, str(ROOT / "tools"))
        import hmi_qemu

        captured_cmds = []

        class FakeProc:
            def __init__(self, cmd):
                captured_cmds.append(cmd)
                self.pid = 999999
                self.returncode = None
                self.stdin = mock.Mock()
                self.stdout = mock.Mock()
                self.stdout.read1.return_value = b""

            def poll(self):
                return 0

            def wait(self, timeout=None):
                return 0

        with mock.patch.object(hmi_qemu.subprocess, "Popen", side_effect=lambda cmd, **kw: FakeProc(cmd)):
            with hmi_qemu.Rcd330Qemu(sd_img="/tmp/sd.img", usb_img="/tmp/usb.img") as _:
                pass
            with hmi_qemu.Rcd330Qemu() as _:
                pass

        self.assertEqual(len(captured_cmds), 2)
        cmd_with_imgs, cmd_default = captured_cmds
        self.assertIn("--sd", cmd_with_imgs)
        self.assertEqual(cmd_with_imgs[cmd_with_imgs.index("--sd") + 1], "/tmp/sd.img")
        self.assertIn("--usb", cmd_with_imgs)
        self.assertEqual(cmd_with_imgs[cmd_with_imgs.index("--usb") + 1], "/tmp/usb.img")
        self.assertNotIn("--sd", cmd_default)
        self.assertNotIn("--usb", cmd_default)


@unittest.skipUnless(
    os.environ.get("RCD330_QEMU_TESTS") == "1",
    "set RCD330_QEMU_TESTS=1 to run the live 5624_vw BT/USB boot test",
)
class TestEmuPlan3LiveBoot(unittest.TestCase):
    """One stock 5624_vw boot covering live opt/bt over UART5 and --usb."""

    @classmethod
    def setUpClass(cls):
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import Rcd330Qemu

        cls._img = tempfile.NamedTemporaryFile(suffix=".img", delete=False)
        cls._img.truncate(1024 * 1024)
        cls._img.close()
        cls.qemu = Rcd330Qemu(usb_img=cls._img.name)
        cls.qemu.start()
        try:
            cls.qemu.wait_serial(r"\[HMI_START\]HMI main start", 240)
        except Exception:
            cls.qemu.close()
            os.unlink(cls._img.name)
            raise

    @classmethod
    def tearDownClass(cls):
        cls.qemu.close()
        os.unlink(cls._img.name)

    def _bt_info(self):
        line = self.qemu.vip("BT INFO")
        head, _, name = line.partition(" LOCAL_NAME=")  # name may contain spaces
        info = dict(tok.split("=", 1) for tok in head.split(" ") if "=" in tok)
        info["LOCAL_NAME"] = name.rstrip("\n")
        return info

    def test_opt_bt_configures_alps_module_over_ttymxc4(self):
        # Retail opt/bt: bt_hw_init pulses gpio176 (BT_RST) -> module boots ->
        # ASIP_INIT/0x0401 over SDMA-driven UART5 -> BtConfigInitSM pushes the
        # local name and config commands back over /dev/ttymxc4.
        deadline = time.monotonic() + 120
        info = self._bt_info()
        while time.monotonic() < deadline:
            info = self._bt_info()
            if info.get("LOCAL_NAME") and int(info.get("CMD_COUNT", "0")) >= 10:
                break
            time.sleep(2)
        self.assertEqual(info.get("LOCAL_NAME"), "VW Radio", info)
        self.assertGreaterEqual(int(info["CMD_COUNT"]), 10, info)
        self.assertEqual(info["ECNR"], "1")
        self.assertTrue(self.qemu.vip("BT STATUS").startswith("ECNR=1 "))
        serial = self.qemu.serial_text()
        self.assertNotIn("Timeout waiting for CH0 ready", serial)
        self.assertNotIn("error in RX dma configuration", serial)

    def test_usb_mass_storage_enumerates(self):
        self.qemu.wait_serial(r"sd \d+:\d+:\d+:\d+: \[sda\] Attached SCSI disk", 60)
        serial = self.qemu.serial_text()
        self.assertIn("using fsl-ehci", serial)
        self.assertRegex(serial, r"scsi\d+ : usb-storage")
        self.assertIn("QEMU HARDDISK", serial)


if __name__ == "__main__":
    unittest.main()
