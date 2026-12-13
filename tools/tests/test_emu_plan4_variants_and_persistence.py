#!/usr/bin/env python3
import gzip
import os
import pathlib
import re
import shlex
import shutil
import signal
import struct
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import rcd330_coding as rc


class TestEmuPlan4VariantsAndPersistence(unittest.TestCase):
    def test_hal_shim_prefers_vip_section_bt_ver(self):
        shim_c = (ROOT / "tools/arm_hal_shim/hal_gpio_shim.c").read_text()
        fn = shim_c.split("read_bt_ver_from_ini(")[1].split("\n}\n")[0]
        self.assertIn("[VIP]", fn)
        self.assertIn("in_vip", fn)

    def test_hal_shim_read_bt_ver_from_ini_behavioral(self):
        shim_c = (ROOT / "tools/arm_hal_shim/hal_gpio_shim.c").read_text()
        fn_start = shim_c.index("static uint16_t read_bt_ver_from_ini(void)")
        fn_end = shim_c.index("\n}\n", fn_start) + 3
        fn_src = shim_c[fn_start:fn_end]

        compiler = shutil.which("cc") or shutil.which("clang") or shutil.which("zig")
        self.assertIsNotNone(compiler, "Need cc, clang, or zig to run host C test")

        with tempfile.TemporaryDirectory() as td:
            td_path = pathlib.Path(td)
            c_path = td_path / "test_ini.c"
            bin_path = td_path / "test_ini"

            harness = f"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_test_pss_ini = NULL;
static const char *g_test_opt_ini = NULL;

static FILE *test_fopen(const char *path, const char *mode) {{
    if (strcmp(path, "/pss1/stdplus.ini") == 0) {{
        return g_test_pss_ini ? fopen(g_test_pss_ini, mode) : NULL;
    }}
    if (strcmp(path, "/opt/stdplus.ini") == 0) {{
        return g_test_opt_ini ? fopen(g_test_opt_ini, mode) : NULL;
    }}
    return fopen(path, mode);
}}

#define fopen test_fopen
{fn_src}
#undef fopen

static void write_file(const char *path, const char *content) {{
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    fwrite(content, 1, strlen(content), f);
    fclose(f);
}}

int main(void) {{
    char ini_a[512], ini_b[512], ini_c[512], ini_d[512];
    snprintf(ini_a, sizeof(ini_a), "%s/a.ini", "{td}");
    snprintf(ini_b, sizeof(ini_b), "%s/b.ini", "{td}");
    snprintf(ini_c, sizeof(ini_c), "%s/c.ini", "{td}");
    snprintf(ini_d, sizeof(ini_d), "%s/d.ini", "{td}");

    /* (a) dual-section CRLF stdplus.ini: [Version] C370, [VIP] C210 -> 0xC210 */
    write_file(ini_a,
        "[Version]\\r\\n"
        "AP_VER=5.4.9.2\\r\\n"
        "BT_VER=C370\\r\\n"
        "[CODING]\\r\\n"
        "BT=1\\r\\n"
        "[VIP]\\r\\n"
        "PLAT=PQ\\r\\n"
        "BT_VER=C210\\r\\n");
    g_test_pss_ini = ini_a;
    g_test_opt_ini = NULL;
    assert(read_bt_ver_from_ini() == 0xC210u);

    /* (b) [VIP] BT_VER=C370 overriding [Version] BT_VER=C210 -> 0xC370 */
    write_file(ini_b,
        "[Version]\\n"
        "BT_VER = C210\\n"
        "[VIP]\\n"
        "BT_VER = C370\\n");
    g_test_pss_ini = ini_b;
    g_test_opt_ini = NULL;
    assert(read_bt_ver_from_ini() == 0xC370u);

    /* (c) [Version]-only BT_VER=C370 (no [VIP] BT_VER) -> 0xC370 */
    write_file(ini_c,
        "[Version]\\r\\n"
        "BT_VER=C370\\r\\n"
        "[VIP]\\r\\n"
        "PLAT=PQ\\r\\n");
    g_test_pss_ini = ini_c;
    g_test_opt_ini = NULL;
    assert(read_bt_ver_from_ini() == 0xC370u);

    /* (d1) missing files -> 0xC210 */
    g_test_pss_ini = NULL;
    g_test_opt_ini = NULL;
    assert(read_bt_ver_from_ini() == 0xC210u);

    /* (d2) file with no BT_VER -> 0xC210 */
    write_file(ini_d, "[Version]\\nAP_VER=8.8.9.1\\n[VIP]\\nPLAT=PQ\\n");
    g_test_pss_ini = NULL;
    g_test_opt_ini = ini_d;
    assert(read_bt_ver_from_ini() == 0xC210u);

    return 0;
}}
"""
            c_path.write_text(harness)
            cmd = [compiler]
            if pathlib.Path(compiler).name == "zig":
                cmd.append("cc")
            cmd += ["-Wall", "-Wextra", "-Werror", str(c_path), "-o", str(bin_path)]
            subprocess.run(cmd, check=True, capture_output=True, text=True)
            subprocess.run([str(bin_path)], check=True, capture_output=True, text=True)

    def test_default_coding_config_recognizes_5814_rcd780_mqb_and_preserves_pq(self):
        for fw_id in ("5814_demo", "rcd780_sysupdate_emu", "std_plus_MQB_ROW"):
            cfg = rc.default_coding_config(fw_id)
            self.assertEqual(cfg["platform"], "MQB", f"Expected MQB for {fw_id}")

        vw_cfg = rc.default_coding_config("5624_vw")
        self.assertEqual(vw_cfg["platform"], "PQ")
        self.assertEqual(vw_cfg["brand"], "VW")

        skoda_cfg = rc.default_coding_config("5606_skoda")
        self.assertEqual(skoda_cfg["platform"], "PQ")
        self.assertEqual(skoda_cfg["brand"], "SKODA")

    def _make_synthetic_fw_tar(self, checkout: pathlib.Path) -> pathlib.Path:
        fw_tree = checkout / "fw_tree"
        (fw_tree / "opt").mkdir(parents=True)
        (fw_tree / "etc").mkdir(parents=True)
        (fw_tree / "lib/firmware").mkdir(parents=True)
        (fw_tree / "usr/lib").mkdir(parents=True)
        (fw_tree / "kernelImage").write_bytes(b"\x00" * 0x24 + b"\x18\x28\x6f\x01" + b"SYNTH_ZIMAGE")
        (fw_tree / "vipImage.bin").write_bytes(b"SYNTH_VIP")
        (fw_tree / "opt/launch.sh").write_text("#!/bin/sh\necho launch\n")
        (fw_tree / "etc/pointercal").write_text("1 2 3 4 5 6 7\n")
        (fw_tree / "lib/firmware/maxtouch.cfg").write_bytes(b"FACTORY_MAXTOUCH")
        (fw_tree / "usr/lib/libfreetype.so.6").write_bytes(b"FW_FREETYPE_SO6")
        (fw_tree / "usr/lib/libEGL-fb.so").write_bytes(b"FW_VIVANTE_EGL")
        (fw_tree / "usr/lib/libEGL.so.1").symlink_to("libEGL-fb.so")

        fw_tar = checkout / "original-fw/synth_base_test.tar"
        fw_tar.parent.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fw_tar, "w") as tf:
            for item in sorted(fw_tree.iterdir()):
                tf.add(item, arcname=item.name)
        return fw_tar

    def _make_synthetic_base_rootfs(
        self,
        checkout: pathlib.Path,
        name: str = "base_rootfs",
        qtcore_bytes: bytes = b"GENUINE_QTCORE_474",
    ) -> pathlib.Path:
        base = checkout / name
        (base / "usr/local/qte4.7.4/lib").mkdir(parents=True)
        (base / "usr/lib").mkdir(parents=True)
        (base / "lib/firmware").mkdir(parents=True)
        (base / "opt/lib").mkdir(parents=True)
        (base / "sbin").mkdir(parents=True)
        (base / "etc").mkdir(parents=True)

        (base / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4").write_bytes(qtcore_bytes)
        (base / "usr/lib/libfreetype.so.6").write_bytes(b"BASE_FREETYPE_SO6_NO_OVERWRITE")
        (base / "usr/lib/libfreetype.so.6.6.2").write_bytes(b"BASE_FREETYPE_662")
        (base / "lib/libts-1.0.so.0.0.0").write_bytes(b"BASE_LIBTS_000")
        (base / "lib/libts-1.0.so.0").symlink_to("libts-1.0.so.0.0.0")
        (base / "usr/lib/libEGL.so.1").write_bytes(b"BASE_EGL_NO_REPLACE")
        (base / "usr/lib/libGLESv2.so.2").write_bytes(b"BASE_GLES_NO_REPLACE")
        (base / "opt/lib/libhal_gpio_shim.so").write_bytes(b"BASE_HAL_NO_REPLACE")
        (base / "sbin/init").write_bytes(b"BASE_INIT_NO_REPLACE")
        (base / "etc/pointercal").write_text("9 9 9 9 9 9 9\n")
        (base / "lib/firmware/maxtouch.cfg").write_bytes(b"BASE_MAXTOUCH_NO_OVERWRITE")
        return base

    def test_build_rootfs_base_rootfs_fails_fast_when_qtcore_missing(self):
        with tempfile.TemporaryDirectory() as td:
            res = subprocess.run(
                [str(ROOT / "tools/build_rootfs.sh"), "--base-rootfs", td],
                capture_output=True, text=True,
            )
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("libQtCore.so.4.7.4", res.stderr)

            res_eq = subprocess.run(
                [str(ROOT / "tools/build_rootfs.sh"), f"--base-rootfs={td}"],
                capture_output=True, text=True,
            )
            self.assertNotEqual(res_eq.returncode, 0)
            self.assertIn("libQtCore.so.4.7.4", res_eq.stderr)

            res_missing = subprocess.run(
                [str(ROOT / "tools/build_rootfs.sh"), "--base-rootfs"],
                capture_output=True, text=True,
            )
            self.assertNotEqual(res_missing.returncode, 0)
            self.assertIn("--base-rootfs", res_missing.stderr)

    def test_run_rcd330_accepts_base_rootfs_flag(self):
        run_sh = (ROOT / "tools/run_rcd330.sh").read_text()
        self.assertIn("--base-rootfs", run_sh)

        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)
            base = self._make_synthetic_base_rootfs(checkout)
            empty_dir = checkout / "empty_base"
            empty_dir.mkdir()

            # Missing libQtCore.so.4.7.4 fails fast in run_rcd330.sh too
            bad = subprocess.run(
                [str(checkout / "tools/run_rcd330.sh"), "--dry-run", "--fw", str(fw_tar), "--base-rootfs", str(empty_dir)],
                capture_output=True, text=True,
            )
            self.assertNotEqual(bad.returncode, 0)
            self.assertIn("libQtCore.so.4.7.4", bad.stderr)

            # Valid --base-rootfs appends _base to FW_ID and paths in --dry-run
            ok = subprocess.run(
                [str(checkout / "tools/run_rcd330.sh"), "--dry-run", "--fw", str(fw_tar), f"--base-rootfs={base}"],
                capture_output=True, text=True, check=True,
            )
            self.assertIn("FW_ID=synth_base_test_base\n", ok.stdout)
            self.assertIn("build/cache/synth_base_test_base/zImage\n", ok.stdout)
            self.assertIn("build/cache/synth_base_test_base/rootfs.cpio.gz\n", ok.stdout)

    def test_build_rootfs_base_rootfs_stages_libs_symlinks_and_isolates_cache(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)
            base = self._make_synthetic_base_rootfs(checkout)

            # 1. Stage without --base-rootfs first (non-base cache)
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(fw_tar)],
                capture_output=True, text=True, check=True,
            )
            non_base_cpio = checkout / "build/cache/synth_base_test/rootfs.cpio.gz"
            self.assertTrue(non_base_cpio.is_file())
            non_base_bytes = non_base_cpio.read_bytes()

            # 2. Stage with --base-rootfs (isolated _base cache)
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(fw_tar), "--base-rootfs", str(base)],
                capture_output=True, text=True, check=True,
            )
            base_cpio = checkout / "build/cache/synth_base_test_base/rootfs.cpio.gz"
            self.assertTrue(base_cpio.is_file())
            self.assertEqual(non_base_cpio.read_bytes(), non_base_bytes)

            # 3. Extract _base cpio and verify library layering, symlinks, and shim preservation
            ext = checkout / "extracted_base"
            ext.mkdir()
            subprocess.run(
                f"gzip -dc '{base_cpio}' | (cd '{ext}' && cpio -idmu 2>/dev/null)",
                shell=True, check=True,
            )

            qt474 = ext / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4"
            qt4 = ext / "usr/local/qte4.7.4/lib/libQtCore.so.4"
            qt47 = ext / "usr/local/qte4.7.4/lib/libQtCore.so.4.7"
            usr_qt4 = ext / "usr/lib/libQtCore.so.4"
            self.assertTrue(qt474.is_file() and not qt474.is_symlink())
            self.assertEqual(qt474.read_bytes(), b"GENUINE_QTCORE_474")
            self.assertTrue(qt4.is_symlink())
            self.assertEqual(str(qt4.readlink()), "libQtCore.so.4.7.4")
            self.assertTrue(qt47.is_symlink())
            self.assertEqual(str(qt47.readlink()), "libQtCore.so.4.7.4")
            self.assertTrue(usr_qt4.is_symlink())
            self.assertEqual(str(usr_qt4.readlink()), "/usr/local/qte4.7.4/lib/libQtCore.so.4.7.4")

            # libfreetype* / libts*: firmware copy kept, missing copies + symlinks added from base_rootfs
            self.assertEqual((ext / "usr/lib/libfreetype.so.6").read_bytes(), b"FW_FREETYPE_SO6")
            self.assertEqual((ext / "usr/lib/libfreetype.so.6.6.2").read_bytes(), b"BASE_FREETYPE_662")
            self.assertEqual((ext / "lib/libts-1.0.so.0.0.0").read_bytes(), b"BASE_LIBTS_000")
            self.assertTrue((ext / "lib/libts-1.0.so.0").is_symlink())
            self.assertEqual(str((ext / "lib/libts-1.0.so.0").readlink()), "libts-1.0.so.0.0.0")

            # Guest shims & factory calibration files must remain untouched
            self.assertNotEqual((ext / "usr/lib/libEGL.so.1").read_bytes(), b"BASE_EGL_NO_REPLACE")
            self.assertNotEqual((ext / "usr/lib/libGLESv2.so.2").read_bytes(), b"BASE_GLES_NO_REPLACE")
            self.assertNotEqual((ext / "opt/lib/libhal_gpio_shim.so").read_bytes(), b"BASE_HAL_NO_REPLACE")
            self.assertNotEqual((ext / "sbin/init").read_bytes(), b"BASE_INIT_NO_REPLACE")
            self.assertEqual((ext / "etc/pointercal").read_text(), "1 2 3 4 5 6 7\n")
            self.assertEqual((ext / "lib/firmware/maxtouch.cfg").read_bytes(), b"FACTORY_MAXTOUCH")

            # 4. Variant fast-path with --base-rootfs= keeps _base isolation
            subprocess.run(
                [
                    str(checkout / "tools/build_rootfs.sh"),
                    "--fw", str(fw_tar),
                    f"--base-rootfs={base}",
                    "--profile-env", "TEST_BASE=1",
                ],
                capture_output=True, text=True, check=True,
            )
            variant_cpio = checkout / "build/cache/synth_base_test_base/rootfs_hmi.cpio.gz"
            self.assertTrue(variant_cpio.is_file())
            self.assertFalse((checkout / "build/cache/synth_base_test/rootfs_hmi.cpio.gz").exists())

    def _install_qemu_stubs(
        self,
        checkout: pathlib.Path,
        argv_log: pathlib.Path | None = None,
    ) -> None:
        qemu_build = checkout / "qemu/build"
        qemu_build.mkdir(parents=True, exist_ok=True)

        log_stmt = (
            f"pathlib.Path({str(argv_log)!r}).write_text('\\n'.join(sys.argv[1:]))\n"
            if argv_log is not None
            else ""
        )
        stub_arm = qemu_build / "qemu-system-arm"
        stub_arm.write_text(f"""#!{sys.executable}
