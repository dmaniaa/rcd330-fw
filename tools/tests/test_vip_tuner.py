#!/usr/bin/env python3
"""Fast offline unit tests for Rcd330Qemu VIP drain/sync/drag helpers.

Note: The HLE VIP tuner peer (`HOSTCMD 05 01` / `TUNER_TRACE`) was retired when
RCD 330 emulation moved to the real Renesas RH850 VIP MCU (`qemu-system-rh850`).
Live RH850 + RIIC0 SAF775x tuner/RDS verification lives in
`tools/tests/test_rh850_vip_boot.py`.
"""
import os
import pathlib
import socket
import struct
import sys
import threading
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from hmi_qemu import Rcd330Qemu  # noqa: E402

FM_EMPTY_SENTINEL = 0x3200  # > 0x2a30 max valid FM freq (10800), from vipImage.bin 0x33e56


def _poll_tuner_events(qemu, since, pred, timeout=3.0):
    deadline = time.monotonic() + timeout
    while True:
        ev = qemu.tuner_events(since)
        if pred(ev):
            return ev
        if time.monotonic() > deadline:
            return ev
        time.sleep(0.02)


class VipHelperUnitTest(unittest.TestCase):
    """Fast offline unit tests for Rcd330Qemu VIP drain/sync/drag helpers."""

    def test_drain_vip_separates_evt_and_async_lines_from_replies(self):
        client, server = socket.socketpair()
        q = Rcd330Qemu()
        q._vip_sock = client
        q._vip_drain = threading.Thread(target=q._drain_vip, args=(client,), daemon=True)
        q._vip_drain.start()

        def peer():
            try:
                f = server.makefile("rwb", buffering=0)
                line1 = f.readline().decode().strip()
                assert line1 == "TUNER_TRACE 1", line1
                f.write(
                    b"HOST_TX 0x01 0x03 len=4\n"
                    b"AUDIO VOL=10 MUTE=0 BAL=9 FAD=9 BASS=9 MID=9 TREB=9\n"
                    b"BACKLIGHT 1\n"
                    b"EVT OTHER ignored\n"
                    b"OK TUNER_TRACE\n"
                )
                line2 = f.readline().decode().strip()
                assert line2 == "HOSTCMD 05 01 370002", line2
                f.write(
                    b"EVT TUNERCMD 370002\n"
                    b"EVT TUNER 3d2e22565720524144494f00000200\n"
                    b"HOST_TX 0x05 0x01 len=3\n"
                    b"OK HOSTCMD\n"
                    b"EVT TUNER 3dc02342415945524e203300000100\n"
                )
                line3 = f.readline().decode().strip()
                assert line3 == "PING", line3
                f.write(b"PONG rcd330-vip\n")
            finally:
                server.close()

        t = threading.Thread(target=peer, daemon=True)
        t.start()
        try:
            q.tuner_trace(True)
            since = q.tuner_mark()
            q.hostcmd(0x05, 0x01, bytes([0x37, 0x00, 0x02]))
            reply = q.vip("PING")
            self.assertEqual(reply, "PONG rcd330-vip")
            ev = _poll_tuner_events(q, since, lambda e: len([p for k, p in e if k == "RX"]) >= 2, timeout=1.0)
            self.assertEqual(ev[0], ("CMD", bytes([0x37, 0x00, 0x02])))
            rx = [p for k, p in ev if k == "RX"]
            self.assertEqual(len(rx), 2)
            self.assertEqual(rx[0][0], 0x3d)
            self.assertEqual(rx[1][0], 0x3d)
        finally:
            client.close()
            q._vip_drain.join(timeout=2)
            t.join(timeout=2)

    def test_vip_discards_stale_reply_after_timeout(self):
        client, server = socket.socketpair()
        q = Rcd330Qemu()
        q._vip_sock = client
        q._vip_drain = threading.Thread(target=q._drain_vip, args=(client,), daemon=True)
        q._vip_drain.start()
        late_sent = threading.Event()

        def peer():
            try:
                f = server.makefile("rwb", buffering=0)
                assert f.readline().decode().strip() == "SLOW"
                time.sleep(0.4)  # reply arrives after the client timed out
                f.write(b"LATE\n")
                late_sent.set()
                assert f.readline().decode().strip() == "PING"
                f.write(b"PONG rcd330-vip\n")
            finally:
                server.close()

        t = threading.Thread(target=peer, daemon=True)
        t.start()
        try:
            with self.assertRaises(TimeoutError):
                q.vip("SLOW", timeout=0.1)
            self.assertTrue(late_sent.wait(2.0))
            time.sleep(0.1)  # let the drain thread queue the stale reply
            self.assertEqual(q.vip("PING", timeout=2.0), "PONG rcd330-vip")
        finally:
            client.close()
            q._vip_drain.join(timeout=2)
            t.join(timeout=2)

    def test_close_shuts_down_vip_socket_before_close(self):
        calls = []

        class FakeSock:
            def shutdown(self, how):
                calls.append(("shutdown", how))

            def close(self):
                calls.append(("close",))

        q = Rcd330Qemu()
        q._vip_sock = FakeSock()
        q.close()
        self.assertEqual(calls, [("shutdown", socket.SHUT_RDWR), ("close",)])

        # A drain thread blocked in recv() unblocks promptly on close().
        client, server = socket.socketpair()
        q = Rcd330Qemu()
        q._vip_sock = client
        q._vip_drain = threading.Thread(target=q._drain_vip, args=(client,), daemon=True)
        q._vip_drain.start()
        start = time.monotonic()
        q.close()
        self.assertLess(time.monotonic() - start, 1.5)
        self.assertIsNone(q._vip_drain)
        server.close()

    def test_drag_sends_press_interpolated_moves_and_release(self):
        q = Rcd330Qemu()
        sent = []
        q._qmp_cmd = lambda payload, timeout=10.0: sent.append(payload) or {"return": {}}
        q.drag(100, 200, 300, 200, steps=4, hold_s=0.0, step_delay_s=0.0)
        self.assertGreaterEqual(len(sent), 6)
        first_events = sent[0]["arguments"]["events"]
        self.assertEqual(first_events[2], {"type": "btn", "data": {"down": True, "button": "left"}})
        xs = [
            ev["data"]["value"]
            for call in sent[:-1]
            for ev in call["arguments"]["events"]
            if ev["type"] == "abs" and ev["data"]["axis"] == "x"
        ]
        self.assertEqual(xs[0], int(round(100 * 32767 / 799.0)))
        self.assertEqual(xs[-1], int(round(300 * 32767 / 799.0)))
        self.assertEqual(xs, sorted(xs))
        last_events = sent[-1]["arguments"]["events"]
        self.assertEqual(last_events, [{"type": "btn", "data": {"down": False, "button": "left"}}])

        with self.assertRaises(ValueError):
            q.drag(-1, 0, 100, 100)
        with self.assertRaises(ValueError):
            q.drag(0, 0, 800, 100)


if __name__ == "__main__":
    unittest.main()
