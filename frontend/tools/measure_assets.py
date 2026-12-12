#!/usr/bin/env python3
"""Report deployed source bytes, separate from fixtures/screenshots and FS overhead."""

from pathlib import Path
import os

ROOT = Path(__file__).resolve().parents[2]
WEB = Path(os.environ["TERRABUDDY_WEB_OUT"]) if os.environ.get("TERRABUDDY_WEB_OUT") else ROOT / "TErraBuddy/data/www"
BUDGET = 192 * 1024


def main():
    total = 0
    for path in sorted(WEB.rglob("*")):
        if path.is_file():
            size = path.stat().st_size
            total += size
            print(f"{size:7,d} B  {path.relative_to(WEB)}")
    profiles = sum(p.stat().st_size for p in (ROOT / "TErraBuddy/data/plants").glob("*.json"))
    print(f"\nWeb total: {total:,} B ({total / 1024:.2f} KiB) / {BUDGET:,} B")
    print(f"Web budget remaining: {BUDGET - total:,} B")
    print(f"Botanical profiles: {profiles:,} B")
    print(f"Web + profiles: {total + profiles:,} B")
    print(f"Nominal space without logs (after reserve/web/profiles): {1408 * 1024 - 64 * 1024 - total - profiles:,} B")
    print(f"Nominal space at maximum logging limits (after reserve/web/profiles): {1408 * 1024 - (1024 + 96 + 64) * 1024 - total - profiles:,} B")
    print("Uncompressed file bytes; excludes filesystem overhead. Actual device capacity is unmeasured.")
    return int(total > BUDGET)


if __name__ == "__main__":
    raise SystemExit(main())
