"""Exercise the actual Win32 file helpers using an isolated executable and directory."""
import configparser
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/native"))
from build_suite import toolchain


class DevelopmentIniDefaults(unittest.TestCase):
    def test_debug_log_defaults_for_the_development_plugins(self):
        settings = [
            ("vehicle-enhancements-hill-assist-and-speed-boost/source/config/PickupTruckHillAssist.ini", "HillAssist"),
            ("cargo-capacity-expansion-for-pickup/source/config/PickupCargoCapacity.ini", "PickupCargoCapacity"),
            ("remove-dhv-magellan-penalty/source/config/ds2_no_magellan_evaluation.ini", "NoMagellanEvaluation"),
            ("weapons-anywhere/source/config/ds2_weapons_anywhere.ini", "WeaponsAnywhere"),
            ("custom-chiral-bandwidth-costs-per-construction/source/config/ds2_chiral_bandwidth_costs.ini", "ChiralBandwidthCosts"),
            ("infrastructure-material-reducer/free-mining/config/ds2_infrastructure_one_unit.ini", "InfrastructureOneUnit"),
            ("individual-apas-upgrade-cost-early-apas-unlock-all/development/4.1.0-preview.1/ds2_apas_memory_costs.ini", "Diagnostics"),
        ]
        inputs = [(ROOT / "mods" / path, section) for path, section in settings]
        # Crafting and both ATLAS add-ons use the same setting.
        inputs.append((Path(__file__).with_name("DS2ModDiagnostics.ini"), "CraftingUnlocks"))
        for path, section in inputs:
            with self.subTest(path=path.name, section=section):
                parser = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=(";", "#"))
                with path.open(encoding="utf-8-sig") as source:
                    parser.read_file(source)
                self.assertEqual(parser.get(section, "DebugLog"), "0")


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
