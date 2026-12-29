"""Check DOS IOCTL 4408h on a synthetic 40 MB SASI disk."""
from pathlib import Path
import subprocess
import sys
import tempfile

from command_test import HERE, ROOT, boot, disk, system_files

sys.path.insert(0, str(ROOT / 'docs/D2'))
from mkhdi import make


def main(image):
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        probe = out / 'HDFIX.COM'
        subprocess.run(['nasm', '-f', 'bin', '-o', probe, HERE / 'HDFIX.NAS'], check=True)
        sector, files = system_files(image, [])
        files.append((probe.name, probe.read_bytes(), 32))
        floppy = disk(sector, files, ['HDFIX'])
        hdi = out / 'blank.hdi'
        make(hdi, 40, 'nec')
        for model in ('va2', 'va'):
            _, screens = boot(out / model, model, floppy, [(750, '')], sasi=hdi.read_bytes())
            print(model, screens[-1], flush=True)
            if 'C FIXED' not in screens[-1].splitlines() or not screens[-1].endswith('A:\\>'):
                raise SystemExit(f'{model}: expected a fixed C drive')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
