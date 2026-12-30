"""Exercise the full-screen VA editor on disposable FAT12 disks."""
import argparse
from pathlib import Path

from command_test import (FIRST_DATA, TOTAL, SECTOR, disk, inspect_disk, path,
                          scratch_dir, system_files)
from keyboard_test import Keyboard


def run(image, out, model, keys, text, expected, full=False):
    sector, files = system_files(image, ['JFP.COM', 'KEDIT.EXE'])
    files.append(('TEST.TXT', text, 32))
    if full:
        clusters = TOTAL - FIRST_DATA - 1 - sum((len(b) + SECTOR - 1) // SECTOR
                                                for _, b, _ in files)
        files.append(('FILL.BIN', b'F' * (clusters * SECTOR), 32))
    _, shots = keys.run(out, model, disk(sector, files, []))
    actual, dirs = inspect_disk(out / 'boot.d88')
    if dirs or set(actual) != {path(n) for n, _, _ in files} | {path('AUTOEXEC.BAT')}:
        raise SystemExit(f'Unexpected disk contents {list(actual)}')
    for name, contents, _ in files:
        if actual[path(name)] != (expected if name == 'TEST.TXT' else contents):
            raise SystemExit(f'{out}: wrong saved data in {name}')
    if not shots['end'].endswith('A:\\>'):
        raise SystemExit(f'{out}: failed to return to COMMAND')
    return shots


def basic(image, out, model):
    p = Keyboard()
    p.line('KEDIT TEST.TXT', 950)
    p.keys('F1', delay=440)
    p.shot('help')
    p.keys('CTRL+G', delay=440)
    p.keys('CTRL+R', 'A', 'RETURN', 'B', 'RETURN', delay=110)
    p.shot('replace')
    p.keys('CTRL+A', 'CTRL+N', 'RIGHT', 'CTRL+C', 'CTRL+E', 'CTRL+V', delay=100)
    p.shot('pasted')
    p.keys('CTRL+U', 'RETURN', 'Z', delay=140)
    p.shot('edit')
    p.keys('CTRL+S', 'CTRL+Q', delay=550)
    p.line('KEDIT TEST.TXT', 950)
    p.shot('reopen')
    p.keys('CTRL+Q', delay=480)
    shots = run(image, out, model, p, b'a1a\n', b'b1b\r\nz\r\n')
    if ('KEDIT Help' not in shots['help'] or 'KEDIT TEST.TXT' not in shots['reopen']
            or '2 replacements.' not in shots['replace']
            or not shots['pasted'].startswith('b1bb\n')
            or not shots['reopen'].startswith('b1b\nz\n')):
        raise SystemExit(f'{out}: help, replacement or reload failed')
    print('PASS', model, 'help, replace, selection, paste, undo, CRLF, reopen', flush=True)


def japanese(image, out, model, mode):
    def convert():
        p.keys('ZENKAKU', *'NIHON', delay=60)
        p.keys('HENKAN', 'KETTEI', 'ZENKAKU', delay=190)

    p = Keyboard()
    p.line('JFP ' + mode, 800)
    p.line('KEDIT TEST.TXT', 950)
    p.keys('CTRL+E', delay=180)
    convert()
    p.shot('wrapped')
    p.keys('CTRL+A', 'CTRL+F', delay=150)
    convert()
    p.keys('RETURN', delay=150)
    p.shot('found')
    p.keys('CTRL+D', 'RIGHT', 'BACKSPACE', delay=150)
    p.shot('deleted')
    convert()
    p.keys('CTRL+B', 'X', delay=155)
    p.shot('edited')
    p.keys('CTRL+S', 'CTRL+Q', delay=550)
    p.line('KEDIT TEST.TXT', 950)
    p.shot('reload')
    p.keys('CTRL+R', delay=160)
    convert()
    p.keys('BACKSPACE', 'RETURN', 'Z', 'RETURN', delay=160)
    p.shot('replaced')
    p.keys('CTRL+Q', 'CTRL+Q', delay=480)
    prefix = '表' + 'a' * 77
    shots = run(image, out, model, p, prefix.encode('cp932'),
                (prefix + '日x本').encode('cp932'))
    # A wide character skips the final cell. Col counts display cells across wraps.
    if not shots['wrapped'].startswith(prefix + '\n日本') or 'Col 81' not in shots['found']:
        raise SystemExit(f'{out}: wrong wrap or find position')
    if not shots['reload'].startswith(prefix + '\n日x本'):
        raise SystemExit(f'{out}: SJIS reopen failed')
    if not shots['replaced'].startswith(prefix + 'z\nx本') or '1 replacements.' not in shots['replaced']:
        raise SystemExit(f'{out}: SJIS replacement failed')
    print('PASS', model, mode, 'SJIS wrap, find, delete both ways, insert and save', flush=True)


