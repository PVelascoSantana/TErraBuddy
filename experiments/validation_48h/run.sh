#!/usr/bin/env bash
set -euo pipefail
csv=$(realpath "${1:-monitoring.csv}")
events=$(realpath "${2:-events.txt}")
cd "$(dirname "$0")"
python3 prepare.py "$csv" "$events" "${@:3}"
for script in 0[1-7]_*.gp; do
  gnuplot "$script"
done
