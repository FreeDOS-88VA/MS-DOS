"""Check the Ng distribution files and edit a Shift-JIS document on VA DOS."""
import argparse
from pathlib import Path

from command_test import ROOT, disk, inspect_disk, path, scratch_dir, system_files
from keyboard_test import Keyboard


def run(image, out, model, vram=False, native_trace=False):
    names = ['JFP.COM', 'VA98.COM', 'NG.COM', 'NGLIC.TXT']
    if vram:
        names.append('VRAM.COM')
    sector, files = system_files(image, names)
    programs = {name: data for name, data, _ in files}
    if not programs['VA98.COM'] or not programs['NG.COM'].startswith(b'MZ'):
        raise SystemExit('Missing VA98 or invalid large-model NG.COM')
    notice = (ROOT / 'vendor/ng/LICENSE').read_bytes()
    if not notice or programs['NGLIC.TXT'] != notice.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'):
        raise SystemExit('NGLIC.TXT differs from the Ng license')

    files.append(('TEST.TXT', '本文\r\n'.encode('cp932'), 32))
    commands = ['JFP FEP', 'IF ERRORLEVEL 1 GOTO END']
    if native_trace:
        from vram_takeover import probe, verify_trace
        files.append(probe(out.parent))
        commands += ['TAKEOVER B', 'IF ERRORLEVEL 1 GOTO END']
    if vram:
        commands += ['VRAM', 'IF ERRORLEVEL 1 GOTO END']
    else:
        commands += ['VA98 /R', 'IF ERRORLEVEL 1 GOTO END']
    commands += ['NG TEST.TXT', 'IF ERRORLEVEL 1 GOTO END', 'ECHO NG-END']
    if native_trace:
        commands.append('TAKEOVER E')
    commands.append(':END')
    keys = Keyboard(1800 if native_trace else 1450 if vram else 1350)
    keys.keys('A', 'B', 'ZENKAKU', *'NIHONGO', 'SPACE', delay=30)
    keys.shot('candidate')
    keys.keys('RETURN', 'ZENKAKU', delay=30)
    keys.shot('edit')
    keys.keys('CTRL+X', 'CTRL+S', delay=70)
    keys.frame += 180
    keys.shot('saved')
    keys.keys('CTRL+Z', delay=450)
    keys.shot('shell')
    keys.line('EXIT', delay=450)
    keys.shot('resumed')
    keys.keys('CTRL+X', 'CTRL+C', delay=65)
    keys.frame += 220
    _, shots = keys.run(out, model, disk(sector, files, commands), ram=640, fdctrace=native_trace)
    if not shots['boot'].startswith('本文\n') or 'Ng: test.txt' not in shots['boot']:
        raise SystemExit(f'{out}: failed to open TEST.TXT')
    from m75_scsi_harness import decode_screen
    candidate = (out / 's1.tvram.bin').read_bytes()
    header = 44 + int.from_bytes(candidate[12:16], 'little')
    main_table = int.from_bytes(candidate[header-28:header-24], 'little')
    if vram and main_table == 0x7f00:
        rsa = int.from_bytes(candidate[header+main_table+0x30:header+main_table+0x34], 'little')
        system_row = header + rsa
    else:
        system_row = header + 25 * 160
    if not candidate[system_row:system_row + 8:2].startswith(b'[C]'):
        raise SystemExit(f'{out}: conversion candidate was not displayed')
    saved = decode_screen(out / 's3.tvram.bin')['lines']
    if len(saved) != 25 or 'Ng: test.txt' not in saved[23] or 'Wrote ' not in saved[24]:
        raise SystemExit(f'{out}: Ng did not use the 25th row')
    for index in (4, 6):
        if len(decode_screen(out / f's{index}.tvram.bin')['lines']) != 24:
            raise SystemExit(f'{out}: DOS key row was not restored')
    if not shots['shell'].endswith('A:\\>') or 'Ng: test.txt' not in shots['resumed']:
        raise SystemExit(f'{out}: shell suspension or return failed')
    if len(decode_screen(out / 's5.tvram.bin')['lines']) != 25:
        raise SystemExit(f'{out}: Ng did not restore all 25 rows')
    expected = 'ab日本語本文'
    if not shots['edit'].startswith(expected + '\n') or 'Wrote a:\\test.txt' not in shots['saved']:
        raise SystemExit(f'{out}: conversion or save failed')
    if 'NG-END' not in shots['end'].splitlines() or not shots['end'].endswith('A:\\>'):
        raise SystemExit(f'{out}: failed to exit to COMMAND')
    actual, _ = inspect_disk(out / 'boot.d88')
    if actual.get(path('TEST.TXT')) != (expected + '\r\n').encode('cp932'):
        raise SystemExit(f'{out}: wrong Shift-JIS bytes or line ending')
    if native_trace:
        if 'M24-NOROM-OK' not in shots['end'].splitlines():
            raise SystemExit(f'{out}: missing poison or rejection proof')
        verify_trace(out / 'vaeg.log')
    print('PASS', model, 'VRAM' if vram else 'VA98', 'Ng 25 rows, JFP, Shift-JIS save and shell')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    parser.add_argument('--vram', action='store_true')
    parser.add_argument('--native-trace', action='store_true', help='require patched vaeg INT 83h trace')
    args = parser.parse_args()
    if args.native_trace and not args.vram:
        parser.error('--native-trace requires --vram')
    run(args.image, scratch_dir(args.output) / 'ng', args.model, args.vram, args.native_trace)
