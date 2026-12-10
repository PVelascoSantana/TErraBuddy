#!/usr/bin/env python3
"""Extract the selected boot without altering the input files."""
import argparse
import csv
import pathlib
import re
from datetime import datetime, timezone

p = argparse.ArgumentParser()
p.add_argument('csv', type=pathlib.Path)
p.add_argument('events', type=pathlib.Path)
p.add_argument('--boot', default='c1a5f759')
a = p.parse_args()
with a.csv.open(newline='') as f:
    reader = csv.DictReader(f)
    fields = reader.fieldnames
    rows = [r for r in reader if r['boot'] == a.boot]
if not rows:
    p.error('No rows for selected boot')
if any(int(b['uptime_ms']) <= int(c['uptime_ms']) for c,b in zip(rows, rows[1:])):
    p.error('Non-increasing uptime')
pathlib.Path('data').mkdir(exist_ok=True)
pathlib.Path('plots').mkdir(exist_ok=True)
with open('data/experiment.csv','w',newline='') as f:
    w = csv.DictWriter(f, fieldnames=fields)
    w.writeheader(); w.writerows(rows)
with open('data/cadence.csv','w',newline='') as f:
    w = csv.writer(f); w.writerow(['elapsed_h','interval_s'])
    for c,b in zip(rows, rows[1:]):
        w.writerow([int(b['uptime_ms'])/3600000, (int(b['uptime_ms'])-int(c['uptime_ms']))/1000])
with open('data/days.csv','w',newline='') as f:
    w = csv.writer(f); w.writerow(['utc_date','lux_h','valid'])
    for line in a.events.read_text().splitlines():
        if not line.startswith(f'boot={a.boot} '): continue
        m = re.search(r'DAY_CLOSED day=(\d+) valid=([01]) lux_h=([\d.]+)',line)
        if m:
            day,valid,lux = m.groups()
            w.writerow([datetime.fromtimestamp(int(day)*86400, timezone.utc).date(),lux,valid])
with open('data/light_target.csv','w',newline='') as f:
    w = csv.writer(f); w.writerow(['position','lux_h']); w.writerow([1,32400])
print(f'{len(rows)} rows; boot={a.boot}; original files unchanged')
