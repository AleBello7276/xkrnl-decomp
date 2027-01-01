import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "config" / "21256.18_D"


class GenerateObjectsTests(unittest.TestCase):
    def setUp(self):
        build = ROOT / "build"
        build.mkdir(exist_ok=True)
        temp = tempfile.TemporaryDirectory(dir=build)
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.output = self.work / "objects.json"

    def generate(self, data, *flags):
        (self.work / "config.json").write_text(json.dumps(data), encoding="utf-8")
        return subprocess.run(
            [
                sys.executable, "-B", ROOT / "gen_objects.py",
                "--build", self.work, "--out", self.output, *flags,
            ],
            cwd=ROOT,
            capture_output=True,
            text=True,
        )

    def test_kernel_split_names_and_round_trip(self):
        # Only headers followed by a section range contribute an object.
        splits = (CONFIG / "splits.txt").read_text(encoding="utf-8")
        names = re.findall(r"^(\S+):\n(?=[ \t]+\S+[ \t]+start:)", splits, re.MULTILINE)
        data = {"units": [{"name": name} for name in names]}
        original = (CONFIG / "objects.json").read_text(encoding="utf-8")
        configured = json.loads(original)

        result = self.generate(data)
        self.assertEqual(result.returncode, 0, result.stderr)
        generated = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(
            {lib: opts["objects"] for lib, opts in generated.items()},
            {lib: dict.fromkeys(opts["objects"], "MISSING") for lib, opts in configured.items()},
        )

        self.output.write_text(original, encoding="utf-8")
        result = self.generate(data)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.output.read_text(encoding="utf-8"), original)

    def test_preserves_overrides_and_custom_groups(self):
        custom = {
            "cflags": "custom",
            "progress_category": "main",
            "mw_version": "custom-version",
            "objects": {
                "ke_d/entry.s": "Matching",
                "init.c": {"status": "NonMatching", "extra_cflags": ["/Od"]},
                "old.c": "MISSING",
            },
        }
        self.output.write_text(json.dumps({"custom": custom}), encoding="utf-8")
        gap = "auto_01_80000000_text"
        names = ["ke_d/entry.s", "init.c", "ke_d/new.c", "custom/new.c", gap]
        data = {"units": [{"name": name} for name in names]}
        result = self.generate(data)
        self.assertEqual(result.returncode, 0, result.stderr)
        generated = json.loads(self.output.read_text(encoding="utf-8"))
        custom["objects"]["custom/new.c"] = "MISSING"
        self.assertEqual(generated["custom"], custom)
        self.assertEqual(generated["ke_d"]["objects"], {"ke_d/new.c": "MISSING"})
        self.assertNotIn("_misc", generated)

        result = self.generate(data, "--include-gaps")
        self.assertEqual(result.returncode, 0, result.stderr)
        generated = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(generated["_misc"]["objects"], {gap: "MISSING"})

    def test_invalid_split_does_not_overwrite_configuration(self):
        original = (CONFIG / "objects.json").read_bytes()
        self.output.write_bytes(original)
        valid = {"name": "new.c"}
        for data in (
            {}, {"units": []}, {"units": [valid, {}]}, {"units": [valid, valid]},
            {"units": [{"name": "auto_01_80000000_text"}]},
        ):
            with self.subTest(data=data):
                result = self.generate(data)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("ERROR:", result.stderr)
                self.assertEqual(self.output.read_bytes(), original)
