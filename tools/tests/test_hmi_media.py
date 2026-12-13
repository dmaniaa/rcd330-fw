#!/usr/bin/env python3
"""Media test fixtures and live parity scenarios."""
import pathlib
import os
import re
import struct
import sys
import tempfile
import time
import unittest

from tools.tests.media_fixture import make_empty_image, make_sd_image, make_usb_image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/tests"))
from hmi_qemu import Rcd330Qemu  # noqa: E402
import test_hmi_parity as parity  # noqa: E402

HMI = ROOT / "build/hmi/hmi"
STOCK_HMI = ROOT / "extracted-fw/5624_vw/opt/hmi"
MQB = os.environ.get("RCD330_CODING_PROFILE", "").strip().lower() == "mqb"

SECTOR = 512
PARTITION_START = 2048
VOLUME = PARTITION_START * SECTOR
DATA_START = 32 + 2 * 1024


def _cluster(image, cluster):
    start = VOLUME + (DATA_START + cluster - 2) * SECTOR
    return image[start:start + SECTOR]


def _entries(data):
    for offset in range(0, len(data), 32):
        row = data[offset:offset + 32]
        if not row or row[0] == 0:
            break
        if row[0] == 0xe5 or row[11] == 0x0f:
            continue
        name = row[:11].decode('ascii').rstrip()
        if name in ('.', '..'):
            continue
        yield name, row[11], *struct.unpack_from('<HI', row, 26)


