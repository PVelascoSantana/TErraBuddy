#!/usr/bin/env python3
"""Prepare a standalone Arduino sketch without touching the production sketch."""
import argparse
import shutil
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
choices = sorted(p.name for p in (root / 'test').iterdir() if p.is_dir() and (p / (p.name + '.ino')).is_file())
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('test', choices=choices)
args = parser.parse_args()
source = root / 'test' / args.test / (args.test + '.ino')
parent = Path(tempfile.mkdtemp(prefix='terrabuddy-test-'))
sketch = parent / args.test
sketch.mkdir()
(sketch_file := sketch / source.name).write_text(source.read_text().replace('../../src/include/', 'src/include/'))
shutil.copytree(root / 'src', sketch / 'src')

if (root / 'data').is_dir():
    shutil.copytree(root / 'data', sketch / 'data')

print(sketch_file)
