"""Compile the real WiFi form/provisioner against deterministic host-only stubs.

This checks malformed forms and network recovery without changing saved device credentials;
it does not establish Arduino SDK ABI or physical radio behaviour.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "TErraBuddy" / "src"
TEST = Path(__file__).resolve().parent / "wifi_provisioning"


@unittest.skipUnless(shutil.which("g++"), "g++ is not installed")
class WiFiProvisioningTests(unittest.TestCase):
    def run_cpp(self, test, modules, stubs=False):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "test"
            cmd = ["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", f"-I{SRC}"]

            if stubs:
                cmd += [f"-I{TEST / 'stubs'}"]
            elif os.environ.get("WIFI_SANITIZERS") == "1":
                cmd += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]

            cmd += [str(SRC / module) for module in modules]
            cmd += [str(TEST / test), "-o", str(exe)]
            subprocess.run(cmd, check=True)
            result = subprocess.run([str(exe)], check=True, text=True, capture_output=True)
            print(result.stdout.strip())

    def test_form(self):
        self.run_cpp("test_form.cpp", ["WifiForm.cpp"])

    def test_provisioning_flow(self):
        self.run_cpp("test_network.cpp", ["WifiProvisioner.cpp", "WifiForm.cpp"], stubs=True)


if __name__ == "__main__":
    unittest.main()
