# SPDX-License-Identifier: GPL-2.0-or-later
"""Working-tree inputs, pinned emu2 checkout, and release packaging."""
import argparse
from datetime import datetime, timedelta, timezone
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
IN_GIT = (ROOT / '.git').exists()
LOCK = json.loads((HERE / 'lock.json').read_text())
EMU = ROOT / 'build/emu2'
VENDOR = 'vendor/emu2'
HOSTDRV = 'vendor/hostdrv'
OUT = ROOT / 'out'


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args])


def digest(data):
    return hashlib.sha256(data).hexdigest()


def identity():
    if IN_GIT:
        commit, timestamp = git(ROOT, 'show', '-s', '--no-notes', '--no-show-signature',
                                '--format=%H%n%ct', 'HEAD', '--').decode().splitlines()
        branch = git(ROOT, 'rev-parse', '--abbrev-ref', 'HEAD').decode().strip()
        milestone = re.match(r'topic/([a-z](?:0|[1-9][0-9]*)(?:\.[1-9][0-9]*)*'
                             r'(?:[a-z](?:[1-9][0-9]*)?)?)(?:-|$)', branch)
        track = milestone[1] if milestone and len(milestone[1]) <= 25 else 'main'
        result = {'commit': commit, 'track': track, 'timestamp': int(timestamp)}
        tags = git(ROOT, 'tag', '--points-at', 'HEAD').decode().splitlines()
        releases = [tag for tag in tags
                    if re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+-[0-9]{8}', tag)]
        if len(releases) == 1:
            result['release'] = releases[0]
            result['track'] = 'main'
        return result
    return json.loads((ROOT / 'VERSION').read_text())


def release_identity(version):
    date = datetime.fromtimestamp(version['timestamp'], timezone(timedelta(hours=9)))
    return {'date': date.strftime('%Y%m%d'), 'date_source': 'commit-jst',
            'track': version['track'], 'short_commit': version['commit'][:8]}


def files(root, paths, in_git):
    """Read working files, using Git's index as the allowlist in a checkout."""
    if in_git:
        names = {os.fsdecode(name) for name in git(root, 'ls-files', '-z', '--', *paths).split(b'\0')
                 if name}
    else:
        names = set()
        for name in paths:
            path = root / name
            if path.is_dir():
                names.update(p.relative_to(root).as_posix() for p in path.rglob('*')
                             if not p.is_dir() and '__pycache__' not in p.parts)
            elif path.is_file():
                names.add(name)
            else:
                raise SystemExit(f'missing source path: {path}')
    for name in sorted(names):
        path = root / name
        if path.is_symlink() or not path.is_file():
            raise SystemExit(f'expected a regular source file: {path}')
        yield name, path


def stage_sources(dest):
    for name, path in files(ROOT, LOCK['msdos']['paths'], IN_GIT):
        if name.startswith('pc88va/build/'):
            continue
        target = dest / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)


def verify_tools(tools):
    for name, expected in LOCK['tool_sha256'].items():
        if digest((tools / name).read_bytes()) != expected:
            raise SystemExit('tool digest mismatch: ' + name)


def prepare_emu():
    if not IN_GIT and not (ROOT / VENDOR / 'LICENSE').is_file():
        raise SystemExit('missing bundled emu2 source')
    if not EMU.exists():
        EMU.parent.mkdir(parents=True, exist_ok=True)
        temp = EMU.with_name('emu2.new')
        try:
            if IN_GIT:
                pin = LOCK['emu2']
                subprocess.run(['git', 'clone', '--no-checkout', pin['repository'], str(temp)], check=True)
                subprocess.run(['git', '-C', str(temp), 'checkout', '--detach', pin['commit']], check=True)
                verify_emu(temp)
            else:
                shutil.copytree(ROOT / VENDOR, temp)
            temp.rename(EMU)
        finally:
            if temp.exists():
                shutil.rmtree(temp)
    if IN_GIT:
        verify_emu(EMU)


def verify_emu(path):
    if (not (path / '.git').exists() or
            git(path, 'rev-parse', 'HEAD').decode().strip() != LOCK['emu2']['commit'] or
            git(path, 'status', '--porcelain', '--untracked-files=no')):
        raise SystemExit(f'{path}: expected a clean checkout at the locked emu2 commit (run make clean)')


