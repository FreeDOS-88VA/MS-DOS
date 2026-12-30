"""Exercise JSTEVIE's DOS console, DBCS delete, JFP input and Shift-JIS save."""
import argparse
from pathlib import Path

from command_test import (FIRST_DATA, ROOT, SECTOR, TOTAL, disk, inspect_disk, path,
                          scratch_dir, system_files)
from keyboard_test import Keyboard


def run(image, out, model):
    sector, files = system_files(image, ['JFP.COM', 'VI.EXE', 'VILIC.TXT'])
    programs = {name: data for name, data, _ in files}
    notice = (ROOT / 'vendor/jstevie/LICENSE').read_bytes()
    if not notice or programs['VILIC.TXT'] != notice.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'):
        raise SystemExit('VILIC.TXT differs from the JSTEVIE notice')
    if not programs['VI.EXE'].startswith(b'MZ'):
        raise SystemExit('Missing VI.EXE header')

    files.append(('TEST.TXT', '字本文\r\n'.encode('cp932'), 32))
    commands = ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END', 'VI TEST.TXT',
                'IF ERRORLEVEL 1 GOTO END', 'ECHO VI-END', ':END']
    keys = Keyboard(1350)
    keys.keys('X', 'I', 'A', 'B', 'ZENKAKU', *'NIHONGO', 'SPACE', 'RETURN', 'ZENKAKU', delay=35)
    keys.shot('edit')
    keys.keys('ESC', 'SHIFT+Z', 'SHIFT+Z', delay=75)
    keys.frame += 300
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640)
    if not shots['boot'].startswith('字本文\n') or '"TEST.TXT"' not in shots['boot']:
        raise SystemExit(f'{out}: failed to open TEST.TXT')
    expected = 'ab日本語本文'
    if not shots['edit'].startswith(expected + '\n'):
        raise SystemExit(f'{out}: DBCS delete or conversion failed')
    if 'VI-END' not in shots['end'].splitlines() or not shots['end'].endswith('A:\\>'):
        raise SystemExit(f'{out}: failed to exit to COMMAND')
    actual, _ = inspect_disk(out / 'boot.d88')
    if actual.get(path('TEST.TXT')) != (expected + '\r\n').encode('cp932'):
        raise SystemExit(f'{out}: wrong Shift-JIS bytes or line ending')
    print('PASS', model, 'JSTEVIE DBCS delete, JFP conversion, Shift-JIS save and exit')


def full_disk(image, out, model):
    """A one-byte insertion would need a second cluster on a full 2HD."""
    sector, files = system_files(image, ['VI.EXE'])
    original = (b'a' * 510 + b'\r\n') * 2
    files.append(('TEST.TXT', original, 32))
    used = sum((len(data) + SECTOR - 1) // SECTOR for _, data, _ in files)
    free = TOTAL - FIRST_DATA - used - 1  # AUTOEXEC.BAT
    files.append(('FILL.DAT', b'X' * (free * SECTOR), 32))
    keys = Keyboard(1300)
    keys.keys('I', 'B', 'ESC', 'SHIFT+Z', 'SHIFT+Z', delay=70)
    keys.frame += 280
    _, shots = keys.run(out, model, disk(sector, files, ['VI TEST.TXT', 'ECHO VI-END']), ram=640)
    if 'No space left on device' not in shots['end'] or 'VI-END' in shots['end']:
        raise SystemExit(f'{out}: expected a space warning with the editor still open')
    actual, _ = inspect_disk(out / 'boot.d88')
    if actual.get(path('TEST.TXT')) != original:
        raise SystemExit(f'{out}: original file changed on a full disk')
    print('PASS', model, 'JSTEVIE preserved original on full 2HD')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.output)
    run(args.image, out / 'vi', args.model)
    full_disk(args.image, out / 'full', args.model)
