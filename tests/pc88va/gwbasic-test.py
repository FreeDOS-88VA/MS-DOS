"""Boot the distribution floppy and exercise the VA GW-BASIC text driver."""
import argparse
import struct
from pathlib import Path
from command_test import ROOT, boot, inspect_disk, path, scratch_dir

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('model', choices=('va', 'va2'))
parser.add_argument('output', type=Path)
parser.add_argument('--image', type=Path, default=ROOT / 'out/msdos4-pc88va-2hd.d88')
args = parser.parse_args()
out = scratch_dir(args.output) / 'gw'
files, _ = inspect_disk(args.image)
for name in ('GWBASIC.EXE', 'GWLIC.TXT', 'BASIC.COM', 'VZ.COM'):
    if not files.get(path(name)):
        raise SystemExit(f'missing {name}')
commands = [
    (950, 'GWBASIC'), (1580, 'PRINT 6*7'), (1870, '10 PRINT 12345'),
    (2180, ('key-tap F2 3',)), (2510, 'SAVE "DEMO",A'),
    (2970, 'SCREEN 1'), (3260, 'SYSTEM'), (3660, 'GWBASIC DEMO'),
    (4320, 'FOR I=1 TO 30:PRINT I:NEXT I'), (5020, 'PRINT "IN=";INPUT$(1)'),
    (5450, ('key-tap Z 3',)), (5760, '10 A$=INKEY$:IF A$="" THEN 10'),
    (6250, '20 PRINT "KEY=";A$'), (6610, 'RUN'), (6930, ('key-tap X 3',)),
    (7260, 'KEY ON'), (7530, 'KEY OFF'), (7800, 'KEY ON'),
    (8070, ('key-tap SHIFT 3',)), (8260, 'SYSTEM'), (8710, ''),
]
_, screens = boot(out, args.model, args.image.read_bytes(), commands, ram=640,
                  screenshots=[2490, 5000, 7780, 8240, 8712])
for idx, expected in [(1, 'GW-BASIC for PC-88VA'), (2, '\n 42\n'), (4, '\n 12345\n'),
                      (6, 'Illegal function call'), (8, ' 12345\nOk'), (9, '\n 29\n 30\nOk'),
                      (11, '\nIN=z\nOk'), (15, '\nKEY=x\nOk')]:
    if expected not in screens[idx]:
        raise SystemExit(f'{out}: missing {expected!r} at frame {commands[idx][0]}')


def system_row(idx):
    # vaeg's normal screen decoder covers only the main split. VAIO puts
    # its separate key line after the full 25-row main allocation.
    data = (out / f's{idx}.tvram.bin').read_bytes()
    start = 44 + struct.unpack_from('<I', data, 12)[0] + 25 * 160
    return data[start:start+160:2]


for idx in (1, 4, 16, 18, 19):
    if not system_row(idx).startswith(b'1LIST   2RUN') or '1LIST' in screens[idx]:
        raise SystemExit(f'{out}: GW-BASIC keys missing or duplicated at frame {commands[idx][0]}')
if system_row(17).strip(b' \0'):
    raise SystemExit(f'{out}: KEY OFF left labels visible')
for idx in (7, 20):
    if system_row(idx) != system_row(0):
        raise SystemExit(f'{out}: SYSTEM did not restore DOS labels')
    if not screens[idx].endswith('A:\\>'):
        raise SystemExit(f'{out}: SYSTEM did not return to DOS')
saved, _ = inspect_disk(out / 'boot.d88')
if saved.get(path('DEMO.BAS')) != b'10 PRINT 12345\r\n\x1a':
    raise SystemExit(f'{out}: incorrect ASCII program')
print('PASS', args.model, 'GW-BASIC prompt, arithmetic, F2, SAVE, SCREEN guard, reload, scroll, INPUT$, INKEY$, key row, SYSTEM')
