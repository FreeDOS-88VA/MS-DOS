"""Check both CLS entry points and both ROM BASIC forms on a disposable disk."""
import argparse
import subprocess
from pathlib import Path

from command_test import boot, disk, scratch_dir, system_files

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('image', type=Path)
parser.add_argument('out', type=Path)
parser.add_argument('model', choices=['va', 'va2'])
args = parser.parse_args()
out = scratch_dir(args.out)
probe = out / 'guard.com'
subprocess.run(['nasm', '-f', 'bin', '-o', probe, Path(__file__).with_name('vram-guard.asm')],
               check=True)
sector, files = system_files(args.image, ['VRAM.COM', 'BASIC.COM', 'CLS.COM', 'VZ.COM', 'JFP.COM'])
files.append(('GUARD.COM', probe.read_bytes(), 32))
batch = []
if args.model == 'va2':
    files[3] = ('CONFIG.SYS', files[3][1] + b'\r\nINSTALL=JFP.COM FEP\r\nINSTALL=VRAM.COM\r\n', 32)
else:
    batch += ['JFP FEP', 'VRAM']
# The second JFP command confirms the preinitialized session survived
# takeover (it refreshes the user table without running ResJFP again).
batch += ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END', 'GUARD HIGH', 'GUARD SET',
          'IF ERRORLEVEL 1 GOTO END', 'ECHO CLEAR-FIRST']
media = disk(sector, files, batch + [':END'])
commands = [(1050, 'CLS 3'), (1270, 'CLS.COM 3'), (1510, 'GUARD'),
            (1720, 'IF NOT ERRORLEVEL 1 ECHO PLANES-OK'), (2020, 'BASIC'),
            (2240, 'BASIC /87'), (2500, 'VZ'), (2910, '')]
# VA starts VRAM in AUTOEXEC and needs more time before the first command.
if args.model == 'va':
    commands = [(frame + 900, command) for frame, command in commands]
_, screens = boot(out / args.model, args.model, media, commands, ram=640)
if screens[0].count('VRAM active: 640 + 256 = 896 KB.') != 1 or 'CONFIG.SYS' in screens[0]:
    raise SystemExit('VRAM activation failed or repeated')
if not any(msg in screens[0] for msg in ('FEP を開始しました', 'Project FEP on.')):
    raise SystemExit('JFP FEP did not start')
if screens[0].count('HIGH DOS TEXT') != 2 or 'HIGH MEMORY OK' not in screens[0]:
    raise SystemExit('High code, stack or DOS text buffer failed')
if 'CLEAR-FIRST' not in screens[0] or any(s.strip() != 'A:\\>' for s in screens[1:3]):
    raise SystemExit('CLS did not clear the text screen')
if 'PLANES-OK' not in screens[4].splitlines():
    raise SystemExit('Graphics memory markers lost')
for i in (5, 6):
    if screens[i].count('BASIC needs a reboot without VRAM.COM.') != i - 4 or not screens[i].endswith('A:\\>'):
        raise SystemExit('ROM BASIC was not refused cleanly')
if 'VZ needs a reboot without VRAM.COM.' not in screens[-1] or not screens[-1].endswith('A:\\>'):
    raise SystemExit('VZ was not refused cleanly')
print('PASS', args.model, 'CLS 3, CLS.COM 3, BASIC, BASIC /87 and VZ')
