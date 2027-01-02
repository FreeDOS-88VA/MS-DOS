"""A failed BASIC close on a full 2HD must not skip the next buffered file."""
import argparse
from pathlib import Path

from command_test import (FIRST_DATA, SECTOR, TOTAL, boot, compose, d88, disk,
                          inspect_disk, path, scratch_dir, system_files)
from vram_takeover import inspect, probe, verify_trace

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('model', choices=('va', 'va2'))
parser.add_argument('image', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
work = scratch_dir(args.output)
sector, files = system_files(args.image, ['GWBASIC.EXE', 'VRAM.COM'])
files += [probe(work)]
media = disk(sector, files, ['SET COMSPEC=A:\\COMMAND.COM', 'TAKEOVER B',
                            'IF ERRORLEVEL 1 GOTO END', 'VRAM', ':END'])
# B: has an available directory entry, but no cluster for the first flush.
filler = bytes((TOTAL - FIRST_DATA) * SECTOR)
second = d88(compose(sector, [('FILLER.BIN', filler, 32)], 'FULL', 0x5821, 20261227), 'FULL')
run = work / 'close'
_, screens = boot(run, args.model, media, [
    (1400, 'GWBASIC'), (2000, 'OPEN "A:GOOD.TXT" FOR OUTPUT AS #1'),
    (2600, 'OPEN "B:BAD.TXT" FOR OUTPUT AS #2'),
    # The last-opened FDB (#2) is first in the close chain.
    (3600, 'PRINT #1,"LATER-RECORD":PRINT #2,"NO-SPACE"'),
    (4300, 'SHELL "TAKEOVER H"'),
    (5100, 'IF ERRORLEVEL 2 ECHO WRONG-STATUS'),
    (5400, 'IF ERRORLEVEL 1 ECHO EXIT-ONE'),
    (5850, 'TAKEOVER E'), (6400, ''),
], second, ram=640, fdctrace=True)
assert screens[4].endswith('Ok') and 'Disk full' not in screens[4], screens[4]
assert 'GW-BASIC could not close all files.' in screens[5], screens[5]
assert 'GW-BASIC needs a free native DOS key row.' in screens[5], screens[5]
assert screens[5].endswith('A:\\>') and '\nOk\n' not in screens[5].split('SHELL "TAKEOVER H"')[-1], screens[5]
assert 'WRONG-STATUS' not in screens[7].splitlines(), screens[7]
assert 'EXIT-ONE' in screens[7].splitlines() and 'M24-NOROM-OK' in screens[-1], screens[-1]
assert inspect(run / 's5.tvram.bin')[2] == 400  # The child hid the label row.
left, _ = inspect_disk(run / 'boot.d88')
right, _ = inspect_disk(run / 'second.d88')
assert right[path('BAD.TXT')] == b'' and right[path('FILLER.BIN')] == filler
assert left[path('GOOD.TXT')] == b'LATER-RECORD\r\n\x1a'
verify_trace(run / 'vaeg.log')
print(f'PASS {args.model}: full first close, later buffered close, both diagnostics, DOS exit 1')
