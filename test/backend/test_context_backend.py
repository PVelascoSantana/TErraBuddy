"""Check real catalogue and hot-reset logic using host filesystem/NVS shims.

The host run verifies profile validation and incompatible-checkpoint rejection without a device.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "TErraBuddy/src"
MODULES = ("Catalogue", "ProfileCodec", "ProfileStore", "FilesystemAccess", "SessionContext", "ContextTransition", "StorageManager", "HistoryManager", "UtcLightTracker", "StateManager", "AlertManager", "PriorityManager", "RiskEvaluator", "TemporalEvaluator", "CombinedRiskEvaluator")


class ContextBackendTests(unittest.TestCase):
    def test_real_catalogue_and_transition(self):
        with tempfile.TemporaryDirectory(prefix="terrabuddy-context-") as temp:
            binary = Path(temp) / "context_backend"
            subprocess.run(["g++", "-std=c++17", "-O1", "-pthread", "-Wno-deprecated-declarations", "-I" + str(ROOT / "test/backend/host_stubs"),
                            "-I" + str(Path.home() / "Arduino/libraries/ArduinoJson/src"),
                            "-I" + str(SRC / "include"), str(ROOT / "test/backend/context_backend.cpp"),
                            *[str(SRC / (name + ".cpp")) for name in MODULES], "-o", str(binary)], check=True)
            output = subprocess.run([str(binary), str(ROOT / "TErraBuddy/data")], capture_output=True, text=True)
            self.assertEqual(output.returncode, 0, output.stderr + "\n" + output.stdout)

        self.assertIn("hot reset A-B-A/custom/force/checkpoint/noop/reboot passed", output.stdout)
        self.assertIn("personalisation/mailbox passed", output.stdout)
        self.assertEqual(output.stdout.count("builtin "), 10)


if __name__ == "__main__":
    unittest.main()
