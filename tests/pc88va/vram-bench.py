"""Benchmark three VRAM.COM cooked INT 21h/AH=40h CON writes on patched vaeg."""
import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess

from command_test import boot, disk, scratch_dir, system_files

BANK = re.compile(r'banktrace port=153 val=([\da-f]{2}) sysm_bank=([\da-f]{2}) '
                  r'old=([\da-f]{2}) tick=(\d+) hz=(\d+)')
ROM = re.compile(r'conbench int83 ah=([\da-f]{2})')
MARKER = 'BENCH-OK PLANES-OK'


def trace(log):
    """Return guest ticks, frequency, port writes, bank changes, and INT 83h AH counts."""
    begin = end = None
    writes = changes = 0
    saw_rom_trace = False
    calls = Counter()
    with log.open(errors='replace') as stream:
        for line in stream:
            bank = BANK.fullmatch(line.rstrip())
            if bank:
                val, new, old = (int(x, 16) for x in bank.group(1, 2, 3))
                tick, hz = map(int, bank.group(4, 5))
                tag = val & 0xa0
                if tag == 0x20 and begin is None and new == old:
                    begin = (tick, hz, val & 0x5f)
                elif tag == 0xa0 and begin and end is None and new == old:
                    end = (tick, hz, val & 0x5f)
                elif tag in (0x20, 0xa0):
                    raise ValueError('unexpected or bank-changing timing marker')
                elif begin and end is None:
                    writes += 1
                    changes += new != old
            else:
                rom = ROM.fullmatch(line.rstrip())
                if rom:
                    saw_rom_trace = True
                    if begin and end is None:
                        calls[int(rom[1], 16)] += 1
    if begin is None or end is None or not saw_rom_trace:
        raise ValueError('missing timing markers or INT 83h trace (use vram-bench-vaeg.patch)')
    if begin[1:] != end[1:] or not begin[1]:
        raise ValueError('timing markers disagree on bank/mode or clock rate')
    ticks = (end[0] - begin[0]) & 0xffffffff
    if not 0 < ticks < begin[1] * 20:
        raise ValueError(f'out-of-range guest tick delta: {ticks}')
    return ticks, begin[1], writes, changes, calls


def workload(out, model, sector, files, name, native=False):
    out.mkdir()
    chunk = 'abcあ亜-' if name == 'sjis' else 'abcdefg-'
    lines = [f'LINE {i:02d}: ' + chunk * 6 + 'xyz012' for i in range(16)]
    payload = ('\r\n'.join(lines) + '\r\n').encode('cp932')
    (out / 'payload.bin').write_bytes(payload)
    options = ['-DSCROLL'] if name == 'scroll' else []
    subprocess.run(['nasm', '-f', 'bin', *options, '-o', 'bench.com',
                    str(Path(__file__).resolve().with_suffix('.asm'))], cwd=out, check=True)
    media = disk(sector, files + [('BENCH.COM', (out / 'bench.com').read_bytes(), 32)],
                 ['VRAM', 'BENCH', f'IF NOT ERRORLEVEL 1 ECHO {MARKER}'])
    run = out / 'run'
    _, (screen,) = boot(run, model, media, [(1450, '')], ram=640, fdctrace=True)
    expected = [''] * (6 if name == 'scroll' else 0) + lines + [MARKER, 'A:\\>']
    if screen.splitlines() != expected:
        raise ValueError(f'unexpected DOS completion/display; see {run / "screens.txt"}')
    ticks, hz, writes, changes, calls = trace(run / 'vaeg.log')
    if native and calls:
        raise ValueError(f'native write issued INT 83h: {dict(calls)}')
    if not native and name == 'scroll' and calls[0x0d] != len(lines):
        raise ValueError(f'expected one ROM Index per LF, got {calls[0x0d]}')
    counts = ' '.join(f'{ah:02X}h:{n}' for ah, n in sorted(calls.items())) or 'none'
    print(f'{model} {name}: {len(payload)} B, {ticks} ticks @ {hz} Hz '
          f'({ticks / hz * 1000:.3f} ms), 0153h {writes} writes / {changes} transitions, '
          f'INT 83h AH={counts}', flush=True)
    print(f'  {len(expected) - len(lines) - 2} leading blank rows; '
          f'{lines[0]!r} … {lines[-1]!r}; {MARKER}; A:\\>', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('model', choices=['va', 'va2'])
    parser.add_argument('--native', action='store_true', help='require zero INT 83h in the write window')
    args = parser.parse_args()
    out = scratch_dir(args.out)
    sector, files = system_files(args.image, ['VRAM.COM'])
    for name in ('ascii', 'sjis', 'scroll'):
        try:
            workload(out / name, args.model, sector, files, name, args.native)
        except ValueError as exc:
            raise SystemExit(f'{args.model} {name}: {exc}') from exc


if __name__ == '__main__':
    main()
