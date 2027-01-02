#!/usr/bin/env python3
"""Tests for firmware layering:
1. CFW rootfs (build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar) contains the 5624 base
   plus the 5 reviewed 8.5.9.9 CR222 replacements, and NO QEMU shims.
2. Running just the HMI (--hmi without --fw / <package.tar>) layers QEMU shims
   + --hmi on top of the CFW rootfs.
3. Running a full package (--fw / <package.tar>, or default without --hmi)
   layers QEMU shims directly on top of that package.
"""
import hashlib
import io
import pathlib
import subprocess
import sys
import tarfile
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import build_cfw_rootfs  # noqa: E402

EXPECTED_CFW_SHA256 = "b96ef5b55e68b0104b38b7a79cfb66bea2376da0365954b4710461256f711227"


def _parse_dry_run(args):
    out = subprocess.check_output(
        [str(ROOT / "tools/run_rcd330.sh"), "--headless", "--dry-run", *args],
        cwd=ROOT,
        text=True,
    )
    kv = {}
    for line in out.splitlines():
        if "=" in line and not line.startswith("/"):
            k, v = line.split("=", 1)
            kv[k.strip()] = v.strip()
    return kv, out


class TestCfwLayering(unittest.TestCase):
    def test_build_cfw_rootfs_does_not_invoke_qemu_staging(self):
        import ast

        tree = ast.parse((ROOT / "tools/build_cfw_rootfs.py").read_text(encoding="utf-8"))
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                names = [alias.name for alias in node.names]
                self.assertNotIn("subprocess", names)
            elif isinstance(node, ast.ImportFrom):
                self.assertNotEqual(node.module, "subprocess")
            elif isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute):
                self.assertNotEqual(node.func.attr, "run")

    def test_cfw_tar_has_exact_replacements_and_no_qemu_shims(self):
        cfw_tar = build_cfw_rootfs.OUTPUT
        if not cfw_tar.is_file():
            self.skipTest(f"{cfw_tar} not built yet")

        h = hashlib.sha256()
        with cfw_tar.open("rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        self.assertEqual(h.hexdigest(), EXPECTED_CFW_SHA256)

        found_replacements = {}
        entry_count = 0
        with tarfile.open(cfw_tar, "r:") as tf:
            for m in tf:
                entry_count += 1
                rel = m.name.lstrip("./")
                if rel in build_cfw_rootfs.REPLACEMENTS:
                    payload = tf.extractfile(m).read()
                    found_replacements[rel] = hashlib.sha256(payload).hexdigest()
                # Check that no QEMU-only shim artifact snuck into the CFW tar.
                if rel in ("opt/lib/libhal_gpio_shim.so", "sbin/init", "bin/busybox", "sbin/ubiattach"):
                    self.fail(f"QEMU shim {rel!r} must not be present inside CFW rootfs tar")
                if rel == "usr/lib/libEGL.so.1":
                    # Stock 5624 ships libEGL.so.1 as a symlink to libEGL-fb.so (not our ELF shim).
                    self.assertTrue(m.issym(), "CFW rootfs usr/lib/libEGL.so.1 must remain stock symlink, not QEMU shim")
                if rel == "opt/launch.sh":
                    launch_txt = tf.extractfile(m).read().decode("latin1")
                    self.assertNotIn("-n 99", launch_txt, "CFW rootfs launch.sh must remain stock (no QEMU pwr_agent patch)")

        self.assertEqual(entry_count, 3749)
        self.assertEqual(found_replacements, build_cfw_rootfs.REPLACEMENTS)

    def test_run_rcd330_hmi_only_defaults_to_cfw_rootfs_with_shims(self):
        stock_5624 = ROOT / "original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if not stock_5624.is_file():
            self.skipTest("5624 base tar not present")

        with tempfile.TemporaryDirectory() as td:
            fake_hmi = pathlib.Path(td) / "hmi"
            fake_hmi.write_bytes(b"\x7fELF")
            fake_coding = pathlib.Path(td) / "coding.json"

            # 1. --hmi without --fw -> layers QEMU shims + --hmi on top of CFW rootfs
            kv, _ = _parse_dry_run(["--hmi", str(fake_hmi), "--coding-file", str(fake_coding)])
            self.assertEqual(kv["FW_ID"], "rcd330-cfw-5624_VW_PQ_ROW")
            self.assertEqual(
                kv["ROOTFS"],
                str(ROOT / "build/cache/rcd330-cfw-5624_VW_PQ_ROW/rootfs_hmi.cpio.gz"),
            )
            self.assertEqual(
                kv["ZIMAGE"],
                str(ROOT / "build/cache/rcd330-cfw-5624_VW_PQ_ROW/zImage"),
            )

            # 2. Default (no --hmi, no --fw) -> full stock 5624 package + QEMU shims
            kv_pkg, _ = _parse_dry_run(["--coding-file", str(fake_coding)])
            self.assertEqual(kv_pkg["FW_ID"], "std_plus_pss-6.5inch_5624_VW_PQ_ROW")
            self.assertEqual(
                kv_pkg["ROOTFS"],
                str(ROOT / "build/cache/std_plus_pss-6.5inch_5624_VW_PQ_ROW/rootfs.cpio.gz"),
            )

            # 3. Explicit full package + --hmi -> honors the explicit package + QEMU shims + --hmi
            kv_explicit, _ = _parse_dry_run([
                "--fw", str(stock_5624),
                "--hmi", str(fake_hmi),
                "--coding-file", str(fake_coding),
            ])
            self.assertEqual(kv_explicit["FW_ID"], "std_plus_pss-6.5inch_5624_VW_PQ_ROW")
            self.assertEqual(
                kv_explicit["ROOTFS"],
                str(ROOT / "build/cache/std_plus_pss-6.5inch_5624_VW_PQ_ROW/rootfs_hmi.cpio.gz"),
            )

    def test_build_rootfs_layers_shims_onto_cfw_when_hmi_only_and_onto_package_when_explicit(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)

            # Synthetic shim-free CFW tar under build/cfw/
            cfw_dir = checkout / "build/cfw"
            cfw_dir.mkdir(parents=True)
            cfw_tar = cfw_dir / "rcd330-cfw-5624_VW_PQ_ROW.tar"
            with tarfile.open(cfw_tar, "w") as tf:
                for name, data, mode in (
                    ("kernelImage", b"\x00" * 64 + b"CFW_ZIMAGE", 0o644),
                    ("opt/audio_proc", b"CR222_AUDIO_PROC", 0o755),
                    ("opt/hmi", b"STOCK_HMI", 0o755),
                    ("opt/launch.sh", b"#!/bin/sh\n./pwr_agent -o -v &\n", 0o755),
                    ("opt/stdplus.ini", b"[Version]\nSW_VER=5624\n", 0o644),
                ):
                    info = tarfile.TarInfo(name)
                    info.size = len(data)
                    info.mode = mode
                    tf.addfile(info, io.BytesIO(data))
            # Make CFW tar newer than build_cfw_rootfs.py so build_rootfs.sh uses our synthetic CFW tar
            cfw_tar.touch()

            # Synthetic full package tar under original-fw/
            pkg_dir = checkout / "original-fw"
            pkg_dir.mkdir(parents=True)
            pkg_tar = pkg_dir / "full_pkg.tar"
            with tarfile.open(pkg_tar, "w") as tf:
                for name, data, mode in (
                    ("kernelImage", b"\x00" * 64 + b"PKG_ZIMAGE", 0o644),
                    ("opt/audio_proc", b"PKG_AUDIO_PROC", 0o755),
                    ("opt/hmi", b"PKG_HMI", 0o755),
                    ("opt/launch.sh", b"#!/bin/sh\n./pwr_agent -o -v &\n", 0o755),
                    ("opt/stdplus.ini", b"[Version]\nSW_VER=5624\n", 0o644),
                ):
                    info = tarfile.TarInfo(name)
                    info.size = len(data)
                    info.mode = mode
                    tf.addfile(info, io.BytesIO(data))

            fake_hmi = checkout / "my_hmi"
            fake_hmi.write_bytes(b"RECREATED_HMI")
            fake_hmi.chmod(0o755)

            # 1. --hmi without --fw stages CFW rootfs + QEMU shims + --hmi
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--hmi", str(fake_hmi)],
                capture_output=True, text=True, check=True,
            )
            cfw_stage = checkout / "build/cache/rcd330-cfw-5624_VW_PQ_ROW/stage"
            self.assertEqual((cfw_stage / "opt/audio_proc").read_bytes(), b"CR222_AUDIO_PROC")
            self.assertTrue((cfw_stage / "opt/lib/libhal_gpio_shim.so").is_file())
            self.assertTrue((cfw_stage / "sbin/init").is_file())
            self.assertTrue((checkout / "build/cache/rcd330-cfw-5624_VW_PQ_ROW/rootfs_hmi.cpio.gz").is_file())

            # 2. Full package stages package + QEMU shims directly
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), str(pkg_tar)],
                capture_output=True, text=True, check=True,
            )
            pkg_stage = checkout / "build/cache/full_pkg/stage"
            self.assertEqual((pkg_stage / "opt/audio_proc").read_bytes(), b"PKG_AUDIO_PROC")
            self.assertTrue((pkg_stage / "opt/lib/libhal_gpio_shim.so").is_file())
            self.assertTrue((pkg_stage / "sbin/init").is_file())
            self.assertTrue((checkout / "build/cache/full_pkg/rootfs.cpio.gz").is_file())


if __name__ == "__main__":
    unittest.main()
