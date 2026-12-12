#!/usr/bin/env python3
"""Generate C++ serializer cases, then run the relocated browser integration check."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    with tempfile.TemporaryDirectory(prefix="terrabuddy-contract-") as temporary:
        env = os.environ.copy()
        env["EMBEDDED_CASES_OUT"] = str(Path(temporary) / "cases.json")
        host = subprocess.run(
            [sys.executable, "-B", "-m", "unittest", "discover", "-s", str(ROOT / "test/backend"), "-p", "test_embedded.py", "-v"],
            cwd=ROOT, env=env, check=False,
        )
        if host.returncode:
            return host.returncode
        browser = subprocess.run(["node", str(ROOT / "test/frontend/production_browser.mjs")], cwd=ROOT, env=env, check=False)
        return browser.returncode


if __name__ == "__main__":
    raise SystemExit(main())
