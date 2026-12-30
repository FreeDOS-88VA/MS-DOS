"""Check the Ng distribution files and edit a Shift-JIS document on VA DOS."""
import argparse
from pathlib import Path

from command_test import ROOT, disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard


def run(image, out, model):
    sector, files = system_files(image, ['JFP.COM', 'VA98.COM', 'NG.COM', 'NGLIC.TXT'])
    programs = {name: data for name, data, _ in files}
    if not programs['VA98.COM'] or not programs['NG.COM'].startswith(b'MZ'):
        raise SystemExit('Missing VA98 or invalid large-model NG.COM')
    notice = (ROOT / 'vendor/ng/LICENSE').read_bytes()
    if not notice or programs['NGLIC.TXT'] != notice.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'):
        raise SystemExit('NGLIC.TXT differs from the Ng license')

    files.append(('TEST.TXT', '本文\r\n'.encode('cp932'), 32))
    commands = ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END', 'NG TEST.TXT',
                'IF ERRORLEVEL 1 GOTO END', 'ECHO NG-END', ':END']
    keys = Keyboard(1350)
    keys.keys('A', 'B', 'ZENKAKU', *'NIHONGO', 'SPACE', 'RETURN', 'ZENKAKU', delay=30)
    keys.shot('edit')
    keys.keys('CTRL+X', 'CTRL+S', delay=70)
    keys.frame += 180
    keys.shot('saved')
    keys.keys('CTRL+X', 'CTRL+C', delay=65)
    keys.frame += 220
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640)
    if not shots['boot'].startswith('本文\n') or 'Ng: test.txt' not in shots['boot']:
        raise SystemExit(f'{out}: failed to open TEST.TXT')
    expected = 'ab日本語本文'
    if not shots['edit'].startswith(expected + '\n') or 'Wrote a:\\test.txt' not in shots['saved']:
        raise SystemExit(f'{out}: conversion or save failed')
    if 'NG-END' not in shots['end'].splitlines() or not shots['end'].endswith('A:\\>'):
        raise SystemExit(f'{out}: failed to exit to COMMAND')
    actual, _ = inspect_disk(out / 'boot.d88')
    if actual.get(path('TEST.TXT')) != (expected + '\r\n').encode('cp932'):
        raise SystemExit(f'{out}: wrong Shift-JIS bytes or line ending')
    print('PASS', model, 'Ng license, VA98, JFP conversion, Shift-JIS save and exit')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    run(args.image, scratch_dir(args.output) / 'ng', args.model)
