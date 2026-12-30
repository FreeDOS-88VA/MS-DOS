"""Verify VA98 launch and resident hooks on disposable VA disks."""
import argparse
from pathlib import Path
import subprocess

from command_test import disk, inspect_disk, path, run, scratch_dir, system_files
from keyboard_test import Keyboard


def fep(sector, files, root, model):
    commands = []
    for command, code in [
            ('FTEST SNAP >PRE.BIN', 0),
            ('VA98 ABSENT.COM', 1),
            ('FTEST SNAP >MISSING.BIN', 0),
            ('VA98 FTEST.COM CHECK', 42),
            ('FTEST SNAP >POST.BIN', 0),
            ('VA98 FTEST.COM CHECK', 42),
            ('FTEST SNAP >AGAIN.BIN', 0),
            ('VA98 /R', 0),
            ('FTEST SR >ACTIVE.BIN', 0),
            ('VA98 /U', 0),
            ('FTEST SNAP >REMOVED.BIN', 0),
            ('FTEST INSTALL', 0),
            ('FTEST SNAP >DRIVER.BIN', 0),
            ('VA98 FTEST.COM LIVE', 42),
            ('FTEST LIVE', 42),
            ('FTEST SNAP >FINAL.BIN', 0)]:
        commands.extend([command, f'IF ERRORLEVEL {code + 1} GOTO END'])
        if code:
            commands.append(f'IF NOT ERRORLEVEL {code} GOTO END')
    commands.extend(['ECHO FEP OK', ':END'])
    out = root / 'fep'
    _, contents, _ = run(out, model, disk(sector, files, commands), 4000,
                         'FEP OK', ram=640)
    before = contents[path('PRE.BIN')]
    driver = contents[path('DRIVER.BIN')]
    if len(before) != 6 or any(contents[path(n + '.BIN')] != before for n in
                               ('MISSING', 'POST', 'AGAIN', 'ACTIVE', 'REMOVED')):
        raise SystemExit('VA98 left INT 6Fh, the memory bank or SW3 changed')
    if len(driver) != 6 or driver[:4] == before[:4] or contents[path('FINAL.BIN')] != driver:
        raise SystemExit('VA98 changed an existing INT 6Fh handler')
    print(f'PASS {model} FEP modes, raw input, graphics, cleanup and existing driver')


def kana(sector, files, root, model):
    commands = ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END', 'VA98 KTEST.COM',
                'IF ERRORLEVEL 43 GOTO END', 'IF NOT ERRORLEVEL 42 GOTO END',
                'ECHO KANA OK', ':END']
    keys = Keyboard(1400)
    keys.keys('ZENKAKU', *'NIHONGO', 'SPACE', 'RETURN', 'ZENKAKU', delay=48)
    keys.keys('B', delay=450)
    out = root / 'kana'
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640)
    if 'KANA OK' not in shots['end'].splitlines():
        raise SystemExit('VA98 kana probe failed, see ' + str(out / 'screens.txt'))
    print(f'PASS {model} kana conversion, commit and return to ASCII')


def quickc(sector, files, root, model):
    commands = [
        'QTEST >BEFORE.BIN',
        'VA98 ABSENT.EXE HELLO.C',
        'IF ERRORLEVEL 2 GOTO END', 'IF NOT ERRORLEVEL 1 GOTO END',
        'QTEST >MISSING.BIN',
        'VA98 VA98.COM QTEST.COM HELLO.C X',
        'IF ERRORLEVEL 2 GOTO END', 'IF NOT ERRORLEVEL 1 GOTO END',
        'QTEST >NESTED.BIN',
        'VA98 QTEST.COM HELLO.C X',
        'IF ERRORLEVEL 43 GOTO END', 'IF NOT ERRORLEVEL 42 GOTO END',
        'QTEST >AFTER.BIN', 'ECHO QC OK', ':END',
    ]
    out = root / 'qc'
    keys = Keyboard(1650)
    keys.keys('A', delay=400)
    media = disk(sector, files, commands)
    _, shots = keys.run(out, model, media, ram=640)
    if ('VA98 wrapper already active.' not in shots['boot'].splitlines()
            or not shots['boot'].endswith('QC READY')
            or 'QC OK' not in shots['end'].splitlines()):
        raise SystemExit('QuickC probe failed, see ' + str(out / 'screens.txt'))
    contents, _ = inspect_disk(out / 'boot.d88')
    before = contents[path('BEFORE.BIN')]
    if len(before) != 30 or any(contents[path(name + '.BIN')] != before
                                for name in ('MISSING', 'NESTED', 'AFTER')):
        raise SystemExit('VA98 left changed vectors or active I/O traps')
    print(f'PASS {model} arguments, keyboard, GDC, cleanup')


