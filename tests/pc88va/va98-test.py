"""Verify temporary SW3, keyboard and I/O handling on disposable VA disks."""
import argparse
from pathlib import Path
import subprocess

from command_test import disk, inspect_disk, path, run, scratch_dir, system_files
from keyboard_test import Keyboard


def quickc(sector, files, root, model):
    probe = root / 'QTEST.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('N2PROBE.NAS'),
                    '-o', probe], check=True)
    commands = [
        'QTEST >BEFORE.BIN',
        'VA98 /QC ABSENT.EXE HELLO.C',
        'IF ERRORLEVEL 2 GOTO END', 'IF NOT ERRORLEVEL 1 GOTO END',
        'QTEST >MISSING.BIN',
        'VA98 /QC VA98.COM /QC QTEST.COM HELLO.C X',
        'IF ERRORLEVEL 2 GOTO END', 'IF NOT ERRORLEVEL 1 GOTO END',
        'QTEST >NESTED.BIN',
        'VA98 /qc QTEST.COM HELLO.C X',
        'IF ERRORLEVEL 43 GOTO END', 'IF NOT ERRORLEVEL 42 GOTO END',
        'QTEST >AFTER.BIN', 'ECHO QC OK', ':END',
    ]
    out = root / 'qc'
    keys = Keyboard(2100)
    keys.keys('A', delay=700)
    media = disk(sector, files + [(probe.name, probe.read_bytes(), 32)], commands)
    _, shots = keys.run(out, model, media, ram=640)
    if ('VA98 /QC is already active.' not in shots['boot'].splitlines()
            or not shots['boot'].endswith('QC READY')
            or 'QC OK' not in shots['end'].splitlines()):
        raise SystemExit('QuickC probe failed, see ' + str(out / 'screens.txt'))
    contents, _ = inspect_disk(out / 'boot.d88')
    before = contents[path('BEFORE.BIN')]
    if len(before) != 16 or any(contents[path(name + '.BIN')] != before
                                for name in ('MISSING', 'NESTED', 'AFTER')):
        raise SystemExit('VA98 left changed vectors or active I/O traps')
    print(f'PASS {model} /QC arguments, keyboard, GDC, cleanup')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=('va', 'va2'))
    args = parser.parse_args()
    root = scratch_dir(args.scratch)
    sector, files = system_files(args.image, ['VA98.COM'])
    probe = root / 'PROBE.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('N1PROBE.NAS'),
                    '-o', probe], check=True)
    files.append((probe.name, probe.read_bytes(), 32))
    quickc(sector, files, root, args.model)
    for ram in (640, 512):
        commands = ['VA98 /?', 'IF ERRORLEVEL 1 GOTO END',
                    'PROBE S', 'IF ERRORLEVEL 1 GOTO END',
                    'VA98 PROBE.COM EXTRA', 'IF ERRORLEVEL 2 GOTO END',
                    'IF NOT ERRORLEVEL 1 GOTO END',
                    'VA98 ABSENT.COM', 'IF ERRORLEVEL 2 GOTO END',
                    'IF NOT ERRORLEVEL 1 GOTO END',
                    'PROBE C', 'IF ERRORLEVEL 1 GOTO END', 'VA98 PROBE.COM']
        if ram == 640:
            commands += ['IF ERRORLEVEL 43 GOTO END', 'IF NOT ERRORLEVEL 42 GOTO END']
        else:
            commands += ['IF NOT ERRORLEVEL 1 GOTO END', 'IF ERRORLEVEL 2 GOTO END']
        commands += ['PROBE C', 'IF ERRORLEVEL 1 GOTO END', 'ECHO VA98 OK', ':END']
        run(root / str(ram), args.model, disk(sector, files, commands), 1800,
            'VA98 OK', ram=ram)
        screen = (root / str(ram) / 'screens.txt').read_text()
        message = ('VA98 could not run the program.' if ram == 640 else
                   'VA98 requires 640 KB of conventional memory.')
        if screen.count(message) != (1 if ram == 640 else 2):
            raise SystemExit('unexpected VA98 diagnostic')
        print(f'PASS {args.model} {ram} KiB')


if __name__ == '__main__':
    main()
