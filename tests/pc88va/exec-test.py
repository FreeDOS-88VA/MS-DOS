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
from build import compose, d88, FIRST_DATA, SECTOR, SPT
from readfile import raw_image, read_file


def assemble(out, name, *options, source='EXECMEM.NAS'):
    output = out / name
    subprocess.run(['nasm', '-f', 'bin', *options, HERE / source,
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


def relocations(count, table=28, child=None, trim=0):
    # Each entry describes a separate word, using both offset and segment.
    # Keep the resident image in its own sector for the I/O error tests.
    header = 2 * SECTOR if table == SECTOR else SECTOR
    words = struct.pack('<512H', *range(512))
    start = 0
    if child is not None:
        start = 0x40
        if len(child) > start:
            raise ValueError('relocation targets overlap child code')
        words = (child.ljust(start, b'\0') + words)[:SECTOR]
    entries = b''.join(struct.pack('<HH', n % 16, n // 16)
                       for n in range(start, start + count * 2, 2))
    size = header if trim else header + SECTOR
    fields = struct.pack('<2s13H', b'MZ', 0, size // 512, count, header // 16,
                         32, 0xffff, 0, SECTOR, 0, 0, 0, table, 0)
    directory = fields.ljust(table, b'\0') + entries
    if len(directory) > header:
        raise ValueError('relocation table too large')
    if trim:
        return directory[:-trim]  # zero resident length, incomplete table
    return directory.ljust(header, b'\0') + words


def relocation_cases(out):
    child = assemble(out, 'CHILD.BIN', '-DCHILD', source='EXECREL.NAS')
    cases = {
        'EXECREL.COM': assemble(out, 'EXECREL.COM', source='EXECREL.NAS'),
        'ZERO.EXE': relocations(0, table=SECTOR),
        'ONE.EXE': relocations(1),
        'BATCH.EXE': relocations(99),
        'NEXT.EXE': relocations(100),
        'EXACT.EXE': relocations(198),
        'LAST.EXE': relocations(205),
        'CUTFIRST.EXE': relocations(99, trim=1),
        'CUTLAST.EXE': relocations(205, trim=1),
        'MISSING.EXE': relocations(100, trim=4),
        'IOERR.EXE': relocations(205, child=child),
        'BADTAB.EXE': relocations(205, table=SECTOR, child=child),
        'PROGRAM.EXE': relocations(205, child=child),
    }
    return cases, list(cases)[1:] + ['MEMORY']


def missing_sectors(disk, files):
    # Follow fcb-age-media.py. Change just the R field of each selected
    # sector ID. The header remains readable in the first sector.
    image = bytearray(disk)
    lba = FIRST_DATA
    for name, payload, _ in files:
        if name in ('ZERO.EXE', 'IOERR.EXE', 'BADTAB.EXE'):
            track, sector = divmod(lba + 1, SPT)
            offset, = struct.unpack_from('<I', image, 0x20 + track * 4)
            r = offset + sector * (16 + SECTOR) + 2
            if image[r] != sector + 1:
                raise ValueError('unexpected D88 track')
            image[r] = 0xf5
        lba += (len(payload) + SECTOR - 1) // SECTOR
    return bytes(image)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('scratch', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    parser.add_argument('--suite', choices=['memory', 'reloc'], default='memory')
    args = parser.parse_args()
    out = args.scratch.resolve()
    if ROOT == out or ROOT in out.parents:
        parser.error('use a fresh directory outside the repository')
    out.mkdir(parents=True)
    raw = raw_image(args.image.read_bytes())
    files = [(n, read_file(raw, n), a) for n, a in
             [('IO.SYS', 7), ('MSDOS.SYS', 7), ('COMMAND.COM', 32),
              ('CONFIG.SYS', 32), ('CHKDSK.COM', 32)]]
    reloc = args.suite == 'reloc'
    cases, labels = relocation_cases(out) if reloc else memory_cases(out)
    probe = b'EXECREL' if reloc else b'EXECMEM'
    batch = (b'@ECHO OFF\r\nPROMPT $P$G\r\n' + probe + b' >EXEC.LOG\r\n'
             b'IF ERRORLEVEL 1 ECHO TEST FAILED\r\n'
             b'IF NOT ERRORLEVEL 1 ECHO EXEC PASSED\r\n'
             b'CHKDSK A:\r\nIF NOT ERRORLEVEL 1 ECHO CHECK OK\r\n')
    files.append(('AUTOEXEC.BAT', batch, 32))
    files.extend((n, data, 32) for n, data in cases.items())
    disk = d88(compose(raw[:1024], files, 'EXEC', 0x5821, 0x20261227), 'EXEC')
    if reloc:
        disk = missing_sectors(disk, files)
    result, screens = boot(out / 'run', args.model, disk, [(3900 if reloc else 2300, '')])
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
