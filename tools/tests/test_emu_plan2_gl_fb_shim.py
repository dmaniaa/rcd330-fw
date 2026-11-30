#!/usr/bin/env python3
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class TestEmuPlan2GlFbShim(unittest.TestCase):
    def test_host_pixel_suite(self):
        with tempfile.TemporaryDirectory() as td:
            exe = pathlib.Path(td) / "test_gl_fb_shim"
            cmd = [
                "cc", "-std=c99", "-O2", "-Wall", "-Wextra",
                "-DGL_FB_SHIM_HOST_TEST",
                str(ROOT / "tools/arm_gl/gl_fb_shim.c"),
                str(ROOT / "tools/tests/test_gl_fb_shim.c"),
                "-lm", "-o", str(exe),
            ]
            subprocess.check_call(cmd)
            subprocess.check_call([str(exe)])


if __name__ == "__main__":
    unittest.main()
