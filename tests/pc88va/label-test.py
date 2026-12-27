#!/usr/bin/env python3
"""Check each LABEL operation on disposable 2HD media and read the final FATs."""
import argparse
from pathlib import Path
import subprocess

from command_test import boot, compare, disk, inspect_disk, path, run, scratch_dir, system_files
from build import compose, d88, FIRST_DATA, ROOT_SECTORS, SECTOR
from readfile import raw_image

PAYLOAD = b'ordinary file with the label name\0\x1a' + bytes(range(256))*6


def check(ok, error):
    if not ok:
        raise SystemExit(error)


def probe(out, name, *options):
    target = out / name
    subprocess.run(['nasm', '-f', 'bin', *options, '-o', target,
                    Path(__file__).with_name('LABELERR.NAS')], check=True)
    return name, target.read_bytes(), 32


def volume(media):
    raw = raw_image(media)
    root = (FIRST_DATA - ROOT_SECTORS) * SECTOR
    return [raw[o:o+11] for o in range(root, FIRST_DATA*SECTOR, 32)
            if raw[o] not in (0, 0xe5) and raw[o+11] & 8]


def labels(image, out, model):
    sector, files = system_files(image, ['LABEL.COM', 'SUBST.EXE', 'ASSIGN.COM', 'CHKDSK.COM'])
    files += [probe(out, 'LABVIEW.COM', '-DSHOW'), probe(out, 'LABELERR.COM'),
              ('CHECK.TXT', b'DRIVE A', 32)]
    second = d88(compose(sector, [('TRIAL', PAYLOAD, 32), ('CHECK.TXT', b'DRIVE B', 32)],
                         'OLD VOLUME', 0x5821, 0x00112233), 'LABEL B')
    commands, expectations = [], []
    current = 'OLD VOLUME'

    def case(command, new=None, ok=True, stdin=None):
        nonlocal current
        key = f'L{len(expectations):02}'
        if stdin is not None:
            files.append((key + '.IN', stdin, 32))
            command += ' <' + key + '.IN'
        condition = 'IF NOT ERRORLEVEL 1' if ok else 'IF ERRORLEVEL 1'
        commands.extend([f'{command} >{key}.LOG', f'{condition} ECHO {key}>>OK.TXT',
                         'LABVIEW >>IDS.BIN'])
        if new is not None:
            current = new
        expectations.append((key, command, current))

    case('LABEL /?')
    case('LABEL B: TRIAL', 'TRIAL', stdin=b'UNWANTED\r\n')
    case('LABEL b:  ABC DEF GHI', 'ABC DEF GHI')
    case('LABEL B:ABCDEFGHIJK', 'ABCDEFGHIJK')
    case('LABEL B:ABCDEFGHIJKL', ok=False, stdin=b'WRONG\r\n')
    for bad in ['?', 'BAD*', 'BAD.NAME', 'C:OTHER', r'BAD\NAME', 'AB"C', '1234567890表']:
        case('LABEL B:' + bad, ok=False, stdin=b'WRONG\r\n')
    case('LABEL Z:INVALID', ok=False)
    case('LABEL B:藹ABC', '藹ABC')
    case('LABEL B:123456表ＡX', '123456表ＡX')
    case('LABEL B:123456789表', '123456789表')
    case('LABEL B:ABCDEFG表AB', 'ABCDEFG表AB')
    for data in (b'', b'\r\n', b'\n', b'\r\nYES\r\n', b'\nY!\n', b'\r\n\x03Y\r\n',
                 b'  \x1aY\r\n', b'\r\nY\x1a', b'A\x81\r\n', b'A\x81\x7f\n',
                 b'A\x00B\n', b'A'*130+b'\r\n'):
        case('LABEL B:', ok=False, stdin=data)
    case('LABEL B:', stdin=b'\r\n n \r\n')
    case('LABELERR R')           # a read error on handle zero
    case('LABELERR D')           # FCB delete fails
    case('LABELERR F')           # create fails, old label must be recreated
    case('LABELERR C', 'NEWLABEL')  # close fails after creation
    case('LABELERR B', '')       # create and rollback both fail
    case('LABEL B:', '', stdin=b'\r\n')
    case('LABEL B:', 'PARTIAL', stdin=b'partial')
    case('LABEL B:', '', stdin=b'\nY\n')
    case('LABEL B:', 'OLD NAME', stdin=b'old name\r\n')
    case('LABEL B:', '', stdin=b'\r\ny\r\n')
    case('LABEL B:FINAL', 'FINAL')
    commands += ['MD ALIAS', r'SUBST H: A:\ALIAS', 'ECHO MAPPED>ALIAS\\OK',
                 r'TYPE H:\OK >SUB.LOG']
    case('LABEL H:SUBSTED', ok=False)
    commands += ['ASSIGN H=B', r'TYPE H:\CHECK.TXT >ASSIGN.LOG']
    case('LABEL H:ASSIGNED', ok=False)
    commands += ['ASSIGN', 'SUBST H: /D', 'ASSIGN B=A', r'TYPE B:\CHECK.TXT >DIRECT.LOG']
    # The reporting FCB is mapped too. This is A's label until ASSIGN resets.
    case('LABEL B:ASSIGNED', 'VA TEST', ok=False)
    commands += ['ASSIGN', 'CHKDSK B: >DISK.LOG', 'IF ERRORLEVEL 1 GOTO END',
                 'CHKDSK A: >BOOT.LOG', 'IF NOT ERRORLEVEL 1 ECHO LABEL CHECK OK', ':END']
    media = disk(sector, files, commands)
    result, after, _ = run(out / 'batch', model, media, 7200, 'LABEL CHECK OK', second)
    check(volume(result) == [b'VA TEST    '], f'wrong drive changed {volume(result)}')
    check(after[path('SUB.LOG')] == b'MAPPED\r\n' and after[path('ASSIGN.LOG')] == b'DRIVE B'
          and after[path('DIRECT.LOG')] == b'DRIVE A', 'alias setup')
    status = after[path('OK.TXT')].decode().splitlines()
    ids = after[path('IDS.BIN')]
    check(len(ids) == 11 * len(expectations), 'missing LABEL result')
    faults = []
    for i, (key, command, label) in enumerate(expectations):
        actual = ids[i*11:i*11+11]
        old = label.encode('cp932').ljust(11) if label else bytes(11)
        ok = key in status
        print(key, command, 'status OK' if ok else 'status WRONG', actual, flush=True)
        if not ok or actual != old:
            faults.append((key, command, old, actual, ok))
        data = after[path(key + '.LOG')]
        check(b'LABEL: ' not in data, 'diagnostic on stdout')
        if i == 0:
            check(b'LABEL [' in data and b'11' in data, 'help text')
    check(not faults, faults)
    screen = (out / 'batch/screens.txt').read_text()
    check('LABEL: Cannot restore' in screen or 'LABEL: 元のボリュームラベルを復元' in screen,
          'missing rollback diagnostic')
    check(screen.count('SUBST') == 3, 'missing alias diagnostic')
    disk_b = out / 'batch/second.d88'
    compare(*inspect_disk(disk_b), {path('TRIAL'): PAYLOAD, path('CHECK.TXT'): b'DRIVE B'}, set())
    check(volume(disk_b.read_bytes()) == [b'FINAL      '], 'root label')
    # VAIO provides get-media-ID only. The DOS directory label can change,
    # while every byte of the boot sector and both FATs stays intact.
    before = raw_image(second)
    raw = raw_image(disk_b.read_bytes())
    root = (FIRST_DATA - ROOT_SECTORS) * SECTOR
    check(raw[:root] == before[:root] and raw[root+32:] == before[root+32:],
          'unexpected changes outside the original volume entry')
    print(f'PASS {model} {len(expectations)} labels and status codes', flush=True)


def interactive(image, out, model):
    sector, files = system_files(image, ['LABEL.COM'])
    enter = ('key-tap RETURN 3',)
    commands = [(1150, 'LABEL'), (1720, 'TRIAL'), (2270, 'LABEL A:'), (2880, enter),
                (3300, 'n'), (3830, 'VOL A:'), (4430, 'LABEL'), (4980, enter),
                (5380, 'y'), (5920, 'VOL A:'), (6480, '')]
    result, screens = boot(out / 'interactive', model, disk(sector, files, []), commands)
    check(all('Y/N' in screens[i] for i in (4, 8)), 'confirmation missing')
    check('TRIAL' in screens[6].split('VOL A:')[-1] and screens[-1].endswith('A:\\>'),
          'label was not kept on N or command did not finish')
    check(not volume(result), 'label was not removed on Y')
    inspect_disk(out / 'interactive/boot.d88')
    print('PASS', model, 'CON input, decline then confirm deletion', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=('va', 'va2'))
    args = parser.parse_args()
    out = scratch_dir(args.scratch)
    labels(args.image, out, args.model)
    interactive(args.image, out, args.model)


if __name__ == '__main__':
    main()
