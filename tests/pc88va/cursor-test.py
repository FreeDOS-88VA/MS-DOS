"""Check the VA interactive COMMAND cursor, including submitted file bytes."""
import argparse
import subprocess
from pathlib import Path

from command_test import disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard

PROMPT = 'A:\\>'
LEFT, RIGHT, HOME, END, DELETE = ('CTRL+' + k for k in 'BFAED')


def expect(shots, name, *lines):
    tail = [line for line in shots[name].splitlines() if line][-len(lines):]
    if tail != list(lines):
        raise SystemExit(f'{name}: expected {lines!r}, got {tail!r}')


def basic(image, out, model):
    sector, files = system_files(image, [])
    tool = out.parent / 'EDBYTES.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('EDBYTES.NAS'),
                    '-o', tool], check=True)
    files.append(('EDBYTES.COM', tool.read_bytes(), 32))
    p = Keyboard()
    p.line('EDBYTES')
    p.keys('Z', LEFT, HOME, 'RETURN', delay=95)
    p.shot('application')
    for letter in ('T', 'U'):
        p.keys(*'ECHO', 'SPACE', 'CTRL+' + letter, 'TAB', 'X', delay=45)
        p.shot('old-' + letter)
        p.keys(LEFT, 'Y', delay=95)
        p.shot('new-' + letter)
        p.keys('CTRL+C', delay=120)
    p.line('ECHO AC')
    p.keys('UP', LEFT, 'B', delay=80)
    p.shot('insert')
    p.keys(LEFT, DELETE, delay=80)
    p.shot('delete')
    p.keys('INS', 'X', 'INS', 'Y', 'BACKSPACE', delay=70)
    p.shot('replace')
    p.keys(HOME, RIGHT, RIGHT, RIGHT, RIGHT, RIGHT, 'Z', delay=65)
    p.shot('home')
    p.keys('RETURN', delay=180)
    p.shot('submit')
    p.keys('UP', LEFT, 'Q', 'CTRL+C', 'UP', delay=140)
    p.shot('break')
    p.keys(LEFT, 'W', 'CTRL+X', 'UP', delay=120)
    p.shot('cancel')
    p.keys(LEFT, END, 'S', delay=70)
    p.line('>RESULT.TXT', 620)
    p.keys(*'ECHO', 'SPACE', 'A', 'TAB', 'B', LEFT, 'X', delay=70)
    p.shot('tab')
    p.keys('RETURN', delay=160)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'application', 'BYTES: 03 7A 02 01 0D', PROMPT)
    for letter in ('T', 'U'):
        old = shots['old-' + letter].splitlines()[-1]
        if not old.endswith('       x'):
            raise SystemExit('unexpected tab position after Ctrl+' + letter)
        expect(shots, 'new-' + letter, old[:-1] + 'yx')
    expect(shots, 'insert', PROMPT + 'ECHO AbC')
    expect(shots, 'delete', PROMPT + 'ECHO AC')
    expect(shots, 'replace', PROMPT + 'ECHO Ax')
    expect(shots, 'home', PROMPT + 'ECHO zAx')
    expect(shots, 'submit', 'zAx', PROMPT)
    expect(shots, 'break', PROMPT + 'ECHO zAx')
    if not shots['cancel'].endswith('ECHO zAx'):
        raise SystemExit('cancel replaced history')
    expect(shots, 'tab', PROMPT + 'echo a      xb')
    result, _ = inspect_disk(out / 'boot.d88')
    if result.get(path('RESULT.TXT')) != b'zAxs\r\n':
        raise SystemExit('wrong submitted text')
    print('PASS', model, 'insert, delete, overwrite, home, end, cancel, tab, submit', flush=True)


def wrap(image, out, model):
    sector, files = system_files(image, [])
    p = Keyboard()
    line = 'ECHO ' + '1234567890' * 12 + 'AB'
    p.line(line, 2100)
    p.keys('UP', LEFT, 'X', delay=190)
    p.shot('full')
    p.keys(DELETE, 'Y', delay=165)
    p.shot('changed')
    p.keys(HOME, DELETE, 'SHIFT+E', END, 'RETURN', delay=195)
    p.keys('UP', delay=160)
    p.shot('recall')
    p.keys('CTRL+C', delay=180)
    edge = 'ECHO ' + 'a'*69 + 'XYZ'
    p.line(edge, 1700)
    p.keys('UP', LEFT, LEFT, 'B', delay=160)
    p.shot('edge')
    p.keys('BACKSPACE', DELETE, 'RETURN', delay=160)
    _, shots = p.run(out, model, disk(sector, files, []))
    for name, text in [('full', line), ('changed', line[:-1] + 'y'),
                       ('recall', line[:-1] + 'y'), ('edge', edge[:-2] + 'bYZ')]:
        row = PROMPT + text
        expect(shots, name, row[:80], row[80:])
    expect(shots, 'end', 'a'*69 + 'XZ', PROMPT)
    inspect_disk(out / 'boot.d88')
    print('PASS', model, '127 bytes and cursor across column 80', flush=True)


