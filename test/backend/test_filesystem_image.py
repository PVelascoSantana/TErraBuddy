"""Verify a temporary LittleFS image by unpacking and comparing file hashes.

Optional backup copies are used so device logs and serial state remain untouched.
"""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(os.environ.get("MKLITTLEFS_TOOL") and os.environ.get("EXPERIMENT_BACKUP_DIR"),
                     "Set MKLITTLEFS_TOOL and EXPERIMENT_BACKUP_DIR for the offline image check")
class FilesystemImageTests(unittest.TestCase):
    def test_assets_profiles_and_backup_logs_round_trip(self):
        backup = Path(os.environ["EXPERIMENT_BACKUP_DIR"]).resolve()
        original_logs = {name: (backup / name).read_bytes() for name in ("monitoring.csv", "events.txt")}

        with tempfile.TemporaryDirectory(prefix="terrabuddy-image-") as temp:
            temp = Path(temp)
            staging, extracted = temp / "data", temp / "extracted"
            # Only a temporary filesystem image is produced. No deployment script.
            shutil.copytree(ROOT / "TErraBuddy/data", staging)
            (staging / "logs").mkdir(exist_ok=True)

            for name, content in original_logs.items():
                (staging / "logs" / name).write_bytes(content)

            expected = {p.relative_to(staging): hashlib.sha256(p.read_bytes()).hexdigest()
                        for p in staging.rglob("*") if p.is_file()}
            payload = sum(p.stat().st_size for p in staging.rglob("*") if p.is_file())
            self.assertLess(payload + 64 * 1024, 0x160000)
            image = temp / "offline-test-only.bin"
            command = [os.environ["MKLITTLEFS_TOOL"], "-b", "4096", "-p", "256", "-s", str(0x160000)]
            subprocess.run([*command, "-c", str(staging), str(image)], check=True, capture_output=True)
            self.assertEqual(image.stat().st_size, 0x160000)
            extracted.mkdir()
            subprocess.run([*command, "-u", str(extracted), str(image)], check=True, capture_output=True)
            actual = {p.relative_to(extracted): hashlib.sha256(p.read_bytes()).hexdigest()
                      for p in extracted.rglob("*") if p.is_file()}
            self.assertEqual(actual, expected)

            for name, content in original_logs.items():
                self.assertEqual((backup / name).read_bytes(), content)

            print(f"Offline LittleFS round-trip: {len(expected)} files, {payload} payload bytes, "
                  f"image={image.stat().st_size} bytes; source logs unchanged")


if __name__ == "__main__":
    unittest.main()
