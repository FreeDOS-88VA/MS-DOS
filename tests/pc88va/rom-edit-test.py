"""Exercise EDIT on a disposable VA or VA2 system disk."""
import argparse
from pathlib import Path

from command_test import compare, disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard


def test(image, output, model):
    sector, files = system_files(image, ['JFP.COM', 'EDIT.EXE'])
    original = '日本語\r\nsecond\r\n'.encode('cp932')
    files.extend([('NOTE.TXT', original, 32), ('RO.TXT', b'protected', 33),
                  ('BAD.TXT', b'head\0tail', 32), ('LONG.TXT', b'L' * 255, 32)])
    commands = ['JFP FEP']
    for arg in ('', ' CON', ' BAD.TXT', ' RO.TXT', ' LONG.TXT',
                ' A.TXT <NUL', ' A.TXT >NUL'):
        commands.extend(['EDIT' + arg, 'IF NOT ERRORLEVEL 1 GOTO END'])
    commands.extend(['ECHO Invalid inputs rejected', ':END'])
    p = Keyboard(3100)
    p.line('EDIT NOTE.TXT', 750)
    p.shot('open')
    p.line('hello', 220)
    p.shot('insert')
    screenshot = p.frame - 10
    p.keys('F10', delay=800)
    p.shot('prompt')
    p.line('EDIT NEW.TXT', 750)
    p.shot('new')
    p.line('first', 220)
    p.keys('F10', delay=800)
    p.line('EDIT NEW.TXT', 750)
    p.shot('reload')
    p.keys('F10', delay=620)
    out = output / model
    _, shots = p.run(out, model, disk(sector, files, commands), ram=640,
                     screenshots=[screenshot, p.frame + 2])
    if ('Invalid inputs rejected' not in shots['boot']
            or '日本語' not in shots['open'] or '[EOB]' not in shots['new']
            or 'hello' not in shots['insert'] or 'first' not in shots['reload']
            or not all(shots[s].endswith('A:\\>') for s in ('prompt', 'end'))):
        raise SystemExit(f'{out}: check screens.txt for EDIT or COMMAND failure')
    actual, dirs = inspect_disk(out / 'boot.d88')
    del actual[path('AUTOEXEC.BAT')]
    expected = {path(n): data for n, data, _ in files}
    expected[path('NOTE.TXT')] = b'hello\r\n' + original
    expected[path('NEW.TXT')] = b'first\r\n\r\n\x1a'
    compare(actual, dirs, expected, set())
    print('PASS', model, 'ROM EDIT, Shift-JIS, F10, create, reopen, input checks')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('model', choices=['va', 'va2'])
    args = ap.parse_args()
    test(args.image, scratch_dir(args.output), args.model)
