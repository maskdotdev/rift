"""Native compiler caching and parallelism, independent of host cache contents."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import build


class BuildSettings(unittest.TestCase):
    def test_jobs(self):
        self.assertEqual(build.jobs({}), build.JOBS)
        with patch.dict(os.environ, {"CMAKE_BUILD_PARALLEL_LEVEL": "3"}, clear=True):
            self.assertEqual(build.jobs(), 3)
            os.environ["RIFT_JOBS"] = "2"
            self.assertEqual(build.jobs(), 2)
            self.assertEqual(build.jobs({"CMAKE_BUILD_PARALLEL_LEVEL": "4"}), 4)
            for value in ("0", "-2", "many"):
                os.environ["RIFT_JOBS"] = value
                with self.assertRaises(ValueError):
                    build.jobs()

    @unittest.skipIf(os.name == "nt", "POSIX compiler launcher fixture")
    def test_configure(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            launcher = root / "ccache"
            launcher.write_text('#!/bin/sh\necho ran >> "$PROBE"\nexec "$@"\n')
            launcher.chmod(0o755)
            env = dict(os.environ, PATH=str(root) + os.pathsep + os.environ["PATH"],
                       PROBE=str(root / "calls"), RIFT_COMPILER_CACHE="auto")
            for lang in ("C", "CXX"):
                env.pop(f"CMAKE_{lang}_COMPILER_LAUNCHER", None)
            out = root / "build"

            def configure(*flags):
                subprocess.run(["cmake", "-S", build.ROOT, "-B", out, "-G", "Ninja",
                                "-DRIFT_TESTS=OFF", *flags],
                               env=env, check=True, stdout=subprocess.DEVNULL)
                return subprocess.check_output(["ninja", "-C", out, "-t", "commands", "rift"],
                                               env=env, text=True)

            self.assertIn(str(launcher), configure())
            subprocess.run(["cmake", "--build", out, "--parallel", "2", "--target", "rift"],
                           check=True, env=env, stdout=subprocess.DEVNULL)
            self.assertTrue((root / "calls").is_file())
            env["RIFT_COMPILER_CACHE"] = "off"
            self.assertNotIn(str(launcher), configure())
            env["RIFT_COMPILER_CACHE"] = "auto"
            env["CMAKE_CXX_COMPILER_LAUNCHER"] = "env-launcher"
            self.assertIn("env-launcher", configure())
            rules = configure("-DCMAKE_CXX_COMPILER_LAUNCHER=custom-launcher")
            self.assertNotIn("env-launcher", rules)
            self.assertIn("custom-launcher", rules)
            self.assertNotIn(str(launcher), rules)


if __name__ == "__main__":
    unittest.main()
