#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the PC-88VA MS-DOS 4.0 distribution disk.

Every program is built from the MIT-licensed MS-DOS 4.0 working tree,
with the original
tools (NMAKE, BUILDIDX, BUILDMSG, NOSRVBLD, MASM 5.10, CL, LINK 3.65,
EXE2BIN) running under emu2 built from its pinned source.  NMAKE builds
MSDOS.SYS, the SYSINIT objects, the utilities and COUNTRY.SYS from their
original makefiles; the PC-88VA BIOS part of IO.SYS, the boot sector and
machine-specific utilities come from pc88va/ and v4.0/pc88va/.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

from project import EMU, HERE, HOSTDRV, LOCK, ROOT, digest, identity, release_identity, stage_sources, verify_tools

BIOSSEG = 0x1340
SECTOR = 1024
TOTAL = 1280
SPT, HEADS = 8, 2
RESERVED, FATS, FAT_SECTORS, ROOT_ENTRIES = 1, 2, 2, 192
MEDIA = 0xFE
ROOT_SECTORS = ROOT_ENTRIES * 32 // SECTOR
FIRST_DATA = RESERVED + FATS * FAT_SECTORS + ROOT_SECTORS
SIGNATURES = (510, 1022)

# Text files get CRLF line ends: NOSRVBLD and MASM read DOS text.
TEXT = ('.ASM', '.INC', '.SKL', '.MSG', '.LNK', '.CTL', '.C', '.H', '.INI', '.BAT',
        '.EQU', '.SW', '.DEF', '.MAK', '.TXT', '.LST', '.DAT', '.CL1')
DEFINES = ('extasw=-DPC88VA', 'extcsw=-DPC88VA')
SYSINIT_OBJECTS = ('SYSINIT1', 'SYSCONF', 'SYSINIT2', 'SYSIMES')
COMMAND_MODULES = ('COMMAND1 COMMAND2 RUCODE RDATA INIT IPARSE UINIT TCODE TBATCH '
                   'TBATCH2 TFOR TCMD1A TCMD1B TCMD2A TCMD2B TENV TENV2 TMISC1 TMISC2 '
                   'TPIPE PARSE2 PATH1 PATH2 TUCODE COPY COPYPR1 COPYPR2 CPARSE TPARSE '
                   'TPRINTF TDATA TSPC').split()
ERRORS = re.compile(r'error [ACLU]\d{4}|fatal error|^Stop\.|Extended Error|'
                    r'[1-9]\d* Severe +Errors|Unresolved externals|Out of memory', re.M | re.I)


def dos_text(data):
    return data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')


def crlf_tree(top):
    for path in sorted(top.rglob('*')):
        name = path.name.upper()
        if path.is_file() and (name.endswith(TEXT) or name == 'MAKEFILE'):
            path.write_bytes(dos_text(path.read_bytes()))


def mz_image(exe, base=None, origin=0):
    if exe[:2] != b'MZ':
        raise ValueError('not an MZ executable')
    last, pages, nrel, header, _, _, _, _, _, ip, cs, relofs = struct.unpack_from('<12H', exe, 2)
    size = pages * 512 - (512 - last if last else 0) - header * 16
    image = bytearray(exe[header * 16:header * 16 + size])
    if nrel and base is None:
        raise ValueError('relocations present but no load segment given')
    for n in range(nrel):
        offset, segment = struct.unpack_from('<HH', exe, relofs + 4 * n)
        where = segment * 16 + offset
        value = struct.unpack_from('<H', image, where)[0]
        struct.pack_into('<H', image, where, (value + base) & 0xFFFF)
    if cs != 0 or ip != origin:
        raise ValueError('unexpected entry point %04X:%04X' % (cs, ip))
    return bytes(image[origin:])


def fat12_set(fat, cluster, value):
    i = cluster * 3 // 2
    if cluster & 1:
        fat[i] = (fat[i] & 0x0F) | ((value << 4) & 0xF0)
        fat[i + 1] = (value >> 4) & 0xFF
    else:
        fat[i] = value & 0xFF
        fat[i + 1] = (fat[i + 1] & 0xF0) | ((value >> 8) & 0x0F)


def dos_name(name):
    stem, _, ext = name.partition('.')
    if not (1 <= len(stem) <= 8 and len(ext) <= 3) or name != name.upper():
        raise ValueError('bad DOS name: ' + name)
    return stem.ljust(8).encode('ascii') + ext.ljust(3).encode('ascii')


