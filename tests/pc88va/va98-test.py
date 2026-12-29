"""Verify temporary SW3 mapping and DOS EXEC status on disposable VA disks."""
import argparse
from pathlib import Path
import subprocess

from command_test import disk, run, scratch_dir, system_files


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
