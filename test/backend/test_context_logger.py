"""Exercise the production logger with an isolated LittleFS shim.

Checks log-schema separation, metadata readiness and storage limits without touching device records.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class ContextLoggerTests(unittest.TestCase):
    def test_v2_logging_and_legacy_preservation(self):
        with tempfile.TemporaryDirectory(prefix="terrabuddy-v2-") as temp:
            binary = Path(temp) / "context_logger"
            subprocess.run(["g++", "-std=c++17", "-I"+str(ROOT / "test/backend/host_stubs"), "-I"+str(ROOT / "TErraBuddy/src/include"),
                            str(ROOT / "test/backend/context_logger.cpp"), str(ROOT / "TErraBuddy/src/DataLogger.cpp"), "-o", str(binary)], check=True)
            run = subprocess.run([str(binary), temp], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr+run.stdout)
            self.assertIn("shared-size limits passed", run.stdout)


if __name__ == "__main__":
    unittest.main()
