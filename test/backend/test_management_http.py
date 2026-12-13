"""Host-check real management HTTP validation and bounded command admission.

Fake network/filesystem services exercise conflicts and failure responses without firmware upload.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "TErraBuddy/src"
MODULES = ("ManagementApi", "Catalogue", "ProfileCodec", "FilesystemAccess", "SessionContext")


class ManagementApiTests(unittest.TestCase):
    def test_local_request_contract(self):
        with tempfile.TemporaryDirectory(prefix="terrabuddy-http-") as temp:
            binary = Path(temp) / "management_http"
            subprocess.run(["g++", "-std=c++17", "-O1", "-pthread", "-Wno-deprecated-declarations",
                            "-I"+str(ROOT / "test/backend/host_stubs"), "-I"+str(Path.home() / "Arduino/libraries/ArduinoJson/src"),
                            "-I"+str(SRC / "include"), str(ROOT / "test/backend/management_http.cpp"),
                            *[str(SRC / (module+".cpp")) for module in MODULES], "-o", str(binary)], check=True)
            result = subprocess.run([str(binary), str(ROOT / "TErraBuddy/data")], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr+result.stdout)
            self.assertIn("same-origin, strict inputs", result.stdout)


if __name__ == "__main__":
    unittest.main()
