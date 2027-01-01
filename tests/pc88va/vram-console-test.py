"""Compare VRAM console output with the ROM path on a disposable disk."""
import argparse
import struct
import subprocess
from pathlib import Path

from command_test import disk, inspect_disk, path, run, scratch_dir, system_files

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('reference', type=Path, help='disk from before the direct console change')
parser.add_argument('image', type=Path)
parser.add_argument('out', type=Path)
parser.add_argument('model', choices=['va', 'va2'])
parser.add_argument('--mode', choices=['cooked', 'raw', 'string'], default='cooked')
args = parser.parse_args()
out = scratch_dir(args.out)
probe = out / 'probe.com'
subprocess.run(['nasm', '-f', 'bin', '-o', probe, Path(__file__).with_name('vram-console.asm')],
               check=True)
states = []
for image, subdir in ((args.reference, 'old'), (args.image, 'new')):
    sector, files = system_files(image, ['VRAM.COM'])
    files.append(('PROBE.COM', probe.read_bytes(), 32))
    command = {'cooked': 'PROBE', 'raw': 'PROBE RAW', 'string': 'PROBE STR'}[args.mode]
    media = disk(sector, files, ['VRAM', command, 'IF NOT ERRORLEVEL 1 ECHO CONSOLE-OK'])
    _, contents, _ = run(out / subdir, args.model, media, 1450, 'CONSOLE-OK', ram=640)
    counts = struct.unpack('<4H', contents[path('COUNTS.BIN')])
    capture = out / subdir / 's0.tvram.bin'
    from m75_scsi_harness import decode_screen
    screen = decode_screen(capture)
    lines = screen['lines']
    states.append(lines)
    row = next(i for i, line in enumerate(lines) if line.startswith('last line in reverse cyan'))
    raw = capture.read_bytes()
    header_size = 44 + len(screen['run_id'].encode())
    table = header_size + screen['texttable']
    start = struct.unpack_from('<I', raw, table + 0x10)[0]
    attribute = raw[header_size + screen['attroffset'] + start + row * 160]
    if attribute != 0x54:
        raise SystemExit(f'{subdir}: expected cyan with reverse, got {attribute:#x}')
    if subdir == 'old':
        previous = sum(counts)
    elif sum(counts) * 4 >= previous:
        raise SystemExit(f'ROM calls did not fall sufficiently: {previous} -> {sum(counts)}')
    print(subdir, dict(zip(('Askloc', 'Askatr', 'Getadr', 'Locate'), counts)))
if states[0] != states[1]:
    raise SystemExit('console output differs from the reference')
