#!/usr/bin/env python3
"""Tests for the QEMU VIP AM/FM tuner peer (`05:01` -> `05:00`), HOSTCMD,
TUNER_TRACE, and Rcd330Qemu trace/drag helpers.

Fast unit tests run always (`VipHelperUnitTest`). Live QEMU tests require
`RCD330_QEMU_TESTS=1` and share one stock HMI boot across `VipTunerLiveTest`.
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


@unittest.skipUnless(
    os.environ.get("RCD330_QEMU_TESTS") == "1",
    "set RCD330_QEMU_TESTS=1 to run live QEMU VIP tuner tests",
)
class VipTunerLiveTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.qemu = Rcd330Qemu()
        cls.qemu.start()
        try:
            cls.qemu.wait_hmi_ready()
            cls.qemu.tuner_trace(True)
        except Exception:
            cls.qemu.close()
            raise

    @classmethod
    def tearDownClass(cls):
        cls.qemu.close()

    def _tune_fm(self, freq_10khz):
        q = self.qemu
        q.hostcmd(0x05, 0x01, bytes([0x30, 0x00]))
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x65, (freq_10khz >> 8) & 0xff, freq_10khz & 0xff]))
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        rx = [p for k, p in ev if k == "RX" and p[0] == 0x3d]
        self.assertTrue(rx, f"expected 0x3d after tuning to {freq_10khz}")
        self.assertEqual(int.from_bytes(rx[-1][1:3], "little"), freq_10khz)
        return rx[-1][1:3]

    def test_seek_up_tunes_next_station(self):
        q = self.qemu
        start_freq = self._tune_fm(8750)
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x37, 0x00, 0x02]))  # OnSeekUpOpera 0xad5d4
        ev = _poll_tuner_events(
            q, since,
            lambda e: len([p for k, p in e if k == "RX" and p and p[0] == 0x3d]) >= 2
            and [p for k, p in e if k == "RX" and p and p[0] == 0x3d][-1][13] == 0x01,
        )
        rx = [p for k, p in ev if k == "RX" and p[0] == 0x3d]
        self.assertGreaterEqual(len(rx), 2)                 # seeking state, then tuned
        self.assertEqual(rx[0][13], 0x02)                   # seek up state
        self.assertEqual(rx[-1][13], 0x01)                  # tuned state
        self.assertNotEqual(rx[-1][1:3], start_freq)        # landed on another station

    def test_step_up_down_with_single_step_byte(self):
        q = self.qemu
        self._tune_fm(8750)

        # Step(+1) sends 0x37 0x02 0x01 and Step(-1) sends 0x37 0x03 0x01 (0xad560);
        # byte[1] == 0x02 / 0x03 must step rather than collide with SeekStop / SeekCancel.
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x37, 0x02, 0x01]))
        ev_up = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        rx_up = [p for k, p in ev_up if k == "RX" and p[0] == 0x3d][-1]
        self.assertEqual(int.from_bytes(rx_up[1:3], "little"), 8760)
        self.assertEqual(rx_up[13], 0x01)

        since_dn = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x37, 0x03, 0x01]))
        ev_dn = _poll_tuner_events(
            q, since_dn, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        rx_dn = [p for k, p in ev_dn if k == "RX" and p[0] == 0x3d][-1]
        self.assertEqual(int.from_bytes(rx_dn[1:3], "little"), 8750)
        self.assertEqual(rx_dn[13], 0x01)

    def test_late_cancel_after_seek_and_manual_tune_does_not_revert(self):
        q = self.qemu
        self._tune_fm(8750)

        # Finish SeekUp completely -> 9120 tuned.
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x37, 0x00, 0x02]))
        ev = _poll_tuner_events(
            q, since,
            lambda e: len([p for k, p in e if k == "RX" and p and p[0] == 0x3d]) >= 2
            and [p for k, p in e if k == "RX" and p and p[0] == 0x3d][-1][13] == 0x01,
        )
        seek_freq = int.from_bytes(
            [p for k, p in ev if k == "RX" and p[0] == 0x3d][-1][1:3], "little"
        )
        self.assertEqual(seek_freq, 9120)

        # Late SeekCancel (0x37 03 00) when idle must NOT revert to 8750.
        since_c1 = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x37, 0x03, 0x00]))
        ev_c1 = _poll_tuner_events(
            q, since_c1, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        rx_c1 = [p for k, p in ev_c1 if k == "RX" and p[0] == 0x3d][-1]
        self.assertEqual(int.from_bytes(rx_c1[1:3], "little"), 9120)
        self.assertEqual(rx_c1[13], 0x01)

        # Manual tune to 10140 then idle ScanCancel / AutoStoreCancel must keep 10140.
        self._tune_fm(10140)
        for cancel_cmd in ([0x40, 0x06, 0x00], [0x3e, 0x02, 0x00]):
            since_c = q.tuner_mark()
            q.hostcmd(0x05, 0x01, bytes(cancel_cmd))
            ev_c = _poll_tuner_events(
                q, since_c, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
            )
            rx_c = [p for k, p in ev_c if k == "RX" and p[0] == 0x3d][-1]
            self.assertEqual(int.from_bytes(rx_c[1:3], "little"), 10140)
            self.assertEqual(rx_c[13], 0x01)

    def test_preset_store_recall_delete(self):
        q = self.qemu
        i = 2  # 0-based preset slot 2 -> 1-based byte (i + 1) = 3
        word_idx = 1 + i
        self._tune_fm(9850)

        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x35, i + 1, 0xff]))   # Store preset
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3f for k, p in e),
        )
        p3f = [p for k, p in ev if k == "RX" and p[0] == 0x3f][-1]
        self.assertEqual(len(p3f), 0x49)
        words = struct.unpack("<36H", p3f[1:])
        self.assertEqual(words[word_idx], 9850)

        self._tune_fm(8750)

        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x36, i + 1, 0xff]))   # Recall preset
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        p3d = [p for k, p in ev if k == "RX" and p[0] == 0x3d][-1]
        self.assertEqual(int.from_bytes(p3d[1:3], "little"), 9850)
        self.assertEqual(p3d[12], i + 1)

        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x4a, i + 1, 0x00]))   # Delete preset
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3f for k, p in e),
        )
        p3f_del = [p for k, p in ev if k == "RX" and p[0] == 0x3f][-1]
        self.assertEqual(len(p3f_del), 0x49)
        words_del = struct.unpack("<36H", p3f_del[1:])
        self.assertEqual(words_del[word_idx], FM_EMPTY_SENTINEL)
        self.assertGreater(words_del[word_idx], 0x2a30)

    def test_scan_and_cancel(self):
        q = self.qemu
        start_freq = self._tune_fm(8750)
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x40, 0x00, 0x00]))  # Scan Up
        ev = _poll_tuner_events(
            q, since,
            lambda e: len([p for k, p in e if k == "RX" and p and p[0] == 0x3d]) >= 2
            and [p for k, p in e if k == "RX" and p and p[0] == 0x3d][-1][1:3] != start_freq,
        )
        rx_scan = [p for k, p in ev if k == "RX" and p[0] == 0x3d]
        self.assertGreaterEqual(len(rx_scan), 2)
        self.assertIn(rx_scan[0][13], (0x06, 0x07))
        self.assertNotEqual(rx_scan[-1][1:3], start_freq)

        since_cancel = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x40, 0x06, 0x00]))  # ScanCancel
        ev_c = _poll_tuner_events(
            q, since_cancel, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        rx_cancel = [p for k, p in ev_c if k == "RX" and p[0] == 0x3d][-1]
        self.assertEqual(rx_cancel[1:3], start_freq)
        self.assertEqual(rx_cancel[13], 0x01)

    def test_autostore_emits_list_and_presets(self):
        q = self.qemu
        self._tune_fm(9580)
        q.hostcmd(0x05, 0x01, bytes([0x49, 0x00, 0x00]))  # Clear FM presets first
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x3e, 0x00, 0x04]))  # AutoStore
        ev = _poll_tuner_events(
            q, since,
            lambda e: any(k == "RX" and p and p[0] == 0x40 for k, p in e)
            and any(k == "RX" and p and p[0] == 0x3f for k, p in e)
            and any(k == "RX" and p and p[0] == 0x3d and p[13] == 0x01 for k, p in e),
        )
        rx_items = [p[0] for k, p in ev if k == "RX" and p]
        self.assertIn(0x40, rx_items)
        self.assertIn(0x3f, rx_items)
        self.assertLess(rx_items.index(0x40), rx_items.index(0x3f))
        p3f = [p for k, p in ev if k == "RX" and p[0] == 0x3f][-1]
        words = struct.unpack("<36H", p3f[1:])
        stored_fm = [words[idx] for idx in (1, 2, 3, 4, 5, 7) if words[idx] <= 0x2a30]
        self.assertEqual(len(stored_fm), 6)

    def test_station_list_request(self):
        q = self.qemu
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x3c, 0x01, 0x00]))  # GetStaionListInfo
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x40 for k, p in e),
        )
        lists = [p for k, p in ev if k == "RX" and p[0] == 0x40]
        self.assertTrue(lists)
        p40 = lists[-1]
        self.assertEqual(p40[1], 0x01)
        self.assertEqual((len(p40) - 2) % 12, 0)
        self.assertGreaterEqual((len(p40) - 2) // 12, 1)

    def _last_status(self, since, item=0x3d, timeout=3.0):
        ev = _poll_tuner_events(
            self.qemu, since, lambda e: any(k == "RX" and p and p[0] == item for k, p in e),
            timeout=timeout,
        )
        rx = [p for k, p in ev if k == "RX" and p and p[0] == item]
        self.assertTrue(rx, f"expected 0x{item:02x} reply")
        return rx[-1]

    def test_band_select_0x33_selects_fm_or_am_without_toggling(self):
        # opt/hmi 0xad88c / vipImage.bin 0x36322: pl[1]=0x01 selects FM, 0x02 AM.
        q = self.qemu
        self._tune_fm(9120)
        try:
            for sel, want_am in ((0x01, False), (0x02, True), (0x02, True), (0x01, False), (0x01, False)):
                with self.subTest(sel=sel, want_am=want_am):
                    since = q.tuner_mark()
                    q.hostcmd(0x05, 0x01, bytes([0x33, sel]))
                    st = self._last_status(since)
                    self.assertEqual(st[11] >= 3, want_am, f"band byte {st[11]}")
        finally:
            q.hostcmd(0x05, 0x01, bytes([0x33, 0x01]))

    def test_stationlist_tune_0x4c_uses_sorted_list_order(self):
        q = self.qemu
        self._tune_fm(8750)
        # FM list sorted by PS (0x09) starts with "BAYERN 3" (91.2), by signal
        # (0x0a) with "RCD 330" (95.8 / sig 96); frequency order with 87.5.
        try:
            for sort_mode, want in ((0x09, 9120), (0x0a, 9580), (0x00, 8750)):
                with self.subTest(sort_mode=sort_mode):
                    q.hostcmd(0x05, 0x01, bytes([0x47, sort_mode]))
                    since = q.tuner_mark()
                    q.hostcmd(0x05, 0x01, bytes([0x4c, 0x01]))
                    st = self._last_status(since)
                    self.assertEqual(int.from_bytes(st[1:3], "little"), want)
                    # 0x40 list order must agree with the 0x4c index
                    since = q.tuner_mark()
                    q.hostcmd(0x05, 0x01, bytes([0x3c, 0x01, 0x00]))
                    p40 = self._last_status(since, item=0x40)
                    self.assertEqual(int.from_bytes(p40[2:4], "little"), want)
        finally:
            q.hostcmd(0x05, 0x01, bytes([0x47, 0x00]))

    def test_seek_mode_set_get(self):
        q = self.qemu
        q.hostcmd(0x05, 0x01, bytes([0x48, 0x08, 0x00]))
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x4e, 0x00, 0x00]))
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x43 for k, p in e),
        )
        rx = [p for k, p in ev if k == "RX" and p[0] == 0x43]
        self.assertEqual(rx, [bytes([0x43, 0x08])])

    def test_unknown_item_is_ignored(self):
        q = self.qemu
        # Let any prior pending replies settle
        q.vip("PING")
        since = q.tuner_mark()
        q.hostcmd(0x05, 0x01, bytes([0x7e, 0x00, 0x00]))
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "CMD" and p and p[0] == 0x7e for k, p in e), timeout=1.0,
        )
        self.assertTrue(any(k == "CMD" and p[0] == 0x7e for k, p in ev))
        self.assertEqual(q.vip("PING"), "PONG rcd330-vip")
        rx = [p for k, p in q.tuner_events(since) if k == "RX"]
        self.assertEqual(rx, [])

    def test_trace_lines_do_not_break_vip_replies(self):
        q = self.qemu
        q.tuner_trace(True)
        since = q.tuner_mark()
        self.assertEqual(q.vip("TUNER 9120 BAYERN 3"), "OK TUNER")
        for _ in range(5):
            self.assertEqual(q.vip("PING"), "PONG rcd330-vip")
        ev = _poll_tuner_events(
            q, since, lambda e: any(k == "RX" and p and p[0] == 0x3d for k, p in e),
        )
        self.assertTrue(any(k == "RX" and p[0] == 0x3d for k, p in ev))


if __name__ == "__main__":
    unittest.main()