import os, pathlib, socket, sys, time
if "--version" in sys.argv:
    print("QEMU emulator stub 1.0")
    sys.exit(0)
{log_stmt}sock_path = None
for arg in sys.argv[1:]:
    if arg.startswith("socket,id=vipbr,path="):
        for part in arg.split(","):
            if part.startswith("path="):
                sock_path = part.split("=", 1)[1]
s = None
if sock_path:
    if os.path.exists(sock_path):
        os.unlink(sock_path)
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.bind(sock_path)
    s.listen(1)
time.sleep(0.25)
if s:
    s.close()
""")
        stub_arm.chmod(0o755)

        stub_rh850 = qemu_build / "qemu-system-rh850"
        stub_rh850.write_text("""#!/bin/sh
if [ "$1" = "--version" ]; then
    echo "QEMU rh850 stub 1.0"
    exit 0
fi
sleep 0.25
exit 0
""")
        stub_rh850.chmod(0o755)

    def _extract_cpio(self, cpio_gz: pathlib.Path, dest: pathlib.Path) -> pathlib.Path:
        if dest.exists():
            shutil.rmtree(dest)
        dest.mkdir(parents=True)
        raw = gzip.decompress(cpio_gz.read_bytes())
        off = 0
        while off < len(raw):
            while off < len(raw) and raw[off:off + 1] == b"\x00":
                off += 1
            if off >= len(raw):
                break
            stream_start = off
            while off + 110 <= len(raw):
                if raw[off:off + 6] not in (b"070701", b"070702"):
                    raise AssertionError(f"Unexpected cpio header at {off}: {raw[off:off + 16]!r}")
                filesize = int(raw[off + 54:off + 62], 16)
                namesize = int(raw[off + 94:off + 102], 16)
                name_end = off + 110 + namesize
                name = raw[off + 110:name_end].rstrip(b"\x00")
                data_off = (name_end + 3) & ~3
                off = data_off + ((filesize + 3) & ~3)
                if name == b"TRAILER!!!":
                    break
            subprocess.run(
                ["cpio", "-idmu"],
                cwd=dest,
                input=raw[stream_start:off],
                check=True,
                stderr=subprocess.DEVNULL,
            )
        return dest

    def _set_tree_mtime(self, root_dir: pathlib.Path, ts: float) -> None:
        for dirpath, dirnames, filenames in os.walk(root_dir, topdown=False):
            dp = pathlib.Path(dirpath)
            for name in filenames + dirnames:
                os.utime(dp / name, (ts, ts), follow_symlinks=False)
        os.utime(root_dir, (ts, ts), follow_symlinks=False)

    def test_base_rootfs_switch_invalidates_stale_cache_with_older_mtime(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)
            dir_a = self._make_synthetic_base_rootfs(
                checkout, name="base_a", qtcore_bytes=b"QTCORE_A"
            )
            dir_b = self._make_synthetic_base_rootfs(
                checkout, name="base_b", qtcore_bytes=b"QTCORE_B"
            )

            # 1. Stage with --base-rootfs dir_a
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(fw_tar), "--base-rootfs", str(dir_a)],
                capture_output=True, text=True, check=True,
            )
            cache_dir = checkout / "build/cache/synth_base_test_base"
            base_cpio = cache_dir / "rootfs.cpio.gz"
            variant_cpio = cache_dir / "rootfs_hmi.cpio.gz"
            stamp_file = cache_dir / ".base_rootfs"
            self.assertTrue(base_cpio.is_file())
            self.assertTrue(stamp_file.is_file())
            self.assertEqual(stamp_file.read_text().strip(), str(dir_a.resolve()))

            # 2. Age dir_b files to 2018 so dir_b is strictly older than base_cpio
            old_ts = 1514764800.0
            self._set_tree_mtime(dir_b, old_ts)
            qtcore_b = dir_b / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4"
            self.assertLess(qtcore_b.stat().st_mtime, base_cpio.stat().st_mtime)

            # 3. Variant build with --base-rootfs dir_b must bypass variant fast-path and re-stage dir_b
            subprocess.run(
                [
                    str(checkout / "tools/build_rootfs.sh"),
                    "--fw", str(fw_tar),
                    "--base-rootfs", str(dir_b),
                    "--profile-env", "SWITCH_TEST=1",
                ],
                capture_output=True, text=True, check=True,
            )
            self.assertEqual(stamp_file.read_text().strip(), str(dir_b.resolve()))
            ext_b_stock = self._extract_cpio(base_cpio, checkout / "ext_b_stock")
            self.assertEqual((ext_b_stock / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4").read_bytes(), b"QTCORE_B")
            ext_b_var = self._extract_cpio(variant_cpio, checkout / "ext_b_var")
            self.assertEqual((ext_b_var / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4").read_bytes(), b"QTCORE_B")
            self.assertIn("export SWITCH_TEST='1'", (ext_b_var / "etc/profile").read_text())

            # 4. Now age dir_a files to 2018 and switch back via run_rcd330.sh (NEED_STAGE logic)
            self._install_qemu_stubs(checkout)
            self._set_tree_mtime(dir_a, old_ts)
            qtcore_a = dir_a / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4"
            self.assertLess(qtcore_a.stat().st_mtime, base_cpio.stat().st_mtime)

            run_back = subprocess.run(
                [
                    str(checkout / "tools/run_rcd330.sh"),
                    "--headless",
                    "--fw", str(fw_tar),
                    "--base-rootfs", str(dir_a),
                ],
                capture_output=True, text=True, check=True,
            )
            self.assertIn("Staging firmware synth_base_test_base from", run_back.stdout + run_back.stderr)
            self.assertEqual(stamp_file.read_text().strip(), str(dir_a.resolve()))
            ext_a = self._extract_cpio(base_cpio, checkout / "ext_a_restaged")
            self.assertEqual((ext_a / "usr/local/qte4.7.4/lib/libQtCore.so.4.7.4").read_bytes(), b"QTCORE_A")

            # 5. Re-running run_rcd330.sh with same dir_a via symlink skips re-staging
            dir_a_link = checkout / "base_a_link"
            dir_a_link.symlink_to(dir_a, target_is_directory=True)
            run_same = subprocess.run(
                [
                    str(checkout / "tools/run_rcd330.sh"),
                    "--headless",
                    "--fw", str(fw_tar),
                    "--base-rootfs", str(dir_a_link),
                ],
                capture_output=True, text=True, check=True,
            )
            self.assertNotIn("Staging firmware synth_base_test_base from", run_same.stdout + run_same.stderr)
            self.assertEqual(stamp_file.read_text().strip(), str(dir_a.resolve()))

            # 6. Staging without --base-rootfs removes any leftover .base_rootfs stamp in that cache dir
            plain_fw = checkout / "original-fw/synth_plain_base.tar"
            shutil.copy2(fw_tar, plain_fw)
            plain_cache = checkout / "build/cache/synth_plain_base"
            plain_cache.mkdir(parents=True, exist_ok=True)
            (plain_cache / ".base_rootfs").write_text("/stale/path\n")
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(plain_fw)],
                capture_output=True, text=True, check=True,
            )
            self.assertFalse((plain_cache / ".base_rootfs").exists())

    def test_rcd330_wires_usdhc2_and_run_exposes_pss_img(self):
        rcd330_c = (ROOT / "qemu/hw/arm/rcd330.c").read_text()
        self.assertIn("drive_get(IF_SD, 0, 1)", rcd330_c)
        self.assertIn("s->soc.usdhc[1]", rcd330_c)

        init_c = (ROOT / "tools/arm_init/init.c").read_text()
        for tok in ("mmcblk1", "MS_BIND", "MS_SYNCHRONOUS", "sdhci-esdhc-imx.1", "PSS_STORAGE", "rcd330.pss=1", "vfat"):
            self.assertIn(tok, init_c)

        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)
            pss_path = checkout / "nonexistent_pss.img"

            def qemu_tokens(extra_args):
                out = subprocess.check_output(
                    [
                        str(checkout / "tools/run_rcd330.sh"),
                        "--headless",
                        "--dry-run",
                        "--fw", str(fw_tar),
                        *extra_args,
                    ],
                    text=True,
                )
                arm_lines = [ln for ln in out.splitlines() if "-M rcd330" in ln]
                self.assertEqual(len(arm_lines), 1, out)
                return shlex.split(arm_lines[0])

            # 1. --pss-img alone -> usb-bot + scsi-hd lun=0 (vendor=RCD330,product=PSS_STORAGE,scsi_version=2) + rcd330.pss=1
            tokens = qemu_tokens(["--pss-img", str(pss_path)])
            self.assertIn(f"if=none,id=pssimg,file={pss_path},format=raw", tokens)
            self.assertIn("usb-bot,id=usbbot,bus=usb-bus.0", tokens)
            self.assertIn(
                "scsi-hd,bus=usbbot.0,lun=0,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2",
                tokens,
            )
            self.assertIn("rcd330.pss=1", tokens[tokens.index("-append") + 1].split())
            self.assertFalse(pss_path.exists(), "--dry-run must not create --pss-img file")

            # 2. --pss-img= syntax
            tokens_eq = qemu_tokens([f"--pss-img={pss_path}"])
            self.assertIn(f"if=none,id=pssimg,file={pss_path},format=raw", tokens_eq)
            self.assertIn(
                "scsi-hd,bus=usbbot.0,lun=0,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2",
                tokens_eq,
            )

            # 3. --usb without --pss-img remains 100% backwards-compatible (usb-storage, no usb-bot, no rcd330.pss=1)
            tokens_usb_only = qemu_tokens(["--usb", "/tmp/test_usb.img"])
            self.assertIn("if=none,id=usbstick,file=/tmp/test_usb.img,format=raw", tokens_usb_only)
            self.assertIn("usb-storage,drive=usbstick,bus=usb-bus.0", tokens_usb_only)
            self.assertFalse(any("usb-bot" in t for t in tokens_usb_only))
            self.assertNotIn("rcd330.pss=1", tokens_usb_only[tokens_usb_only.index("-append") + 1].split())

            # 4. --sd + --usb + --pss-img coexist cleanly (uSDHC1 index=0, usb-bot LUN 0 usbstick + LUN 1 pssimg)
            tokens_all = qemu_tokens([
                "--sd", "/tmp/test_sd.img",
                "--usb", "/tmp/test_usb.img",
                "--pss-img", "/tmp/test_pss.img",
            ])
            self.assertIn("if=sd,index=0,file=/tmp/test_sd.img,format=raw", tokens_all)
            self.assertIn("if=none,id=usbstick,file=/tmp/test_usb.img,format=raw", tokens_all)
            self.assertIn("if=none,id=pssimg,file=/tmp/test_pss.img,format=raw", tokens_all)
            self.assertIn("usb-bot,id=usbbot,bus=usb-bus.0", tokens_all)
            self.assertIn("scsi-hd,bus=usbbot.0,lun=0,drive=usbstick,scsi_version=2", tokens_all)
            self.assertIn(
                "scsi-hd,bus=usbbot.0,lun=1,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2",
                tokens_all,
            )
            self.assertFalse(any("usb-storage" in t for t in tokens_all))
            self.assertIn("rcd330.pss=1", tokens_all[tokens_all.index("-append") + 1].split())

            missing_arg = subprocess.run(
                [str(checkout / "tools/run_rcd330.sh"), "--pss-img"],
                capture_output=True, text=True,
            )
            self.assertNotEqual(missing_arg.returncode, 0)
            self.assertIn("--pss-img", missing_arg.stderr)

            # 5. Verify qemu-system-arm -M rcd330 realizes uSDHC1 + uSDHC2 + usb-bot multi-LUN scsi-hd simultaneously
            sys.path.insert(0, str(ROOT / "tools/tests"))
            from test_emu_plan1_vip_pss_and_shims import QEMU_BIN, QemuVipHarness

            self.assertTrue(QEMU_BIN.exists(), f"Missing {QEMU_BIN}")
            sd_file = checkout / "sd.img"
            sd2_file = checkout / "sd2.img"
            usb_file = checkout / "usb.img"
            pss_file = checkout / "pss.img"
            sd_file.write_bytes(b"\x00" * (1024 * 1024))
            sd2_file.write_bytes(b"\x00" * (1024 * 1024))
            usb_file.write_bytes(b"\x00" * (1024 * 1024))
            pss_file.write_bytes(b"\x00" * (1024 * 1024))
            with QemuVipHarness(
                extra_args=[
                    "-drive", f"if=sd,index=0,file={sd_file},format=raw",
                    "-drive", f"if=sd,index=1,file={sd2_file},format=raw",
                    "-drive", f"if=none,id=usbstick,file={usb_file},format=raw",
                    "-drive", f"if=none,id=pssimg,file={pss_file},format=raw",
                    "-device", "usb-bot,id=usbbot,bus=usb-bus.0",
                    "-device", "scsi-hd,bus=usbbot.0,lun=0,drive=usbstick,scsi_version=2",
                    "-device", "scsi-hd,bus=usbbot.0,lun=1,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2",
                ]
            ) as qemu:
                blocks = qemu.qmp_cmd("query-block").get("return", [])
                attached_files = [
                    b.get("inserted", {}).get("file")
                    for b in blocks
                    if b.get("inserted")
                ]
                self.assertIn(str(sd_file), attached_files)
                self.assertIn(str(sd2_file), attached_files)
                self.assertIn(str(usb_file), attached_files)
                self.assertIn(str(pss_file), attached_files)

    def test_init_c_compiles_and_discovers_usdhc2_and_scsi_pss_devices(self):
        compiler = shutil.which("cc") or shutil.which("clang") or shutil.which("zig")
        self.assertIsNotNone(compiler, "Need cc, clang, or zig to run host C test")

        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            harness_c = tp / "test_init_sysfs.c"
            harness_bin = tp / "test_init_sysfs"

            harness_c.write_text(r"""
