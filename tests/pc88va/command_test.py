"""Shared disposable-disk helpers for the VA command tests."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT / 'pc88va/build'), str(ROOT / 'docs/J1')]
from build import compose, d88, FIRST_DATA, SECTOR, TOTAL
from readfile import raw_image, read_file
from check import contents
from vaeg_test import boot


def scratch_dir(path):
    target = path.resolve()
    if target == ROOT or ROOT in target.parents:
        raise ValueError('use a new scratch directory outside the repository')
    target.mkdir(parents=True)
    return target


def system_files(image, programs):
    raw = raw_image(image.read_bytes())
    files = [(name, read_file(raw, name), attr) for name, attr in
             [('IO.SYS', 7), ('MSDOS.SYS', 7), ('COMMAND.COM', 32), ('CONFIG.SYS', 32)]]
    files.extend((name, read_file(raw, name), 32) for name in programs)
    return raw[:SECTOR], files


def disk(boot_sector, files, commands):
    batch = ['@ECHO OFF', 'PATH A:\\', 'PROMPT $P$G'] + commands + ['']
    autoexec = ('AUTOEXEC.BAT', '\r\n'.join(batch).encode('cp932'), 32)
    raw = compose(boot_sector, files + [autoexec], 'VA TEST', 0x5821, 0x20261227)
    return d88(raw, 'VA TEST')


def run(out, model, media, frames, marker, second=None, *, ram=None):
    result, screens = boot(out, model, media, [(frames, '')], second, ram=ram)
    text = screens[-1]
    print(text, flush=True)
    if marker not in text.splitlines() or not text.endswith('A:\\>'):
        raise SystemExit('guest batch incomplete or error marker missing')
    files, dirs = inspect_disk(out / 'boot.d88')
    return result, files, dirs


def inspect_disk(image):
    raw = raw_image(image.read_bytes())
    if raw[SECTOR:3*SECTOR] != raw[3*SECTOR:5*SECTOR] or raw[SECTOR:SECTOR+3] != b'\xfe\xff\xff':
        raise SystemExit('FAT12 copies or reserved entries damaged')
    files, dirs = contents(image)
    # These fixtures use one cluster per subdirectory (at most 30 children).
    # The J1 walk checks for cross-links. Count allocated clusters as well
    # so that losing a chain without freeing its clusters cannot pass.
    expected = len(dirs) + sum((len(data) + SECTOR - 1) // SECTOR for data in files.values())
    allocated = 0
    for cluster in range(2, 2 + TOTAL - FIRST_DATA):
        offset = SECTOR + cluster * 3 // 2
        word = int.from_bytes(raw[offset:offset + 2], 'little')
        entry = word >> 4 if cluster & 1 else word & 0xfff
        allocated += bool(entry)
    if allocated != expected:
        raise SystemExit(f'expected {expected} allocated clusters, found {allocated}')
    return files, dirs


def path(name):
    # Split first. A Shift-JIS trail byte may have the value 5Ch.
    return tuple(part.encode('cp932') for part in name.split('\\'))


def compare(files, dirs, expected_files, expected_dirs):
    if dirs != expected_dirs:
        raise SystemExit(f'unexpected directory differences: {dirs ^ expected_dirs}')
    if files.keys() != expected_files.keys():
        raise SystemExit(f'unexpected file differences: {files.keys() ^ expected_files.keys()}')
    for name, data in expected_files.items():
        if files[name] != data:
            raise SystemExit(f'unexpected contents of {name!r}')
