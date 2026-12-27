#!/usr/bin/env python3
"""Exercise MOVE with two disposable VA 2HD floppies and compare their complete trees."""
import argparse
from pathlib import Path
import struct
import subprocess

from command_test import compare, disk, inspect_disk, path, run, scratch_dir, system_files
from build import compose, d88, dos_name, FIRST_DATA, ROOT_SECTORS, SECTOR, TOTAL
from readfile import raw_image

DATA = bytes(range(256)) * 35 + b'\0\x1aend'
BFILES = [
    ('BACK.BIN', DATA[::-1], 32), ('OLD.BIN', b'previous', 32),
    ('BLOCK.BIN', b'read only', 33), ('~MV000.TMP', b'user file', 32)
]
NESTED = [
    r'FROM\ONE.TXT', r'FROM\TWO.TXT', r'FROM\KEPT.TXT', r'TO\ORIG.TXT',
    r'REN\SUB\DEEP.TXT', r'ALIAS\SELF.TXT', r'ALIAS\HERE\FILE',
    r'ALIAS2\FREE.TXT', r'ACTIVE\HERE\SAFE', r'DUP\EARLY',
    r'A表\ソ.TXT', r'表\Ａ.TXT', r'表\Ｂ.TXT', r'SRC\CHILD\FILE',
]


def root_meta(media, name):
    raw = raw_image(media)
    for offset in range((FIRST_DATA - ROOT_SECTORS) * SECTOR, FIRST_DATA * SECTOR, 32):
        if raw[offset:offset+11] == dos_name(name):
            return raw[offset+11], struct.unpack_from('<HH', raw, offset+22)
    raise SystemExit(f'missing metadata for {name}')


def floppy(sector, entries):
    raw = compose(sector, entries, 'MOVE B', 0x5821, 0x20261228)
    return d88(raw, 'MOVE B')


