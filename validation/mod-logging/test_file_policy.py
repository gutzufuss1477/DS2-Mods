"""Exercise the actual Win32 file helpers using an isolated executable and directory."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/native"))
from build_suite import toolchain


@unittest.skipUnless(os.name == "nt", "requires Windows")
class FilePolicy(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.root = Path(cls.temp.name)
        vc, sdk, version, _ = toolchain()
        compiler = vc / "bin/Hostx64/x64/cl.exe"
        includes = [vc / "include"] + [sdk / "Include" / version / name for name in ("um", "shared", "ucrt")]
        libraries = [vc / "lib/x64"] + [sdk / "Lib" / version / name / "x64" for name in ("um", "ucrt")]
        cls.exe = cls.root / "probe.exe"
        subprocess.run([compiler, "/nologo", "/std:c++17", "/MT", "/W4", "/WX",
                        *("/I" + str(p) for p in includes), Path(__file__).with_name("file_probe.cpp"),
                        "/Fe:" + str(cls.exe), "/link", *("/libpath:" + str(p) for p in libraries),
                        "kernel32.lib"], cwd=cls.root, check=True)

    def setUp(self):
        self.ini = self.root / "fixture.ini"
        self.output = self.root / "output.log"
        self.original = self.root / "original.txt"
        for path in (self.ini, self.output, self.original):
            if path.is_dir():
                path.rmdir()
            else:
                path.unlink(missing_ok=True)

    def enable(self):
        self.ini.write_text("[Test]\nDebugLog=1\n")

    def run_probe(self, mode, expected):
        result = subprocess.run([self.exe, mode], cwd=self.root)
        self.assertEqual(result.returncode, expected)

    def test_missing_ini_and_disabled(self):
        for setting in (None, "0", "10", "unspecified"):
            with self.subTest(setting=setting):
                if setting is not None:
                    self.ini.write_text("[Test]\nDebugLog=" + setting + "\n")
                self.run_probe("replace", 10)
                self.assertFalse(self.output.exists())
                self.output.write_bytes(b"existing")
                self.run_probe("replace", 10)
                self.assertEqual(self.output.read_bytes(), b"existing")
                self.output.unlink()

    def test_opt_in_create_replace_append(self):
        self.enable()
        self.run_probe("append", 0)
        self.assertEqual(self.output.read_bytes(), b"A")
        self.output.write_bytes(b"existing")
        self.run_probe("append", 0)
        self.assertEqual(self.output.read_bytes(), b"existingA")
        self.run_probe("replace", 0)
        self.assertEqual(self.output.read_bytes(), b"A")

    def test_concurrent_append_handles(self):
        self.enable()
        self.run_probe("concurrent", 0)
        self.assertEqual(self.output.read_bytes(), b"AB")

    def test_link_target_preserved(self):
        self.enable()
        self.original.write_bytes(b"protected")
        os.link(self.original, self.output)
        for mode in ("append", "replace"):
            self.run_probe(mode, 11)
            self.assertEqual(self.original.read_bytes(), b"protected")

    def test_directory_refused(self):
        self.enable()
        self.output.mkdir()
        self.run_probe("replace", 11)
        self.assertTrue(self.output.is_dir())


if __name__ == "__main__":
    unittest.main(verbosity=2)
