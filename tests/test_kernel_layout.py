import os
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


class KernelLayoutTests(unittest.TestCase):
    @unittest.skipUnless(os.name == "nt", "requires the Windows X360 compiler")
    def test_kernel_layout(self):
        build = ROOT / "build"
        compilers = sorted((build / "compilers" / "X360").glob("*/cl.exe"))
        if not compilers:
            self.skipTest("X360 compiler not installed")

        sources = sorted((ROOT / "tests").glob("*_layout.c"))
        self.assertTrue(sources)
        with tempfile.TemporaryDirectory(dir=build) as work:
            for compiler in compilers:
                with self.subTest(version=compiler.parent.name):
                    result = subprocess.run(
                        [
                            compiler, "/nologo", "/c", "/TC", "/I", ROOT / "src",
                            *sources,
                        ],
                        cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                    )
                    self.assertEqual(result.returncode, 0, result.stdout)


if __name__ == "__main__":
    unittest.main()