def fixture(image):
    sector, files = system_files(image, ['MOVE.EXE', 'SUBST.EXE', 'CHKDSK.COM'])
    files += [
        ('NEW', b'new data', 32), ('OLD', b'old data', 32), ('EARLY', b'early', 32),
        ('YES.IN', b'y\r\n', 32), ('NO.IN', b'N\r\n', 32), ('BAD.IN', b'Y!\r\n', 32),
        ('EMPTY.IN', b'', 32), ('TOOLOONG.TXT', b'8 bytes', 32),
        ('HIDDEN', b'hidden', 2), ('LOCK', b'read only', 33),
        ('ITEM1', b'1', 32), ('ITEM2', b'2', 32), ('ITEM3', b'3', 32),
        ('CROSS.BIN', DATA, 32), ('REPLACE', DATA[1:], 32),
        ('ZERO', b'', 32), ('RO.BIN', DATA[2:], 33), ('~MV000.TMP', b'reserved', 32),
        ('AGAIN', b'newer', 32), ('GO', b'short move', 32),
    ]
    dirs = set()
    setup = ['IF EXIST MADE.FLG GOTO TEST']
    for name in NESTED:
        parts = name.split('\\')
        for n in range(1, len(parts)):
            parent = '\\'.join(parts[:n])
            if path(parent) not in dirs:
                setup.append('MD ' + parent)
                dirs.add(path(parent))
        setup.append('ECHO ' + parts[-1] + '>' + name)
    setup += ['ECHO OK>MADE.FLG', 'ECHO FIXTURE READY', 'GOTO END', ':TEST']
    commands, checks = [], []

    def check(cmd, ok=True):
        label = f'T{len(checks)+1:02}'
        condition = 'IF NOT ERRORLEVEL 1' if ok else 'IF ERRORLEVEL 1'
        commands.extend([cmd, f'{condition} ECHO {label}>>A:\\RESULT.LOG'])
        checks.append((label, cmd))

    check('MOVE /? >HELP.TXT')
    for args in ['EARLY', '/X EARLY TO', 'EARLY MISSING TO', 'EARLY,MISSING TO',
                 'EARLY,DUP\\EARLY TO', 'EARLY,,NEW TO', 'EARLY,NEW OLD',
                 'EARLY EVERLONGX', 'TOOLOONGX.TXT TO', 'EARLY NUL', 'EARLY TO\\*.*',
                 'EARLY LOCK', 'EARLY HIDDEN', 'HIDDEN TO', 'EARLY EARLY', 'EARLY A:\\',
                 'SRC SRC\\CHILD', 'SRC,SRC\\CHILD\\FILE TO', 'REN B:\\NEW',
                 'EARLY,REN TO', 'EARLY,REN NEVER',
                 'EARLY B:\\BLOCK.BIN']:
        check('MOVE /Y ' + args, False)
    check(r'SUBST H: A:\ALIAS')
    check(r'MOVE /Y H:\SELF.TXT ALIAS\SELF.TXT', False)
    check('MOVE /Y ALIAS OTHER', False)
    check(r'MOVE /Y ALIAS2\FREE.TXT H:\MOVED.TXT')
    commands += [r'CD H:\HERE', r'CD H: >CWD.LOG']
    check(r'MOVE /Y ALIAS\HERE DENIED', False)
    check('SUBST H: /D')
    commands += [r'CD ACTIVE\HERE', r'CD >>A:\CWD.LOG']
    check(r'MOVE /Y A:\ACTIVE A:\DENIED', False)
    commands += ['CD \\']
    check('MOVE NEW OLD <NO.IN')
    check('MOVE /-Y NEW OLD <BAD.IN')
    check('MOVE /Y /-Y NEW OLD <EMPTY.IN')
    check('MOVE /-Y NEW OLD <YES.IN')
    check('MOVE /-Y /Y AGAIN OLD <NO.IN')
    check(r'MOVE FROM\ONE.TXT , FROM\TWO.TXT TO')
    check('MOVE ITEM? REJECT <NO.IN', False)
    check('MOVE /Y ITEM? PARENT\\CHILD')
    check('MOVE REN RENAMED')
    check('MOVE GO TO\\CHANGED')
    check(r'MOVE 表\Ｂ.TXT 表\改.TXT')
    check(r'MOVE A表\ソ.TXT B:\表.TXT')
    check('MOVE CROSS.BIN B:\\')
    check(r'MOVE /Y REPLACE B:\OLD.BIN')
    check(r'MOVE RO.BIN B:\RO2.BIN')
    check(r'MOVE ZERO B:\EMPTY')
    check(r'MOVE B:\BACK.BIN A:\FROMB.BIN')
    commands += ['CHKDSK B:', 'IF ERRORLEVEL 1 GOTO END', 'CHKDSK A:',
                 'IF NOT ERRORLEVEL 1 ECHO MOVE CHECK OK', ':END']
    return disk(sector, files, setup + commands), files, dirs, checks, sector