def japanese(image, out, model, mode):
    sector, files = system_files(image, ['JFP.COM'])
    p = Keyboard()
    p.line('JFP ' + mode, 800)
    p.keys(*'ECHO', 'SPACE', 'ZENKAKU', *'NIHON', delay=50)
    p.keys('HENKAN', 'KETTEI', 'ZENKAKU', delay=160)
    p.shot('converted')
    p.keys(LEFT, 'A', delay=100)
    p.shot('split')
    p.keys('BACKSPACE', LEFT, DELETE, delay=100)
    p.shot('erase')
    p.keys('ZENKAKU', *'NIHON', delay=55)
    p.keys('HENKAN', 'KETTEI', 'ZENKAKU', delay=160)
    p.shot('added')
    p.keys(DELETE, END, delay=100)
    p.line('>J.TXT', 650)
    p.keys('UP', delay=100)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'converted', PROMPT + 'echo 日本')
    expect(shots, 'split', PROMPT + 'echo 日a本')
    expect(shots, 'erase', PROMPT + 'echo 本')
    expect(shots, 'added', PROMPT + 'echo 日本本')
    expect(shots, 'end', PROMPT + 'echo 日本>J.TXT')
    result, _ = inspect_disk(out / 'boot.d88')
    if result.get(path('J.TXT')) != '日本\r\n'.encode('cp932'):
        raise SystemExit('Shift-JIS bytes changed')
    print('PASS', model, mode, 'conversion, edit, delete, submitted bytes', flush=True)


def edge_pairs(image, out, model):
    sector, files = system_files(image, ['JFP.COM'])
    p = Keyboard()
    p.line('JFP FEP', 800)
    prefix = 'ECHO ' + 'A' * 70
    p.line(prefix, 1400)
    p.keys('UP', delay=160)
    p.keys('ZENKAKU', *'NIHON', delay=55)
    p.keys('HENKAN', 'KETTEI', 'ZENKAKU', delay=130)
    p.shot('wrapped')
    p.keys(LEFT, LEFT, 'B', delay=185)
    p.shot('inserted')
    p.keys('BACKSPACE', DELETE, delay=175)
    p.shot('after')
    p.keys(END, delay=90)
    p.line('>CHECK.TXT', 600)
    p.keys('UP', delay=140)
    p.shot('saved')
    p.keys('CTRL+C', delay=160)
    p.line(prefix + 'Z', 1400)
    p.keys('UP', LEFT, 'CTRL+X', delay=180)
    p.shot('cancel')
    p.keys('UP', delay=160)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'wrapped', PROMPT + prefix, '日本')
    expect(shots, 'inserted', PROMPT + prefix + 'b', '日本')
    expect(shots, 'after', PROMPT + prefix, '本')
    expect(shots, 'saved', PROMPT + prefix, '本>CHECK.TXT')
    expect(shots, 'cancel', PROMPT + prefix + 'Z', '\\')
    if not shots['end'].endswith(prefix + 'Z'):
        raise SystemExit('missing recall after cancel at column 80')
    result, _ = inspect_disk(out / 'boot.d88')
    if result.get(path('CHECK.TXT')) != b'A'*70 + '本\r\n'.encode('cp932'):
        raise SystemExit('edge pair was split')
    print('PASS', model, 'DBCS at column 80, cancel on a full row', flush=True)


def colored(image, out, model):
    sector, files = system_files(image, ['JFP.COM'])
    p = Keyboard()
    p.line('ECHO AC')
    p.keys('UP', LEFT, 'B', delay=100)
    p.shot('insert')
    p.keys('RETURN', delay=165)
    p.keys('UP', LEFT, 'CTRL+X', 'UP', LEFT, 'Y', delay=100)
    p.shot('cancel')
    p.keys('CTRL+C', delay=140)
    p.line('JFP FEP', 800)
    prefix = 'ECHO ' + 'A'*70
    p.line(prefix, 1500)
    p.keys('UP', delay=160)
    p.keys('ZENKAKU', *'NIHON', delay=55)
    p.keys('HENKAN', 'KETTEI', 'ZENKAKU', 'BACKSPACE', 'TAB', 'X', delay=130)
    p.shot('original')
    p.keys(LEFT, 'Y', delay=130)
    p.shot('new')
    p.keys(END, 'RETURN', delay=180)
    _, shots = p.run(out, model, disk(sector, files, ['PROMPT $E[0m$P$G']))
    expect(shots, 'insert', PROMPT + 'ECHO AbC')
    expect(shots, 'cancel', '    ECHO AbyC')
    expect(shots, 'original', PROMPT + prefix, '日    x')
    expect(shots, 'new', PROMPT + prefix, '日    yx')
    inspect_disk(out / 'boot.d88')
    print('PASS', model, 'CSI prompt and DBCS padding before tab', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.output)
    basic(args.image, out / 'basic', args.model)
    wrap(args.image, out / 'wrap', args.model)
    edge_pairs(args.image, out / 'edge', args.model)
    colored(args.image, out / 'color', args.model)
    for mode in ('FEP', 'ROM'):
        japanese(args.image, out / mode, args.model, mode)


if __name__ == '__main__':
    main()
