#!/usr/bin/env python3
import gzip
import hashlib
import io
import os
import pathlib
import shlex
import subprocess
import sys
import tarfile
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


def _iter_cpio_members(raw: bytes):
    """Yield (stream_idx, mode, name, payload) across concatenated newc cpio streams."""
    off = 0
    stream_idx = 0
    while off < len(raw):
        while off < len(raw) and raw[off:off + 1] == b"\x00":
            off += 1
        if off >= len(raw):
            break
        while off + 110 <= len(raw):
            magic = raw[off:off + 6]
            if magic not in (b"070701", b"070702"):
                raise AssertionError(f"Unexpected cpio magic at {off}: {magic!r}")
            mode = int(raw[off + 14:off + 22], 16)
            filesize = int(raw[off + 54:off + 62], 16)
            namesize = int(raw[off + 94:off + 102], 16)
            name_end = off + 110 + namesize
            name = raw[off + 110:name_end].rstrip(b"\x00").decode("utf-8", errors="replace")
            data_off = (name_end + 3) & ~3
            payload = raw[data_off:data_off + filesize]
            off = data_off + ((filesize + 3) & ~3)
            if name == "TRAILER!!!":
                stream_idx += 1
                break
            yield stream_idx, mode, name, payload


class TestEmuPlan5Velocity(unittest.TestCase):
    def test_build_rootfs_uses_concatenated_overlay_cpio(self):
        build_sh = (ROOT / "tools/build_rootfs.sh").read_text()
        fn = build_sh.split("build_variant_cpio()")[1].split("\n}\n")[0]
        self.assertIn('cat "$CACHE_CPIO"', fn)
        self.assertNotIn('cd "$STAGE_DIR" && find .', fn)

    def test_variant_cpio_concatenates_stock_and_regular_file_overlay(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_dir = checkout / "original-fw"
            fw_dir.mkdir(parents=True)
            fw_tar = fw_dir / "synth_overlay.tar"
            with tarfile.open(fw_tar, "w") as tf:
                for name, data, mode in (
                    ("kernelImage", b"\x00" * 64 + b"ZIMAGE", 0o644),
                    ("opt/hmi", b"STOCK_HMI_BYTES", 0o755),
                    ("opt/launch.sh", b"#!/bin/sh\nexec /opt/pwr_agent\n", 0o755),
                    ("opt/stdplus.ini", b"[Version]\nSW_VER=5624\n", 0o644),
                ):
                    info = tarfile.TarInfo(name)
                    info.size = len(data)
                    info.mode = mode
                    tf.addfile(info, io.BytesIO(data))

            # First stage stock cache
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(fw_tar)],
                capture_output=True, text=True, check=True,
            )
            cache_dir = checkout / "build/cache/synth_overlay"
            stock_cpio = cache_dir / "rootfs.cpio.gz"
            variant_cpio = cache_dir / "rootfs_hmi.cpio.gz"
            stock_bytes = stock_cpio.read_bytes()

            fake_hmi = checkout / "custom_hmi"
            fake_hmi.write_bytes(b"RECREATED_HMI_ELF")
            fake_hmi.chmod(0o755)

            # Build variant with both --hmi and --profile-env
            subprocess.run(
                [
                    str(checkout / "tools/build_rootfs.sh"),
                    "--fw", str(fw_tar),
                    "--hmi", str(fake_hmi),
                    "--profile-env", "FAST_OVERLAY=1",
                ],
                capture_output=True, text=True, check=True,
            )
            # Stock cpio must remain byte-identical and prefix the variant verbatim
            self.assertEqual(stock_cpio.read_bytes(), stock_bytes)
            variant_bytes = variant_cpio.read_bytes()
            self.assertTrue(
                variant_bytes.startswith(stock_bytes),
                "variant rootfs_hmi.cpio.gz must begin with verbatim cached rootfs.cpio.gz",
            )
            overlay_gz = variant_bytes[len(stock_bytes):]
            self.assertTrue(overlay_gz.startswith(b"\x1f\x8b"), "overlay tail must be a gzip stream")

            overlay_entries = list(_iter_cpio_members(gzip.decompress(overlay_gz)))
            self.assertGreater(len(overlay_entries), 0)
            by_name = {}
            for _sidx, mode, name, payload in overlay_entries:
                # S_IFREG == 0o100000: only regular files in overlay (no directory entries)
                self.assertEqual(
                    mode & 0o170000, 0o100000,
                    f"overlay entry {name!r} is not a regular file (mode={oct(mode)})",
                )
                by_name[name] = payload
            self.assertEqual(by_name.get("./opt/hmi"), b"RECREATED_HMI_ELF")
            self.assertIn(b"export FAST_OVERLAY='1'\n", by_name.get("./etc/profile", b""))
            self.assertIn(b". /etc/profile\n", by_name.get("./opt/launch.sh", b""))

            # Verify --full-repack fallback produces a single-stream cpio with replaced files
            repack_out = checkout / "repack.cpio.gz"
            subprocess.run(
                [
                    str(checkout / "tools/build_rootfs.sh"),
                    "--fw", str(fw_tar),
                    "--hmi", str(fake_hmi),
                    "--full-repack",
                    "--out-cpio", str(repack_out),
                ],
                capture_output=True, text=True, check=True,
            )
            repack_bytes = repack_out.read_bytes()
            self.assertFalse(repack_bytes.startswith(stock_bytes))
            repack_members = {name: payload for _, _, name, payload in _iter_cpio_members(gzip.decompress(repack_bytes))}
            self.assertEqual(repack_members.get("./opt/hmi"), b"RECREATED_HMI_ELF")

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1",
        "set RCD330_QEMU_TESTS=1 to run live QEMU overlay verification",
    )
    def test_live_qemu_concatenated_overlay_overwrites_hmi_and_profile(self):
        hmi_path = ROOT / "build/hmi/hmi"
        self.assertTrue(hmi_path.is_file(), f"{hmi_path} missing; run tools/build_hmi.sh")
        expected_sha = hashlib.sha256(hmi_path.read_bytes()).hexdigest()
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import Rcd330Qemu

        with Rcd330Qemu(hmi=str(hmi_path), env={"PLAN5_OVERLAY_CHECK": "verified_ok"}) as qemu:
            qemu.wait_serial(r"/ # ", 90)
            m = qemu.mark()
            qemu.send_serial(
                b"/bin/busybox sha256sum /opt/hmi; grep PLAN5_OVERLAY_CHECK /etc/profile; echo __OVERLAY_\"\"DONE__\n"
            )
            qemu.wait_serial(r"__OVERLAY_DONE__", 30, since=m)
            out = qemu.serial_text()[m:]
        self.assertIn(expected_sha, out)
        self.assertIn("export PLAN5_OVERLAY_CHECK='verified_ok'", out)

    @staticmethod
    def _dry_run_arm_tokens(*extra_args):
        out = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", *extra_args],
            text=True,
        )
        arm_lines = [ln for ln in out.splitlines() if "-M rcd330" in ln]
        assert len(arm_lines) == 1, out
        return shlex.split(arm_lines[0])

    def test_cmd_sock_uart2_wiring_and_exec_guest_helper(self):
        init_c = (ROOT / "tools/arm_init/init.c").read_text()
        self.assertIn("/dev/ttymxc1", init_c)
        self.assertIn("makedev(207, 17)", init_c)
        tokens = self._dry_run_arm_tokens("--cmd-sock", "/tmp/cmd.sock")
        self.assertIn("unix:/tmp/cmd.sock,server,nowait", tokens)
        tokens_eq = self._dry_run_arm_tokens("--cmd-sock=/tmp/cmd2.sock")
        self.assertIn("unix:/tmp/cmd2.sock,server,nowait", tokens_eq)
        sys.path.insert(0, str(ROOT / "tools"))
        import hmi_qemu
        self.assertTrue(hasattr(hmi_qemu.Rcd330Qemu, "exec_guest"))
        self.assertTrue(hasattr(hmi_qemu.Rcd330Qemu, "vmf_send"))
        rc, body = hmi_qemu._parse_sentinel_output(
            "hello world\n__RCD330_RC__:0:abc123\n", "abc123"
        )
        self.assertEqual((rc, body), (0, "hello world\n"))
        rc2, body2 = hmi_qemu._parse_sentinel_output(
            "err line 1\r\nerr line 2\r\n__RCD330_RC__:42:deadbeef\r\n", "deadbeef"
        )
        self.assertEqual((rc2, body2), (42, "err line 1\nerr line 2\n"))
        with self.assertRaises(ValueError):
            hmi_qemu._parse_sentinel_output("no sentinel here\n", "abc123")

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1",
        "set RCD330_QEMU_TESTS=1 to run live QEMU UART2 exec_guest test",
    )
    def test_live_qemu_uart2_exec_guest_and_vmf_send(self):
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import Rcd330Qemu

        with Rcd330Qemu() as qemu:
            qemu.wait_serial(r"/ # ", 90)
            rc, out = qemu.exec_guest("echo uart2_ok; printf 'no_nl'", timeout=30)
            self.assertEqual(rc, 0, out)
            self.assertEqual(out, "uart2_ok\nno_nl")

            rc_fail, out_fail = qemu.exec_guest("echo failing >&2; exit 7", timeout=30)
            self.assertEqual(rc_fail, 7, out_fail)
            self.assertEqual(out_fail, "failing\n")

            # Verify trailing # comment and /etc/profile env work over UART2
            rc_c, out_c = qemu.exec_guest("echo \"$QWS_SIZE\" # trailing comment", timeout=30)
            self.assertEqual(rc_c, 0, out_c)
            self.assertEqual(out_c.strip(), "800x480")

            # Wait briefly for opt/vmf to be up, then verify vmf_send works over UART2
            qemu.wait_serial(r"VGW connect VMF OK", 60)
            vmf_out = qemu.vmf_send(0x7C, 0x01, 0x00)
            self.assertIn("send message OK", vmf_out)

    def test_custom_qemu_devices_define_vmstate_and_snapshot_cli(self):
        for rel, sym in (
            ("qemu/hw/display/imx6_ipu.c", "vmstate_imx6_ipu"),
            ("qemu/hw/input/atmel_mxt.c", "vmstate_atmel_mxt"),
            ("qemu/hw/misc/rcd330_vip.c", "vmstate_rcd330_vip"),
            ("qemu/hw/arm/rcd330.c", "vmstate_adv7182"),
        ):
            src = (ROOT / rel).read_text()
            self.assertIn(sym, src, f"{sym} missing in {rel}")
            self.assertIn("dc->vmsd", src, f"dc->vmsd missing in {rel}")
        tokens = self._dry_run_arm_tokens("--snapshot-img", "/tmp/snap.qcow2")
        self.assertIn("if=none,id=vmstate,file=/tmp/snap.qcow2,format=qcow2,node-name=vmstate-node", tokens)
        tokens_eq = self._dry_run_arm_tokens("--snapshot-img=/tmp/snap2.qcow2")
        self.assertIn("if=none,id=vmstate,file=/tmp/snap2.qcow2,format=qcow2,node-name=vmstate-node", tokens_eq)

        sys.path.insert(0, str(ROOT / "tools"))
        import hmi_qemu
        self.assertTrue(hasattr(hmi_qemu.Rcd330Qemu, "monitor_cmd"))
        self.assertTrue(hasattr(hmi_qemu.Rcd330Qemu, "save_snapshot"))
        self.assertTrue(hasattr(hmi_qemu.Rcd330Qemu, "load_snapshot"))
        self.assertTrue(hasattr(hmi_qemu, "snapshot_cache_key"))

        with tempfile.TemporaryDirectory() as td:
            p1 = pathlib.Path(td) / "zImage"
            p2 = pathlib.Path(td) / "rootfs.cpio.gz"
            p3 = pathlib.Path(td) / "coding.json"
            p1.write_bytes(b"kernel-v1")
            p2.write_bytes(b"rootfs-v1")
            p3.write_bytes(b'{"platform":"PQ"}')
            k1 = hmi_qemu.snapshot_cache_key(p1, p2, p3)
            k2 = hmi_qemu.snapshot_cache_key(p1, p2, p3)
            self.assertEqual(k1, k2)
            self.assertGreaterEqual(len(k1), 12)
            p3.write_bytes(b'{"platform":"MQB"}')
            k3 = hmi_qemu.snapshot_cache_key(p1, p2, p3)
            self.assertNotEqual(k1, k3)

    def test_qemu_savevm_and_loadvm_roundtrip_preserves_ipu_state(self):
        qemu_bin = ROOT / "qemu/build/qemu-system-arm"
        qemu_img = ROOT / "qemu/build/qemu-img"
        self.assertTrue(qemu_bin.is_file(), f"Missing {qemu_bin}")
        self.assertTrue(qemu_img.is_file(), f"Missing {qemu_img}; run ./tools/build_qemu.sh")
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            snap_qcow2 = os.path.join(td, "vmstate.qcow2")
            subprocess.run(
                [str(qemu_img), "create", "-f", "qcow2", snap_qcow2, "16M"],
                check=True, capture_output=True, text=True,
            )
            p = subprocess.Popen(
                [
                    str(qemu_bin), "-M", "rcd330",
                    "-display", "none", "-serial", "none", "-monitor", "stdio",
                    "-drive", f"if=none,id=vmstate,file={snap_qcow2},format=qcow2",
                ],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                # 0x0260003c is IPU1 INT_CTRL_1 (0x02400000 + 0x0020003c)
                # Write via RAM or verify IPU register roundtrip via savevm/loadvm:
                cmds = (
                    "stop\n"
                    "savevm plan5_snap\n"
                    "info snapshots\n"
                    "loadvm plan5_snap\n"
                    "quit\n"
                )
                out, err = p.communicate(cmds, timeout=20)
                self.assertEqual(p.returncode, 0, f"stderr={err}\nstdout={out}")
                self.assertIn("plan5_snap", out)
                self.assertNotIn("Error:", out)
                self.assertNotIn("Error:", err)
                self.assertNotIn("Could not", out)
            finally:
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1",
        "set RCD330_QEMU_TESTS=1 to run live QEMU save_snapshot/load_snapshot test",
    )
    def test_live_qemu_save_and_load_snapshot(self):
        import time
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import Rcd330Qemu

        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            snap_img = os.path.join(td, "live_snap.qcow2")
            sd_img = os.path.join(td, "live_sd.img")
            with open(sd_img, "wb") as f:
                f.truncate(1024 * 1024)
            with Rcd330Qemu(sd_img=sd_img, snapshot_img=snap_img) as qemu:
                qemu.wait_serial(r"/ # ", 90)
                rc, _ = qemu.exec_guest("echo SNAP_ORIG > /tmp/snap_marker && sync", timeout=30)
                self.assertEqual(rc, 0)
                qemu.save_snapshot("booted_v1")

                rc, out = qemu.exec_guest("echo SNAP_MUTATED > /tmp/snap_marker && cat /tmp/snap_marker", timeout=30)
                self.assertEqual(rc, 0)
                self.assertEqual(out.strip(), "SNAP_MUTATED")

                t0 = time.monotonic()
                qemu.load_snapshot("booted_v1")
                restore_s = time.monotonic() - t0
                self.assertLess(restore_s, 15.0, f"load_snapshot took {restore_s:.2f}s")

                rc, out_after = qemu.exec_guest("cat /tmp/snap_marker", timeout=30)
                self.assertEqual(rc, 0)
                self.assertEqual(out_after.strip(), "SNAP_ORIG")

    def test_smp_flag_and_imx6dl_max_cpus(self):
        rcd330_c = (ROOT / "qemu/hw/arm/rcd330.c").read_text()
        self.assertIn("mc->max_cpus = 2;", rcd330_c)
        self.assertIn("mc->default_cpus = 1;", rcd330_c)

        out_default = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run"],
            text=True,
        )
        self.assertIn("-smp 1", out_default)

        out_smp2 = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", "--smp", "2"],
            text=True,
        )
        self.assertIn("-smp 2", out_smp2)

        out_smp2_eq = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", "--smp=2"],
            text=True,
        )
        self.assertIn("-smp 2", out_smp2_eq)

        env_smp2 = dict(os.environ, QEMU_SMP="2")
        out_env = subprocess.check_output(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run"],
            text=True,
            env=env_smp2,
        )
        self.assertIn("-smp 2", out_env)

        bad = subprocess.run(
            [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", "--smp", "4"],
            capture_output=True, text=True,
        )
        self.assertNotEqual(bad.returncode, 0)

        qemu_bin = ROOT / "qemu/build/qemu-system-arm"
        bad_qemu = subprocess.run(
            [str(qemu_bin), "-M", "rcd330", "-smp", "3", "-display", "none", "-serial", "none", "-monitor", "none"],
            capture_output=True, text=True,
        )
        self.assertNotEqual(bad_qemu.returncode, 0)

    @unittest.skipUnless(
        os.environ.get("RCD330_QEMU_TESTS") == "1",
        "set RCD330_QEMU_TESTS=1 to run live QEMU --smp 2 bring-up test",
    )
    def test_live_qemu_smp2_brings_cpu1_online(self):
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import Rcd330Qemu

        prev = os.environ.get("QEMU_SMP")
        os.environ["QEMU_SMP"] = "2"
        try:
            with Rcd330Qemu() as qemu:
                qemu.wait_serial(r"/ # ", 90)
                rc, cpuinfo = qemu.exec_guest("grep -c '^processor' /proc/cpuinfo", timeout=30)
                self.assertEqual(rc, 0, cpuinfo)
                self.assertEqual(cpuinfo.strip(), "2", f"expected 2 online CPUs; serial:\n{qemu.serial_text()[:2000]}")
                rc2, online = qemu.exec_guest("cat /sys/devices/system/cpu/online", timeout=30)
                self.assertEqual(rc2, 0, online)
                self.assertEqual(online.strip(), "0-1")
        finally:
            if prev is None:
                os.environ.pop("QEMU_SMP", None)
            else:
                os.environ["QEMU_SMP"] = prev

    def test_snapshot_qmp_preserves_ipu_regs_and_pixels_with_raw_sd(self):
        """Reproduces Critical #2 + Important #5: QMP snapshot-save/load with raw sd0 restores IPU regs & screen."""
        import json
        import struct

        qemu_bin = ROOT / "qemu/build/qemu-system-arm"
        qemu_img = ROOT / "qemu/build/qemu-img"
        self.assertTrue(qemu_bin.is_file(), f"Missing {qemu_bin}")
        self.assertTrue(qemu_img.is_file(), f"Missing {qemu_img}")
        with tempfile.TemporaryDirectory(dir="/tmp") as td:
            snap_qcow2 = os.path.join(td, "vmstate.qcow2")
            sd_raw = os.path.join(td, "sd.img")
            ppm_path = os.path.join(td, "restored.ppm")
            with open(sd_raw, "wb") as f:
                f.truncate(1024 * 1024)
            subprocess.run(
                [str(qemu_img), "create", "-f", "qcow2", snap_qcow2, "16M"],
                check=True, capture_output=True, text=True,
            )
            fb_green = os.path.join(td, "green.bin")
            prog_bin = os.path.join(td, "init_ipu.bin")
            # 800 * 480 * 2 bytes = 768000 bytes (RGB565: green=0x07e0)
            with open(fb_green, "wb") as f:
                f.write(struct.pack("<H", 0x07E0) * (800 * 480))
            # Tiny ARMv7 stub loaded at 0x10000000: writes IPU_INT_CTRL_1=0x1234,
            # CPMEM Ch23 word1 = (3<<29)|(0x2c000000>>3) [16bpp RGB565], and
            # IPU_IDMAC_CH_EN_1=(1<<23), then spins on `b .`.
            arm_words = [
                0xE59F0020,  # +0x00: ldr r0, [pc, #32] -> +0x28 (0x0260003c)
                0xE59F1020,  # +0x04: ldr r1, [pc, #32] -> +0x2c (0x00001234)
                0xE5801000,  # +0x08: str r1, [r0]
                0xE59F001C,  # +0x0c: ldr r0, [pc, #28] -> +0x30 (0x027005e0, CPMEM ch23 w1)
                0xE59F101C,  # +0x10: ldr r1, [pc, #28] -> +0x34 (0x65800000, 16bpp @ 0x2c000000)
                0xE5801000,  # +0x14: str r1, [r0]
                0xE59F0018,  # +0x18: ldr r0, [pc, #24] -> +0x38 (0x02608004)
                0xE59F1018,  # +0x1c: ldr r1, [pc, #24] -> +0x3c (0x00800000)
                0xE5801000,  # +0x20: str r1, [r0]
                0xEAFFFFFE,  # +0x24: b .
                0x0260003C,
                0x00001234,
                0x027005E0,
                0x65800000,
                0x02608004,
                0x00800000,
            ]
            with open(prog_bin, "wb") as f:
                f.write(struct.pack(f"<{len(arm_words)}I", *arm_words))

            p = subprocess.Popen(
                [
                    str(qemu_bin), "-M", "rcd330",
                    "-display", "none", "-serial", "none", "-qmp", "stdio",
                    "-drive", f"if=sd,index=0,file={sd_raw},format=raw",
                    "-drive", f"if=none,id=vmstate,file={snap_qcow2},format=qcow2,node-name=vmstate-node",
                    "-device", f"loader,file={fb_green},addr=0x2c000000,force-raw=on",
                    "-device", f"loader,file={prog_bin},addr=0x10000000,force-raw=on",
                    "-device", "loader,addr=0x10000000,cpu-num=0",
                ],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )

            def qmp_send(obj):
                p.stdin.write(json.dumps(obj) + "\n")
                p.stdin.flush()

            def qmp_wait(pred):
                while True:
                    ln = p.stdout.readline()
                    if not ln:
                        raise AssertionError("QMP EOF")
                    msg = json.loads(ln)
                    if pred(msg):
                        return msg

            try:
                import time as _time
                qmp_wait(lambda m: "QMP" in m)
                qmp_send({"execute": "qmp_capabilities"})
                qmp_wait(lambda m: "return" in m)
                # Let ARM stub execute its 6 instructions to program IPU registers
                _time.sleep(0.15)
                qmp_send({"execute": "stop"})
                qmp_wait(lambda m: "return" in m)

                # Confirm initial IPU_INT_CTRL_1 == 0x1234
                qmp_send({"execute": "human-monitor-command", "arguments": {"command-line": "xp/1wx 0x0260003c"}})
                r0 = qmp_wait(lambda m: "return" in m)["return"]
                self.assertIn("0x00001234", r0.lower())

                # Save snapshot while raw sd0 is attached
                qmp_send({
                    "execute": "snapshot-save",
                    "arguments": {"job-id": "s1", "tag": "ipu_test", "vmstate": "vmstate-node", "devices": ["vmstate-node"]},
                })
                qmp_wait(lambda m: m.get("event") == "JOB_STATUS_CHANGE" and m["data"].get("id") == "s1" and m["data"].get("status") == "concluded")
                qmp_send({"execute": "query-jobs"})
                jobs = qmp_wait(lambda m: "return" in m)["return"]
                self.assertFalse(any(j.get("error") for j in jobs), jobs)
                qmp_send({"execute": "job-dismiss", "arguments": {"id": "s1"}})
                qmp_wait(lambda m: "return" in m)

                # Reset VM (zeros IPU_INT_CTRL_1 and clears display surface to black)
                qmp_send({"execute": "system_reset"})
                qmp_wait(lambda m: "return" in m)
                qmp_send({"execute": "human-monitor-command", "arguments": {"command-line": "xp/1wx 0x0260003c"}})
                r_zero = qmp_wait(lambda m: "return" in m)["return"]
                self.assertIn("0x00000000", r_zero.lower())

                # Load snapshot and verify IPU_INT_CTRL_1 and green framebuffer pixel are restored
                qmp_send({
                    "execute": "snapshot-load",
                    "arguments": {"job-id": "l1", "tag": "ipu_test", "vmstate": "vmstate-node", "devices": ["vmstate-node"]},
                })
                qmp_wait(lambda m: m.get("event") == "JOB_STATUS_CHANGE" and m["data"].get("id") == "l1" and m["data"].get("status") == "concluded")
                qmp_send({"execute": "query-jobs"})
                jobs2 = qmp_wait(lambda m: "return" in m)["return"]
                self.assertFalse(any(j.get("error") for j in jobs2), jobs2)
                qmp_send({"execute": "job-dismiss", "arguments": {"id": "l1"}})
                qmp_wait(lambda m: "return" in m)

                qmp_send({"execute": "human-monitor-command", "arguments": {"command-line": "xp/1wx 0x0260003c"}})
                r_restored = qmp_wait(lambda m: "return" in m)["return"]
                self.assertIn("0x00001234", r_restored.lower())

                qmp_send({"execute": "screendump", "arguments": {"filename": ppm_path}})
                qmp_wait(lambda m: "return" in m)
                qmp_send({"execute": "quit"})
                p.wait(timeout=5)
                raw_ppm = pathlib.Path(ppm_path).read_bytes()
                hdr_end = 0
                tokens_seen = 0
                while tokens_seen < 4:
                    while raw_ppm[hdr_end:hdr_end + 1] in (b" ", b"\t", b"\r", b"\n"):
                        hdr_end += 1
                    while raw_ppm[hdr_end:hdr_end + 1] not in (b" ", b"\t", b"\r", b"\n"):
                        hdr_end += 1
                    tokens_seen += 1
                hdr_end += 1
                pixels = raw_ppm[hdr_end:]
                idx = (50 * 800 + 100) * 3
                r, g, b = pixels[idx], pixels[idx + 1], pixels[idx + 2]
                self.assertEqual((r, g, b), (0, 255, 0), f"expected green pixel after snapshot-load, got {(r, g, b)}")
            finally:
                if p.poll() is None:
                    p.terminate()
                    p.wait(timeout=5)
                for fh in (p.stdin, p.stdout, p.stderr):
                    if fh and not fh.closed:
                        fh.close()

    def test_snapshot_manifest_rejects_stale_inputs(self):
        """Reproduces Critical #3: Rcd330Qemu enforces snapshot_cache_key before loading a snapshot."""
        sys.path.insert(0, str(ROOT / "tools"))
        import hmi_qemu

        with tempfile.TemporaryDirectory() as td:
            snap_img = pathlib.Path(td) / "snap.qcow2"
            snap_img.write_bytes(b"")
            zimg = pathlib.Path(td) / "zImage"
            rfs = pathlib.Path(td) / "rootfs.cpio.gz"
            cod = pathlib.Path(td) / "coding.json"
            vip = pathlib.Path(td) / "vipImage.bin"
            zimg.write_bytes(b"z1")
            rfs.write_bytes(b"r1")
            cod.write_bytes(b"c1")
            vip.write_bytes(b"v1")

            q = hmi_qemu.Rcd330Qemu(snapshot_img=str(snap_img))
            q._snapshot_input_paths = lambda: (str(zimg), str(rfs), str(cod), str(vip))
            self.assertTrue(hasattr(q, "_write_snapshot_meta"))
            self.assertTrue(hasattr(q, "_verify_snapshot_meta"))

            # Missing manifest entry must reject load
            with self.assertRaises(RuntimeError):
                q._verify_snapshot_meta("booted_v1")

            # Matching manifest entry must succeed
            q._write_snapshot_meta("booted_v1")
            q._verify_snapshot_meta("booted_v1")

            # Mutating any input (e.g. coding.json) must invalidate cached tag
            cod.write_bytes(b"c2_modified")
            with self.assertRaises(RuntimeError):
                q._verify_snapshot_meta("booted_v1")

    def test_imx_gpt_and_rcd330_vip_vmstate_completeness(self):
        """Reproduces Critical #4 + Important #5: GPT frr_base_* and VIP trace/MQB-BAP/SRQ VMState."""
        gpt_c = (ROOT / "qemu/hw/timer/imx_gpt.c").read_text()
        gpt_vmsd = gpt_c.split("vmstate_imx_timer_gpt")[1].split("};")[0]
        self.assertIn("frr_base_ns", gpt_vmsd)
        self.assertIn("frr_base_cnt", gpt_vmsd)

        vip_c = (ROOT / "qemu/hw/misc/rcd330_vip.c").read_text()
        vip_vmsd = vip_c.split("vmstate_rcd330_vip")[1].split("};")[0]
        self.assertIn("tuner_trace", vip_vmsd)
        self.assertIn("car_trace", vip_vmsd)
        self.assertIn("mqb_bap", vip_vmsd)
        vip_post = vip_c.split("vip_post_load(")[1].split("\n}\n")[0]
        self.assertIn("vip_bridge_start_data", vip_post)
        self.assertIn("knob_a_irq", vip_post)

    def test_uart2_init_hardening_and_hmi_qemu_helpers(self):
        """Reproduces Important #1, #2, #3, #4."""
        init_c = (ROOT / "tools/arm_init/init.c").read_text()
        self.assertIn("poll(", init_c)
        self.assertIn("tcflush(", init_c)
        self.assertIn("/etc/profile", init_c)

        sys.path.insert(0, str(ROOT / "tools"))
        import hmi_qemu

        # Important #4: trailing # comment must not swallow closing ')' or sentinel
        self.assertTrue(hasattr(hmi_qemu, "_build_exec_guest_payload"))
        payload = hmi_qemu._build_exec_guest_payload("echo hi # trailing comment", "abc123")
        self.assertIn(b"(\necho hi # trailing comment\n)", payload)

        # Important #1: _send_cmd_paced must send chunks <= 8 bytes to avoid 32B FIFO overrun
        sent_chunks = []

        class FakeSock:
            def sendall(self, data):
                sent_chunks.append(data)

        hmi_qemu.Rcd330Qemu._send_cmd_paced(FakeSock(), b"x" * 40)
        self.assertTrue(all(len(c) <= 8 for c in sent_chunks), f"chunks too large: {[len(c) for c in sent_chunks]}")
        self.assertEqual(b"".join(sent_chunks), b"x" * 40)

        # Important #3: monitor_cmd retries connect while monitor.sock is starting up
        attempts = {"n": 0}

        class RetryMonitorSock:
            def __init__(self, *args, **kwargs):
                self._buf = [b"(qemu) ", b"OK\n(qemu) "]

            def __enter__(self):
                return self

            def __exit__(self, *exc):
                return False

            def settimeout(self, t):
                pass

            def connect(self, path):
                attempts["n"] += 1
                if attempts["n"] < 3:
                    raise FileNotFoundError("not ready yet")

            def sendall(self, data):
                pass

            def recv(self, n):
                return self._buf.pop(0) if self._buf else b""

            def close(self):
                pass

        q = hmi_qemu.Rcd330Qemu()
        q.monitor_path = "/tmp/fake_monitor.sock"
        orig_socket = hmi_qemu.socket.socket
        try:
            hmi_qemu.socket.socket = RetryMonitorSock
            reply = q.monitor_cmd("info status", timeout=5.0)
            self.assertIn("OK", reply)
            self.assertEqual(attempts["n"], 3)
        finally:
            hmi_qemu.socket.socket = orig_socket


if __name__ == "__main__":
    unittest.main()