def move_suite(image, out, model):
    initial, originals, dirs, checks, sector = fixture(image)
    media, before, old_dirs = run(out / 'prepare', model, initial, 1900, 'FIXTURE READY')
    wanted = {path(n): b for n, b, _ in originals}
    wanted[path('AUTOEXEC.BAT')] = before[path('AUTOEXEC.BAT')]
    wanted[path('MADE.FLG')] = b'OK\r\n'
    for n in NESTED:
        wanted[path(n)] = path(n)[-1] + b'\r\n'
    compare(before, old_dirs, wanted, dirs)
    other = floppy(sector, BFILES)
    a, after, new_dirs = run(out / 'move', model, media, 6500, 'MOVE CHECK OK', other)
    b_image = out / 'move/second.d88'
    b_files, b_dirs = inspect_disk(b_image)
    log = after.pop(path('RESULT.LOG')).decode('ascii').splitlines()
    if log != [label for label, _ in checks]:
        raise SystemExit(f'missing results: {[c for c in checks if c[0] not in log]}')
    text = after.pop(path('HELP.TXT')).decode('cp932')
    if not text.startswith('MOVE [/Y | /-Y] ') or '/-Y' not in text.splitlines()[-1]:
        raise SystemExit(f'wrong help: {text!r}')
    cwd = after.pop(path('CWD.LOG')).decode('ascii').splitlines()
    if cwd != [r'H:\HERE', r'A:\ACTIVE\HERE']:
        raise SystemExit(f'wrong working directories: {cwd}')
    for old, new in [(r'ALIAS2\FREE.TXT', r'ALIAS\MOVED.TXT'),
                     ('NEW', 'OLD'), ('AGAIN', 'OLD'), (r'FROM\ONE.TXT', r'TO\ONE.TXT'),
                     (r'FROM\TWO.TXT', r'TO\TWO.TXT'), ('GO', r'TO\CHANGED'),
                     (r'REN\SUB\DEEP.TXT', r'RENAMED\SUB\DEEP.TXT'),
                     (r'表\Ｂ.TXT', r'表\改.TXT')]:
        wanted[path(new)] = wanted.pop(path(old))
    dirs -= {path('REN'), path(r'REN\SUB')}
    dirs.update(map(path, ['RENAMED', r'RENAMED\SUB', 'PARENT', r'PARENT\CHILD']))
    for name in ['ITEM1', 'ITEM2', 'ITEM3']:
        wanted[path('PARENT\\CHILD\\' + name)] = wanted.pop(path(name))
    expected_b = {path(n): data for n, data, _ in BFILES}
    for old, new in [(r'A表\ソ.TXT', '表.TXT'), ('CROSS.BIN', 'CROSS.BIN'),
                     ('REPLACE', 'OLD.BIN'), ('RO.BIN', 'RO2.BIN'), ('ZERO', 'EMPTY')]:
        expected_b[path(new)] = wanted.pop(path(old))
        if old.isascii() and root_meta(media, old) != root_meta(b_image.read_bytes(), new):
            raise SystemExit(f'attributes or timestamp changed for {new}')
    wanted[path('FROMB.BIN')] = expected_b.pop(path('BACK.BIN'))
    if root_meta(other, 'BACK.BIN') != root_meta(a, 'FROMB.BIN'):
        raise SystemExit('attributes or timestamp changed for FROMB.BIN')
    compare(after, new_dirs, wanted, dirs)
    compare(b_files, b_dirs, expected_b, set())
    print('PASS', model, len(checks), 'status checks, exact A and B trees, attributes and times')


def full_suite(image, out, model, free):
    sector, files = system_files(image, ['MOVE.EXE', 'CHKDSK.COM'])
    files.extend([('KEEP.BIN', DATA, 32), ('ALSO.BIN', DATA[::-1], 33)])
    # Fill all but one or five clusters. Each copy needs nine.
    filler = b'x' * ((TOTAL - FIRST_DATA - 1 - free) * SECTOR)
    other = floppy(sector, [('OLD.BIN', b'original', 32), ('FILL.BIN', filler, 32)])
    media = disk(sector, files, [
        r'MOVE /Y KEEP.BIN B:\OLD.BIN', 'IF NOT ERRORLEVEL 1 GOTO END',
        r'MOVE /Y ALSO.BIN B:\NEW.BIN', 'IF NOT ERRORLEVEL 1 GOTO END',
        'CHKDSK B:', 'IF NOT ERRORLEVEL 1 ECHO FULL CHECK OK', ':END'])
    dest = out / f'full-{free}'
    a, after, dirs = run(dest, model, media, 2400, 'FULL CHECK OK', other)
    expected = {path(n): data for n, data, _ in files}
    expected[path('AUTOEXEC.BAT')] = after[path('AUTOEXEC.BAT')]
    compare(after, dirs, expected, set())
    for name in ['KEEP.BIN', 'ALSO.BIN']:
        if root_meta(a, name) != root_meta(media, name):
            raise SystemExit(f'source changed: {name}')
    second = dest / 'second.d88'
    files_b, dirs_b = inspect_disk(second)
    compare(files_b, dirs_b, {path('OLD.BIN'): b'original', path('FILL.BIN'): filler}, set())
    # Verify that the second case reached the data write before failing.
    if free == 5 and raw_image(second.read_bytes())[-5*SECTOR:-SECTOR] != DATA[::-1][:4096]:
        raise SystemExit('expected one complete chunk in the freed staging area')
    print('PASS', model, free, 'clusters free, original files retained, no leaked clusters')


