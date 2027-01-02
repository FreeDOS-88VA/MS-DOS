"""Shared INT 83h trace + poison fixture; see vram-takeover.asm."""
from pathlib import Path
import re
import subprocess
from struct import unpack_from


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


def probe(out):
    binary = out / 'takeover.com'
    subprocess.run(['nasm', '-f', 'bin', '-o', binary,
                    Path(__file__).with_name('vram-takeover.asm')], check=True)
    return 'TAKEOVER.COM', binary.read_bytes(), 32


def verify_trace(log):
    # The INT instruction trace runs before vector dispatch. The begin and
    # end markers write ignored bits only, even though the two banks differ.
    event = re.compile(r'conbench int83 ah=([\da-f]{2})|'
                       r'banktrace port=153 val=([\da-f]{2}) sysm_bank=([\da-f]{2}) '
                       r'old=([\da-f]{2}) tick=\d+ hz=\d+')
    regions = [[]]
    tags = []
    with log.open(errors='replace') as stream:
        for line in stream:
            match = event.fullmatch(line.rstrip())
            if not match:
                continue
            ah, value, new, old = match.groups()
            if ah is not None:
                regions[-1].append(ah)
            elif int(value, 16) & 0xa0:
                if new != old:
                    raise ValueError(f'{log}: bank-changing marker')
                tags.append(int(value, 16) & 0xa0)
                regions.append([])
    if tags != [0x20, 0xa0] or regions[0][-1:] != ['26'] or regions[2] != ['25']:
        raise ValueError(f'{log}: missing markers/positive INT 83h controls or late calls')
    if regions[1]:
        raise ValueError(f'{log}: software INT 83h in native window: {regions[1]}')
    print(f'{log}: protected window INT 83h=0; both trace controls seen', flush=True)