def xz(output, write):
    compressor = shutil.which('xz')
    if compressor is None:
        raise SystemExit('xz is required; install it or add it to PATH')
    temp = output.with_name(output.name + '.new')
    env = {k: v for k, v in os.environ.items() if k not in ('XZ_DEFAULTS', 'XZ_OPT')}
    try:
        with temp.open('wb') as dest:
            with subprocess.Popen([compressor, '-9e', '-T1', '-c'], env=env,
                                  stdin=subprocess.PIPE, stdout=dest) as proc:
                with proc.stdin as stream:
                    write(stream)
                if proc.wait():
                    raise SystemExit('xz failed')
        temp.replace(output)
    finally:
        temp.unlink(missing_ok=True)


def check_version(version):
    # Keep make dist compatible with the original numbered previews.
    if re.fullmatch(r'[0-9]+(?:\.[0-9]+)*', version):
        return
    tag = re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+-([0-9]{8})', version)
    if not tag:
        raise SystemExit('VERSION must be numeric, dotted numeric or MAJOR.MINOR.PATCH-YYYYMMDD')
    try:
        datetime.strptime(tag[1], '%Y%m%d')
    except ValueError:
        raise SystemExit('Invalid release date in VERSION') from None


def dist(version):
    check_version(version)
    verify_tools(ROOT / 'v4.0/src/TOOLS')
    if digest((ROOT / HOSTDRV / 'HOSTDRV.COM').read_bytes()) != LOCK['hostdrv']['sha256']:
        raise SystemExit('HOSTDRV.COM digest mismatch')
    entries = dict(files(ROOT, [*LOCK['msdos']['paths'], 'Makefile', 'BUILD.txt', HOSTDRV], IN_GIT))
    if IN_GIT:
        emu_files = files(EMU, ['GNUmakefile', 'platform.mk', 'src', 'LICENSE', 'README.md'], True)
    else:
        emu_files = files(ROOT / VENDOR, ['.'], False)
    entries.update((f'{VENDOR}/{name}', path) for name, path in emu_files)
    top = f'msdos4-va-{version}'
    directories = {parent.as_posix() for name in entries for parent in Path(name).parents
                   if parent != Path('.')}
    version_data = json.dumps(identity(), sort_keys=True).encode() + b'\n'

    def archive(stream):
        with tarfile.open(fileobj=stream, mode='w|', format=tarfile.PAX_FORMAT) as tar:
            for name in ['', *sorted(entries.keys() | directories | {'VERSION'})]:
                info = tarfile.TarInfo(f'{top}/{name}' if name else top)
                # TarInfo defaults to uid/gid/mtime 0 and empty owner names.
                if not name or name in directories:
                    info.type = tarfile.DIRTYPE
                    info.mode = 0o755
                    tar.addfile(info)
                else:
                    data = version_data if name == 'VERSION' else entries[name].read_bytes()
                    info.mode = 0o644
                    info.size = len(data)
                    tar.addfile(info, io.BytesIO(data))

    OUT.mkdir(exist_ok=True)
    output = OUT / f'{top}-src.tar.xz'
    xz(output, archive)
    print(output.relative_to(ROOT))


def disk_names():
    disk = LOCK['disk']['image']
    return disk, disk + '.xz'


def sums(directory):
    return ''.join(f'{digest((directory / name).read_bytes())}  {name}\n' for name in disk_names())


def publish(disk):
    OUT.mkdir(exist_ok=True)
    compressed = disk.with_name(disk.name + '.xz')
    xz(compressed, lambda stream: stream.write(disk.read_bytes()))
    manifest = disk.with_name('SHA256SUMS')
    manifest.write_text(sums(disk.parent), encoding='ascii')
    # Publish the manifest last: only a complete output set can pass check.
    for path in (disk, compressed, manifest):
        path.replace(OUT / path.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('emu')
    commands.add_parser('check')
    commands.add_parser('dist').add_argument('version')
    commands.add_parser('publish').add_argument('disk', type=Path)
    args = parser.parse_args()
    if args.command == 'emu':
        prepare_emu()
    elif args.command == 'dist':
        dist(args.version)
    elif args.command == 'publish':
        publish(args.disk)
    else:
        manifest = OUT / 'SHA256SUMS'
        if not all((OUT / name).is_file() for name in (*disk_names(), manifest.name)):
            raise SystemExit('missing disk build outputs; run make first')
        verify_tools(ROOT / 'v4.0/src/TOOLS')
        if manifest.read_text(encoding='ascii') != sums(OUT):
            raise SystemExit('out/SHA256SUMS does not match the D88 and XZ')
        print('DOS tools, D88 and XZ: SHA-256 OK')


if __name__ == '__main__':
    main()
