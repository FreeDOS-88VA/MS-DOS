"""Exercise VA COMMAND history with real keyboard events on disposable disks."""
import argparse
from pathlib import Path
import subprocess

from command_test import disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard

PROMPT = 'A:\\>'
SCRIPT = ('LINES.TXT', b'ECHO SCRIPT\r\n\x0bECHO SECOND\r\nEXIT\r\n', 32)


def expect(screens, name, *lines):
    tail = [line for line in screens[name].splitlines() if line][-len(lines):]
    if tail != list(lines):
        raise SystemExit(f'{name}: expected {lines!r}, found {tail!r}')


def exercise(image, out, model):
    sector, files = system_files(image, ['MEM.EXE'])
    p = Keyboard()
    p.line('ECHO TEST')
    p.keys('UP', delay=80)
    p.shot('recalled')
    p.keys('BACKSPACE', 'X', 'RETURN', delay=65)
    p.shot('executed')
    p.keys('RETURN', 'SPACE', 'TAB', 'RETURN', 'UP', delay=90)
    p.shot('blanks')
    p.keys('A', 'CTRL+X', 'UP', delay=90)
    p.shot('cancel')
    p.keys('B', 'CTRL+C', 'UP', delay=120)
    p.shot('break')
    p.keys('CTRL+C', delay=150)
    p.line('MEM /C', 700)
    p.keys('UP', delay=95)
    p.shot('external')
    p.keys('CTRL+C', delay=150)
    # Exactly 127 text bytes. Z overflows after two erases and two inserts.
    line = 'ECHO ' + '1234567890' * 12 + 'ab'
    edited = line[:-2] + 'xy'
    p.line(line, 2100)
    p.keys('F4', 'UP', delay=150)
    p.shot('long')
    p.keys('BACKSPACE', 'BACKSPACE', 'X', 'Y', 'Z', delay=48)
    p.shot('edited')
    p.keys('RETURN', delay=160)
    p.shot('result')
    p.keys('UP', delay=200)
    p.shot('again')
    p.keys('CTRL+C', delay=150)
    p.line('ECHO TEST')
    p.keys('F4', 'UP', 'UP', delay=100)
    p.shot('nonempty')
    p.keys('BACKSPACE', 'CTRL+X', 'F1', 'F3', delay=70)
    p.shot('template')
    p.keys('CTRL+X', 'A', 'B', 'F7', 'UP', delay=60)
    p.shot('reedit')
    p.keys('CTRL+C', 'UP', delay=130)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'recalled', 'TEST', PROMPT + 'ECHO TEST')
    expect(shots, 'executed', 'TESx', PROMPT)
    expect(shots, 'blanks', PROMPT + 'ECHO TESx')
    expect(shots, 'cancel', '    ECHO TESx')
    expect(shots, 'break', PROMPT + 'ECHO TESx')
    expect(shots, 'external', PROMPT + 'MEM /C')
    for name, text in [('long', line), ('edited', edited), ('again', edited)]:
        row = PROMPT + text
        expect(shots, name, row[:80], row[80:])
    expect(shots, 'result', edited[5:85], edited[85:], PROMPT)
    expect(shots, 'nonempty', PROMPT + 'ECHO TEST^K')
    expect(shots, 'template', '    ECHO TEST')
    expect(shots, 'reedit', '    ab')
    expect(shots, 'end', PROMPT + 'ECHO TEST')
    inspect_disk(out / 'boot.d88')
    print('PASS', model, 'blank lines, edits, cancel, break, 127 bytes, wrap, templates', flush=True)


def isolation(image, out, model):
    sector, files = system_files(image, [])
    tool = out.parent / 'HISTAPI.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('HISTAPI.NAS'),
                    '-o', tool], check=True)
    files.extend([('HISTAPI.COM', tool.read_bytes(), 32), SCRIPT,
                  ('BATCH.BAT', b'@ECHO OFF\r\nECHO CHILD\r\n', 32)])
    p = Keyboard()
    p.line('HISTAPI')
    p.keys('UP', 'X', 'RETURN', 'UP', 'Y', 'RETURN', delay=60)
    p.keys('UP', delay=640)
    p.keys('UP', delay=90)
    p.shot('reloaded')
    p.keys('CTRL+C', delay=150)
    redirect = 'COMMAND <LINES.TXT >RED.TXT'
    p.line(redirect, 1500)
    p.keys('UP', delay=120)
    p.shot('redirect')
    p.keys('CTRL+C', delay=150)
    p.line('BATCH', 700)
    p.keys('UP', delay=80)
    p.shot('batch')
    p.keys('CTRL+C', delay=150)
    p.line('COMMAND', 800)
    p.keys('UP', delay=80)
    p.shot('nested')
    p.keys('BACKSPACE', delay=80)
    p.line('ECHO INNER')
    p.keys('UP', delay=80)
    p.shot('inner')
    p.keys('CTRL+C', delay=150)
    p.line('EXIT', 600)
    p.keys('UP', delay=90)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'reloaded', 'CONSOLE API PASS', PROMPT + 'HISTAPI')
    expect(shots, 'redirect', PROMPT + redirect)
    expect(shots, 'batch', 'CHILD', PROMPT + 'BATCH')
    expect(shots, 'nested', PROMPT + '^K')
    expect(shots, 'inner', 'INNER', PROMPT + 'ECHO INNER')
    expect(shots, 'end', PROMPT + 'COMMAND')
    result, _ = inspect_disk(out / 'boot.d88')
    if result[path('RED.TXT')] != (b'\r\nA:\\>ECHO SCRIPT\r\r\nSCRIPT\r\n\r\n'
                                   b'A:\\>^KECHO SECOND\r\r\n\r\nA:\\>EXIT\r\r\n'):
        raise SystemExit('redirected input changed')
    print('PASS', model, '0Ah, cooked, raw, reload, redirection, batch, nested shell', flush=True)


