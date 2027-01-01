import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
VERSION = "21256.18_D"
CONFIG = Path("config") / VERSION


class BuildTests(unittest.TestCase):
    def setUp(self):
        build = ROOT / "build"
        build.mkdir(exist_ok=True)
        temp = tempfile.TemporaryDirectory(dir=build)
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.config = self.work / CONFIG
        self.config.mkdir(parents=True)
        self.manifest = self.config / "orig.sha1"
        for name in ("orig.sha1", "config.json", "config.yml", "objects.json"):
            shutil.copy(ROOT / CONFIG / name, self.config)
        self.orig = self.work / "orig" / VERSION
        self.orig.mkdir(parents=True)

    def command(self, *args):
        return subprocess.run(
            args, cwd=self.work, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
        )

    def configure(self, *args):
        return self.command(sys.executable, "-B", ROOT / "configure.py", *args)

    def write_fixtures(self):
        lines = []
        for name in ("xboxkrnld.exe", "xboxkrnld.pdb"):
            data = name.encode()
            path = self.orig / name
            path.write_bytes(data)
            expected = hashlib.sha1(data, usedforsecurity=False).hexdigest()
            lines.append(f"{expected}  {path.relative_to(self.work).as_posix()}\n")
        self.manifest.write_text("".join(lines), encoding="utf-8")

    def test_manifest_covers_the_splitter_inputs(self):
        config = (self.config / "config.yml").read_text(encoding="utf-8").splitlines()
        paths = {line.split()[1] for line in config if line.startswith(("object:", "pdb:"))}
        entries = self.manifest.read_text(encoding="utf-8").splitlines()
        self.assertEqual({line.split(maxsplit=1)[1] for line in entries}, paths)

    def test_check_lists_both_originals_and_does_not_configure(self):
        result = self.configure("check")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("xboxkrnld.exe: missing", result.stdout)
        self.assertIn("xboxkrnld.pdb: missing", result.stdout)
        (self.orig / "xboxkrnld.exe").write_bytes(b"wrong")
        result = self.configure("check")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("xboxkrnld.exe: SHA-1 mismatch", result.stdout)
        self.assertIn(hashlib.sha1(b"wrong", usedforsecurity=False).hexdigest(), result.stdout)
        self.assertIn("xboxkrnld.pdb: missing", result.stdout)
        self.write_fixtures()
        result = self.configure("check")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertFalse((self.work / "build.ninja").exists())
        self.assertFalse((self.work / "build").exists())

    def test_invalid_manifest(self):
        for text in ("", "bad  file", "0" * 40 + "  file\n" + "1" * 40 + "  file"):
            with self.subTest(text=text):
                self.manifest.write_text(text, encoding="utf-8")
                result = self.configure("check")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("orig.sha1", result.stdout)
                self.assertNotIn("Traceback", result.stdout)

    @unittest.skipUnless(shutil.which("ninja"), "Ninja is required")
    def test_ninja_checks_before_download_and_tracks_changes(self):
        tools = self.work / "tools"
        tools.mkdir()
        shutil.copy(ROOT / "tools/check_orig.py", tools)
        # Stop at the download boundary even if a dependency regresses.
        (tools / "download_tool.py").write_text('raise SystemExit("download attempted")')
        result = self.configure()
        self.assertEqual(result.returncode, 0, result.stdout)
        result = self.command("ninja")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("xboxkrnld.pdb: missing", result.stdout)
        self.assertNotIn("download attempted", result.stdout)

        self.write_fixtures()
        # Run the generated rule in isolation, without rebuilding build.ninja.
        shutil.copy(self.work / "build.ninja", self.work / "test.ninja")
        target = ("ninja", "-f", "test.ninja", f"build/{VERSION}/orig.ok")
        result = self.command(*target)
        self.assertEqual(result.returncode, 0, result.stdout)
        result = self.command(*target)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertNotIn("CHECK", result.stdout)
        (self.orig / "xboxkrnld.pdb").write_bytes(b"replacement")
        result = self.command(*target)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("xboxkrnld.pdb: SHA-1 mismatch", result.stdout)
        (self.orig / "xboxkrnld.exe").unlink()
        result = self.command(*target)
        self.assertIn("xboxkrnld.exe: missing", result.stdout)

    @unittest.skipUnless(shutil.which("ninja"), "Ninja is required")
    def test_local_splitter_still_requires_verified_inputs(self):
        (self.work / "tools").mkdir()
        shutil.copy(ROOT / "tools/check_orig.py", self.work / "tools")
        # An existing file selects the local tool path. It must never be run.
        (self.work / "splitter").touch()
        result = self.configure("--dtk", "splitter")
        self.assertEqual(result.returncode, 0, result.stdout)
        result = self.command("ninja")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("xboxkrnld.exe: missing", result.stdout)
        self.assertNotIn("SPLIT", result.stdout)

    def write_split(self, *names):
        out = self.work / "build" / VERSION
        out.mkdir(parents=True)
        split = {
            "version": "0.4.0", "name": "test", "module_id": 0, "ldscript": "",
            "entry": "", "modules": [], "links": [],
            "units": [
                {"name": name, "object": str(Path(name).with_suffix(".obj")),
                 "autogenerated": False}
                for name in names
            ],
        }
        (out / "config.json").write_text(json.dumps(split), encoding="utf-8")

    @unittest.skipUnless(shutil.which("ninja"), "Ninja is required")
    def test_masm_tracks_local_and_shared_includes(self):
        objects = self.config / "objects.json"
        data = json.loads(objects.read_text(encoding="utf-8"))
        data["ke_d"]["objects"]["ke_d/unrelated.s"] = "Matching"
        objects.write_text(json.dumps(data), encoding="utf-8")
        self.write_split("ke_d/entry.s", "ke_d/unrelated.s")
        src = self.work / "src"
        ke = src / "ke_d"
        ke.mkdir(parents=True)
        (ke / "entry.s").write_text("  INCLUDE pcr.s ; PCR struct\n")
        (ke / "pcr.s").write_text("include ppc.inc\n")
        (src / "ppc.inc").touch()
        (ke / "unrelated.s").write_text("; include pcr.s\n")
        result = self.configure()
        self.assertEqual(result.returncode, 0, result.stdout)
        result = self.command("ninja", "-t", "query", f"build/{VERSION}/src/ke_d/unrelated.obj")
        self.assertEqual(result.returncode, 0, result.stdout)
        for header in ("src/ke_d/pcr.s", "src/ppc.inc"):
            result = self.command("ninja", "-t", "query", header)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertIn("entry.obj", result.stdout)
            self.assertNotIn("unrelated.obj", result.stdout)
            self.assertIn("build.ninja", result.stdout)
        result = self.command("ninja", "-t", "commands", f"build/{VERSION}/src/ke_d/entry.obj")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("entry.s", result.stdout)
        self.assertNotIn("pcr.s", result.stdout)
        self.assertNotIn("ppc.inc", result.stdout)

    def test_post_split_default_targets(self):
        self.write_split("init.c")
        (self.work / "src").mkdir()
        (self.work / "src/init.c").touch()
        for flags, target in [
            ([], "progress"),
            (["--no-progress"], "all_source"),
            (["--non-matching"], "all_source"),
            (["--no-progress", "--non-matching"], "all_source"),
        ]:
            with self.subTest(flags=flags):
                result = self.configure(*flags)
                self.assertEqual(result.returncode, 0, result.stdout)
                graph = (self.work / "build.ninja").read_text(encoding="utf-8")
                self.assertIn(f"default {target}\n", graph)
                self.assertIn("build all_source: phony", graph)
                if shutil.which("ninja"):
                    result = self.command("ninja", "-t", "commands")
                    self.assertEqual(result.returncode, 0, result.stdout)
                    self.assertIn("init.c", result.stdout)
                    self.assertEqual("report generate" in result.stdout, target == "progress")