#define INIT_HOST_TEST 1
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "init.c"

static void mkdir_p(const char *path) {
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", path);
    for (char *p = buf + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(buf, 0755);
            *p = '/';
        }
    }
    mkdir(buf, 0755);
}

static void write_text(const char *path, const char *txt) {
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    fwrite(txt, 1, strlen(txt), f);
    fclose(f);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const char *root = argv[1];

    /* 1. parse_sysfs_dev_numbers */
    unsigned int maj = 999, min = 999;
    assert(parse_sysfs_dev_numbers("179:8\n", &maj, &min) == 0 && maj == 179 && min == 8);
    assert(parse_sysfs_dev_numbers("179:0\r\n", &maj, &min) == 0 && maj == 179 && min == 0);
    assert(parse_sysfs_dev_numbers("8:16\n", &maj, &min) == 0 && maj == 8 && min == 16);
    assert(parse_sysfs_dev_numbers("", &maj, &min) != 0);
    assert(parse_sysfs_dev_numbers("abc:1\n", &maj, &min) != 0);
    assert(parse_sysfs_dev_numbers("179\n", &maj, &min) != 0);
    assert(parse_sysfs_dev_numbers("-1:0\n", &maj, &min) != 0);
    assert(parse_sysfs_dev_numbers("179:8:1\n", &maj, &min) != 0);

    char dev_name[64];
    char p[1024];

    /* 2. cmdline_has_flag word-boundary matching */
    snprintf(p, sizeof(p), "%s/cmdline_yes", root);
    write_text(p, "console=ttymxc0,115200 lpj=1000000 rdinit=/sbin/init rcd330.pss=1\n");
    assert(cmdline_has_flag(p, "rcd330.pss=1") == 1);
    snprintf(p, sizeof(p), "%s/cmdline_exact", root);
    write_text(p, "rcd330.pss=1");
    assert(cmdline_has_flag(p, "rcd330.pss=1") == 1);
    snprintf(p, sizeof(p), "%s/cmdline_prefix", root);
    write_text(p, "xrcd330.pss=1 rcd330.pss=10 rcd330.pss=0\n");
    assert(cmdline_has_flag(p, "rcd330.pss=1") == 0);
    snprintf(p, sizeof(p), "%s/cmdline_missing", root);
    assert(cmdline_has_flag(p, "rcd330.pss=1") == 0);

    /* 3. find_pss_scsi_block_dev: empty sysfs -> 0 */
    snprintf(p, sizeof(p), "%s/scsi_empty", root);
    mkdir_p(p);
    assert(find_pss_scsi_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 0);

    /* 4. USB stick only (vendor=QEMU, model=QEMU HARDDISK) -> ignored (0) */
    snprintf(p, sizeof(p), "%s/scsi_usb/block/sda/device", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/scsi_usb/block/sda/device/vendor", root);
    write_text(p, "QEMU    \n");
    snprintf(p, sizeof(p), "%s/scsi_usb/block/sda/device/model", root);
    write_text(p, "QEMU HARDDISK   \n");
    snprintf(p, sizeof(p), "%s/scsi_usb/block/sda/dev", root);
    write_text(p, "8:0\n");
    snprintf(p, sizeof(p), "%s/scsi_usb", root);
    assert(find_pss_scsi_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 0);

    /* 5. PSS alone (LUN 0 -> sda, 8:0) */
    snprintf(p, sizeof(p), "%s/scsi_pss_only/block/sda/device", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/scsi_pss_only/block/sda/device/vendor", root);
    write_text(p, "RCD330  \n");
    snprintf(p, sizeof(p), "%s/scsi_pss_only/block/sda/device/model", root);
    write_text(p, "PSS_STORAGE     \n");
    snprintf(p, sizeof(p), "%s/scsi_pss_only/block/sda/dev", root);
    write_text(p, "8:0\n");
    snprintf(p, sizeof(p), "%s/scsi_pss_only", root);
    memset(dev_name, 0, sizeof(dev_name));
    assert(find_pss_scsi_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 1);
    assert(strcmp(dev_name, "sda") == 0);
    assert(maj == 8 && min == 0);

    /* 6. USB (sda, 8:0) + PSS (sdb, 8:16) -> picks sdb (8:16) */
    snprintf(p, sizeof(p), "%s/scsi_both/block/sda/device", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/scsi_both/block/sda/device/vendor", root);
    write_text(p, "QEMU    \n");
    snprintf(p, sizeof(p), "%s/scsi_both/block/sda/device/model", root);
    write_text(p, "QEMU HARDDISK   \n");
    snprintf(p, sizeof(p), "%s/scsi_both/block/sda/dev", root);
    write_text(p, "8:0\n");
    snprintf(p, sizeof(p), "%s/scsi_both/block/sdb/device", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/scsi_both/block/sdb/device/vendor", root);
    write_text(p, "RCD330  \n");
    snprintf(p, sizeof(p), "%s/scsi_both/block/sdb/device/model", root);
    write_text(p, "PSS_STORAGE     \n");
    snprintf(p, sizeof(p), "%s/scsi_both/block/sdb/dev", root);
    write_text(p, "8:16\n");
    snprintf(p, sizeof(p), "%s/scsi_both", root);
    memset(dev_name, 0, sizeof(dev_name));
    assert(find_pss_scsi_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 1);
    assert(strcmp(dev_name, "sdb") == 0);
    assert(maj == 8 && min == 16);

    /* 7. uSDHC2 secondary fallback checks */
    snprintf(p, sizeof(p), "%s/only_usdhc1/devices/platform/sdhci-esdhc-imx.0/mmc_host/mmc0/mmc0:0001/block/mmcblk0", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/only_usdhc1/devices/platform/sdhci-esdhc-imx.0/mmc_host/mmc0/mmc0:0001/block/mmcblk0/dev", root);
    write_text(p, "179:0\n");
    snprintf(p, sizeof(p), "%s/only_usdhc1", root);
    assert(find_usdhc2_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 0);

    snprintf(p, sizeof(p), "%s/usdhc2_both/devices/platform/sdhci-esdhc-imx.1/mmc_host/mmc1/mmc1:aaaa/block/mmcblk1", root);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/usdhc2_both/devices/platform/sdhci-esdhc-imx.1/mmc_host/mmc1/mmc1:aaaa/block/mmcblk1/dev", root);
    write_text(p, "179:8\n");
    snprintf(p, sizeof(p), "%s/usdhc2_both", root);
    memset(dev_name, 0, sizeof(dev_name));
    assert(find_usdhc2_block_dev(p, dev_name, sizeof(dev_name), &maj, &min) == 1);
    assert(strcmp(dev_name, "mmcblk1") == 0);
    assert(maj == 179 && min == 8);

    return 0;
}
""")
            cmd = [compiler]
            if pathlib.Path(compiler).name == "zig":
                cmd.append("cc")
            cmd += [
                "-Wall", "-Wextra", "-Werror",
                f"-I{ROOT / 'tools/arm_init'}",
                str(harness_c),
                "-o", str(harness_bin),
            ]
            subprocess.run(cmd, check=True, capture_output=True, text=True)
            subprocess.run([str(harness_bin), str(tp)], check=True, capture_output=True, text=True)

            if shutil.which("zig"):
                arm_init = tp / "init_arm"
                subprocess.run(
                    [
                        "zig", "cc", "-target", "arm-linux-musleabi",
                        "-Wall", "-Wextra", "-Werror", "-O2", "-static",
                        str(ROOT / "tools/arm_init/init.c"),
                        "-o", str(arm_init),
                    ],
                    check=True,
                    capture_output=True,
                    text=True,
                )
                self.assertTrue(arm_init.is_file())

    def test_run_rcd330_creates_fat32_pss_img_without_mke2fs_and_preserves_existing(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)
            argv_log = checkout / "qemu_argv.txt"
            self._install_qemu_stubs(checkout, argv_log=argv_log)

            # Strip mke2fs / newfs_msdos from PATH to prove zero external formatter dependency
            clean_bin = checkout / "clean_bin"
            clean_bin.mkdir()
            for pdir in os.environ.get("PATH", "").split(os.pathsep):
                if not pdir or not os.path.isdir(pdir):
                    continue
                for entry in os.scandir(pdir):
                    if entry.name in ("mke2fs", "mkfs.ext2", "newfs_msdos", "mkfs.vfat", "mkdosfs"):
                        continue
                    dst = clean_bin / entry.name
                    if not dst.exists():
                        try:
                            dst.symlink_to(entry.path)
                        except OSError:
                            pass
            env_pure_py = dict(os.environ, PATH=str(clean_bin))

            pss_img = checkout / "nested/persist/pss.img"

            # 1. Auto-creates 33 MiB (67584 * 512 B) FAT32 superfloppy image
            res_create = subprocess.run(
                [
                    str(checkout / "tools/run_rcd330.sh"),
                    "--headless",
                    "--fw", str(fw_tar),
                    "--pss-img", str(pss_img),
                ],
                env=env_pure_py,
                capture_output=True, text=True, check=True,
            )
            self.assertTrue(pss_img.is_file(), res_create.stdout + res_create.stderr)
            raw = pss_img.read_bytes()
            self.assertEqual(len(raw), 67584 * 512)

            sec0 = raw[0:512]
            sec1 = raw[512:1024]
            sec6 = raw[6 * 512 : 7 * 512]
            self.assertEqual(sec0, sec6)
            self.assertEqual(sec0[510:512], b"\x55\xaa")
            self.assertEqual(sec0[0x47:0x52], b"RCD330_PSS ")
            self.assertEqual(sec0[0x52:0x5A], b"FAT32   ")
            bps, spc, rsvd, nfats = struct.unpack_from("<HBHB", sec0, 0x0B)
            tot_sec32, fat_sz32 = struct.unpack_from("<II", sec0, 0x20)
            root_clus, fsinfo_sec, bk_sec = struct.unpack_from("<IHH", sec0, 0x2C)
            self.assertEqual((bps, spc, rsvd, nfats), (512, 1, 32, 2))
            self.assertEqual((tot_sec32, fat_sz32), (67584, 528))
            self.assertEqual((root_clus, fsinfo_sec, bk_sec), (2, 1, 6))

            # FSInfo checks
            self.assertEqual(sec1[0:4], b"RRaA")
            self.assertEqual(sec1[0x1E4:0x1E8], b"rrAa")
            self.assertEqual(sec1[0x1FC:0x200], b"\x00\x00\x55\xaa")

            # FAT1 == FAT2 initial cluster entries
            fat1_off = 32 * 512
            fat2_off = (32 + 528) * 512
            self.assertEqual(raw[fat1_off : fat1_off + 12], raw[fat2_off : fat2_off + 12])
            e0, e1, e2 = struct.unpack_from("<3I", raw, fat1_off)
            self.assertEqual((e0, e1, e2), (0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF))

            # Verify macOS fsck_msdos accepts the image cleanly when present
            if pathlib.Path("/sbin/fsck_msdos").exists():
                fsck = subprocess.run(
                    ["/sbin/fsck_msdos", "-n", str(pss_img)],
                    capture_output=True, text=True,
                )
                self.assertEqual(fsck.returncode, 0, fsck.stdout + fsck.stderr)

            argv_lines = argv_log.read_text().splitlines()
            self.assertIn(f"if=none,id=pssimg,file={pss_img},format=raw", argv_lines)
            self.assertIn("usb-bot,id=usbbot,bus=usb-bus.0", argv_lines)
            self.assertIn(
                "scsi-hd,bus=usbbot.0,lun=0,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2",
                argv_lines,
            )
            self.assertIn("rcd330.pss=1", argv_lines[argv_lines.index("-append") + 1].split())

            # 2. Never overwrites existing --pss-img
            sentinel = b"DO_NOT_OVERWRITE_PSS_IMAGE" + b"\x5a" * (4096 - 26)
            pss_img.write_bytes(sentinel)
            subprocess.run(
                [
                    str(checkout / "tools/run_rcd330.sh"),
                    "--headless",
                    "--fw", str(fw_tar),
                    "--pss-img", str(pss_img),
                ],
                env=env_pure_py,
                capture_output=True, text=True, check=True,
            )
            self.assertEqual(pss_img.read_bytes(), sentinel)

    def test_build_rootfs_injects_msc_pss_storage_guard(self):
        with tempfile.TemporaryDirectory() as tmp:
            checkout = pathlib.Path(tmp).resolve()
            (checkout / "tools").symlink_to(ROOT / "tools", target_is_directory=True)
            fw_tar = self._make_synthetic_fw_tar(checkout)

            # Build a tar that includes /usr/bin/msc
            msc_tree = checkout / "msc_tree"
            with tarfile.open(fw_tar, "r") as tf:
                tf.extractall(msc_tree)
            msc_file = msc_tree / "usr/bin/msc"
            msc_file.parent.mkdir(parents=True, exist_ok=True)
            msc_file.write_text("#!/bin/sh\nexec /usr/bin/race_daemon \"$@\"\n")
            msc_file.chmod(0o755)
            fw_tar_msc = checkout / "original-fw/synth_msc_test.tar"
            with tarfile.open(fw_tar_msc, "w") as tf:
                for item in sorted(msc_tree.iterdir()):
                    tf.add(item, arcname=item.name)

            out_cpio = checkout / "out.cpio.gz"
            subprocess.run(
                [str(checkout / "tools/build_rootfs.sh"), "--fw", str(fw_tar_msc), "--out-cpio", str(out_cpio)],
                capture_output=True, text=True, check=True,
            )
            ext = checkout / "extracted_msc"
            ext.mkdir()
            subprocess.run(
                f"gzip -dc '{out_cpio}' | (cd '{ext}' && cpio -idmu 2>/dev/null)",
                shell=True, check=True,
            )
            staged_msc = ext / "usr/bin/msc"
            self.assertTrue(staged_msc.is_file())
            self.assertEqual(staged_msc.stat().st_mode & 0o777, 0o755)
            txt = staged_msc.read_text()
            self.assertTrue(txt.startswith("#!/bin/sh\n"))
            self.assertIn("PSS_STORAGE", txt)
            self.assertIn("exec /usr/bin/race_daemon", txt)
            self.assertLess(txt.index("PSS_STORAGE"), txt.index("race_daemon"))
            self.assertEqual(txt.count("PSS_STORAGE"), 1)

    def test_hal_shim_emulates_virtual_mtd5_with_memerase_and_badblock(self):
        shim_c = (ROOT / "tools/arm_hal_shim/hal_gpio_shim.c").read_text()
        self.assertIn("/dev/mtd5", shim_c)
        self.assertIn("/pss2/mtd5.bin", shim_c)
        self.assertIn("0x40084d0b", shim_c)  # MEMGETBADBLOCK
        self.assertIn("0x40084d02", shim_c)  # MEMERASE
        self.assertIn("0x00c00000", shim_c.lower())
        self.assertIn("g_mtd5_fds", shim_c)
        self.assertIn("/dev/mtd0", shim_c)
        self.assertIn("/pss2/mtd0.bin", shim_c)

    def test_hal_shim_virtual_mtd5_and_mtd0_behavioral(self):
        compiler = shutil.which("cc") or shutil.which("clang") or shutil.which("zig")
        self.assertIsNotNone(compiler, "Need cc, clang, or zig to run host C test")

        harness = r"""
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char g_test_root[512];
static char g_mtd0_fallthrough_path[512];
static int g_mtd0_fallthrough_count = 0;
static int g_dev_mem_open_count = 0;
static int g_dev_mem_last_fd = -1;
static int g_dev_mem_closed_count = 0;

static const char *remap_pss2(const char *path, char *buf, size_t sz) {
    if (path && (strcmp(path, "/pss2") == 0 || strncmp(path, "/pss2/", 6) == 0)) {
        snprintf(buf, sz, "%s%s", g_test_root, path);
        return buf;
    }
    return path;
}

static int mock_real_open(const char *pathname, int flags, ...) {
    char buf[1024];
    const char *p = remap_pss2(pathname, buf, sizeof(buf));
    if (pathname && strcmp(pathname, "/dev/mem") == 0) {
        int pfd[2];
        if (pipe(pfd) != 0) {
            return -1;
        }
        close(pfd[1]);
        __atomic_fetch_add(&g_dev_mem_open_count, 1, __ATOMIC_RELAXED);
        __atomic_store_n(&g_dev_mem_last_fd, pfd[0], __ATOMIC_RELEASE);
        return pfd[0];
    }
    if (pathname && strcmp(pathname, "/dev/mtd0") == 0) {
        g_mtd0_fallthrough_count++;
        if (g_mtd0_fallthrough_path[0] != '\0') {
            p = g_mtd0_fallthrough_path;
        } else {
            errno = ENOENT;
            return -1;
        }
    }
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        int mode = va_arg(ap, int);
        va_end(ap);
        return open(p, flags, mode);
    }
    return open(p, flags);
}

static int mock_real_open64(const char *pathname, int flags, ...) {
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        int mode = va_arg(ap, int);
        va_end(ap);
        return mock_real_open(pathname, flags, mode);
    }
    return mock_real_open(pathname, flags);
}

static int mock_real_access(const char *pathname, int mode) {
    char buf[1024];
    const char *p = remap_pss2(pathname, buf, sizeof(buf));
    return access(p, mode);
}

static int mock_real_mkdir(const char *pathname, mode_t mode) {
    char buf[1024];
    const char *p = remap_pss2(pathname, buf, sizeof(buf));
    return mkdir(p, mode);
}

static int mock_real_close(int fd) {
    int last_mem_fd = __atomic_load_n(&g_dev_mem_last_fd, __ATOMIC_ACQUIRE);
    if (fd >= 0 && fd == last_mem_fd) {
        __atomic_store_n(&g_dev_mem_last_fd, -1, __ATOMIC_RELEASE);
        __atomic_fetch_add(&g_dev_mem_closed_count, 1, __ATOMIC_RELAXED);
    }
    return close(fd);
}

static int mock_real_ioctl(int fd, unsigned long req, ...) {
    (void)fd;
    (void)req;
    errno = ENOTTY;
    return -1;
}

static void *mock_dlsym(void *handle, const char *symbol) {
    if (strcmp(symbol, "open") == 0) return (void *)mock_real_open;
    if (strcmp(symbol, "open64") == 0) return (void *)mock_real_open64;
    if (strcmp(symbol, "access") == 0) return (void *)mock_real_access;
    if (strcmp(symbol, "close") == 0) return (void *)mock_real_close;
    if (strcmp(symbol, "ioctl") == 0) return (void *)mock_real_ioctl;
    return dlsym(handle, symbol);
}

int shim_open(const char *pathname, int flags, ...);
int shim_open64(const char *pathname, int flags, ...);
int shim_ioctl(int fd, unsigned long req, ...);
int shim_close(int fd);
int shim_access(const char *pathname, int mode);

#define dlsym mock_dlsym
#define mkdir mock_real_mkdir
#define open shim_open
#define open64 shim_open64
#define ioctl shim_ioctl
#define close shim_close
#define access shim_access

#include "hal_gpio_shim.c"

#undef dlsym
#undef mkdir
#undef open
#undef open64
#undef ioctl
#undef close
#undef access

struct test_erase_info_user {
    uint32_t start;
    uint32_t length;
};

static void verify_all_ff(int fd, uint64_t off, size_t len) {
    uint8_t buf[4096];
    size_t done = 0;
    while (done < len) {
        size_t chunk = (len - done > sizeof(buf)) ? sizeof(buf) : (len - done);
        ssize_t r = pread(fd, buf, chunk, (off_t)(off + done));
        assert(r == (ssize_t)chunk);
        for (size_t i = 0; i < chunk; i++) {
            assert(buf[i] == 0xFF);
        }
        done += chunk;
    }
}

int main(int argc, char **argv) {
    assert(argc == 2);
    snprintf(g_test_root, sizeof(g_test_root), "%s", argv[1]);

    char mtd5_real[1024];
    snprintf(mtd5_real, sizeof(mtd5_real), "%s/pss2/mtd5.bin", g_test_root);

    /* 1. Initial open("/dev/mtd5", O_RDWR) creates /pss2/mtd5.bin at 12 MiB (0xC00000) filled with 0xFF, offset 0 */
    int fd1 = shim_open("/dev/mtd5", O_RDWR);
    assert(fd1 >= 0);
    assert(lseek(fd1, 0, SEEK_CUR) == 0);
    assert((fcntl(fd1, F_GETFD) & FD_CLOEXEC) == 0);
    struct stat st;
    assert(fstat(fd1, &st) == 0);
    assert(st.st_size == 0x00C00000);
    verify_all_ff(fd1, 0, 0x00C00000u);

    /* O_CLOEXEC propagation on /dev/mtd5 via open and open64 */
    int fd_clo = shim_open("/dev/mtd5", O_RDWR | O_CLOEXEC);
    assert(fd_clo >= 0);
    assert((fcntl(fd_clo, F_GETFD) & FD_CLOEXEC) == FD_CLOEXEC);
    assert(shim_close(fd_clo) == 0);
    int fd_clo64 = shim_open64("/dev/mtd5", O_RDWR | O_CLOEXEC);
    assert(fd_clo64 >= 0);
    assert((fcntl(fd_clo64, F_GETFD) & FD_CLOEXEC) == FD_CLOEXEC);
    assert(shim_close(fd_clo64) == 0);

    /* 2. Nested concurrent open (0x1fb9a0 -> 0x1fb5a8 pattern) leaves fd1 active */
    uint8_t page_before[2048];
    uint8_t page_target[2048];
    uint8_t page_end_blk[2048];
    uint8_t page_after[2048];
    uint8_t read_buf[2048];
    memset(page_before, 0x11, sizeof(page_before));
    memset(page_target, 0x22, sizeof(page_target));
    memset(page_end_blk, 0x33, sizeof(page_end_blk));
    memset(page_after, 0x44, sizeof(page_after));

    assert(pwrite(fd1, page_before, sizeof(page_before), 0x2FF800) == sizeof(page_before));
    assert(pwrite(fd1, page_target, sizeof(page_target), 0x300000) == sizeof(page_target));
    assert(pwrite(fd1, page_end_blk, sizeof(page_end_blk), 0x31F800) == sizeof(page_end_blk));
    assert(pwrite(fd1, page_after, sizeof(page_after), 0x320000) == sizeof(page_after));

    int fd2 = shim_open64("/dev/mtd5", O_RDWR);
    assert(fd2 >= 0);
    assert(fd2 != fd1);
    int64_t bad_off = 0x300000;
    assert(shim_ioctl(fd2, 0x40084d0bUL, &bad_off) == 0);
    assert(shim_close(fd2) == 0);

    /* fd1 still works for pread, MEMGETBADBLOCK, and MEMERASE */
    assert(pread(fd1, read_buf, sizeof(read_buf), 0x300000) == sizeof(read_buf));
    assert(memcmp(read_buf, page_target, sizeof(read_buf)) == 0);

    /* 3. MEMGETBADBLOCK (0x40084d0b): valid offsets, out-of-range EINVAL, NULL EFAULT */
    bad_off = 0x0;
    assert(shim_ioctl(fd1, 0x40084d0bUL, &bad_off) == 0);
    bad_off = 0x300000;
    assert(shim_ioctl(fd1, 0x40084d0bUL, &bad_off) == 0);
    bad_off = 0xBE0000;
    assert(shim_ioctl(fd1, 0x40084d0bUL, &bad_off) == 0);
    bad_off = 0xBFFFFF;
    assert(shim_ioctl(fd1, 0x40084d0bUL, &bad_off) == 0);

    int64_t bad_oob[] = {-1, -0x20000, 0xC00000, 0xD00000};
    for (size_t i = 0; i < sizeof(bad_oob) / sizeof(bad_oob[0]); i++) {
        errno = 0;
        assert(shim_ioctl(fd1, 0x40084d0bUL, &bad_oob[i]) == -1);
        assert(errno == EINVAL);
    }
    errno = 0;
    assert(shim_ioctl(fd1, 0x40084d0bUL, NULL) == -1);
    assert(errno == EFAULT);

    /* 4. MEMERASE (0x40084d02): erases [0x300000, 0x320000) back to 0xFF, leaves adjacent untouched and preserves fd offset */
    assert(lseek(fd1, 0x1234, SEEK_SET) == 0x1234);
    struct test_erase_info_user ei = {0x300000u, 0x20000u};
    assert(shim_ioctl(fd1, 0x40084d02UL, &ei) == 0);
    assert(lseek(fd1, 0, SEEK_CUR) == 0x1234);
    verify_all_ff(fd1, 0x300000u, 0x20000u);

    assert(pread(fd1, read_buf, sizeof(read_buf), 0x2FF800) == sizeof(read_buf));
    assert(memcmp(read_buf, page_before, sizeof(read_buf)) == 0);
    assert(pread(fd1, read_buf, sizeof(read_buf), 0x320000) == sizeof(read_buf));
    assert(memcmp(read_buf, page_after, sizeof(read_buf)) == 0);

    /* Unaligned partial erase across >4KB boundary */
    uint8_t aa_buf[5000];
    memset(aa_buf, 0xAA, sizeof(aa_buf));
    assert(pwrite(fd1, aa_buf, sizeof(aa_buf), 0x100000) == (ssize_t)sizeof(aa_buf));
    ei.start = 0x100010u;
    ei.length = 4900u;
    assert(shim_ioctl(fd1, 0x40084d02UL, &ei) == 0);
    uint8_t verify_aa[5000];
    assert(pread(fd1, verify_aa, sizeof(verify_aa), 0x100000) == (ssize_t)sizeof(verify_aa));
    for (size_t i = 0; i < 16; i++) assert(verify_aa[i] == 0xAA);
    for (size_t i = 16; i < 16 + 4900; i++) assert(verify_aa[i] == 0xFF);
    for (size_t i = 16 + 4900; i < sizeof(verify_aa); i++) assert(verify_aa[i] == 0xAA);

    /* MEMERASE NULL -> EFAULT and out-of-bounds / uint32 overflow -> EINVAL */
    errno = 0;
    assert(shim_ioctl(fd1, 0x40084d02UL, NULL) == -1);
    assert(errno == EFAULT);

    struct test_erase_info_user bad_erases[] = {
        {0xC00000u, 0x20000u},
        {0xBE0000u, 0x40000u},
        {0xFF000000u, 0x2000000u},
        {0x100000u, 0xFFFFFF00u},
    };
    for (size_t i = 0; i < sizeof(bad_erases) / sizeof(bad_erases[0]); i++) {
        errno = 0;
        assert(shim_ioctl(fd1, 0x40084d02UL, &bad_erases[i]) == -1);
        assert(errno == EINVAL);
    }

    /* Closing fd1 untracks it cleanly so a reused fd number doesn't trigger mtd5 ioctl */
    assert(shim_close(fd1) == 0);
    char reg_path[1024];
    snprintf(reg_path, sizeof(reg_path), "%s/regular.bin", g_test_root);
    int reg_fd = shim_open(reg_path, O_RDWR | O_CREAT, 0644);
    assert(reg_fd >= 0);
    errno = 0;
    bad_off = 0;
    assert(shim_ioctl(reg_fd, 0x40084d0bUL, &bad_off) == -1);
    assert(errno == ENOTTY);
    assert(shim_close(reg_fd) == 0);

    /* 5. Concurrent fd table capacity (16 slots, 17th fails with EMFILE) */
    int fds[16];
    for (int i = 0; i < 16; i++) {
        fds[i] = (i % 2 == 0) ? shim_open("/dev/mtd5", O_RDWR) : shim_open64("/dev/mtd5", O_RDWR);
        assert(fds[i] >= 0);
    }
    errno = 0;
    assert(shim_open("/dev/mtd5", O_RDWR) == -1);
    assert(errno == EMFILE);
    errno = 0;
    assert(shim_open64("/dev/mtd5", O_RDWR) == -1);
    assert(errno == EMFILE);

    assert(shim_close(fds[7]) == 0);
    fds[7] = shim_open("/dev/mtd5", O_RDWR);
    assert(fds[7] >= 0);
    bad_off = 0;
    assert(shim_ioctl(fds[0], 0x40084d0bUL, &bad_off) == 0);
    assert(shim_ioctl(fds[7], 0x40084d0bUL, &bad_off) == 0);
    assert(shim_ioctl(fds[15], 0x40084d0bUL, &bad_off) == 0);
    for (int i = 0; i < 16; i++) {
        assert(shim_close(fds[i]) == 0);
    }

    /* 6. Partial pre-existing mtd5.bin preserves existing prefix and extends remainder with 0xFF */
    assert(unlink(mtd5_real) == 0);
    int seed_fd = open(mtd5_real, O_RDWR | O_CREAT | O_TRUNC, 0666);
    assert(seed_fd >= 0);
    uint8_t prefix[1024];
    memset(prefix, 0x5A, sizeof(prefix));
    assert(write(seed_fd, prefix, sizeof(prefix)) == (ssize_t)sizeof(prefix));
    assert(close(seed_fd) == 0);

    fd1 = shim_open("/dev/mtd5", O_RDWR);
    assert(fd1 >= 0);
    assert(lseek(fd1, 0, SEEK_CUR) == 0);
    assert(fstat(fd1, &st) == 0 && st.st_size == 0x00C00000);
    uint8_t got_prefix[1024];
    assert(pread(fd1, got_prefix, sizeof(got_prefix), 0) == (ssize_t)sizeof(got_prefix));
    assert(memcmp(got_prefix, prefix, sizeof(got_prefix)) == 0);
    verify_all_ff(fd1, 1024u, 0x00C00000u - 1024u);
    assert(shim_close(fd1) == 0);

    /* Re-opening full-sized mtd5.bin preserves existing data */
    fd1 = shim_open("/dev/mtd5", O_RDWR);
    assert(fd1 >= 0);
    assert(pread(fd1, got_prefix, sizeof(got_prefix), 0) == (ssize_t)sizeof(got_prefix));
    assert(memcmp(got_prefix, prefix, sizeof(got_prefix)) == 0);
    assert(shim_close(fd1) == 0);

    /* 7. /dev/mtd0 optional read-only backing */
    g_mtd0_fallthrough_count = 0;
    g_mtd0_fallthrough_path[0] = '\0';
    errno = 0;
    assert(shim_open("/dev/mtd0", O_RDONLY) == -1);
    assert(errno == ENOENT);
    assert(g_mtd0_fallthrough_count == 1);

    errno = 0;
    assert(shim_open64("/dev/mtd0", O_RDWR) == -1);
    assert(errno == ENOENT);
    assert(g_mtd0_fallthrough_count == 2);

    snprintf(g_mtd0_fallthrough_path, sizeof(g_mtd0_fallthrough_path), "%s/fallthrough_mtd0.bin", g_test_root);
    int ft_fd = open(g_mtd0_fallthrough_path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    assert(ft_fd >= 0);
    assert(write(ft_fd, "FALLBACK_MTD0", 13) == 13);
    assert(close(ft_fd) == 0);
    int mtd0_fd = shim_open("/dev/mtd0", O_RDONLY);
    assert(mtd0_fd >= 0);
    assert(g_mtd0_fallthrough_count == 3);
    char mtd0_buf[32] = {0};
    assert(read(mtd0_fd, mtd0_buf, 13) == 13);
    assert(memcmp(mtd0_buf, "FALLBACK_MTD0", 13) == 0);
    assert(shim_close(mtd0_fd) == 0);

    /* Now create /pss2/mtd0.bin */
    char mtd0_real[1024];
    snprintf(mtd0_real, sizeof(mtd0_real), "%s/pss2/mtd0.bin", g_test_root);
    int m0_seed = open(mtd0_real, O_RDWR | O_CREAT | O_TRUNC, 0644);
    assert(m0_seed >= 0);
    assert(write(m0_seed, "HAB_RSA_PUBKEY_DATA", 19) == 19);
    assert(close(m0_seed) == 0);

    int ft_before = g_mtd0_fallthrough_count;
    mtd0_fd = shim_open("/dev/mtd0", O_RDONLY);
    assert(mtd0_fd >= 0);
    assert((fcntl(mtd0_fd, F_GETFD) & FD_CLOEXEC) == 0);
    memset(mtd0_buf, 0, sizeof(mtd0_buf));
    assert(read(mtd0_fd, mtd0_buf, 19) == 19);
    assert(memcmp(mtd0_buf, "HAB_RSA_PUBKEY_DATA", 19) == 0);
    assert(shim_close(mtd0_fd) == 0);

    mtd0_fd = shim_open64("/dev/mtd0", O_RDONLY | O_CLOEXEC);
    assert(mtd0_fd >= 0);
    assert((fcntl(mtd0_fd, F_GETFD) & FD_CLOEXEC) == FD_CLOEXEC);
    memset(mtd0_buf, 0, sizeof(mtd0_buf));
    assert(read(mtd0_fd, mtd0_buf, 19) == 19);
    assert(memcmp(mtd0_buf, "HAB_RSA_PUBKEY_DATA", 19) == 0);
    assert(shim_close(mtd0_fd) == 0);

    /* opt/sysupdate (0x1bbfc) opens /dev/mtd0 with O_RDWR (2) and only calls lseek/read/close */
    mtd0_fd = shim_open("/dev/mtd0", O_RDWR);
    assert(mtd0_fd >= 0);
    assert((fcntl(mtd0_fd, F_GETFD) & FD_CLOEXEC) == 0);
    assert(lseek(mtd0_fd, 4, SEEK_SET) == 4);
    memset(mtd0_buf, 0, sizeof(mtd0_buf));
    assert(read(mtd0_fd, mtd0_buf, 10) == 10);
    assert(memcmp(mtd0_buf, "RSA_PUBKEY", 10) == 0);
    errno = 0;
    assert(write(mtd0_fd, "X", 1) == -1);
    assert(errno == EBADF);
    assert(shim_close(mtd0_fd) == 0);

    mtd0_fd = shim_open64("/dev/mtd0", O_RDWR | O_CLOEXEC);
    assert(mtd0_fd >= 0);
    assert((fcntl(mtd0_fd, F_GETFD) & FD_CLOEXEC) == FD_CLOEXEC);
    assert(lseek(mtd0_fd, 4, SEEK_SET) == 4);
    memset(mtd0_buf, 0, sizeof(mtd0_buf));
    assert(read(mtd0_fd, mtd0_buf, 10) == 10);
    assert(memcmp(mtd0_buf, "RSA_PUBKEY", 10) == 0);
    errno = 0;
    assert(write(mtd0_fd, "X", 1) == -1);
    assert(errno == EBADF);
    assert(shim_close(mtd0_fd) == 0);
    assert(g_mtd0_fallthrough_count == ft_before);

    /* Write-only or mutating flags must still be rejected with EROFS */
    errno = 0;
    assert(shim_open("/dev/mtd0", O_WRONLY) == -1);
    assert(errno == EROFS);
    errno = 0;
    assert(shim_open("/dev/mtd0", O_RDWR | O_TRUNC) == -1);
    assert(errno == EROFS);
    errno = 0;
    assert(shim_open("/dev/mtd0", O_RDWR | O_APPEND) == -1);
    assert(errno == EROFS);
    errno = 0;
    assert(shim_open64("/dev/mtd0", O_WRONLY | O_CREAT, 0666) == -1);
    assert(errno == EROFS);
    errno = 0;
    assert(shim_open64("/dev/mtd0", O_RDWR | O_TRUNC) == -1);
    assert(errno == EROFS);
    errno = 0;
    assert(shim_open64("/dev/mtd0", O_RDWR | O_APPEND) == -1);
    assert(errno == EROFS);

    /* Ensure /pss2/mtd0.bin was not altered */
    m0_seed = open(mtd0_real, O_RDONLY);
    assert(m0_seed >= 0);
    memset(mtd0_buf, 0, sizeof(mtd0_buf));
    assert(read(m0_seed, mtd0_buf, 19) == 19);
    assert(memcmp(mtd0_buf, "HAB_RSA_PUBKEY_DATA", 19) == 0);
    assert(close(m0_seed) == 0);

    /* 8. close() inside get_vip_mmio() (/dev/mem) and open_virtual_event0() (/dev/event0) must not self-deadlock on g_shim_lock */
    alarm(5);
    assert(get_vip_mmio(mock_real_open) == NULL);
    assert(__atomic_load_n(&g_dev_mem_open_count, __ATOMIC_RELAXED) == 1);
    assert(__atomic_load_n(&g_dev_mem_closed_count, __ATOMIC_RELAXED) == 1);

    int ev0_a = shim_open("/dev/event0", O_RDONLY);
    assert(ev0_a >= 0);
    int ev0_b = shim_open("/dev/event0", O_RDONLY);
    assert(ev0_b >= 0);
    assert(shim_close(ev0_a) == 0);
    assert(shim_close(ev0_b) == 0);

    int check_fd = shim_open("/dev/mtd5", O_RDWR);
    assert(check_fd >= 0);
    assert(shim_close(check_fd) == 0);
    alarm(0);

    return 0;
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            src = tp / "test_mtd_shim.c"
            bin_path = tp / "test_mtd_shim"
            src.write_text(harness)
            cmd = [compiler]
            if pathlib.Path(compiler).name == "zig":
                cmd.append("cc")
            cmd += [
                "-O2",
                "-Wall",
                "-Wextra",
                "-Werror",
                f"-I{ROOT / 'tools/arm_hal_shim'}",
                str(src),
                "-o",
                str(bin_path),
                "-ldl",
                "-lpthread",
            ]
            comp = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(
                comp.returncode,
                0,
                f"Compile failed:\nstdout:\n{comp.stdout}\nstderr:\n{comp.stderr}",
            )
            self.assertEqual(comp.stderr.strip(), "", f"Unexpected warnings:\n{comp.stderr}")
            run_res = subprocess.run([str(bin_path), str(tp)], capture_output=True, text=True)
            self.assertEqual(
                run_res.returncode,
                0,
                f"Host C behavioral test failed ({run_res.returncode}):\nstdout:\n{run_res.stdout}\nstderr:\n{run_res.stderr}",
            )



@unittest.skipUnless(
    os.environ.get("RCD330_QEMU_TESTS") == "1",
    "set RCD330_QEMU_TESTS=1 to run the live 5624_vw 2-boot persistent /pss test",
)
class TestEmuPlan4LivePersistence(unittest.TestCase):
    def _run_boot(
        self,
        pss_img: pathlib.Path,
        coding_file: pathlib.Path,
        vip_dflash: pathlib.Path,
        commands,
        *,
        sd_img: pathlib.Path | None = None,
        usb_img: pathlib.Path | None = None,
        wait_dev_regex: str = r"init: persistent /pss1 \+ /pss2 backed by /dev/sd[a-z]+",
        extra_wait_patterns=(),
    ):
        sys.path.insert(0, str(ROOT / "tools"))
        from hmi_qemu import _free_tcp_port

        fw_tar = ROOT / "original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
        if not fw_tar.exists():
            self.skipTest("5624_vw firmware tar not present")

        cmd = [
            str(ROOT / "tools/run_rcd330.sh"),
            "--headless",
            "--fw", str(fw_tar),
            "--coding-file", str(coding_file),
            "--vip-dflash", str(vip_dflash),
            "--pss-img", str(pss_img),
        ]
        if sd_img is not None:
            cmd += ["--sd", str(sd_img)]
        if usb_img is not None:
            cmd += ["--usb", str(usb_img)]

        env = dict(os.environ, QEMU_VIP_PORT=str(_free_tcp_port()))
        proc = subprocess.Popen(
            cmd,
            cwd=ROOT,
            env=env,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
        serial = bytearray()
        serial_lock = threading.Lock()

        def reader():
            for chunk in iter(lambda: proc.stdout.read1(4096), b""):
                with serial_lock:
                    serial.extend(chunk)

        t = threading.Thread(target=reader, daemon=True)
        t.start()

        def serial_text():
            with serial_lock:
                return serial.decode("utf-8", errors="replace")

        def send_serial(s: str):
            data = s.encode("utf-8")
            for off in range(0, len(data), 4):
                proc.stdin.write(data[off : off + 4])
                proc.stdin.flush()
                time.sleep(0.01)

        def wait_for(pattern: str, timeout: float, since: int = 0):
            rx = re.compile(pattern)
            deadline = time.monotonic() + timeout
            while True:
                txt = serial_text()
                m = rx.search(txt, since)
                if m:
                    return m.group(0)
                if proc.poll() is not None:
                    raise AssertionError(
                        f"QEMU exited ({proc.returncode}) waiting for /{pattern}/:\n{txt[-3000:]}"
                    )
                if time.monotonic() > deadline:
                    raise AssertionError(
                        f"Timed out after {timeout}s waiting for /{pattern}/:\n{txt[max(since, len(txt) - 4000):]}"
                    )
                time.sleep(0.25)

        try:
            wait_for(wait_dev_regex, 60)
            wait_for(r"rcS Start!", 30)
            # Wait until /sbin/init finishes rcS/launch.sh and enters interactive /bin/sh
            deadline = time.monotonic() + 90
            sh_mark = len(serial_text())
            while True:
                send_serial("\necho __SH_READY__\n")
                try:
                    wait_for(r"\n__SH_READY__\r?\n", 2.0, since=sh_mark)
                    break
                except AssertionError:
                    if time.monotonic() > deadline:
                        raise
            for pat in extra_wait_patterns:
                wait_for(pat, 60)
            for cmd, expect_pat in commands:
                mark = len(serial_text())
                send_serial(cmd + "\n")
                wait_for(expect_pat, 20, since=mark)
            return serial_text()
        finally:
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGTERM)
                try:
                    proc.wait(timeout=15)
                except subprocess.TimeoutExpired:
                    os.killpg(proc.pid, signal.SIGKILL)
                    proc.wait()
            if proc.stdin:
                proc.stdin.close()
            t.join(timeout=5)
            proc.stdout.close()

    def test_persistent_pss_survives_two_qemu_boots(self):
        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            pss_img = tp / "pss_persist.img"
            coding_file = tp / "coding.json"
            vip_dflash = tp / "vip_dflash.bin"

            # Boot 1: auto-creates 33 MiB FAT32, seeds /pss1 & /pss2, writes sentinel files
            serial1 = self._run_boot(
                pss_img,
                coding_file,
                vip_dflash,
                [
                    (
                        "grep -E ' /pss[12] ' /proc/mounts && echo __MOUNTS_OK__",
                        r"(?m)^__MOUNTS_OK__\r?$",
                    ),
                    (
                        "echo PSS1_PERSIST_OK > /pss1/persist_check.txt && echo __W1__",
                        r"(?m)^__W1__\r?$",
                    ),
                    (
                        "echo PSS2_PERSIST_OK > /pss2/persist_check2.txt && echo __W2__",
                        r"(?m)^__W2__\r?$",
                    ),
                    (
                        "echo '# PERSIST_MARKER_5624' >> /pss1/stdplus.ini && echo __W3__",
                        r"(?m)^__W3__\r?$",
                    ),
                    (
                        "sync && echo __SYNC1__",
                        r"(?m)^__SYNC1__\r?$",
                    ),
                    (
                        "echo \"MEDIA_MNTS=$(mount | grep -c ' /media/')\"",
                        r"(?m)^MEDIA_MNTS=0\r?$",
                    ),
                ],
            )
            self.assertIn("init: seeding persistent /pss1 and /pss2", serial1)
            self.assertIn("init: persistent /pss1 + /pss2 backed by /dev/sd", serial1)
            self.assertTrue(pss_img.is_file())

            # Boot 2: reuses same pss.img without re-seeding, verifies sentinel files & stdplus.ini survived
            serial2 = self._run_boot(
                pss_img,
                coding_file,
                vip_dflash,
                [
                    (
                        "cat /pss1/persist_check.txt && echo __R1__",
                        r"PSS1_PERSIST_OK[\s\S]*\n__R1__\r?\n",
                    ),
                    (
                        "cat /pss2/persist_check2.txt && echo __R2__",
                        r"PSS2_PERSIST_OK[\s\S]*\n__R2__\r?\n",
                    ),
                    (
                        "grep PERSIST_MARKER_5624 /pss1/stdplus.ini && echo __R3__",
                        r"# PERSIST_MARKER_5624[\s\S]*\n__R3__\r?\n",
                    ),
                ],
            )
            self.assertIn("init: persistent /pss1 + /pss2 backed by /dev/sd", serial2)
            self.assertNotIn("init: seeding persistent /pss1", serial2)

    def test_sd_usb_and_pss_img_live_coexistence_and_persistence(self):
        sys.path.insert(0, str(ROOT / "tools/tests"))
        import media_fixture

        with tempfile.TemporaryDirectory() as tmp:
            tp = pathlib.Path(tmp)
            sd_img = tp / "sd_media.img"
            usb_img = tp / "usb_media.img"
            pss_img = tp / "pss_coexist.img"
            coding_file = tp / "coding.json"
            vip_dflash = tp / "vip_dflash.bin"

            media_fixture.make_sd_image(sd_img)
            media_fixture.make_usb_image(usb_img)

            # Boot 1: --sd (mmcblk0) + --usb (lun=0 -> sda) + --pss-img (lun=1 -> sdb) simultaneously
            serial1 = self._run_boot(
                pss_img,
                coding_file,
                vip_dflash,
                [
                    (
                        "cat /sys/block/sda/device/model && echo __M0__",
                        r"QEMU HARDDISK[\s\S]*\n__M0__\r?\n",
                    ),
                    (
                        "cat /sys/block/sdb/device/model && echo __M1__",
                        r"PSS_STORAGE[\s\S]*\n__M1__\r?\n",
                    ),
                    (
                        "ls -l /dev/sda1 /dev/mmcblk0p1 /dev/sdb && echo __D0__",
                        r"/dev/mmcblk0p1[\s\S]*/dev/sda1[\s\S]*/dev/sdb[\s\S]*\n__D0__\r?\n",
                    ),
                    (
                        "echo COEXIST_PSS1_OK > /pss1/coexist_check.txt && echo __W1__",
                        r"(?m)^__W1__\r?$",
                    ),
                    (
                        "echo COEXIST_PSS2_OK > /pss2/coexist_check2.txt && sync && echo __W2__",
                        r"(?m)^__W2__\r?$",
                    ),
                    (
                        "echo \"SDB_RACE=$(grep '^/dev/sdb' /proc/mounts | grep -Ec ' /(tmp/race|race|media)/')\"",
                        r"(?m)^SDB_RACE=0\r?$",
                    ),
                    (
                        "i=0; while [ $i -lt 8 ]; do grep -Eq '^/dev/(mmcblk0p1|sda1) /(tmp/race|race|media)/' /proc/mounts && break; i=$((i+1)); sleep 1; done; echo __MOUNTS_BEGIN__; grep -E '^/dev/(mmcblk0p1|sda1|sdb) ' /proc/mounts; echo __MOUNTS__",
                        r"\n__MOUNTS_BEGIN__\r?\n[\s\S]*?\n__MOUNTS__\r?\n",
                    ),
                ],
                sd_img=sd_img,
                usb_img=usb_img,
                wait_dev_regex=r"init: persistent /pss1 \+ /pss2 backed by /dev/sdb\b",
                extra_wait_patterns=[
                    r"VMediaProxy::MSG_MEDIA_APP_DEVICE_STATE_RET pData\[1\]=6\b",
                ],
            )
            self.assertIn("init: seeding persistent /pss1 and /pss2", serial1)
            self.assertIn("mmcblk0: p1", serial1)
            self.assertIn("sda: sda1", serial1)
            self.assertRegex(serial1, r"sd \d+:\d+:\d+:0: \[sda\] Attached SCSI disk")
            self.assertRegex(serial1, r"sd \d+:\d+:\d+:1: \[sdb\] Attached SCSI disk")

            mounts_match = re.search(
                r"\n__MOUNTS_BEGIN__\r?\n([\s\S]*?)\n__MOUNTS__\r?\n", serial1
            )
            self.assertIsNotNone(mounts_match, "Missing /proc/mounts capture block")
            mounts = re.findall(
                r"(?m)^(/dev/(?:mmcblk0p1|sda1|sdb))\s+(\S+)\s+\S+",
                mounts_match.group(1),
            )
            # Stock 5624_vw devicemanager mounts one active RACE volume at /tmp/race/mount/base/0_0
            # (unmounting 0_0 before switching); pData[1]=6 above already proved USB+SD detection.
            race_mounts = [
                (dev, mnt)
                for dev, mnt in mounts
                if dev in ("/dev/mmcblk0p1", "/dev/sda1")
                and re.match(r"^/(?:tmp/race|race|media)/", mnt)
            ]
            self.assertTrue(race_mounts, f"Expected media mount under /(tmp/race|race|media)/, got: {mounts}")
            sdb_mounts = [mnt for dev, mnt in mounts if dev == "/dev/sdb"]
            self.assertIn("/mnt/rwfs", sdb_mounts)
            self.assertEqual(set(sdb_mounts), {"/mnt/rwfs", "/pss1", "/pss2"})

            # Boot 2: reboot with all 3 devices attached and verify persistence without re-seeding
            serial2 = self._run_boot(
                pss_img,
                coding_file,
                vip_dflash,
                [
                    (
                        "cat /pss1/coexist_check.txt && echo __R1__",
                        r"COEXIST_PSS1_OK[\s\S]*\n__R1__\r?\n",
                    ),
                    (
                        "cat /pss2/coexist_check2.txt && echo __R2__",
                        r"COEXIST_PSS2_OK[\s\S]*\n__R2__\r?\n",
                    ),
                ],
                sd_img=sd_img,
                usb_img=usb_img,
                wait_dev_regex=r"init: persistent /pss1 \+ /pss2 backed by /dev/sdb\b",
            )
            self.assertIn("init: persistent /pss1 + /pss2 backed by /dev/sdb", serial2)
            self.assertNotIn("init: seeding persistent /pss1", serial2)
            self.assertIn("mmcblk0: p1", serial2)
            self.assertIn("sda: sda1", serial2)


if __name__ == "__main__":
    unittest.main()
