#!/usr/bin/env python3
"""Run backend, frontend and WiFi host suites and retain a failing exit status."""

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def main():
    failures = []
    for group in ("backend", "frontend", "wifi"):
        print(f"\nHost tests: {group}", flush=True)
        result = subprocess.run(
            [sys.executable, "-B", "-m", "unittest", "discover", "-s", str(ROOT / "test" / group), "-p", "test_*.py", "-v"],
            cwd=ROOT,
            check=False,
        )
        if result.returncode:
            failures.append(group)
    if failures:
        print("Failed groups: " + ", ".join(failures), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