def assign_suite(image, out, model):
    """ASSIGN maps once per DOS call. Check both the mapping and the result."""
    sector, files = system_files(image, ['MOVE.EXE', 'ASSIGN.COM', 'SUBST.EXE'])
    files += [('DUP.BIN', b'AAA', 32), ('IN.BIN', b'unchanged', 32)]
    other = floppy(sector, [('DUP.BIN', b'BBB', 32), ('ONCE.BIN', DATA, 32)])
    media = disk(sector, files, [
        'MD ALIAS', r'SUBST H: A:\ALIAS', 'ASSIGN H=B',
        r'MOVE /Y H:\ONCE.BIN A:\SINGLE.BIN', 'IF ERRORLEVEL 1 GOTO END',
        'ASSIGN H=B B=A', r'TYPE H:\DUP.BIN >H.LOG', r'TYPE B:\DUP.BIN >B.LOG',
        r'MOVE /Y H:\DUP.BIN A:\NEW.BIN', 'IF NOT ERRORLEVEL 1 GOTO END',
        r'MOVE /Y A:\IN.BIN H:\DST.BIN', 'IF NOT ERRORLEVEL 1 GOTO END',
        'ASSIGN', 'SUBST H: /D', 'ECHO ASSIGN CHECK OK', ':END'])
    _, after, dirs = run(out / 'assign', model, media, 2900, 'ASSIGN CHECK OK', other)
    expected = {path(n): data for n, data, _ in files}
    expected.update({path('AUTOEXEC.BAT'): after[path('AUTOEXEC.BAT')],
                     path('H.LOG'): b'BBB', path('B.LOG'): b'AAA', path('SINGLE.BIN'): DATA})
    compare(after, dirs, expected, {path('ALIAS')})
    files_b, dirs_b = inspect_disk(out / 'assign/second.d88')
    compare(files_b, dirs_b, {path('DUP.BIN'): b'BBB'}, set())
    print('PASS', model, 'single ASSIGN, chained source and destination refused')


def fault_suite(image, out, model):
    probe = out / 'MOVEFAIL.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('MOVEFAIL.NAS'),
                    '-o', probe], check=True)
    sector, files = system_files(image, ['MOVE.EXE', 'CHKDSK.COM'])
    files.extend([('MOVEFAIL.COM', probe.read_bytes(), 32), ('SRC.BIN', DATA, 32),
                  ('RO.BIN', DATA[::-1], 33), ('OLD.BIN', b'old A', 32)])
    other = floppy(sector, [('OLD.BIN', b'old B', 32), ('HOLD.BIN', b'old copy', 32),
                            ('~MV000.TMP', b'user file', 32)])
    media = disk(sector, files, [
        'MOVEFAIL', 'IF ERRORLEVEL 1 GOTO END', 'CHKDSK B:', 'IF ERRORLEVEL 1 GOTO END',
        'CHKDSK A:', 'IF NOT ERRORLEVEL 1 ECHO FAULT CHECK OK', ':END'])
    a, after, dirs = run(out / 'fault', model, media, 3450, 'FAULT CHECK OK', other)
    expected = {path(n): data for n, data, _ in files}
    expected[path('AUTOEXEC.BAT')] = after[path('AUTOEXEC.BAT')]
    compare(after, dirs, expected, set())
    second = out / 'fault/second.d88'
    b_files, b_dirs = inspect_disk(second)
    compare(b_files, b_dirs, {path('OLD.BIN'): b'old B', path('HOLD.BIN'): DATA[::-1],
            path('~MV000.TMP'): b'user file', path('~MV002.TMP'): b'old copy'}, set())
    original = root_meta(media, 'RO.BIN')
    if root_meta(a, 'RO.BIN') != original or root_meta(second.read_bytes(), 'HOLD.BIN') != original:
        raise SystemExit('read-only source or published copy lost its attributes or timestamp')
    print('PASS', model, 'two rollback renames, early EOF, growth, denied source removal')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.scratch)
    move_suite(args.image, out, args.model)
    for free in (1, 5):
        full_suite(args.image, out, args.model, free)
    assign_suite(args.image, out, args.model)
    fault_suite(args.image, out, args.model)


if __name__ == '__main__':
    main()
