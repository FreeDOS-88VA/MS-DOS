#!/usr/bin/env python3
"""Run DELTREE on a fresh 2HD disk, compare the entire live tree and check both FATs."""
import argparse
from pathlib import Path

from command_test import compare, disk, path, run, scratch_dir, system_files
from build import d88, FIRST_DATA, ROOT_SECTORS, SECTOR
from readfile import raw_image

TREES = [
    r'TREE\D1\D2\D3\D4\D5\D6\D7\D8\D9\DEEP.TXT',
    r'TREE\A.TXT', r'TREE\D1\B.TXT', r'TREE\D1\D2\C.TXT',
    r'A表\ソ\表.TXT', r'Ａ\Ｂ.TXT', r'WILD\KEEP.TXT',
    r'WILD\ONE.DEL', r'WILD\TWO.DEL', r'WILD\SUB.DEL\FILE',
    r'NODE\HERE\SAFE.TXT', r'NODE\OTHER.TXT', r'NODEX\OK.TXT',
    r'REAL\ROOT\SUB\SAFE.TXT', r'REAL\ROOT\KEEP.TXT', r'REAL\KEEP.TXT',
    r'REALX\OK.TXT', r'LONGNAME\KEEP.TXT', r'PROMPT\KEEP.TXT', r'ALIAS\FILE',
]
DELETED = [
    'TREE', 'A表', 'Ａ', 'NODEX', 'REALX', r'WILD\ONE.DEL',
    r'WILD\TWO.DEL', r'WILD\SUB.DEL', 'RO.TXT', 'SECRET.BIN',
    'YES.TXT', 'OTHER.TXT', 'SECOND.TXT', 'ALIAS',
]


def fixture(image):
    sector, files = system_files(image, ['DELTREE.EXE', 'SUBST.EXE', 'CHKDSK.COM'])
    files.extend([
        ('RO.TXT', b'read only', 33), ('SECRET.BIN', b'hidden system read only', 7),
        ('YES.IN', b'Y\r\n', 32), ('NO.IN', b'n\r\n', 32), ('JUNK.IN', b'Yes\r\n', 32),
        ('EOF.IN', b'', 32), ('TRUNC.IN', b'y', 32), ('TWO.IN', b'N\r\ny\r\n', 32),
        ('CTRLZ.IN', b'Y\x1a\r\n', 32), ('ZERO.IN', b'y\x00\n', 32),
        ('STOP.IN', b'N\x1aY\r\n', 32), ('BREAK.IN', b'\x03Y\r\n', 32),
    ])
    for name in ['YES.TXT', 'NO.TXT', 'FIRST.TXT', 'SECOND.TXT', 'OTHER.TXT', 'KEEP.TXT']:
        files.append((name, name.encode('ascii'), 32))
    setup = ['IF EXIST MADE.FLG GOTO TEST']
    dirs = set()
    for name in TREES:
        parts = name.split('\\')
        for n in range(1, len(parts)):
            parent = '\\'.join(parts[:n])
            if path(parent) not in dirs:
                setup.append('MD ' + parent)
                dirs.add(path(parent))
        setup.append('ECHO MARK>' + name)
    setup += ['ECHO OK>MADE.FLG', 'ECHO FIXTURE READY', 'GOTO END', ':TEST']
    tests = []
    expected = []

    def check(command, success=True):
        label = f'T{len(expected)+1:02}'
        condition = 'IF NOT ERRORLEVEL 1' if success else 'IF ERRORLEVEL 1'
        tests.extend([command, f'{condition} ECHO {label}>>A:\\RESULT.LOG'])
        expected.append((label, command))

    check('DELTREE /? >HELP.TXT')
    check('DELTREE /Q', False)
    check('DELTREE /Y', False)
    check('DELTREE /Y TREE\\')
    check('DELTREE /Y A表 Ａ')
    check(r'DELTREE /Y WILD\*.DEL')
    check('DELTREE /Y RO.TXT SECRET.BIN OTHER.TXT')
    check('DELTREE NO.TXT <NO.IN')
    check('DELTREE KEEP.TXT <JUNK.IN')
    check('DELTREE PROMPT <EOF.IN')
    check('DELTREE PROMPT <TRUNC.IN')
    check('DELTREE PROMPT <CTRLZ.IN')
    check('DELTREE PROMPT <ZERO.IN')
    check('DELTREE PROMPT <NUL')
    check('DELTREE YES.TXT <YES.IN')
    check('DELTREE FIRST.TXT SECOND.TXT <TWO.IN')
    check('DELTREE /Y LONGNAMEX', False)
    check('DELTREE /Y KEEP.TXT\\', False)
    check('DELTREE /Y NUL', False)
    check('DELTREE /Y NOFILE', False)
    # CD is internal and can leave the preceding ERRORLEVEL intact.
    tests += [r'CD NODE\HERE', r'CD >A:\CWD.LOG']
    for operand in ['.', '..', r'A:\NODE', r'A:\NODE\HERE']:
        check('DELTREE /Y ' + operand, False)
    check(r'DELTREE /Y A:\NODEX')
    tests += ['CD \\', 'CD >>CWD.LOG']
    check(r'SUBST H: A:\REAL\ROOT')
    tests += [r'CD H:\SUB', 'CD H: >>CWD.LOG']
    for operand in ['REAL', r'REAL\ROOT', r'REAL\ROOT\SUB', r'H:\SUB',
                    'H:\\', r'H:\*.*', r'REAL\ROOT\*.*']:
        check('DELTREE /Y ' + operand, False)
    check('DELTREE /Y REALX')
    check('SUBST H: /D')
    check('SUBST H: A:\\')
    check(r'DELTREE /Y H:\ALIAS')
    check(r'DELTREE /Y H:\*.*', False)
    check('SUBST H: /D')
    for operand in ['A:', 'A:\\', '\\', r'A:\*.*', 'A:*', '????????.???',
                    r'NODE\..', r'NODE\\HERE', r'.\*.*', r'NODE\..\????????.*',
                    '?*.???', 'KEEP*XXX.*']:
        check('DELTREE /Y ' + operand, False)
    check('DELTREE FIRST.TXT NO.TXT <STOP.IN')
    check('DELTREE FIRST.TXT KEEP.TXT <BREAK.IN')
    tests += ['CHKDSK A:', 'IF NOT ERRORLEVEL 1 ECHO DELTREE CHECK OK', ':END']
    return disk(sector, files, setup + tests), files, dirs, expected


