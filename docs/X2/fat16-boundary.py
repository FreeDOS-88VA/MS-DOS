#!/usr/bin/env python3
"""Create or check the X2 FAT16 scratch disk. See allocate.md for DOS commands."""
import argparse
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'docs/D2'))
from mkhdi import BLOCK, HEADER, make

VBR = HEADER + 4 * BLOCK
SECTOR = 512
LIMIT = 65536 * SECTOR


def geometry(f):
    f.seek(VBR)
    header = f.read(SECTOR)
    bps, spc, reserved, copies, entries, _, _, spf = struct.unpack_from('<HBHBHHBH', header, 11)
    if (bps, spc, reserved, copies, entries, spf) != (512, 4, 1, 2, 512, 80):
        raise ValueError('unexpected D2 BPB or overwritten boot sector')
    data_start = reserved + copies * spf + entries // 16
    # Leave just one free cluster before the end of the file chain.
    # Its final sector is 10000h. Wrong carry handling overwrites LBA 0.
    hole = 2 + (65536 - data_start) // spc
    if data_start + (hole - 2) * spc != 65533:
        raise ValueError('fixture would not cross the sector boundary')
    clusters = list(range(2, hole)) + list(range(hole + 1, LIMIT // (spc * bps) + 3))
    return spf, spc, data_start, hole, clusters


def prepare(path):
    make(path, 40, 'native', 16)  # exclusive creation
    with path.open('r+b') as f:
        spf, spc, data, hole, chain = geometry(f)
        fat = bytearray(spf * SECTOR)
        fat[:4] = b'\xf8\xff\xff\xff'
        for cur, nxt in zip(chain, chain[1:] + [0xffff]):
            struct.pack_into('<H', fat, cur * 2, nxt)
        f.seek(VBR + SECTOR)
        f.write(fat * 2)
        f.write(struct.pack('<11sB10xHHHI', b'BOUND   BIN', 32, 0, 0x5821, 2, LIMIT - 7))
        f.seek(VBR + 65533 * SECTOR)
        f.write(b'!' * (spc * SECTOR))
        f.seek(VBR + (data + (chain[-1] - 2) * spc) * SECTOR)
        f.write(b'Q' * (spc * SECTOR - 7) + b'!' * 7)


def check(path, original):
    if path.samefile(original):
        raise ValueError('use a separate pristine image for comparison')
    with path.open('rb') as f, original.open('rb') as before:
        spf, spc, data, hole, chain = geometry(f)
        f.seek(0)
        if f.read(VBR + SECTOR) != before.read(VBR + SECTOR):
            raise ValueError('HDI prefix or VBR changed')
        fat = f.read(spf * SECTOR)
        if f.read(len(fat)) != fat:
            raise ValueError('FAT copies differ')
        expected = bytearray(before.read(len(fat)))
        extra = chain[-1] + 1
        for cur, nxt in [(hole, 0xffff), (chain[-1], extra), (extra, 0xffff)]:
            struct.pack_into('<H', expected, cur * 2, nxt)
        if fat != expected:
            raise ValueError('unexpected FAT links')
        root = f.read(64)
        if (root[:11] != b'BOUND   BIN' or struct.unpack_from('<HI', root, 26) != (2, LIMIT + 6)
                or root[32:43] != b'CROSS      ' or not root[43] & 16
                or struct.unpack_from('<H', root, 58)[0] != hole):
            raise ValueError('wrong file length or directory placement')
        f.seek(VBR + 65533 * SECTOR)
        directory = f.read(spc * SECTOR)
        if (directory[:11] != b'.          ' or directory[32:43] != b'..         '
                or any(directory[64:])):
            raise ValueError('new directory was not cleared across LBA 10000h')
        f.seek(VBR + (data + (chain[-1] - 2) * spc) * SECTOR)
        if f.read(spc * SECTOR + 6) != b'Q' * (spc * SECTOR - 7) + b'ABCDE\r\nGROW\r\n':
            raise ValueError('append at 32 MiB failed')
        print('PASS: VBR, both FATs, directory at sectors 65533-65536, file end and append')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('--check-against', type=Path)
    args = parser.parse_args()
    if args.check_against:
        check(args.image, args.check_against)
    elif ROOT in args.image.resolve().parents:
        parser.error('create the scratch image outside the repository')
    else:
        prepare(args.image)
