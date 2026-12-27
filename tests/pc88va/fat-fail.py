#!/usr/bin/env python3
"""Build disposable 2HD media from a VA system image and run FATFAIL.
Set VAEG, VAEG_ROMS and VAEG_QA (vaeg tools/qa). Requires NASM.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'pc88va/build'))
from build import compose, d88, dos_name, FIRST_DATA, ROOT_SECTORS, SECTOR
from readfile import raw_image, read_file

PAYLOAD = b'Q' * SECTOR
FILE = 'X2DATA.BIN'


def media(source, out):
    raw = raw_image(source.read_bytes())
    probe = out / 'FATFAIL.COM'
    subprocess.run(['nasm', '-f', 'bin', HERE / 'FATFAIL.NAS', '-o', probe], check=True)
    files = [(name, read_file(raw, name), attr) for name, attr in
             [('IO.SYS', 7), ('MSDOS.SYS', 7), ('COMMAND.COM', 32),
              ('CONFIG.SYS', 32), ('AUTOEXEC.BAT', 32), ('CHKDSK.COM', 32)]]
    files.append(('FATFAIL.COM', probe.read_bytes(), 32))
    # Keep FAT sector two cold until the write. FAT12 entry 700 starts
    # at byte 1050. No reads of the padding file are needed.
    first = 2 + sum((len(data) + SECTOR - 1) // SECTOR for _, data, _ in files)
    files += [('PAD.BIN', bytes((700 - first) * SECTOR), 32), (FILE, PAYLOAD, 32)]
    return d88(compose(raw[:SECTOR], files, 'X2', 0x5821, 0x20261227), 'X2')


def boot(out, model, disk, commands):
    from m75_scsi_harness import decode_screen
    out.mkdir()
    path = out / 'boot.d88'
    path.write_bytes(disk)
    script = ['debug-script 1', 'limit-frame ' + str(commands[-1][0] + 400)]
    for n, (frame, cmd) in enumerate(commands):
        script += [f'wait-frame {frame}', f'capture-tvram s{n}']
        if cmd:
            script.append('input-line ' + cmd)
    (out / 'run.debug').write_text('\n'.join(script + ['exit', '']))
    args = [os.environ['VAEG'], '--model', model, '--roms', os.environ['VAEG_ROMS'],
            '--no-cfg', '--no-bkupmem', '--debug', '--nowait', '--frameskip', 'full',
            '--debug-output-dir', '.', '--debug-script', 'run.debug',
            '--fdd1', 'boot.d88', '--fdd2', 'none', '--2td-drives', '0']
    env = dict(os.environ, TMPDIR=str(out), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    with (out / 'vaeg.log').open('wb') as log:
        subprocess.run(args, cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT,
                       check=True, timeout=480)
    screens = []
    for n in range(len(commands)):
        lines = decode_screen(out / f's{n}.tvram.bin')['lines']
        screens.append('\n'.join(s.rstrip('? ') for s in lines).rstrip())
    (out / 'screens.txt').write_text('\n====\n'.join(screens) + '\n')
    return path.read_bytes(), screens


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image', type=Path)
    ap.add_argument('scratch', type=Path)
    ap.add_argument('model', choices=['va', 'va2'])
    a = ap.parse_args()
    sys.path.insert(0, os.environ['VAEG_QA'])
    out = a.scratch.resolve()
    if ROOT == out or ROOT in out.parents:
        ap.error('use a new scratch directory outside the repository')
    out.mkdir(parents=True)
    initial = media(a.image, out)
    disk, screens = boot(out / 'write', a.model, initial, [(1400, 'FATFAIL'), (2300, '')])
    print(screens[-1], flush=True)
    before, after = map(raw_image, (initial, disk))
    match = re.search(r'X2 CF=(.) AX=(....) FAT=(..)/(..) INT24=(..)', screens[-1])
    if not match or match.groups()[2:] != ('06', '03', '01'):
        raise SystemExit('required FAT retries and INT 24h Fail not observed')
    if match.groups()[:2] != ('1', '0005'):
        raise SystemExit('expected write error 5 (access denied)')
    # DOS marks the SFT dirty before the failed lookup. Only this file's
    # modification time and date may differ on close.
    root = (FIRST_DATA - ROOT_SECTORS) * SECTOR
    stamp = before.index(dos_name(FILE), root, FIRST_DATA * SECTOR) + 22
    if before[:stamp] != after[:stamp] or before[stamp + 4:] != after[stamp + 4:]:
        raise SystemExit('failed write changed the disk beyond the timestamp')

    disk, screens = boot(out / 'reboot', a.model, disk,
                         [(1400, 'ECHO APPEND>>' + FILE), (2150, 'CHKDSK A:'),
                          (3300, 'IF NOT ERRORLEVEL 1 ECHO X2CHECKOK'), (3950, '')])
    print(screens[-1], flush=True)
    raw = raw_image(disk)
    if raw[1024:3072] != raw[3072:5120] or read_file(raw, FILE) != PAYLOAD + b'APPEND\r\n':
        raise SystemExit('normal append failed after reboot')
    if ('CHKDSK A:' not in screens[-2] or not screens[-2].endswith('A:\\>')
            or not re.search(r'^ +582,?656 ', screens[-2], re.M)
            or 'X2CHECKOK' not in screens[-1].splitlines()):
        raise SystemExit('expected CHKDSK to report 569 free clusters and return to the prompt')
    print('PASS', a.model, 'check CHKDSK output above')


if __name__ == '__main__':
    main()
