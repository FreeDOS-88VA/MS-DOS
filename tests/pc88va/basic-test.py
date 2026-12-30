"""Run V3 BASIC under VA DOS and check graphics pixels across CLS variants."""
import argparse
import os
from pathlib import Path
import sys

from command_test import boot, disk, scratch_dir, system_files


def check(image, out, model):
    sector, files = system_files(image, ['BASIC.COM', 'CLS.COM', 'JFP.COM'])
    if model == 'low':
        files[3] = ('CONFIG.SYS', b'BIOSAREA=1000\r\n', 32)
        _, screens = boot(out, 'va2', disk(sector, files, ['BASIC', 'VER']), [(1200, '')], ram=640)
        if 'BIOSAREA=1340' not in screens[0] or 'MS-DOS Version 4.00' not in screens[0]:
            raise SystemExit('Reduced BIOSAREA was not rejected cleanly')
        return
    files.append(('LINE.BAS', b'10 SCREEN WIDTH 1,640,4\r\n20 FOR X=100 TO 540\r\n'
                  b'30 PSET (X,200),15\r\n40 NEXT X\r\n50 PRINT SQR(2#)\r\n', 32))
    commands = [(780, 'BASIC'), (1160, '10 PRINT 6*7'), (1370, 'RUN'),
                (1580, 'SYSTEM'), (1900, 'VER'), (2120, '')]
    shots = {}
    if model == 'va2':
        commands = [(780, 'BASIC /87'), (1130, 'LOAD "LINE.BAS"'), (1440, 'RUN'),
                    (1810, 'SYSTEM'), (2090, 'CLS'), (2210, 'CLS 3'),
                    (2460, 'BASIC /87'), (2810, 'LOAD "LINE.BAS"'), (3110, 'RUN'),
                    (3510, 'SYSTEM'), (3790, 'cls.com 3'), (4030, 'VER'), (4180, '')]
        # Capture before the next command. Plain CLS must leave the line intact.
        shots = {2080: True, 2200: True, 2450: False, 3780: True, 4020: False}
    _, screens = boot(out, model, disk(sector, files, ['JFP FEP']), commands,
                      ram=640, ndp=bool(shots), screenshots=[*shots, 4182] if shots else ())
    if 'MS-DOS Version 4.00' not in screens[-1] or not screens[-1].endswith('A:\\>'):
        raise SystemExit('SYSTEM did not return to DOS')
    if not shots:
        if ' 42' not in screens[-1]:
            raise SystemExit('BASIC program did not run')
        return
    sys.path.insert(0, os.environ['VAEG_QA'])
    from screen_compare import read_png
    for i in (3, 9):
        if '1.4142135623731' not in screens[i]:
            raise SystemExit('BASIC /87 LOAD or RUN failed')
    for frame, visible in shots.items():
        width, height, pixels = read_png((out / f'{frame}.png').read_bytes())
        if width != 640 or height < 400:
            raise SystemExit('Unexpected capture geometry')
        start = ((height-400+200)*width+100)*4
        lit = sum(any(pixels[i:i+3]) for i in range(start, start+441*4, 4))
        if lit != (441 if visible else 0):
            raise SystemExit(f'{frame}: {lit} lit pixels, expected visible={visible}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('model', choices=['va', 'va2', 'low'])
    args = parser.parse_args()
    check(args.image, scratch_dir(args.out) / args.model, args.model)
    print('PASS', args.model)