def compose(boot, files, label, fat_date, serial):
    """Return a raw FAT12 image: boot sector, label, files in order."""
    raw = bytearray(TOTAL * SECTOR)
    fat = bytearray(FAT_SECTORS * SECTOR)
    fat12_set(fat, 0, 0xF00 | MEDIA)
    fat12_set(fat, 1, 0xFFF)
    root = bytearray(ROOT_SECTORS * SECTOR)
    entries = [struct.pack('<11sB10sHHHI', label.ljust(11).encode('ascii'), 0x08, bytes(10),
                           0, fat_date, 0, 0)]
    cluster = 2
    for name, data, attr in files:
        count = (len(data) + SECTOR - 1) // SECTOR
        first = cluster if count else 0
        for n in range(count):
            fat12_set(fat, cluster + n, cluster + n + 1 if n + 1 < count else 0xFFF)
            lba = FIRST_DATA + cluster + n - 2
            raw[lba * SECTOR:(lba + 1) * SECTOR] = data[n * SECTOR:(n + 1) * SECTOR].ljust(SECTOR, b'\0')
        cluster += count
        entries.append(struct.pack('<11sB10sHHHI', dos_name(name), attr, bytes(10), 0, fat_date,
                                   first, len(data)))
    if cluster - 2 > TOTAL - FIRST_DATA or len(entries) > ROOT_ENTRIES:
        raise ValueError('files exceed the disk')
    root[:32 * len(entries)] = b''.join(entries)
    sector = bytearray(boot)
    if len(sector) != SECTOR or any(sector[o:o + 2] != b'\x55\xaa' for o in SIGNATURES):
        raise ValueError('boot sector shape')
    struct.pack_into('<I', sector, 39, serial)
    sector[43:54] = label.ljust(11).encode('ascii')
    raw[:SECTOR] = sector
    for n in range(FATS):
        offset = (RESERVED + n * FAT_SECTORS) * SECTOR
        raw[offset:offset + len(fat)] = fat
    offset = (RESERVED + FATS * FAT_SECTORS) * SECTOR
    raw[offset:offset + len(root)] = root
    return bytes(raw)


def d88(raw, name):
    header = bytearray(0x2B0)
    header[:len(name)] = name.encode('ascii')
    header[0x1B] = 0x20
    track_bytes = SPT * (16 + SECTOR)
    tracks = TOTAL // SPT
    struct.pack_into('<I', header, 0x1C, len(header) + tracks * track_bytes)
    out = bytearray()
    for track in range(tracks):
        struct.pack_into('<I', header, 0x20 + 4 * track, len(header) + track * track_bytes)
        cylinder, head = divmod(track, HEADS)
        for r in range(SPT):
            out += struct.pack('<BBBBHBBB5sH', cylinder, head, r + 1, 3, SPT, 0, 0, 0, bytes(5), SECTOR)
            lba = track * SPT + r
            out += raw[lba * SECTOR:(lba + 1) * SECTOR]
    return bytes(header + out)


def boot_include(boot, label="BOOTCODE"):
    """MASM source defining BOOTCODE, the 1024-byte boot sector."""
    lines = [f'{label} LABEL BYTE']
    lines += ['        DB      ' + ','.join('%03XH' % b for b in boot[i:i + 16])
              for i in range(0, len(boot), 16)]
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


def boot_menu_crc(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xA001 if crc & 1 else 0)
    return crc


class Dos:
    """Run DOS tools under emu2 and fail on any reported error."""

    def __init__(self, emu, logs, drive_root):
        self.emu, self.logs, self.root, self.step = emu, logs, drive_root, 0

    def run(self, cwd, program, *arguments, env=()):
        self.step += 1
        log = self.logs / '{:03d}-{}-{}.log'.format(
            self.step, cwd.name.lower(), Path(program).stem.lower())
        dos_cwd = ('D:\\' + str(cwd.relative_to(self.root)).replace('/', '\\')).upper()
        host = {k: v for k, v in os.environ.items() if not k.startswith('EMU2_')}
        host.update(EMU2_DRIVE_D=str(self.root), EMU2_DEFAULT_DRIVE='D:', EMU2_CWD=dos_cwd,
                    EMU2_DOSVER='4.00')
        command = [str(self.emu), str(program), *arguments]
        if env:
            command += ['--', *env]
        with log.open('wb') as handle:
            subprocess.run(command, cwd=cwd, env=host, stdout=handle, stderr=subprocess.STDOUT,
                           stdin=subprocess.DEVNULL, check=True, timeout=3600)
        text = log.read_bytes().decode('latin-1')
        if ERRORS.search(text):
            raise SystemExit('tool reported errors, see ' + str(log))
        return text


