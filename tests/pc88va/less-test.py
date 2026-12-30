"""Check ja-less on a 2HD, including a Shift-JIS trail byte of 5Ch (表)."""
import argparse
from pathlib import Path

from command_test import ROOT, disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard


def run(image, out, model):
    sector, files = system_files(image, ['JFP.COM', 'LESS.EXE', 'LESSLIC.TXT'])
    programs = {name: data for name, data, _ in files}
    notice = (ROOT / 'vendor/less/LICENSE').read_bytes()
    if not notice or programs['LESSLIC.TXT'] != notice.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'):
        raise SystemExit('LESSLIC.TXT differs from the Less License')
    if not programs['LESS.EXE'].startswith(b'MZ'):
        raise SystemExit('Missing LESS.EXE header')

    lines = [f'{i:02} テスト 表示 ｶﾅ ' + ('日本語' if i == 52 else '本文') for i in range(1, 81)]
    data = ('\r\n'.join(lines) + '\r\n').encode('cp932')
    files.append(('VIEW.TXT', data, 32))
    # The binary probe looks at the first 64 bytes. A NUL later in the
    # stream must survive redirection, including across read buffers.
    raw_data = data * 6 + b'\0END\r\n'
    files.append(('RAW.TXT', raw_data, 32))
    commands = ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END', 'LESS VIEW.TXT',
                'IF ERRORLEVEL 1 GOTO END', 'LESS RAW.TXT > COPY.TXT',
                'IF ERRORLEVEL 1 GOTO END', 'ECHO LESS-END', ':END']
    keys = Keyboard(1500)
    keys.keys('SPACE', delay=430)
    keys.shot('next')
    keys.keys('B', delay=430)
    keys.shot('back')
    keys.keys('SLASH', 'ZENKAKU', *'NIHONGO', 'SPACE', 'RETURN', 'ZENKAKU', 'RETURN', delay=35)
    keys.frame += 550
    keys.shot('found')
    keys.keys('Q', delay=800)
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640)
    for index, (name, first) in enumerate([('boot', 1), ('next', 24), ('back', 1), ('found', 52)]):
        # vaeg's text decoder represents half-width kana as question marks.
        # Verify their actual character cells on every visible line.
        raw = (out / f's{index}.tvram.bin').read_bytes()
        expected = [s.replace('ｶﾅ', '??') for s in lines[first-1:first+22]]
        if shots[name].splitlines()[:23] != expected or raw.count(b'\xb6\x00\xc5\x00') < 23:
            raise SystemExit(f'{out}: unexpected page at {name}')
    if 'LESS-END' not in shots['end'].splitlines() or not shots['end'].endswith('A:\\>'):
        raise SystemExit(f'{out}: failed to exit to COMMAND')
    actual, _ = inspect_disk(out / 'boot.d88')
    if actual.get(path('VIEW.TXT')) != data or actual.get(path('COPY.TXT')) != raw_data:
        raise SystemExit(f'{out}: input or redirected output changed')
    print('PASS', model, 'less paging, kana, JFP search, quit and redirection')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    run(args.image, scratch_dir(args.output) / 'less', args.model)
