"""Check VA ASSIGN on two disposable 2HD disks and, on VA2, a 2TD."""
import argparse
from pathlib import Path
import re
import struct
import subprocess

from command_test import boot, d88, compose, disk, inspect_disk, path, run, scratch_dir, system_files
from build import fat12_set


def probe(out, name, *args):
    binary = out / name
    subprocess.run(['nasm', '-f', 'bin', *args, Path(__file__).with_name('ASSGTEST.NAS'),
                    '-o', binary], check=True)
    return name, binary.read_bytes(), 32


def floppy_suite(image, out, model):
    sector, files = system_files(image, ['ASSIGN.COM', 'MEM.EXE'])
    files.extend([('SAME.TXT', b'A' * 128, 32), probe(out, 'ASGTEST.COM')])
    other = d88(compose(sector, [('SAME.TXT', b'B' * 128, 32)],
                        'SECOND', 0x5821, 0x1234), 'ASSIGN B')
    commands = []
    checks = []
    failures = []
    names = {}

    def check(command, expected=b'', name=None, error=False):
        n = len(checks)
        logfile = f'L{n}.TXT'
        checks.append((command, path(logfile), expected))
        if name:
            names[name] = path(logfile)
        if error:
            failures.append(f'E{n}'.encode())
        commands.extend([f'{command} >{logfile}', f'IF ERRORLEVEL 1 ECHO E{n}>>ERR.LOG'])

    check('ASSIGN /BAD', error=True)
    check('ASSIGN B=', error=True)
    check('ASSIGN /STATUS')
    check('ASGTEST', bytes(8))
    check('TYPE B:SAME.TXT', b'B' * 128)
    check('ASSIGN B=A')
    check('ASGTEST', None, 'psp')
    check('ASGTEST F')
    check('ASSIGN /STA', None, 'active')
    check('MEM /C', None, 'memory')
    check('ASSIGN B /STA', error=True)
    check('ASSIGN B=Z', error=True)
    check('ASSIGN /BAD', error=True)
    check('ASSIGN /STATUS', None, 'untouched')
    check('TYPE B:SAME.TXT', b'A' * 128)
    check('ASSIGN B=B')
    check('TYPE B:SAME.TXT', b'B' * 128)
    check('ASSIGN B=A')
    check('ASSIGN /STATUS', None, 'updated')
    check('ASSIGN')
    check('ASSIGN /STATUS')
    check('TYPE B:SAME.TXT', b'B' * 128)
    check('ASGTEST', None, 'reset')
    check('MEM /C', None, 'after')
    commands.append('ECHO ASSIGN CHECK OK')
    work = out / 'floppy'
    _, result, _ = run(work, model, disk(sector, files, commands), 4700,
                       'ASSIGN CHECK OK', other)
    if result[path('ERR.LOG')].splitlines() != failures:
        raise SystemExit(f"unexpected ERRORLEVELs {result[path('ERR.LOG')]!r}")
    for command, key, expected in checks:
        if expected is not None and result[key] != expected:
            raise SystemExit(f'unexpected stdout from {command}: {result[key]!r}')
    screen = (work / 'screens.txt').read_text()

    def data(name):
        return result[names[name]]

    if data('active') == 'B: の割り当て先は A: です\r\n'.encode('cp932'):
        switch, param = 'スイッチが正しくありません', '引数が正しくありません'
    elif data('active') == b'Original B: set to A:\r\n':
        switch, param = 'Invalid switch', 'Invalid parameter'
    else:
        raise SystemExit(f"unexpected mapping {data('active')!r}")
    errors = [line for line in screen.splitlines() if line.startswith('ASSIGN: ')]
    expected = [(switch, '/BAD'), (param, 'B='), (param, 'B /STA'),
                (param, 'B=Z'), (switch, '/BAD')]
    if errors != [f'ASSIGN: {kind} - {arg}' for kind, arg in expected]:
        raise SystemExit(f'bad diagnostics {errors!r}')
    if not data('active') == data('untouched') == data('updated'):
        raise SystemExit('mapping changed unexpectedly')
    psp, env, owner, paragraphs = struct.unpack('<4H', data('psp'))
    if (not psp or env or psp != owner or paragraphs != 99 or data('psp') != data('reset')
            or data('memory') != data('after') or
            not re.search(rb'(?m)^ASSIGN +1600\r?$', data('memory'))):
        raise SystemExit('incorrect TSR environment, ownership or memory usage')
    if (work / 'second.d88').read_bytes() != other or result[path('SAME.TXT')] != b'A' * 128:
        raise SystemExit('data changed')
    print('PASS', model, len(checks), 'commands, ordinary and extended FCBs, 1600 bytes')


def full_td():
    """480 tracks, 38 sectors per track, 2,270 allocated 4 KiB clusters."""
    header = bytearray(0x7a0)
    header[:3] = b'2TD'
    header[0x1b] = 0x50
    track = (512 + 16) * 38
    struct.pack_into('<I', header, 28, len(header) + 480 * track)
    for i in range(480):
        struct.pack_into('<I', header, 32 + 4*i, len(header) + i * track)
    fat = bytearray(7 * 512)
    fat[:3] = b'\xe9\xff\xff'
    for i in range(2, 2272):
        fat12_set(fat, i, i + 1 if i < 2271 else 0xfff)
    raw = bytearray(18240 * 512)
    raw[512:15*512] = fat + fat
    struct.pack_into('<11sB10xHHHI', raw, 15*512, b'FULL    BIN', 32, 0, 0x5861, 2, 2270*4096)
    media = header
    for i in range(18240):
        media.extend(struct.pack('<BBBBH8xH', i//76, (i//38) % 2, i % 38 + 1, 2, 38, 512))
        media.extend(raw[i*512:(i+1)*512])
    return media


def td_suite(image, out):
    sector, files = system_files(image, ['ASSIGN.COM', 'CHKDSK.COM'])
    files.append(probe(out, 'TDTEST.COM', '-DTD'))
    media = disk(sector, files, [
        'TDTEST', 'IF NOT ERRORLEVEL 1 GOTO END',
        'ASSIGN B=C', 'IF ERRORLEVEL 1 GOTO END', 'ASSIGN /STATUS',
        'TDTEST', 'IF ERRORLEVEL 1 GOTO END',
        'ASSIGN', 'IF ERRORLEVEL 1 GOTO END',
        'TDTEST', 'IF NOT ERRORLEVEL 1 GOTO END',
        'CHKDSK C:', 'IF NOT ERRORLEVEL 1 ECHO ASSIGN 2TD PASS', ':END'])
    work = out / 'td'
    td = full_td()
    _, screens = boot(work, 'va2', media, [(3650, '')], td=td)
    if ('ASSIGN 2TD PASS' not in screens[-1].splitlines()
            or not screens[-1].endswith('A:\\>') or (work / 'td.d88').read_bytes() != td):
        raise SystemExit(screens[-1])
    inspect_disk(work / 'boot.d88')
    print('PASS va2 B=C, 08F6h and 08F7h, unchanged 2TD')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = scratch_dir(args.output)
    floppy_suite(args.image, out, args.model)
    if args.model == 'va2':
        td_suite(args.image, out)


if __name__ == '__main__':
    main()