def expect(path):
    for candidate in path.parent.iterdir():
        if candidate.name.lower() == path.name.lower():
            return candidate.read_bytes()
    raise SystemExit('missing build output: ' + str(path))


def build_program(dos, root, tools, env, source_dir, target, flags=(), asm=(), stack=8192):
    """Build a large-model 8086 program using the bundled Microsoft C 5.10."""
    stem = Path(target).stem
    work = root / stem
    shutil.copytree(root.parent / 'vendor' / source_dir, work)
    objects = []
    for source in sorted(work.glob('*.C')):
        dos.run(work, tools / 'CL.EXE', '-c', '-AL', '-Os', *flags, source.name, env=env)
        objects.append(source.stem + '.OBJ')
    for module in asm:
        dos.run(work, tools / 'MASM.EXE', '-Mx', module + ';', env=env)
        objects.append(module + '.OBJ')
    response = ' +\n'.join(objects) + f'\n{target}/NOE/NOI/ST:{stack}/F/PACKCODE\nNUL\nLLIBCE;\n'
    linkfile = stem + '.LNK'
    (work / linkfile).write_bytes(dos_text(response.encode('ascii')))
    dos.run(work, tools / 'LINK.EXE', '@' + linkfile, env=env)
    return expect(work / target)


def build_gwbasic(dos, root, tools):
    """Use the link order from the reconstruction. GWDATA and BIBOOT bookend the image."""
    work = root / 'GWBASIC'
    shutil.copytree(root.parent / 'vendor/gwbasic/src', work)
    for line in (work / 'GWBASIC.LNK').read_text(encoding='ascii').splitlines():
        if line.rstrip('+').endswith('.OBJ'):
            dos.run(work, tools / 'MASM.EXE', '-t', line.split('.')[0] + ';')
    dos.run(work, tools / 'LINK.EXE', '@GWBASIC.LNK')
    return expect(work / 'GWBASIC.EXE')


