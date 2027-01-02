"""Exercise native CON, CLS, and COMMAND and prove the ROM was not called."""
import argparse
from pathlib import Path
from struct import unpack_from

from command_test import boot, disk, scratch_dir, system_files
from keyboard_test import Keyboard
from vram_takeover import probe, verify_trace


def inspect(path):
    raw = path.read_bytes()
    header = 44 + unpack_from('<I', raw, 12)[0]
    table, attr, raster, cursor, sprite = unpack_from('<5I', raw, header - 28)
    if (table, attr, cursor, sprite) != (0x7f00, 0x8000, 31, 0x7e00):
        raise ValueError(f'{path}: not the native display')
    mem = raw[header:]
    rsa, _, height = unpack_from('<3H', mem, table + 0x10)
    label, _, label_height = unpack_from('<3H', mem, table + 0x30)
    return mem, rsa, height, raster, label, label_height


def cursor_visible(path):
    mem, *_ = inspect(path)
    return bool(unpack_from('<H', mem, 0x7ef8)[0] & 0x200)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def test(image, out, model):
    sector, files = system_files(image, ['VRAM.COM', 'CLS.COM'])
    test_program = probe(out)
    files.append(test_program)
    batch = ['TAKEOVER B', 'IF ERRORLEVEL 1 GOTO END', 'VRAM',
             'IF ERRORLEVEL 1 GOTO END', ':END']
    keys = Keyboard(1050)
    keys.line('VRAM')
    keys.line('IF NOT ERRORLEVEL 1 ECHO REPEAT-PASS')
    keys.shot('repeat')
    keys.line('TAKEOVER C')
    keys.shot('shown')
    keys.line('TAKEOVER S')
    keys.shot('screen')
    keys.line('IF NOT ERRORLEVEL 1 ECHO CURSOR-PASS')
    keys.shot('cursor')
    keys.line('TAKEOVER T')
    keys.shot('20row')
    keys.line('CLS')
    keys.shot('cls')
    keys.line('ECHO CLEAR-ME')
    keys.line('CLS.COM 3')
    keys.shot('clscom')
    keys.keys(*'ECHO', 'SPACE', *'EDT', 'CTRL+B', 'I', 'RETURN', delay=40)
    keys.shot('editor')
    keys.line('TAKEOVER E')
    run = out / 'run'
    _, shots = keys.run(run, model, disk(sector, files, batch), ram=640, fdctrace=True)
    def tvram(name):
        index = next(i for i, (shot, _, _) in enumerate(keys.actions) if shot == name)
        return run / f's{index}.tvram.bin'

    require('VRAM active: 640 + 256 = 896 KB.' in shots['boot'], 'activation failed')
    require(not cursor_visible(tvram('boot')), 'takeover did not preserve hidden cursor')
    require('REPEAT-PASS' in shots['repeat'].splitlines(), 'active native loader status failed')
    require(cursor_visible(tvram('shown')), 'cursor could not be shown after takeover')
    lines = shots['screen'].splitlines()
    require(lines[0] == 'TOP' and lines[1] == 'RSあ' and lines[3].strip() == 'OK'
            and lines[4] == 'CURSOR' and lines[8] == 'INSERT', f'wrong line operations: {lines}')
    mem, rsa, height, raster, label, label_height = inspect(tvram('screen'))
    require((rsa, height, raster, label, label_height) == (72 * 160, 400, 16, 0x7d00, 16),
            'missing RSA advance/compaction, or wrong 25-row layout')
    start = 0x8000 + rsa + 3 * 160 + 9 * 2
    require(mem[start:start+4] == b'\x14\x00\x14\x00', 'wrong text attributes')
    row = rsa + 3 * 160
    require(mem[row:row+18:2] == b' ' * 9 and mem[row+22:row+30] == b' \0' * 4
            and mem[row-160+18:row-160+22] == b' \0X\0', 'orphan Shift-JIS cell')
    require(not (unpack_from('<H', mem, 0x7ef8)[0] & 0x200), 'cursor not hidden')
    require('CURSOR-PASS' in shots['cursor'].splitlines(), 'native cursor query failed')
    mem, rsa, height, raster, label, label_height = inspect(tvram('20row'))
    require((height, raster, label, label_height) == (380, 20, 0x7d00, 20), 'wrong 20-row split')
    require('TWENTY' in shots['20row'] and b'C1' in mem[label:label+160:2],
            'missing bottom-row text or soft-key labels')
    require(unpack_from('<H', mem, 0x7ef8)[0] & 0x200, 'cursor not restored')
    require(shots['cls'].strip() == shots['clscom'].strip() == 'A:\\>', 'CLS failed')
    require('edit' in shots['editor'].splitlines() and ' C1 ' not in shots['editor'],
            'COMMAND insertion failed or ROM labels leaked into the main split')
    require('M24-NOROM-OK' in shots['end'].splitlines(), 'missing poison or rejection proof')
    verify_trace(run / 'vaeg.log')
    print(model, 'PASS takeover/repeat, cursor hide/show, ASCII/Shift-JIS, RSA, 80x20, CLS, COMMAND',
          flush=True)
    return test_program


