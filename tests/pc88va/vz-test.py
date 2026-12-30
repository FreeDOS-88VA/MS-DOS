#!/usr/bin/env python3
"""Exercise the bundled VZ on an unmodified copy of the system floppy."""
import argparse
from pathlib import Path
from command_test import ROOT, inspect_disk, path, scratch_dir
from keyboard_test import Keyboard

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('model', choices=('va', 'va2'))
parser.add_argument('output', type=Path)
args = parser.parse_args()
out = scratch_dir(args.output) / 'vz'
keys = Keyboard(950)
keys.line('ECHO test>NOTE.TXT', 320)
keys.line('VZ NOTE.TXT', 1150)
keys.shot('editor')
keys.keys('F1', delay=250)
keys.shot('menu')
keys.keys('ESC', delay=210)
keys.shot('resume')
keys.keys('ZENKAKU', *'NIHON', delay=60)
keys.keys('HENKAN', 'KETTEI', 'ZENKAKU', delay=180)
keys.keys('RETURN', delay=120)
keys.shot('edited')
keys.keys('ESC', 'S', delay=150)
keys.keys('RETURN', delay=630)
keys.keys('ESC', 'E', delay=180)
keys.line('ECHO VZOK>RESULT.TXT', 920)
keys.keys('ESC', delay=410)
keys.shot('back')
keys.keys('ESC', 'Q', 'Y', delay=175)
keys.frame += 450
media = (ROOT / 'out/msdos4-pc88va-2hd.d88').read_bytes()
_, screens = keys.run(out, args.model, media, ram=640,
                      screenshots=[f - 10 for name, f, _ in keys.actions if name in ('menu', 'edited')] + [keys.frame + 2])
files, _ = inspect_disk(out / 'boot.d88')
for name, expected in [('editor', 'NOTE.TXT'), ('menu', 'ファイルメニュー'),
                       ('menu', 'ファイルのオープン'), ('resume', 'test'),
                       ('edited', '日本'), ('back', 'NOTE.TXT')]:
    if expected not in screens[name]:
        raise SystemExit(f'{out}: missing {expected} on {name}')
if 'ファイルメニュー' in screens['resume'] or not screens['end'].endswith('A:\\>'):
    raise SystemExit(f'{out}: failed to exit menu or editor')
if (files.get(path('NOTE.TXT')) != '日本\r\ntest\r\n\x1a'.encode('cp932')
        or files.get(path('RESULT.TXT')) != b'VZOK\r\n'):
    raise SystemExit(f'{out}: incorrect saved file or shell output')
print('PASS', args.model, 'VZ F1, JFP, save, shell, quit')