def build_vz(dos, root, tools):
    """Assemble the VA4 target with MASM 5.10, preserving VZ.LNK order."""
    work = root / 'VZ'
    shutil.copytree(root.parent / 'vendor/vz/src', work)
    modules = (work / 'VZ.LNK').read_text(encoding='ascii').split(chr(26))[0].replace('+', ' ').split()
    for module in modules:
        dos.run(work, tools / 'MASM.EXE', '-Ml', '-DVADOS4', module + ';')
    response = '+\n'.join(modules) + '\nvz.exe\nNUL;\n'
    (work / 'VZ.RSP').write_bytes(dos_text(response.encode('ascii')))
    dos.run(work, tools / 'LINK.EXE', '/NOI', '@VZ.RSP')
    return mz_image(expect(work / 'VZ.EXE'), origin=0x100)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--messages', choices=('en', 'ja'), default='ja')
    args = parser.parse_args()
    lock = LOCK
    hostdrv = (ROOT / HOSTDRV / 'HOSTDRV.COM').read_bytes()
    if digest(hostdrv) != lock['hostdrv']['sha256']:
        raise SystemExit('HOSTDRV.COM digest mismatch')
    out = args.output.resolve()
    if out.exists():
        raise SystemExit('output directory exists: %s' % out)
    out.mkdir(parents=True)
    logs = out / 'logs'
    logs.mkdir()

    version = identity()
    banner = release_identity(version)
    tree = out / 'tree'
    stage_sources(tree)
    include = tree / 'v4.0/src/CMD/COMMAND/VAREL.INC'
    if not include.is_file():
        raise SystemExit('the MS-DOS source does not include the R1 boot banner')
    release = version.get('release')
    display = release or '{date} ({track}, {short_commit})'.format(**banner)
    include.write_bytes(f"\tDB\t'Release {display}'\n".encode('ascii'))
    root = tree / 'v4.0'
    src = root / 'src'
    tools = src / 'TOOLS'
    verify_tools(tools)
    message = 'USA-MS'
    if args.messages == 'ja':
        with (logs / 'localize.log').open('wb') as log:
            subprocess.run([sys.executable, '-B', str(src / 'MESSAGES/localize.py'),
                            '--export-tree', str(tree)],
                           stdout=log, stderr=subprocess.STDOUT, check=True)
        message = 'JPN-MS'
    crlf_tree(tree)
    dos = Dos(EMU / 'emu2', logs, root)

    # Bootstrap COMMAND.COM: NMAKE needs a command interpreter for COPY and
    # DEL.  Assemble it module by module as in the 4.0 makefile.
    boot_cmd = out / 'bootstrap-command'
    shutil.copytree(src / 'CMD/COMMAND', boot_cmd)
    for path in (src / 'INC').iterdir():
        if path.is_file() and not (boot_cmd / path.name).exists():
            shutil.copy(path, boot_cmd / path.name)
    for tool in ('BUILDIDX.EXE', 'BUILDMSG.EXE', 'MASM.EXE', 'LINK.EXE', 'EXE2BIN.EXE'):
        shutil.copy(tools / tool, boot_cmd)
    shutil.copy(src / 'MESSAGES' / (message + '.MSG'), boot_cmd)
    dos.root = out
    dos.run(boot_cmd, boot_cmd / 'BUILDIDX.EXE', message + '.MSG')
    dos.run(boot_cmd, boot_cmd / 'BUILDMSG.EXE', message, 'COMMAND.SKL')
    for module in COMMAND_MODULES:
        dos.run(boot_cmd, boot_cmd / 'MASM.EXE', '-Mx', '-t', '-DPC88VA', module + '.ASM;')
    (boot_cmd / 'CMD.LNK').write_bytes(('+\r\n'.join(m + '.OBJ' for m in COMMAND_MODULES)
                                        + ',COMMAND.EXE,,;\r\n').encode('ascii'))
    dos.run(boot_cmd, boot_cmd / 'LINK.EXE', '@CMD.LNK')
    dos.run(boot_cmd, boot_cmd / 'EXE2BIN.EXE', 'COMMAND.EXE', 'COMMAND.COM')
    bootstrap_command = expect(boot_cmd / 'COMMAND.COM')
    (tools / 'COMMAND.COM').write_bytes(bootstrap_command)
    dos.root = root

    env = ('PATH=D:\\SRC\\TOOLS', 'COMSPEC=D:\\SRC\\TOOLS\\COMMAND.COM', 'INIT=D:\\SRC\\TOOLS',
           'INCLUDE=D:\\SRC\\TOOLS\\BLD\\INC', 'LIB=D:\\SRC\\TOOLS\\BLD\\LIB', 'COUNTRY=' + message.lower())

    def nmake(directory, *targets):
        return dos.run(src / directory, tools / 'NMAKE.EXE', *DEFINES, *targets, env=env)

    # Top-level makefile order.  The DOS makefile builds INC through
    # "cd ..\\inc", which does not carry across emu2 processes, so make the
    # message include it needs, then INC, then the rest of DOS.
    if args.messages == 'ja':
        nmake('MESSAGES', 'country=jpn-ms')
    else:
        nmake('MESSAGES')
    nmake('MAPPER')
    nmake('DOS', 'msdos.cl1')
    nmake('INC')
    nmake('DOS')
    nmake('BIOS', 'msbio.cl1', *(m.lower() + '.obj' for m in SYSINIT_OBJECTS))
    built = {
        'GWBASIC.EXE': build_gwbasic(dos, root, tools),
        'VZ.COM': build_vz(dos, root, tools),
        'NG.COM': build_program(dos, root, tools, env, 'ng', 'NG.COM', asm=('RAWGETC',)),
        'VI.EXE': build_program(dos, root, tools, env, 'jstevie', 'VI.EXE',
                                flags=('-Gs', '-DDOS', '-DSJIS')),
        'LESS.EXE': build_program(dos, root, tools, env, 'less', 'LESS.EXE',
                                  flags=('-Gs', '-I.'), stack=12288),
    }
    for name, (directory, product) in lock['programs'].items():
        nmake(directory)
        built[name] = expect(src / directory / product)
    nmake('CMD/COMMAND')
    msdos_sys = expect(src / 'DOS/msdos.sys')
    command = expect(src / 'CMD/COMMAND/command.com')
    if command != bootstrap_command:
        raise SystemExit('NMAKE COMMAND.COM differs from the bootstrap build')

    # PC-88VA parts.
    va = out / 'va'
    va.mkdir()
    for path in sorted((tree / 'pc88va').iterdir()) + sorted((root / 'pc88va').iterdir()):
        shutil.copy(path, va / path.name.upper())
    shutil.copy(src / 'CMD/COMMAND/VACLEAR.INC', va)
    for module in SYSINIT_OBJECTS:
        shutil.copy(src / 'BIOS' / (module.lower() + '.obj'), va / (module + '.OBJ'))
    for tool in ('MASM.EXE', 'LINK.EXE'):
        shutil.copy(tools / tool, va)
    dos.root = out
    dos.run(va, va / 'MASM.EXE', 'VAMENU;')
    dos.run(va, va / 'LINK.EXE', 'VAMENU,VAMENU.EXE;')
    menu = mz_image(expect(va / 'VAMENU.EXE'))
    if not 0 < len(menu) <= 4096:
        raise SystemExit('VAMENU must fit the four-sector menu buffer')
    (va / 'VAMENUSZ.INC').write_bytes(
        f'MENUSIZE EQU {len(menu)}\r\nMENUCRC EQU 0{boot_menu_crc(menu):04X}H\r\n'.encode('ascii')
    )
    (va / 'VAMENUBIN.INC').write_bytes(boot_include(menu, 'MENUBINARY'))
    dos.run(va, va / 'MASM.EXE', 'VAHDBOOT;')
    dos.run(va, va / 'LINK.EXE', 'VAHDBOOT,VAHDBOOT.EXE;')
    hdboot = mz_image(expect(va / 'VAHDBOOT.EXE'))
    if len(hdboot) != 1024:
        raise SystemExit('VAHDBOOT must occupy four SASI blocks')
    (va / 'VAHDBOOT.INC').write_bytes(
        boot_include(hdboot, 'HDBOOTCODE') +
        f'HDSTAGECRC EQU 0{boot_menu_crc(hdboot[512:]):04X}H\r\n'.encode('ascii'))
    (va / 'VAHDSIG.INC').write_bytes(boot_include(hdboot[:12], 'HDSIG'))
    dos.run(va, va / 'MASM.EXE', 'VABOOT;')
    dos.run(va, va / 'LINK.EXE', 'VABOOT,VABOOT.EXE;')
    boot = mz_image(expect(va / 'VABOOT.EXE'))
    (va / 'VABOOT.INC').write_bytes(boot_include(boot))
    dos.run(va, va / 'MASM.EXE', 'VATDBOOT;')
    dos.run(va, va / 'LINK.EXE', 'VATDBOOT,VATDBOOT.EXE;')
    tdboot = mz_image(expect(va / 'VATDBOOT.EXE'))
    if len(tdboot) != 512:
        raise SystemExit('VATDBOOT must occupy one native 2TD sector')
    (va / 'VATDBOOT.INC').write_bytes(boot_include(tdboot, 'TDBOOTCODE'))
    for module in ('VAIO', 'VAFORMAT', 'VASYS', 'VAKEY', 'VAJFP', 'VADCOPY', 'VASPEED', 'VA98',
                   'VABASIC', 'VACLS', 'VAVRAM'):
        dos.run(va, va / 'MASM.EXE', module + ';')
    (va / 'IO.LNK').write_bytes(('VAIO+' + '+'.join(SYSINIT_OBJECTS) + ',IO.EXE,IO.MAP;\r\n')
                                .encode('ascii'))
    dos.run(va, va / 'LINK.EXE', '@IO.LNK')
    dos.run(va, va / 'LINK.EXE', 'VAFORMAT,VAFORMAT.EXE;')
    dos.run(va, va / 'LINK.EXE', 'VASYS,VASYS.EXE;')
    dos.run(va, va / 'LINK.EXE', 'VAKEY,VAKEY.EXE;')
    dos.run(va, va / 'LINK.EXE', 'VAJFP,VAJFP.EXE;')
    dos.run(va, va / 'LINK.EXE', 'VADCOPY,VADCOPY.EXE;')
    dos.run(va, va / 'LINK.EXE', 'VASPEED,VASPEED.EXE;')
    for module in ('VA98', 'VABASIC', 'VACLS', 'VAVRAM'):
        dos.run(va, va / 'LINK.EXE', f'{module},{module}.EXE;')
    iosys = mz_image(expect(va / 'IO.EXE'), base=BIOSSEG)
    # Floppy and SASI round both files to 1 KiB; native 2TD uses 512 B.
    # Keep even the larger extent below the IPL and its stack/buffers.
    load_end = BIOSSEG * 16 + sum((len(data) + 1023) & ~1023
                                  for data in (iosys, msdos_sys))
    if load_end > 0x30000:
        raise SystemExit('Boot-loaded kernel overlaps the IPL at 3000:0')
    built['FORMAT.COM'] = mz_image(expect(va / 'VAFORMAT.EXE'), origin=0x100)
    built['SYS.COM'] = mz_image(expect(va / 'VASYS.EXE'), origin=0x100)
    built['JFP.COM'] = mz_image(expect(va / 'VAJFP.EXE'), origin=0x100)
    built['DISKCOPY.COM'] = mz_image(expect(va / 'VADCOPY.EXE'), origin=0x100)
    built['SPEED.COM'] = mz_image(expect(va / 'VASPEED.EXE'), origin=0x100)
    for module in ('VA98', 'VABASIC', 'VACLS', 'VAVRAM'):
        name = module if module == 'VA98' else module[2:]
        built[name + '.COM'] = mz_image(expect(va / (module + '.EXE')), origin=0x100)
    built['KEY.COM'] = mz_image(expect(va / 'VAKEY.EXE'), origin=0x100)

    disk = lock['disk']
    fat_date = ((disk['date'][0] - 1980) << 9) | (disk['date'][1] << 5) | disk['date'][2]
    text = {name: dos_text((HERE / 'disk' / name).read_bytes()) for name in disk['text_files']}
    text['LICENSE.TXT'] = dos_text((tree / 'LICENSE').read_bytes())
    text['DOS4LIC.TXT'] = dos_text((tree / 'v4.0/LICENSE').read_bytes())
    text['NGLIC.TXT'] = dos_text((tree / 'vendor/ng/LICENSE').read_bytes())
    text['LESSLIC.TXT'] = dos_text((tree / 'vendor/less/LICENSE').read_bytes())
    text['GWLIC.TXT'] = dos_text((tree / 'vendor/gwbasic/LICENSE').read_bytes())
    vz = tree / 'vendor/vz'
    text['VZLIC.TXT'] = dos_text((vz / 'LICENSE').read_bytes())
    text['VZVA4.DOC'] = dos_text((vz / 'VZVA4.DOC').read_bytes())
    for definition in (vz / 'def').glob('*.DEF'):
        text[definition.name] = definition.read_bytes()
    text['VILIC.TXT'] = dos_text((tree / 'vendor/jstevie/LICENSE').read_bytes())
    text['EDITLIC.TXT'] = dos_text((tree / 'v4.0/src/CMD/EDIT/EDITLIC.TXT').read_bytes())
    files = [('IO.SYS', iosys, 0x07), ('MSDOS.SYS', msdos_sys, 0x07),
             ('COMMAND.COM', command, 0x20)]
    files += [(name, text[name], 0x20) for name in sorted(text)]
    built['HOSTDRV.COM'] = hostdrv
    files += [(name, built[name], 0x20) for name in sorted(built)]
    serial = int(disk['serial'].replace('-', ''), 16)
    raw = compose(boot, files, disk['label'], fat_date, serial)
    image = d88(raw, release if release and len(release) <= 16 else disk['d88_name'])
    (out / disk['image']).write_bytes(image)
    record = {
        'distribution': 'msdos4-va',
        'msdos_commit': version['commit'],
        'msdos_release': banner,
        'messages': args.messages,
        'emu2_commit': lock['emu2']['commit'],
        'tool_sha256': lock['tool_sha256'],
        'boot_sha256': digest(boot),
        'files': {name: {'sha256': digest(data), 'size': len(data)} for name, data, _ in files},
        'image': {'name': disk['image'], 'sha256': digest(image), 'size': len(image)},
    }
    (out / 'build-record.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps(record['image']))


if __name__ == '__main__':
    main()