def handles(image, out, model):
    sector, files = system_files(image, [])
    tool = out.parent / 'HMODE.COM'
    subprocess.run(['nasm', '-f', 'bin', Path(__file__).with_name('HISTMODE.NAS'),
                    '-o', tool], check=True)
    files.extend([('HMODE.COM', tool.read_bytes(), 32), SCRIPT])
    p = Keyboard()
    p.line('HMODE R')
    p.shot('raw')
    p.line('ECHO HIDDEN', 400)
    p.keys('UP', delay=80)
    p.shot('raw-up')
    p.keys('BACKSPACE', delay=80)
    p.line('HMODE C', 520)
    p.keys('UP', delay=120)
    p.shot('restored')
    p.keys('CTRL+C', delay=140)
    p.line('COMMAND <LINES.TXT', 1400)
    p.shot('input')
    p.line('COMMAND >OUT.LOG', 850)
    p.line('ECHO PRINTED')
    p.keys('UP', 'RETURN', delay=170)
    p.frame += 250
    p.line('EXIT', 700)
    p.keys('UP', delay=120)
    _, shots = p.run(out, model, disk(sector, files, []))
    expect(shots, 'raw', 'RAW ON', PROMPT)
    expect(shots, 'raw-up', 'HIDDEN', PROMPT + '^K')
    expect(shots, 'restored', 'RAW OFF', PROMPT + 'HMODE R')
    if PROMPT + '^KECHO SECOND' not in shots['input'].splitlines():
        raise SystemExit('prompt expanded Up with redirected stdin')
    expect(shots, 'end', PROMPT + 'COMMAND >OUT.LOG')
    result, _ = inspect_disk(out / 'boot.d88')
    if result[path('OUT.LOG')] != (b'\r\nA:\\>ECHO PRINTED\r\r\nPRINTED\r\n\r\n'
                                   b'A:\\>^K\r\r\n\r\nA:\\>EXIT\r\r\n'):
        raise SystemExit('prompt changed with redirected stdout')
    print('PASS', model, 'raw mode, input-only and output-only redirection', flush=True)


def japanese(image, out, model, mode):
    sector, files = system_files(image, ['JFP.COM'])
    p = Keyboard()
    p.line('JFP ' + mode, 800)
    p.shot('enabled')
    p.keys(*'ECHO', 'SPACE', 'ZENKAKU', *'NIHON', delay=40)
    p.keys('HENKAN', delay=145)
    p.shot('converting')
    p.keys('KETTEI', delay=140)
    p.shot('confirmed')
    p.keys('ZENKAKU', 'RETURN', delay=140)
    p.keys('UP', delay=80)
    p.shot('recalled')
    p.keys('BACKSPACE', delay=80)
    p.shot('deleted')
    p.keys('RETURN', delay=140)
    p.keys('UP', delay=80)
    p.shot('again')
    p.keys('CTRL+X', 'F3', delay=70)
    p.shot('template')
    p.line('>J.TXT', 500)
    p.keys(*'ECHO', 'SPACE', 'ZENKAKU', *'NIHON', delay=40)
    p.shot('pending')
    p.keys('ESC', 'ZENKAKU', 'CTRL+C', 'UP', delay=120)
    p.shot('canceled')
    p.keys('CTRL+C', delay=140)
    p.line('COPY CON Z.TXT', 650)
    p.keys('A', 'B', 'C', 'RETURN', 'F10', 'RETURN', delay=85)
    p.frame += 250
    p.keys('UP', delay=100)
    _, shots = p.run(out, model, disk(sector, files, []))
    # Check the selector's response, independently of the typed command.
    response = shots['enabled'].split('JFP ' + mode + '\n')[-1]
    if mode not in response:
        raise SystemExit(f'{mode} selection failed: {response!r}')
    expect(shots, 'converting', PROMPT + 'echo')
    expect(shots, 'confirmed', PROMPT + 'echo 日本')
    expect(shots, 'recalled', '日本', PROMPT + 'echo 日本')
    expect(shots, 'deleted', PROMPT + 'echo 日')
    expect(shots, 'again', '日', PROMPT + 'echo 日')
    expect(shots, 'template', '    echo 日')
    expect(shots, 'pending', PROMPT + 'echo')
    expect(shots, 'canceled', PROMPT + 'echo 日>J.TXT')
    expect(shots, 'end', PROMPT + 'COPY CON Z.TXT')
    result, _ = inspect_disk(out / 'boot.d88')
    if result[path('J.TXT')] != b'\x93\xfa\r\n' or result[path('Z.TXT')] != b'abc\r\n':
        raise SystemExit('unexpected Shift-JIS or cooked file contents')
    print('PASS', model, mode, 'conversion, DBCS erase, F3, cancel and COPY CON', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.output)
    exercise(args.image, out / 'prompt', args.model)
    isolation(args.image, out / 'isolation', args.model)
    handles(args.image, out / 'handles', args.model)
    for mode in ('FEP', 'ROM'):
        japanese(args.image, out / mode, args.model, mode)


if __name__ == '__main__':
    main()