class MediaFixtureTest(unittest.TestCase):
    def test_sd_usb_and_empty_fat32_volumes(self):
        with tempfile.TemporaryDirectory() as temp:
            paths = [pathlib.Path(temp) / name for name in ('sd.img', 'usb.img', 'empty.img')]
            make_sd_image(paths[0])
            make_usb_image(paths[1])
            make_empty_image(paths[2])
            for path in paths:
                image = path.read_bytes()
                self.assertEqual(len(image), 64 * 1024 * 1024)
                self.assertEqual(image[510:512], b'\x55\xaa')
                self.assertEqual(image[VOLUME + 82:VOLUME + 90], b'FAT32   ')
                self.assertEqual(image[510:512], b'\x55\xaa')
                self.assertEqual(struct.unpack_from('<H', image, VOLUME + 11)[0], SECTOR)
            sd = paths[0].read_bytes()
            root = list(_entries(_cluster(sd, 2)))
            self.assertEqual([row[0] for row in root[:2]], ['ALBUM_A', 'ALBUM_B'])
            album = list(_entries(_cluster(sd, root[0][2])))
            self.assertEqual(album[0][0], 'TRACK001MP3')
            fat = sd[VOLUME + (32 + 1024) * SECTOR:VOLUME + (32 + 1024) * SECTOR + 4096]
            first = album[0][2]
            chain = []
            current = first
            while 2 <= current < 0x0ffffff8:
                chain.append(current)
                nxt = struct.unpack_from('<I', fat, current * 4)[0] & 0x0fffffff
                if nxt >= 0x0ffffff8:
                    break
                current = nxt
            content = b''.join(_cluster(sd, c) for c in chain)
            self.assertTrue(content.startswith(b'ID3\x03\x00'))
            self.assertEqual(content[10:14], b'TIT2')
            self.assertEqual(content[20], 1)  # ID3v2.3 permits Latin-1 or UTF-16 text.
            tag_length = 0
            for byte in content[6:10]:
                tag_length = (tag_length << 7) | byte
            audio_start = offset = 10 + tag_length
            info, flags, frames, size = struct.unpack_from('>4sIII', content, audio_start + 36)
            self.assertEqual((info, flags, frames), (b'Info', 3, 575))
            for _ in range(575):
                self.assertEqual(content[offset:offset + 2], b'\xff\xfb')
                self.assertIn(content[offset + 2], (0x90, 0x92))
                offset += 417 + ((content[offset + 2] >> 1) & 1)
            self.assertEqual(offset - audio_start, 575 * 18432000 // 44100)
            self.assertEqual(size, offset - audio_start)
            self.assertEqual(offset, album[0][3])
            usb = paths[1].read_bytes()
            usb_root = list(_entries(_cluster(usb, 2)))
            self.assertEqual(usb_root[0][0], 'USB_DISK')
            usb_track = list(_entries(_cluster(usb, usb_root[0][2])))[0]
            self.assertEqual(usb_track[0], 'USB00001MP3')
            usb_content = usb[VOLUME + (DATA_START + usb_track[2] - 2) * SECTOR:]
            self.assertTrue(usb_content.startswith(b'ID3\x04\x00'))
            self.assertEqual(usb_content[20], 3)  # ID3v2.4 permits UTF-8 text.
            self.assertEqual(list(_entries(_cluster(paths[2].read_bytes(), 2))), [])


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class MediaNavigationQemuTest(unittest.TestCase):
    def test_recreated_hmi_starts_usb_playback(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        with tempfile.TemporaryDirectory() as temp:
            sd = pathlib.Path(temp) / "sd.img"
            usb = pathlib.Path(temp) / "usb.img"
            make_sd_image(sd)
            make_usb_image(usb)
            with Rcd330Qemu(hmi=str(HMI), sd_img=sd, usb_img=usb) as qemu:
                qemu.wait_hmi_ready()
                qemu.wait_serial(r"MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=6\b", 60)
                # The device mask can arrive before the first scan finishes.
                time.sleep(8)
                for _ in range(4):
                    qemu.vip("BTN MEDIA 1")
                    time.sleep(0.3)
                    qemu.vip("BTN MEDIA 0")
                    time.sleep(2)
                    if "InsertAudioMode TargetMode=5" in qemu.serial_text():
                        break
                qemu.wait_serial(r"InsertAudioMode TargetMode=5\b", 10)
                qemu.wait_serial(r"Media playback active on device 1\b", 15)
                qemu.wait_serial(r"Media track tags received on device 1\b", 15)

                since = qemu.mark()
                qemu.vip("BTN RADIO 1")
                time.sleep(0.3)
                qemu.vip("BTN RADIO 0")
                qemu.wait_serial(r"VPageManager::ShowPage 249\b", 15, since=since)

                since = qemu.mark()
                qemu.vip("BTN MEDIA 1")
                time.sleep(0.3)
                qemu.vip("BTN MEDIA 0")
                qemu.wait_serial(r"VPageManager::ShowPage 82\b", 15, since=since)
                since = qemu.mark()
                _source_row("pu_usb")(qemu)
                qemu.wait_serial(r"Media playback active on device 1\b", 15, since=since)

    def test_media_overview_browser_back_navigation(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        sd = None
        if MQB:
            fixture = tempfile.TemporaryDirectory()
            self.addCleanup(fixture.cleanup)
            sd = pathlib.Path(fixture.name) / "sd.img"
            make_sd_image(sd)
        with Rcd330Qemu(hmi=str(HMI), sd_img=sd) as qemu:
            qemu.wait_hmi_ready()
            since = qemu.mark()
            qemu.vip("BTN MEDIA 1")
            time.sleep(0.3)
            qemu.vip("BTN MEDIA 0")
            qemu.wait_serial(r"VPageManager::ShowPage 82\b", 30, since=since)

            if MQB:
                # This profile has no AUX row. Select the mounted SD instead.
                qemu.wait_serial(r"MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=4\b", 60)
                _source_row("pu_sd")(qemu)
                qemu.wait_serial(r"Media playback active on device 2\b", 30)
            else:
                qemu.vip("AUX 1")
                time.sleep(3)
                since = qemu.mark()
                _source_row("pu_aux")(qemu)
                qemu.wait_serial(r"InsertAudioMode TargetMode=4", 30, since=since)

            since = qemu.mark()
            qemu.touch(192, 438)
            qemu.wait_serial(r"VPageManager::ShowPage 79\b", 30, since=since)

            qemu.touch(749, 30)
            time.sleep(0.5)
            since = qemu.mark()
            qemu.touch(192, 438)
            qemu.wait_serial(r"VPageManager::ShowPage 79\b", 30, since=since)
            qemu.touch(749, 30)
            time.sleep(0.3)
            since = qemu.mark()
            qemu.touch(700, 438)
            qemu.wait_serial(r"VPageManager::ShowPage 83\b", 30, since=since)
            # Back to 0x52; with no A2DP device the push-up BT row opens the
            # BT audio device selection 0x50 (the setup page has no path to
            # it: its Bluetooth row pushes 0x5d, VMediaSetup 0x000a6b98).
            qemu.touch(749, 30)
            time.sleep(1)
            since = qemu.mark()
            _source_row("pu_bt")(qemu)
            qemu.wait_serial(r"VPageManager::ShowPage 80\b", 30, since=since)

            since = qemu.mark()
            qemu.vip("BTN MEDIA 1")
            time.sleep(0.3)
            qemu.vip("BTN MEDIA 0")
            qemu.wait_serial(r"VPageManager::ShowPage 82\b", 30, since=since)


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class StockMediaFixtureQemuTest(unittest.TestCase):
    def test_stock_media_daemon_mounts_fixtures_and_starts_usb_playback(self):
        self.assertTrue(STOCK_HMI.is_file(), f"{STOCK_HMI} missing; extract 5624_vw first")
        with tempfile.TemporaryDirectory() as temp:
            sd = pathlib.Path(temp) / "sd.img"
            usb = pathlib.Path(temp) / "usb.img"
            make_sd_image(sd)
            make_usb_image(usb)
            with Rcd330Qemu(hmi=str(STOCK_HMI), sd_img=sd, usb_img=usb) as qemu:
                qemu.wait_hmi_ready()
                qemu.wait_serial(r"mmcblk0: p1\b", 15)
                qemu.wait_serial(r"sda: sda1\b", 15)
                since = qemu.mark()
                qemu.vip("BTN MEDIA 1")
                time.sleep(0.3)
                qemu.vip("BTN MEDIA 0")
                qemu.wait_serial(r"MSG_MEDIA_APP_MOUNT_PATH_RET:", 45, since=since)
                for device in (1, 2):
                    for status in (2, 5):
                        qemu.wait_serial(
                            rf"VMediaProxy::HandleMediaMount:\.para\[2\]={device} {status}\b",
                            15, since=since,
                        )
                qemu.wait_serial(r"DEVICE_STATE_RET pData\[1\]=[26]\b", 25, since=since)
                since = qemu.mark()
                qemu.vip("BTN MEDIA 1")
                time.sleep(0.3)
                qemu.vip("BTN MEDIA 0")
                qemu.wait_serial(r"InsertAudioMode TargetMode=5\b", 25, since=since)
                qemu.wait_serial(r"MSG_MEDIA_APP_PLAYTIME_RET", 25, since=since)
                # The stock HMI logs decoded tag lengths instead of the item name.
                qemu.wait_serial(
                    r"titleLen = [1-9]\d*, albumLen = [1-9]\d*, artistLen = [1-9]\d*",
                    25, since=since,
                )



def _progress_fill(ppm_path):
    """Count saturated progress-bar pixels on both coding profiles."""
    data = pathlib.Path(ppm_path).read_bytes()
    magic, width, _height, _maxval, pixels = data.split(maxsplit=4)
    assert magic == b"P6", magic
    width = int(width)
    count = 0
    for y in range(350, 360):
        row = pixels[(y * width + 130) * 3:(y * width + 670) * 3]
        for i in range(0, len(row), 3):
            rgb = row[i:i + 3]
            if max(rgb) > 150 and max(rgb) - min(rgb) > 120:
                count += 1
    return count


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class StockMediaPlaybackQemuTest(unittest.TestCase):
    """Stock rootfs + stock opt/hmi: opt/media really plays the fixtures.

    Guards the emulator audio path (staged /usr/share/alsa/alsa.conf, the
    imx6.asrc model behind hw:0,2, SDMA p2p channels). Without it the
    media_player pipeline never reaches PAUSED, the total stays 0 ("--:--",
    no progress bar), the PLAYTIME stream stops, or the guest hangs in
    asrc_start_conv as soon as playback starts.
    """

    def _assert_playing(self, qemu, temp, tag):
        since = qemu.mark()
        time.sleep(12)
        text = qemu.serial_text()[since:]
        self.assertGreaterEqual(text.count("[HMI Media Proxy] totaltime Ret"), 8,
                                f"{tag}: PLAYTIME/total stream stalled")
        self.assertNotIn("Unvalid SDMA MODE!", text)
        fills = []
        for i in range(4):
            shot = pathlib.Path(temp) / f"{tag}{i}.ppm"
            qemu.screendump(str(shot))
            fills.append(_progress_fill(shot))
            time.sleep(2)
        # A non-zero total draws a fill that grows (a track change may reset it once).
        self.assertTrue(any(b > a > 0 for a, b in zip(fills, fills[1:])),
                        f"{tag}: progress bar not advancing, progress fill per shot = {fills}")
        # Guest still alive: new daemon output keeps arriving after the shots.
        qemu.wait_serial(r"MSG_MEDIA_APP_PLAYTIME_RET", 10, since=qemu.mark())

    def test_stock_usb_and_sd_report_real_totals_and_advance(self):
        with tempfile.TemporaryDirectory() as temp:
            sd = pathlib.Path(temp) / "sd.img"
            usb = pathlib.Path(temp) / "usb.img"
            make_sd_image(sd)
            make_usb_image(usb)
            with Rcd330Qemu(sd_img=sd, usb_img=usb) as qemu:
                qemu.wait_hmi_ready()
                qemu.wait_serial(r"VMediaProxy::HandleMediaMount:\.para\[2\]=2 5\b", 120)
                since = qemu.mark()
                qemu.press("MEDIA")
                time.sleep(8)
                qemu.press("MEDIA")
                qemu.wait_serial(r"PLAYMODE_RET .*devid = 1\b", 30, since=since)
                self._assert_playing(qemu, temp, "usb")
                # Source push-up -> "SD card" (stock devid 2).
                since = qemu.mark()
                _source_row("pu_sd")(qemu)
                qemu.wait_serial(r"PLAYMODE_RET .*devid = 2\b", 30, since=since)
                self._assert_playing(qemu, temp, "sd")

# --- Media main overview (0x52) parity: SCENARIO_MEDIA_MAIN -----------------
#
# Stock and the recreated hmi boot with the same SD + USB fixtures and run
# the same steps. Every frame scores >= parity.MIN_MATCH; a frame taken while
# the track plays (PLAYING_STEPS) masks the live elapsed text and progress bar.
# A pause issued during a track change also masks the remaining-time text.
# Paused and idle frames must score >= PAUSED_MIN_MATCH. The media
# / audio commands the hmi logs per step (stock log formats, see
# MEDIA_CMD_RE) must be equal.

MEDIA_OUT_DIR = ROOT / "build/hmi/media"
PAUSED_MIN_MATCH = 0.9988
XY = dict(source=(66, 438), browse=(192, 438), prev=(313, 438), play=(434, 438), next=(555, 438),
          setup=(708, 438), repeat=(62, 300), mix=(133, 300), pu_sd=(155, 183), pu_usb=(155, 245),
          pu_bt=(155, 305), pu_aux=(155, 366))
if MQB:
    # With no AUX row, the source menu's three entries start one row lower.
    XY.update(pu_sd=(155, 245), pu_usb=(155, 305), pu_bt=(155, 366))
# Elapsed "M:SS" text (x 60..124) and the progress bar with its knob
# (x 128..668), y 340..370 (scene 0x52 nodes 0x41000053 / 0x41000054).
PLAYING_MASK = [(60, 340, 124, 370), (128, 340, 668, 370)]
FIRST_PAUSE_MASK = PLAYING_MASK + [(675, 340, 754, 370)]
# Phase 3f owns the MQB driving profile and outside temperature in the
# status line. Leave the Media controls, headings and blue accent compared.
MQB_STATUS_MASK = [(0, 0, 155, 40), (690, 0, 800, 40)] if MQB else []
# With the source push-up open (x 5..306, y 0x8e..0x197) the elapsed text and
# the left part of the bar are under the panel, whose rows (AUX at y
# 336..397) must stay compared: mask only the bar right of the panel.
PUSHUP_PLAYING_MASK = [(307, 340, 668, 370)]
MEDIA_CMD_RE = re.compile(
    r"==== HMI ==== \S+ (VMediaProxy::ControlHMIPlayMode :\d+ \d+"
    r"|\[Media Proxy\] &+(?:OnPauseOpera|onPlayOpera)&+"
    r"|\[HMI Media Proxy\]::(?:OnNextOpera|OnPreviousOpera|OnPlayOpera) line =\d+, send to media \S+ =\d+"
    r"|VMediaProxy::(?:OnRepeatOpera|OnShuffleOpera) pData\[5\] = \d+"
    r"|VMediaProxy::OnDirectSeekOpera pData\[4\]=\d+"
    r"|VMediaProxy::HMIPlayModeStatusNotifyCmd \d+"
    r"|VAudioProxy::Set(?:Un)?MuteCmd!\S+"
    r"|VAudioProxy::InsertAudioMode TargetMode=\d+"
    r"|VAudioProxy::OnBuildConnectionReq pData\[6\]=\d+)")


def _tap(name):
    return lambda q: q.tap(*XY[name])


def _press(button):
    return lambda q: q.press(button)


def _media_start(q):
    """MEDIA twice: the first press waits for the daemon's mount reports,
    the second selects USB (channel 5), which then plays track 1."""
    q.press("MEDIA")
    time.sleep(8)
    q.press("MEDIA")
    time.sleep(6)


def _crop(q, path, box):
    q.screendump(path)
    _w, _h, rgb = parity.read_ppm(path)
    x0, y0, x1, y1 = box
    return b"".join(rgb[(y * parity.W + x0) * 3:(y * parity.W + x1) * 3] for y in range(y0, y1))


def _wait_elapsed(q, lo_s, hi_s, timeout=40):
    """Waits until the playing track's elapsed time is within [lo_s, hi_s]
    seconds, judged by the progress fill (tracks are 15 s; measured on
    both hmis the fill is ~74 pixels for the knob plus ~91 per second:
    347 at 0:03, 1076 at 0:11). Keeps transport taps away from a track
    end, where the daemon's own advance would race the command, and puts
    Previous on the same side of its 3 s restart / previous-track split on
    both hmis."""
    probe = MEDIA_OUT_DIR / "probe.ppm"
    deadline = time.monotonic() + timeout
    while True:
        q.screendump(probe)
        fill = _progress_fill(probe)
        if 74 + lo_s * 91 <= fill <= 74 + hi_s * 91 and fill > 0:
            probe.unlink(missing_ok=True)
            return
        if time.monotonic() > deadline:
            raise AssertionError(f"elapsed never reached {lo_s}..{hi_s} s (progress fill {fill})")
        time.sleep(1.0)


def _safe_tap(name, lo_s, hi_s):
    def act(q):
        _wait_elapsed(q, lo_s, hi_s)
        q.tap(*XY[name])
    return act


def _elapsed_shows_digits(q, path):
    """True when the elapsed text is a time, False for the "--:--" both hmis
    show while the daemon reports a zero total (the first PLAYTIME_RET of a
    new track). Digits span the full 15-row cap height; dashes and the colon
    light only a few rows."""
    q.screendump(path)
    _w, _h, rgb = parity.read_ppm(path)
    x0, y0, x1, y1 = PLAYING_MASK[0]
    lit = 0
    for y in range(y0, y1):
        row = rgb[(y * parity.W + x0) * 3:(y * parity.W + x1) * 3]
        if any(row[i] > 120 and row[i + 1] > 120 for i in range(0, len(row), 3)):
            lit += 1
    return lit >= 12


def _next_then_pause(q):
    """Pauses within the first second of the next track, so both sides
    freeze on the same frame. After Next the daemon's first PLAYTIME_RET of
    the new track has a zero total, shown as "--:--"; the pause is tapped
    then. Waiting for 0:00 instead races the daemon: its echo of the Next
    ballache (0:00) and its next periodic PLAYTIME_RET (0:01) can arrive
    milliseconds apart. The pause bumps the ballache index, so the late Next
    echo is dropped and the frame shows the daemon's paused position."""
    probe = MEDIA_OUT_DIR / "probe.ppm"
    _wait_elapsed(q, 1, 9)
    q.tap(*XY["next"])
    deadline = time.monotonic() + 10
    while _elapsed_shows_digits(q, probe):
        if time.monotonic() > deadline:
            raise AssertionError('the next track never showed "--:--"')
        time.sleep(0.05)
    q.tap(*XY["play"])
    probe.unlink(missing_ok=True)


SEEK_X = 190
# Target seconds as both hmis compute them (0x0006e19c: ceil((x - 128) *
# total / 521)), 2 s on the 15 s fixture tracks.
SEEK_S = -(-(SEEK_X - 128) * 15 // 521)


def _fill_seconds(fill):
    """Elapsed seconds from the progress fill (~74 + 91 px per second,
    see _wait_elapsed; good from ~2 s on)."""
    return (fill - 74) / 91


def _seek_hold(q):
    """Drags the knob back to SEEK_X and keeps the finger down. The page
    stops drawing PLAYTIME_RET while seeking and shows the drag target, so
    the frame is static and compared unmasked: it checks the target time
    and remaining time texts and the bar / knob at the target. The track
    keeps playing underneath for the ~7 s of drag, settle time and stable
    frame. "play" resumed the track at 0:00 ~3.5 s ago on both hmis, so the
    0.5..2.5 s window lands both on the start of the next track, and the
    release comes ~6 s before that track ends: the daemon restarts its
    pipeline to seek, and a release near the end raced the track change."""
    _wait_elapsed(q, 0.5, 2.5)
    # 0.1 s per step: at the default 0.02 s one run held the knob on
    # different moves (0:02 ours, 0:03 stock), not on the last one.
    q.drag(400, 356, SEEK_X, 356, steps=12, step_delay_s=0.1, release=False)


def _seek_release(q):
    """Releases the drag (sends the direct seek), then follows the bar for
    2 s: the elapsed time must stay between the target and the target plus
    the time since the release. A seek the daemon did not apply, or a
    PLAYTIME_RET still carrying the pre-seek time (>= 7 s by now), would
    snap the bar back up; a bar left behind the target is caught too."""
    q.touch_release()
    released = time.monotonic()
    probe = MEDIA_OUT_DIR / "probe.ppm"
    while time.monotonic() - released < 2:
        q.screendump(probe)
        elapsed = _fill_seconds(_progress_fill(probe))
        lo, hi = SEEK_S - 1.5, SEEK_S + time.monotonic() - released + 1.0
        if not lo <= elapsed <= hi:
            raise AssertionError(f"seek not held: elapsed ~{elapsed:.1f} s, expected {lo:.1f}..{hi:.1f} s")
        time.sleep(0.3)
    probe.unlink(missing_ok=True)


def _radio_media(q):
    q.press("RADIO")
    time.sleep(4)
    q.press("MEDIA")


def _source_row(row):
    """Opens the source push-up and taps a row once the push-up has slid in
    and settled. A fixed delay is not enough: right after a source switch
    the stock hmi sometimes takes longer to show the push-up, and the row tap
    then lands on the page below."""
    def act(q):
        probe = MEDIA_OUT_DIR / "probe.ppm"
        box = (20, 160, 300, 330)  # push-up SD .. BT rows; above the progress bar
        closed = _crop(q, probe, box)
        q.tap(*XY["source"])
        deadline = time.monotonic() + 10
        prev = _crop(q, probe, box)
        while True:
            time.sleep(0.5)
            cur = _crop(q, probe, box)
            if cur != closed and cur == prev:
                break
            if time.monotonic() > deadline:
                raise AssertionError("the source push-up never opened")
            prev = cur
        probe.unlink(missing_ok=True)
        q.tap(*XY[row])
    return act


SCENARIO_MEDIA_MAIN = [
    ("usb_playing", _media_start),
    ("next", _safe_tap("next", 1, 9)),
    ("prev", _safe_tap("prev", 5, 9)),
    ("repeat", _tap("repeat")),
    ("mix", _tap("mix")),
    ("usb_paused", _next_then_pause),
    ("play", _tap("play")),
    ("seek_hold", _seek_hold),
    ("seek", _seek_release),
    ("source_pushup", _tap("source")),
    ("sd_playing", _tap("pu_sd")),
    *([] if MQB else [
        ("aux", lambda q: (q.vip("AUX 1"), time.sleep(3), _source_row("pu_aux")(q))),
        ("back_to_sd", _source_row("pu_sd")),
    ]),
    ("radio_media", _radio_media),
    # Both hmis come back from the tuner on the No-Media channel ("No source
    # available."); Next and Play are disabled there and must stay inert.
    ("no_media_taps", lambda q: (q.tap(*XY["next"]), time.sleep(0.5), q.tap(*XY["play"]))),
]
PLAYING_STEPS = {"usb_playing", "next", "prev", "repeat", "mix", "play", "seek", "source_pushup",
                 "sd_playing", "back_to_sd"}
PUSHUP_STEPS = {"source_pushup"}  # steps whose frame has the source push-up open


def run_media_scenario(hmi, scenario, side, out_dir, playing=None, cmd_re=MEDIA_CMD_RE):
    """Boots one hmi (None = stock) with the SD + USB fixtures and runs
    scenario. Steps in playing (default PLAYING_STEPS) are dumped at once,
    the rest once stable. Returns ({step: rgb}, {step: [cmd_re matches]})."""
    playing = PLAYING_STEPS if playing is None else playing
    frames, cmds = {}, {}
    with tempfile.TemporaryDirectory() as temp:
        sd = pathlib.Path(temp) / "sd.img"
        usb = pathlib.Path(temp) / "usb.img"
        make_sd_image(sd)
        make_usb_image(usb)
        with Rcd330Qemu(hmi=hmi, sd_img=sd, usb_img=usb) as q:
            try:
                q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
                time.sleep(parity.SETTLE_S)
                q.vip(parity.CLOCK)
                q.wait_serial(r"sda: sda1\b", 60)
                time.sleep(25)  # the daemon mounts and indexes both volumes
                for name, action in scenario:
                    mark = q.mark()
                    action(q)
                    time.sleep(parity.SETTLE_S)
                    path = out_dir / f"{side}_{name}.ppm"
                    if name in playing:
                        q.screendump(path)
                    else:
                        q.screendump_stable(path)
                    w, h, frames[name] = parity.read_ppm(path)
                    if (w, h) != (parity.W, parity.H):
                        raise AssertionError(f"{path}: {w}x{h}, expected {parity.W}x{parity.H}")
                    cmds[name] = cmd_re.findall(q.serial_text()[mark:])
            finally:
                (out_dir / f"{side}_serial.txt").write_text(q.serial_text())
    return frames, cmds


@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class MediaMainParityQemuTest(unittest.TestCase):
    def test_media_main_frames_and_trace(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        MEDIA_OUT_DIR.mkdir(parents=True, exist_ok=True)
        ours, ours_cmds = run_media_scenario(str(HMI), SCENARIO_MEDIA_MAIN, "ours", MEDIA_OUT_DIR)
        stock, stock_cmds = run_media_scenario(None, SCENARIO_MEDIA_MAIN, "stock", MEDIA_OUT_DIR)
        if MQB:
            for side, frames in (("stock", stock), ("ours", ours)):
                pixels = frames["usb_playing"]
                accent = pixels[396 * parity.W * 3:397 * parity.W * 3]
                self.assertGreater(sum(b > r + 100 for r, b in zip(accent[::3], accent[2::3])),
                                   parity.W // 2, f"{side}: expected a blue MQB Media accent")
        scores = {}
        for name, _ in SCENARIO_MEDIA_MAIN:
            rects = []
            if name in PLAYING_STEPS:
                rects = PUSHUP_PLAYING_MASK if name in PUSHUP_STEPS else PLAYING_MASK
            if name == "usb_paused":
                rects = FIRST_PAUSE_MASK
                for side, cmds in (("ours", ours_cmds), ("stock", stock_cmds)):
                    self.assertTrue(any("OnPauseOpera" in line for line in cmds[name]),
                                    f"{side}: expected a pause command after the track change")
            match, count, diff = parity.compare(stock[name], ours[name], parity.build_mask(rects + MQB_STATUS_MASK))
            scores[name] = match / count
            parity.write_png(MEDIA_OUT_DIR / f"diff_{name}.png", parity.W, parity.H, bytes(diff))
        table = "\n".join(f"  {n}: {v:.4%}" + ((" (masked: playing, right of push-up)" if n in PUSHUP_STEPS
                                                 else " (masked: playing)") if n in PLAYING_STEPS else "")
                          for n, v in scores.items())
        print("\n" + table)
        for side, cmds in (("stock", stock_cmds), ("ours", ours_cmds)):
            (MEDIA_OUT_DIR / f"{side}_mediacmd.txt").write_text(
                "".join(f"{n}: {c}\n" for n, _ in SCENARIO_MEDIA_MAIN for c in cmds[n]))
        for name, score in scores.items():
            floor = parity.MIN_MATCH if name in PLAYING_STEPS else PAUSED_MIN_MATCH
            self.assertGreaterEqual(score, floor, f"step {name} below {floor:.2%}:\n{table}")
        for name, _ in SCENARIO_MEDIA_MAIN:
            self.assertEqual(ours_cmds[name], stock_cmds[name], f"step {name}: media command logs differ")


# Media browser (screen 0x4f), SD source. The SD track is paused on the
# first frame of the next track (_next_then_pause), so the browse frames are
# static and compared unmasked: open, knob down / up, drag the list, root,
# ALBUM_A, root, ALBUM_B, play TRACK004 (the list rebinds through
# SigMediaPlayPauseNotify), back, Next + pause, reopen from the media page, back. The browse
# and media command logs per step (stock log formats) must be equal.
BROWSE_CMD_RE = re.compile(MEDIA_CMD_RE.pattern[:-1] +
                           r"|OnStartBrowse: MSG_MEDIA_BROWSE_START"
                           r"|OnBrowseIn: MSG_MEDIA_BROWSE_IN"
                           r"|OnBrowseBack: MSG_MEDIA_BROWSE_BACK"
                           r"|OnItemClicked: idx = \d+"
                           r"|OnBtnSrcRootClicked|OnBtnBackClicked"
                           r"|ShowPlayModeBtn = m_PlayBtnType: \d+)")
BROWSE_XY = dict(root=(130, 30), back=(749, 30), row1=(300, 165), row2=(300, 233))
SCENARIO_BROWSE = [
    ("usb_playing", _media_start),
    ("sd_playing", _source_row("pu_sd")),
    ("sd_paused", _next_then_pause),
    ("browse", _tap("browse")),
    ("knob_down", lambda q: q.knob(1)),
    ("knob_up", lambda q: q.knob(-1)),
    ("drag", lambda q: q.drag(400, 300, 400, 180, steps=10)),
    ("root", lambda q: q.tap(*BROWSE_XY["root"])),
    ("album_a", lambda q: q.tap(*BROWSE_XY["row1"])),
    ("root_again", lambda q: q.tap(*BROWSE_XY["root"])),
    ("album_b", lambda q: q.tap(*BROWSE_XY["row2"])),
    ("play_track", lambda q: q.tap(*BROWSE_XY["row2"])),
    ("back_playing", lambda q: q.tap(*BROWSE_XY["back"])),
    # Freezes playback (on the first frame of the track after TRACK004):
    # with the 15 s fixture tracks playing on, a track change during the
    # later steps raced their logs (stock and ours got the daemon's
    # PLAY_EVENT_RET on different sides of the next tap).
    ("paused", _next_then_pause),
    ("reopen", _tap("browse")),
    ("back", lambda q: q.tap(*BROWSE_XY["back"])),
]
# Media page frames while a track plays (dumped at once).
BROWSE_PLAYING_STEPS = {"usb_playing", "sd_playing", "back_playing"}
# The two daemons can settle at different timestamps after the first pause.
# Each capture must stabilize and contain the same metadata and controls.
# The final pause, overview suite and all browse screens retain their checks.
BROWSE_MASKED_STEPS = BROWSE_PLAYING_STEPS
BROWSE_OVERVIEW_STEPS = BROWSE_PLAYING_STEPS | {"sd_paused", "paused", "back"}

@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class MediaBrowseParityQemuTest(unittest.TestCase):
    def test_browse_frames_and_trace(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        out = MEDIA_OUT_DIR / "browse"
        out.mkdir(parents=True, exist_ok=True)
        args = (SCENARIO_BROWSE,)
        kw = dict(playing=BROWSE_PLAYING_STEPS, cmd_re=BROWSE_CMD_RE)
        ours, ours_cmds = run_media_scenario(str(HMI), *args, "ours", out, **kw)
        stock, stock_cmds = run_media_scenario(None, *args, "stock", out, **kw)
        scores = {}
        for name, _ in SCENARIO_BROWSE:
            rects = PLAYING_MASK if name in BROWSE_MASKED_STEPS else []
            if name == "sd_paused":
                rects = FIRST_PAUSE_MASK
                for side, cmds in (("ours", ours_cmds), ("stock", stock_cmds)):
                    self.assertTrue(any("OnPauseOpera" in line for line in cmds[name]),
                                    f"{side}: expected a pause command before opening the browser")
            if name in BROWSE_OVERVIEW_STEPS:
                rects = rects + MQB_STATUS_MASK
            match, count, diff = parity.compare(stock[name], ours[name], parity.build_mask(rects))
            scores[name] = match / count
            parity.write_png(out / f"diff_{name}.png", parity.W, parity.H, bytes(diff))
        table = "\n".join(f"  {n}: {v:.4%}" + (" (masked: playing)" if n in BROWSE_MASKED_STEPS
                                               else " (masked: pause timing)" if n == "sd_paused" else "")
                          for n, v in scores.items())
        print("\n" + table)
        for side, cmds in (("stock", stock_cmds), ("ours", ours_cmds)):
            (out / f"{side}_browsecmd.txt").write_text(
                "".join(f"{n}: {c}\n" for n, _ in SCENARIO_BROWSE for c in cmds[n]))
        for name, score in scores.items():
            floor = parity.MIN_MATCH if name in BROWSE_MASKED_STEPS else PAUSED_MIN_MATCH
            self.assertGreaterEqual(score, floor, f"step {name} below {floor:.2%}:\n{table}")
        for name, _ in SCENARIO_BROWSE:
            self.assertEqual(ours_cmds[name], stock_cmds[name], f"step {name}: browse command logs differ")


# Media Setup (screen 0x53) and BT audio device selection (screen 0x50), USB
# playing with SD mounted. The push-up BT row opens 0x50 (no A2DP device;
# the empty paired list leaves "Search for devices" only), Back, Setup opens
# 0x53, the subfolders check box toggles (AUTO_MODE_SCOPE + PSS block 0x4f
# write), the "Remove safely" drop-down opens, its USB row unmounts the stick
# (UMOUNT_DEVICE; the removal switches to No-Media and popup 0x1d, screen
# 0x00, closes itself within the 4 s wait), Back. Sound (0xe6) and the setup
# Bluetooth row (0x5d) open pages not ported yet and are not tapped.
# AUTO_MODE_SCOPE_RET is not traced: it races the PSS write log in stock too.
# The subfolders tap also writes PSS block 0x4f (VPSSProxy line 0x6bf log),
# traced like the other commands.
SETUP_CMD_RE = re.compile(MEDIA_CMD_RE.pattern[:-1] +
                          r"|##########################VPageManager::ShowPage \d+"
                          r"|\[Media Proxy\]  m_isSubfolder = \d+"
                          r"|\[Media Proxy\] OnAutoModeScopeCmd withsubfolder = \d+"
                          r"|VPSSProxy::OnSendPSSWriteMediaSubfolderincRequest \d+ \d+"
                          r"|VMediaProxy::OnUnmountOpera pData\[4\]=\d+ \d+"
                          r"|VMediaProxy::MSG_MEDIA_APP_DEVICE_REMOVED_RET  \d+"
                          r"|VMediaProxy::MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=\d+"
                          r"|\[BT PROXY \]getPairedBtAudioListNum m_pairedDeviceNum = \d+)")
SETUP_XY = dict(back=(749, 30), subfolders=(400, 166), unmount=(400, 302), dd_usb=(588, 371))

def _setup_tap(name):
    return lambda q: q.tap(*SETUP_XY[name])

def _unmount_usb(q):
    q.tap(*SETUP_XY["dd_usb"])
    time.sleep(4)  # removal, source switch and popup 0x1d (2 s) settle

SCENARIO_MEDIA_SETUP = [
    ("usb_playing", _media_start),
    ("bt_select", _source_row("pu_bt")),
    ("bt_back", _setup_tap("back")),
    ("setup", _tap("setup")),
    ("subfolders", _setup_tap("subfolders")),
    ("unmount_open", _setup_tap("unmount")),
    ("usb_unmount", _unmount_usb),
    ("setup_back", _setup_tap("back")),
]
# Every frame is dumped at once (the 0x53 / 0x50 pages are static); the two
# media pages that show a playing track are compared with PLAYING_MASK.
SETUP_MASKED_STEPS = {"usb_playing", "bt_back"}

@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class MediaSetupParityQemuTest(unittest.TestCase):
    def test_media_setup_frames_and_trace(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        out = MEDIA_OUT_DIR / "setup"
        out.mkdir(parents=True, exist_ok=True)
        steps = {n for n, _ in SCENARIO_MEDIA_SETUP}
        kw = dict(playing=steps, cmd_re=SETUP_CMD_RE)
        ours, ours_cmds = run_media_scenario(str(HMI), SCENARIO_MEDIA_SETUP, "ours", out, **kw)
        stock, stock_cmds = run_media_scenario(None, SCENARIO_MEDIA_SETUP, "stock", out, **kw)
        scores = {}
        for name, _ in SCENARIO_MEDIA_SETUP:
            rects = PLAYING_MASK if name in SETUP_MASKED_STEPS else []
            if name in SETUP_MASKED_STEPS or name == "setup_back":
                rects = rects + MQB_STATUS_MASK
            match, count, diff = parity.compare(stock[name], ours[name], parity.build_mask(rects))
            scores[name] = match / count
            parity.write_png(out / f"diff_{name}.png", parity.W, parity.H, bytes(diff))
        table = "\n".join(f"  {n}: {v:.4%}" + (" (masked: playing)" if n in SETUP_MASKED_STEPS else "")
                          for n, v in scores.items())
        print("\n" + table)
        for side, cmds in (("stock", stock_cmds), ("ours", ours_cmds)):
            (out / f"{side}_setupcmd.txt").write_text(
                "".join(f"{n}: {c}\n" for n, _ in SCENARIO_MEDIA_SETUP for c in cmds[n]))
        for name, score in scores.items():
            floor = parity.MIN_MATCH if name in SETUP_MASKED_STEPS else PAUSED_MIN_MATCH
            self.assertGreaterEqual(score, floor, f"step {name} below {floor:.2%}:\n{table}")
        # usb_playing is left out: its ShowPage / audio-connection lines race
        # at source start (MediaMainParityQemuTest traces that step).
        for name, _ in SCENARIO_MEDIA_SETUP[1:]:
            if name == "usb_unmount":
                # The daemon notifications, outbound commands and display
                # queue run independently. Keep each command sequence exact
                # while allowing the popup and overview to arrive in either
                # order.
                for prefixes in (("VMediaProxy::OnUnmountOpera", "VAudioProxy::"),
                                 ("VMediaProxy::MSG_MEDIA_APP_DEVICE_",)):
                    self.assertEqual(
                        [line for line in ours_cmds[name] if line.startswith(prefixes)],
                        [line for line in stock_cmds[name] if line.startswith(prefixes)],
                        f"step {name}: media trace differs")
                self.assertCountEqual(ours_cmds[name], stock_cmds[name], f"step {name}: setup events differ")
                continue
            self.assertEqual(ours_cmds[name], stock_cmds[name], f"step {name}: setup command logs differ")

# --- Media popups (Task 9) -------------------------------------------------
#
# Popup 0x6e (screen 0xca, "SD card: No playable files.") from an empty SD
# card: the media daemon reports MSG_MEDIA_APP_ERROR_TYPE_RET 2 3 once the
# card mounts and the media notify filter shows the popup over the tuner by
# itself (MEDIA alone never shows it: stock switches to No-Media, then AUX).
# The popup is dumped 1.5 s after its ShowPage log (it closes itself after
# 5 s). Then the stock source-selection path: MEDIA (No source available),
# the source push-up's SD row (OnPuSdClicked, error 3 -> popup 0x6e again,
# error code 6) and a touch release, which closes it. PSS lines are not
# traced here: stock's boot-time Exlap-server write (block 0x60, VPSSProxy
# 0x001c4204, from its PSS read reply 0x001c5a90; not ported) logs the
# subfolder text and can land in the mount window.
#
# Popup 0x1f (screen 0xb5) is not driven live: browse Mix / Repeat ask for
# it only when BROWSE_ENTRY_INFO header byte 0x11 is set and byte 0x12 clear
# (VMediaBrwPage 0x00110140), and stock opt/media never sets them
# (media_app_spt_send_msg_build 0x00016248: byte 0x10 is the window count,
# 0x11 / 0x12 stay 0). Its key handling is host-tested (test_proxies).
POPUP_CMD_RE = re.compile(MEDIA_CMD_RE.pattern[:-1] +
                          r"|##########################VPageManager::ShowPage \d+)")
POPUP_XY = dict(popup_bar=(400, 30))
NO_FILES_STEPS = ["mount_popup", "no_source", "pushup_sd", "release"]
POPUP_MIN_MATCH = 0.995

def _wait_page(q, scr, mark, timeout=30):
    q.wait_serial(rf"VPageManager::ShowPage {scr}\b", timeout, since=mark)

def run_no_files_scenario(hmi, side, out_dir):
    """Boots one hmi (None = stock) with only an empty SD card. Returns
    ({step: rgb}, {step: [POPUP_CMD_RE matches]})."""
    frames, cmds = {}, {}
    with tempfile.TemporaryDirectory() as temp:
        sd = pathlib.Path(temp) / "sd.img"
        make_empty_image(sd)
        with Rcd330Qemu(hmi=hmi, sd_img=sd) as q:
            try:
                q.wait_hmi_ready(parity.BOOT_TIMEOUT_S, parity.FRAME_TIMEOUT_S)
                q.vip(parity.CLOCK)

                def dump(name, since, stable=False):
                    path = out_dir / f"{side}_{name}.ppm"
                    (q.screendump_stable if stable else q.screendump)(path)
                    w, h, frames[name] = parity.read_ppm(path)
                    if (w, h) != (parity.W, parity.H):
                        raise AssertionError(f"{path}: {w}x{h}, expected {parity.W}x{parity.H}")
                    cmds[name] = POPUP_CMD_RE.findall(q.serial_text()[since:])

                _wait_page(q, 202, 0, timeout=120)
                # Traced from the popup's ShowPage on: boot lines before it
                # race the mount on both sides.
                shown = re.search(r" ==== HMI ==== \S+ #+VPageManager::ShowPage 202\b", q.serial_text())
                time.sleep(1.5)
                dump("mount_popup", shown.start())
                time.sleep(8)  # the popup's 5 s timer closes it
                mark = q.mark()
                q.press("MEDIA")
                time.sleep(6)
                dump("no_source", mark, stable=True)
                mark = q.mark()
                _source_row("pu_sd")(q)
                _wait_page(q, 202, mark)
                time.sleep(1.5)
                dump("pushup_sd", mark)
                mark = q.mark()
                q.tap(*POPUP_XY["popup_bar"])
                time.sleep(parity.SETTLE_S)
                dump("release", mark, stable=True)
            finally:
                (out_dir / f"{side}_serial.txt").write_text(q.serial_text())
    return frames, cmds

@unittest.skipUnless(os.environ.get("RCD330_QEMU_TESTS") == "1", "set RCD330_QEMU_TESTS=1")
class MediaPopupsParityQemuTest(unittest.TestCase):
    def test_media_popups_frames_and_trace(self):
        self.assertTrue(HMI.is_file(), f"{HMI} missing; run tools/build_hmi.sh")
        out = MEDIA_OUT_DIR / "popups"
        out.mkdir(parents=True, exist_ok=True)
        scores, failures = {}, []
        ours, ours_cmds = run_no_files_scenario(str(HMI), "ours", out)
        stock, stock_cmds = run_no_files_scenario(None, "stock", out)
        for name in NO_FILES_STEPS:
            match, count, diff = parity.compare(stock[name], ours[name], parity.build_mask(MQB_STATUS_MASK))
            scores[name] = match / count
            parity.write_png(out / f"diff_{name}.png", parity.W, parity.H, bytes(diff))
            # Source changes can interleave the display and audio threads.
            # Compare order within each thread's trace.
            if name in ("no_source", "pushup_sd"):
                same = all(
                    [line for line in ours_cmds[name] if line.startswith("#") == display]
                    == [line for line in stock_cmds[name] if line.startswith("#") == display]
                    for display in (False, True))
            else:
                same = ours_cmds[name] == stock_cmds[name]
            if not same:
                failures.append(f"step {name}: logs differ\n  stock {stock_cmds[name]}\n  ours  {ours_cmds[name]}")
        table = "\n".join(f"  {n}: {v:.4%}" for n, v in scores.items())
        print("\n" + table)
        for name, score in scores.items():
            self.assertGreaterEqual(score, POPUP_MIN_MATCH, f"step {name} below {POPUP_MIN_MATCH:.2%}:\n{table}")
        self.assertEqual(failures, [])

if __name__ == '__main__':
    unittest.main()
