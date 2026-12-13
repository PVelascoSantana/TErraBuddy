#!/usr/bin/env python3
"""Prepare archived hardware tests in an isolated Arduino sketch.

Arduino IDE compiles sketch-local sources, so the helper copies current modules without editing firmware.
"""

import argparse
import shutil
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
sketch_root = root / 'TErraBuddy'
choices = sorted(
    str(p.relative_to(root / 'test').parent)
    for p in (root / 'test').glob('*/*/*.ino')
    if p.stem == p.parent.name
)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('test', choices=choices)
args = parser.parse_args()
name = Path(args.test).name
source = root / 'test' / args.test / (name + '.ino')
parent = Path(tempfile.mkdtemp(prefix='terrabuddy-test-'))
sketch = parent / name
sketch.mkdir()
(sketch_file := sketch / source.name).write_text(source.read_text().replace('../../src/include/', 'src/include/'))
shutil.copytree(sketch_root / 'src', sketch / 'src')

if (sketch_root / 'data').is_dir():
    shutil.copytree(sketch_root / 'data', sketch / 'data')

print(sketch_file)
