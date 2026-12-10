#!/usr/bin/env python3
"""Extract LittleFS logs without erasing them. Requires pyserial.
    This file is AI Generated. """
import argparse
import pathlib
import re
import time
import serial

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('port',nargs='?',default='/dev/ttyUSB0')
p.add_argument('--out',default='terrabuddy_logs')
a=p.parse_args()
out=pathlib.Path(a.out)
out.mkdir(parents=True,exist_ok=True)

for name in ('monitoring.csv','events.txt'):
    if (out/name).exists() or (out/(name+'.part')).exists():
        raise SystemExit(f'Output already exists: {out/name}; choose another --out')

with serial.Serial(a.port,115200,timeout=1,write_timeout=5) as ser:
    # Opening USB serial may reset the board. Wait for setup and then stop logging.
    time.sleep(3)
    ser.reset_input_buffer()
    ser.write(b'LOG_STOP\nLOG_INFO\n');ser.flush()
    deadline=time.monotonic()+25
    # Obtain exact byte counts before starting binary-safe extraction.
    sizes=None

    while time.monotonic()<deadline:
        line=ser.readline()
        match=re.search(rb'LOG_INFO active=(\d+) csv=(\d+) events=(\d+)',line)
        if match and match[1]==b'0':
            sizes=[int(match[2]),int(match[3])];break

    if sizes is None:raise SystemExit('No LOG_INFO response. Check firmware, port and serial monitor.')

    print(f'Expected bytes: CSV={sizes[0]}, events={sizes[1]}')

    ser.write(b'LOG_DUMP\n');ser.flush()

    for tag,name,size in zip((b'CSV',b'EVENTS'),('monitoring.csv','events.txt'),sizes):
        deadline=time.monotonic()+30

        while time.monotonic()<deadline:
            if ser.readline().strip()==b'BEGIN_'+tag:break
        else:raise SystemExit(f'Missing BEGIN_{tag.decode()}')

        # Keep incomplete transfers separate from completed log files.
        part=out/(name+'.part')
        remaining=size
        deadline=time.monotonic()+max(30,size/4000+30)

        with part.open('wb') as f:
            while remaining and time.monotonic()<deadline:
                chunk=ser.read(min(4096,remaining))
                f.write(chunk);remaining-=len(chunk)
        if remaining:raise SystemExit(f'Incomplete {name}: {remaining} bytes missing; .part retained')

        if ser.readline().strip() or ser.readline().strip()!=b'END_'+tag:
            raise SystemExit(f'Invalid end marker for {name}; .part retained')

        # Publish only after validating the byte count and end marker.
        part.rename(out/name)
        print(f'Saved {out/name} ({size} bytes)')
    deadline=time.monotonic()+10

    while time.monotonic()<deadline:
        if ser.readline().strip()==b'LOG_DUMP_DONE':break
    else:raise SystemExit('Missing final completion marker; verify both files')

print('Export completed. Device logs were not erased.')