def mark_directories(media):
    """Give the directories themselves read-only, hidden and system flags."""
    raw = bytearray(raw_image(media))
    targets = {b'TREE       ', b'ALIAS      '}
    for offset in range((FIRST_DATA - ROOT_SECTORS) * SECTOR, FIRST_DATA * SECTOR, 32):
        name = bytes(raw[offset:offset + 11])
        if name in targets and raw[offset + 11] & 16:
            raw[offset + 11] |= 7
            targets.remove(name)
    if targets:
        raise SystemExit(f'directory attributes not set for {targets}')
    return d88(bytes(raw), 'VA TEST')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.scratch)
    initial, originals, dirs, checks = fixture(args.image)
    media, before, old_dirs = run(out / 'prepare', args.model, initial, 2200, 'FIXTURE READY')
    wanted = {path(name): data for name, data, _ in originals}
    wanted[path('AUTOEXEC.BAT')] = before[path('AUTOEXEC.BAT')]
    wanted[path('MADE.FLG')] = b'OK\r\n'
    wanted.update((path(n), b'MARK\r\n') for n in TREES)
    compare(before, old_dirs, wanted, dirs)
    media = mark_directories(media)
    _, after, new_dirs = run(out / 'test', args.model, media, 6200, 'DELTREE CHECK OK')
    log = after.pop(path('RESULT.LOG')).decode('ascii').splitlines()
    cwd = after.pop(path('CWD.LOG')).decode('ascii').splitlines()
    if cwd != [r'A:\NODE\HERE', 'A:\\', r'H:\SUB']:
        raise SystemExit(f'wrong working directories: {cwd}')
    help_text = after.pop(path('HELP.TXT')).decode('cp932')
    print(help_text)
    if not help_text.startswith('DELTREE [/Y] ') or '/Y' not in help_text.splitlines()[-1]:
        raise SystemExit('missing help')
    if log != [label for label, command in checks]:
        print('Missing results:', [item for item in checks if item[0] not in log])
        raise SystemExit('unexpected command status')
    removed = [path(p) for p in DELETED]

    def kept(key):
        return not any(key[:len(prefix)] == prefix for prefix in removed)

    compare(after, new_dirs, {k: v for k, v in before.items() if kept(k)},
            {k for k in dirs if kept(k)})
    print('PASS', args.model, len(checks), 'status checks and exact live tree')


if __name__ == '__main__':
    main()
