#!/usr/bin/env python3
"""Run the DOS EXEC tests on a fresh 2HD disk. See docs/X2/exec-memory.md."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys

from vaeg_test import boot

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'pc88va/build'))
from build import compose, d88
from readfile import raw_image, read_file


def assemble(out, name, *options):
    output = out / name
    subprocess.run(['nasm', '-f', 'bin', *options, HERE / 'EXECMEM.NAS',
                    '-o', output], check=True)
    return output.read_bytes()


def mz(pages=1, header=2, minimum=32, maximum=0xffff, check_minimum=False):
    # Normal exit 42. MAXMIN also checks the available paragraphs via
    # PSP:2 minus CS before exiting. Its own stack lies inside the image.
    code = b'\xb8\x2a\x4c\xcd\x21'
    if check_minimum:
        code = bytes.fromhex('a1 02 00 8c ca 29 d0 83 f8 3e 73 05 b8 01 4c cd 21') + code
    fields = struct.pack('<2s13H', b'MZ', 0, pages, 0, header, minimum, maximum,
                         0, 480, 0, 0, 0, 28, 0)
    return (fields.ljust(32, b'\0') + code).ljust(512, b'\0')


def memory_cases(out):
    normal = mz()
    big = assemble(out, 'BIG.BIN', '-DCHILD_SP=0xfffe')
    small = assemble(out, 'LOW.BIN', '-DCHILD_SP=0x3fe')
    cases = {
        'EXECMEM.COM': assemble(out, 'EXECMEM.COM'),
        'FIT.COM': big.ljust(0xfefe, b'Z'),
        'OVER.COM': big.ljust(0xfeff, b'Z'),
        'LONG.COM': big.ljust(0x10000, b'Z'),
        'NORMAL.EXE': normal,
        'HEADER.EXE': mz(header=33),
        'PAGES.EXE': mz(pages=0x801),
        'BADMIN.EXE': mz(minimum=0xffff),
        'MAXMIN.EXE': mz(maximum=1, check_minimum=True),
        'SMALL.COM': small.ljust(0x2fe, b'Z'),
        'LOWOVER.COM': small.ljust(0x2ff, b'Z'),
        'AGAIN.EXE': normal,
    }
    labels = ('FIT.COM OVER.COM LONG.COM NORMAL.EXE NUL HEADER.EXE PAGES.EXE '
              'BADMIN.EXE MAXMIN.EXE ENVLIMIT OVERLAY SMALL.COM '
              'LOWOVER.COM PARENT AGAIN.EXE MEMORY').split()
    return cases, labels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    args = parser.parse_args()
    out = args.scratch.resolve()
    if ROOT == out or ROOT in out.parents:
        parser.error('use a fresh directory outside the repository')
    out.mkdir(parents=True)
    raw = raw_image(args.image.read_bytes())
    files = [(n, read_file(raw, n), a) for n, a in
             [('IO.SYS', 7), ('MSDOS.SYS', 7), ('COMMAND.COM', 32),
              ('CONFIG.SYS', 32), ('CHKDSK.COM', 32)]]
    cases, labels = memory_cases(out)
    batch = (b'@ECHO OFF\r\nPROMPT $P$G\r\nEXECMEM >EXEC.LOG\r\n'
             b'IF ERRORLEVEL 1 ECHO TEST FAILED\r\n'
             b'IF NOT ERRORLEVEL 1 ECHO EXEC PASSED\r\n'
             b'CHKDSK A:\r\nIF NOT ERRORLEVEL 1 ECHO CHECK OK\r\n')
    files.append(('AUTOEXEC.BAT', batch, 32))
    files.extend((n, data, 32) for n, data in cases.items())
    disk = d88(compose(raw[:1024], files, 'EXEC', 0x5821, 0x20261227), 'EXEC')
    result, screens = boot(out / 'run', args.model, disk, [(2300, '')])
    log = read_file(raw_image(result), 'EXEC.LOG').decode('ascii')
    print(log, screens[-1], sep='\n')
    if (log.splitlines() != [label + ' OK' for label in labels]
            or 'EXEC PASSED' not in screens[-1].splitlines() or 'TEST FAILED' in screens[-1]
            or 'CHECK OK' not in screens[-1].splitlines()
            or not screens[-1].endswith('A:\\>')):
        raise SystemExit('EXEC or CHKDSK failed')
    print('PASS', args.model, len(labels), 'cases')


if __name__ == '__main__':
    main()
