"""Build and boot VNTTEST on fresh disposable VA and VA2 disks."""
import argparse
from pathlib import Path
import runpy
from struct import unpack_from

if not __debug__:
    raise SystemExit('vram-native-test.py requires assertions; run Python without -O or PYTHONOPTIMIZE.')

from command_test import HERE, ROOT, boot, disk, scratch_dir, system_files
from build import Dos, EMU, dos_text, expect, mz_image


def build_probe(out, tools):
    for source in (HERE / 'VNTTEST.ASM', ROOT / 'v4.0/pc88va/VANTEXT.INC'):
        (out / source.name).write_bytes(dos_text(source.read_bytes()))
    dos = Dos(EMU / 'emu2', out, out)
    dos.run(out, tools / 'MASM.EXE', 'VNTTEST,VNTTEST.OBJ,VNTTEST.LST;')
    dos.run(out, tools / 'LINK.EXE', 'VNTTEST,VNTTEST.EXE;')
    return mz_image(expect(out / 'VNTTEST.EXE'), origin=0x100)


def check_capture(path, screen):
    data = path.read_bytes()
    frame, attr, height, cursor, sprite = unpack_from('<5I', data, 16 + len('s0'))
    mem = data[16 + len('s0') + 28:]
    assert (frame, attr, height, cursor, sprite) == (0x7f00, 0x8000, 16, 31, 0x7e00)

    def words(offset, count):
        return unpack_from(f'<{count}H', mem, offset)

    rsa, hi, rh, rw = words(frame + 0x10, 4)
    assert (rsa, hi, rh, rw) == (5 * 160, 0, 400, 640)
    assert words(frame + 4, 4) == (200, 0, 160, 0x7001)
    assert words(sprite, 31 * 4) == (0,) * (31 * 4)
    assert words(sprite + 31 * 8, 4) == (0x4c0, 0x458, 0x3ed0, 0xf0)
    assert words(0x7da0, 16) == (0,) * 14 + (0xff, 0)

    def row(offset, glyphs, colors):
        assert words(offset, 80) == tuple(glyphs), f'glyphs at {offset:04x}'
        assert words(offset + attr, 80) == tuple(colors), f'attributes at {offset:04x}'

    def line(offset, n, blank_color):
        # The bottom row was erased with the preceding line's color.
        prefix = list(f'L{n:03X}'.encode())
        pairs = [0x2204, 0xa204, 0x2110, 0xa110, 0x213f, 0xa13f]
        color = ((n & 7) + 1) * 16
        row(offset, prefix + pairs + [32] * 69 + [ord('R')],
            [color] * 10 + [blank_color] * 69 + [color])

    for i, n in enumerate(range(333, 357)):
        line(rsa + 160 * i, n, (((n - 1) & 7) + 1) * 16)
    row(rsa + 24 * 160, [32] * 80, [0x50] * 80)
    # The first five rows at the head were compacted, but have since scrolled off.
    for i, n in enumerate(range(328, 333)):
        line(160 * i, n, (((n - 1) & 7) + 1) * 16)
    row(0x7d00, [ord('L'), 0x2204, 0xa204, ord('F')] + [32] * 75 + [ord('!')],
        [0x54] * 4 + [0x70] * 75 + [0x64])
    assert screen.splitlines() == [f'L{n:03X}あ亜漾' + ' ' * 69 + 'R' for n in range(333, 357)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--tools', type=Path, default=ROOT / 'build/dos/va')
    args = parser.parse_args()
    out = scratch_dir(args.out)
    probe = build_probe(out, args.tools.resolve())
    sector, files = system_files(args.image, ['VRAM.COM'])
    media = disk(sector, files + [('VNTTEST.COM', probe, 32)], ['VRAM', 'VNTTEST'])
    trace = runpy.run_path(str(HERE / 'vram-bench.py'))['trace']
    for model in ('va', 'va2'):
        run = out / model
        _, (screen,) = boot(run, model, media, [(1500, '')], ram=640,
                            screenshots=(1510,), fdctrace=True)
        check_capture(run / 's0.tvram.bin', screen)
        ticks, hz, writes, changes, calls = trace(run / 'vaeg.log')
        assert changes > 0 and writes > 0 and not calls, calls
        print(f'{model}: PASS 80x25, 357 scrolls (two compactions), RSA=0320h, '
              f'exact text/attributes, cursor/label, four GVRAM planes intact, INT 83h=0 '
              f'({writes} bank writes, {ticks / hz:.3f}s guest)', flush=True)


if __name__ == '__main__':
    main()