def msc(sector, files, root, model):
    commands = []
    for command, code in [
            ('MTEST INSTALL', 0),
            ('VA98 /MSC MTEST.COM /L', 1),
            ('VA98 /qc MTEST.COM /L', 1),
            ('VA98 /MSCX MTEST.COM /L', 1),
            ('VA98 ABSENT.EXE /L', 1),
            ('MTEST CHECK', 0),
            ('VA98 VA98.COM MTEST.COM /L', 1),
            ('MTEST CHECK', 0),
            ('VA98 MTEST.COM /L', 42),
            ('MTEST CHECK', 0),
            ('VA98 /R', 0),
            ('MTEST /L', 42),
            ('MTEST ARM', 0),
            ('MTEST VERIFY', 0),
            ('VA98 MTEST.COM /L', 1),
            ('MTEST /L', 42),
            ('VA98 /U', 0),
            ('MTEST CHECK', 0),
            ('VA98 /R', 0),
            ('MTEST HOOK', 0),
            ('VA98 /U', 1),
            ('MTEST /L', 42)]:
        commands.extend([command, f'IF ERRORLEVEL {code + 1} GOTO END'])
        if code:
            commands.append(f'IF NOT ERRORLEVEL {code} GOTO END')
    commands.extend(['ECHO MSC OK', ':END'])
    run(root / 'msc', model, disk(sector, files, commands), 4500, 'MSC OK', ram=640)
    print(f'PASS {model} timer callback, chaining, exclusion and cleanup')


def resident(sector, files, root, model):
    # Every diagnostic is checked via DOS ERRORLEVEL, independently
    # of screen scrolling and language. End with a deliberate conflict.
    commands = []

    def check(command, code=0):
        commands.extend([command, f'IF ERRORLEVEL {code + 1} GOTO END'])
        if code:
            commands.append(f'IF NOT ERRORLEVEL {code} GOTO END')

    check('VA98 /S', 1)
    check('VA98 /U', 1)
    check('QTEST >PRE.BIN')
    check('VA98 /r >INSTALL.LOG')
    check('QTEST HANDLES')
    check('QTEST >ACTIVE.BIN')
    check('VA98 /s')
    check('VA98 /R', 1)
    check('VA98 ABSENT.COM', 1)
    check('QTEST HELLO.C X', 42)
    check('VA98 /u')
    check('VA98 /S', 1)
    check('QTEST >POST.BIN')
    check('VA98 /R')
    check('VA98 /U')
    check('QTEST >AGAIN.BIN')
    check('VA98 /R')
    check('QTEST HOOK')
    check('VA98 /U', 1)
    check('QTEST HELLO.C X', 42)
    commands.extend(['ECHO RESIDENT OK', ':END'])
    out = root / 'resident'
    keys = Keyboard(1800)
    keys.keys('A', delay=1500)
    keys.shot('guard')
    keys.keys('A', delay=400)
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640)
    if (not all(shots[name].endswith('QC READY') for name in ('boot', 'guard'))
            or shots['boot'].count('VA98 already resident.') != 2
            or 'VA98 vectors or owner changed.' not in shots['guard'].splitlines()
            or 'RESIDENT OK' not in shots['end'].splitlines()):
        raise SystemExit('resident check failed, see ' + str(out / 'screens.txt'))
    contents, _ = inspect_disk(out / 'boot.d88')
    before = contents[path('PRE.BIN')]
    active = contents[path('ACTIVE.BIN')]
    if (len(active) != 30 or any(active[i:i+4] == before[i:i+4] for i in range(0, 24, 4))
            or active[26:28] != before[26:28]
            or int.from_bytes(active[-2:], 'little') >= int.from_bytes(before[-2:], 'little')):
        raise SystemExit('VA98 /R did not install cleanly')
    if len(before) != 30 or any(contents[path(n + '.BIN')] != before
                                for n in ('POST', 'AGAIN')):
        raise SystemExit('VA98 /U did not restore state or available memory')
    print(f'PASS {model} install, status, use, remove, repeat and guard')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=('va', 'va2'))
    args = parser.parse_args()
    root = scratch_dir(args.scratch)
    sector, files = system_files(args.image, ['VA98.COM', 'JFP.COM'])
    for name, source in [('PROBE.COM', 'N1PROBE.NAS'), ('QTEST.COM', 'N2PROBE.NAS'),
                         ('MTEST.COM', 'N6PROBE.NAS'), ('FTEST.COM', 'N11PROBE.NAS'),
                         ('KTEST.COM', 'N15PROBE.NAS')]:
        probe = root / name
        subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name(source),
                        '-o', probe], check=True)
        files.append((name, probe.read_bytes(), 32))
    kana(sector, files, root, args.model)
    fep(sector, files, root, args.model)
    msc(sector, files, root, args.model)
    quickc(sector, files, root, args.model)
    resident(sector, files, root, args.model)
    for ram in (640, 512):
        commands = ['VA98 /?', 'IF ERRORLEVEL 1 GOTO END',
                    'PROBE S', 'IF ERRORLEVEL 1 GOTO END',
                    'VA98 /? EXTRA', 'IF ERRORLEVEL 2 GOTO END',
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