def full_disk(image, out, model):
    p = Keyboard()
    p.line('KEDIT TEST.TXT', 950)
    p.keys('X', 'CTRL+S', delay=480)
    p.shot('failed')
    p.keys('CTRL+Q', delay=180)
    p.shot('dirty')
    p.keys('CTRL+Q', delay=500)
    text = b'original\r\n'
    shots = run(image, out, model, p, text, text, True)
    if 'Save failed.' not in shots['failed'] or 'Unsaved changes.' not in shots['dirty']:
        raise SystemExit('Missing save error or unsaved quit warning')
    print('PASS', model, 'full disk, original intact, no leaked clusters', flush=True)


def safety(image, out, model):
    sector, files = system_files(image, ['KEDIT.EXE'])
    files += [('BAD.TXT', b'x\x95', 32), ('RO.TXT', b'file\r\n', 33),
              ('A.TXT', b'original', 32)]
    commands = []
    for cmd in ('KEDIT BAD.TXT', 'KEDIT CON', 'KEDIT A.TXT <NUL', 'KEDIT A.TXT >NUL'):
        commands.extend([cmd, 'IF NOT ERRORLEVEL 1 GOTO END'])
    commands.extend(['ECHO hi >表.TXT', 'KEDIT 表.TXT', ':END'])
    p = Keyboard(3400)
    p.keys('CTRL+E', 'B', 'CTRL+S', delay=360)
    p.shot('sjis')
    p.keys('CTRL+Q', delay=480)
    p.line('KEDIT RO.TXT', 850)
    p.keys('X', 'CTRL+S', delay=280)
    p.shot('readonly')
    p.keys('CTRL+Q', 'CTRL+Q', delay=370)
    p.line('KEDIT NEW.TXT', 850)
    p.keys('Z', 'F2', delay=200)
    p.line('A.TXT', 700)
    p.shot('conflict')
    p.keys('CTRL+G', 'CTRL+S', delay=510)
    p.shot('save')
    p.keys('CTRL+Q', delay=470)
    _, shots = p.run(out, model, disk(sector, files, commands), ram=256)
    if ('Saved.' not in shots['sjis'] or 'protected' not in shots['readonly']
            or 'Ctrl-S replaces.' not in shots['conflict'] or 'Saved.' not in shots['save']
            or not shots['end'].endswith('A:\\>')):
        raise SystemExit(f'{out}: protection or console check failed')
    actual, dirs = inspect_disk(out / 'boot.d88')
    expected = {path(n): b for n, b, _ in files}
    expected.update({path('表.TXT'): b'hi b\r\n', path('NEW.TXT'): b'z'})
    del actual[path('AUTOEXEC.BAT')]
    if actual != expected or dirs:
        raise SystemExit(f'{out}: unexpected change to files')
    print('PASS', model, '256 KiB, NUL, bad input, 5C trail, read-only, Save As', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    directory = scratch_dir(args.output)
    basic(args.image, directory / 'basic', args.model)
    full_disk(args.image, directory / 'full', args.model)
    for mode in ('FEP', 'ROM'):
        japanese(args.image, directory / mode, args.model, mode)
    safety(args.image, directory / 'safety', args.model)