def compatibility(image, reference, out, model, test_program):
    new_sector, new = system_files(image, ['VRAM.COM', 'JFP.COM'])
    old_sector, old = system_files(reference, ['VRAM.COM'])
    for name, sector, files, loader, setup in (
            ('old-loader', new_sector, new, old[4], []),
            ('old-io', old_sector, old, new[4], []),
            ('rom-jfp', new_sector, new, new[4], ['JFP ROM', 'IF ERRORLEVEL 1 GOTO END',
                                                 'TAKEOVER G', 'IF ERRORLEVEL 1 GOTO END'])):
        commands = setup + ['VRAM', 'IF NOT ERRORLEVEL 1 GOTO END', 'TAKEOVER R',
                            'IF ERRORLEVEL 1 GOTO END']
        if name == 'rom-jfp':
            commands += ['TAKEOVER V', 'IF ERRORLEVEL 1 GOTO END']
        commands += ['ECHO M24-ROLLBACK-OK', ':END']
        media = disk(sector, files[:4] + [loader, test_program] + files[5:], commands)
        _, (screen,) = boot(out / name, model, media, [(1750, '')], ram=640)
        require('M24-ROLLBACK-OK' in screen.splitlines(), f'{model} {name}: rollback failed')
        require('VRAM active:' not in screen, f'{model} {name}: improperly activated')
    media = disk(old_sector, old[:4] + [test_program, ('VRAMOLD.COM', old[4][1], 32),
                                       ('VRAMNEW.COM', new[4][1], 32)],
                 ['VRAMOLD', 'IF ERRORLEVEL 1 GOTO END', 'TAKEOVER A',
                  'IF ERRORLEVEL 1 GOTO END', 'VRAMNEW', 'IF NOT ERRORLEVEL 1 GOTO END',
                  'TAKEOVER A', 'IF NOT ERRORLEVEL 1 ECHO M24-LEGACY-REFUSED', ':END'])
    _, (screen,) = boot(out / 'old-active', model, media, [(1750, '')], ram=640)
    require('M24-LEGACY-REFUSED' in screen.splitlines(), f'{model}: old active ABI not refused')
    require(screen.count('VRAM active:') == 1, f'{model}: wrong active status count')
    print(model, 'PASS incompatible pairings, old active ABI refusal, and ROM-JFP four-plane preservation',
          flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    parser.add_argument('--reference', type=Path, help='frozen M22 image for mixed-version rejection')
    args = parser.parse_args()
    out = scratch_dir(args.out)
    test_program = test(args.image, out, args.model)
    if args.reference:
        compatibility(args.image, args.reference, out, args.model, test_program)
