# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the separate development floppies and a bootable VA SASI HDI."""
import argparse
import json
import struct
import zipfile

from build import (FIRST_DATA, SECTOR, TOTAL, compose, d88, dos_name, expect,
                   fat12_set, mz_image, dos_text, TEXT)
from project import LOCK, OUT, ROOT, digest, verify_tools, xz
from readfile import raw_image, read_file

BUILD = ROOT / 'build/dos'
KIT = 'msdos4-va-dev'
HDD = KIT + '-40m.hdi'
# MS-DOS file date shared with the system disk.
YEAR, MONTH, DAY = LOCK['disk']['date']
DATE = (YEAR - 1980) << 9 | MONTH << 5 | DAY


def volume(files, boot, label=None, serial=0):
    """Write FAT12 directories, reserving one cluster per subdirectory."""
    if label:
        # 2HD. Retain the BPB and the volume label from the system builder.
        raw = bytearray(compose(boot, [], label, DATE, serial))
        fat_size, data_start, cluster_size = 2 * SECTOR, FIRST_DATA * SECTOR, SECTOR
        limit = TOTAL * SECTOR
        media = 0xfe
    else:
        # Legacy 40 MB SASI layout from VAHDINIT. The BIOS uses 256-byte
        # blocks, DOS uses 1024-byte sectors and 16 KiB clusters.
        raw = bytearray(615 * 8 * 33 * 256)
        if len(boot) != SECTOR:
            raise ValueError('unexpected SASI boot length')
        raw[:SECTOR] = boot
        fat_size, data_start, cluster_size = 4096, 105 * SECTOR, 16 * SECTOR
        limit = 39593 * SECTOR
        media = 0xd3

    fat = bytearray(fat_size)
    fat[:3] = bytes((media, 255, 255))
    root = SECTOR + 2 * fat_size
    next_cluster = 2

    def entry(name, attr, cluster, length=0):
        return struct.pack('<11sB12xHHI', name, attr, DATE, cluster, length)

    def folder(contents, parent=0, current=0):
        nonlocal next_cluster
        directory = bytearray()
        if current:
            directory += entry(b'.'.ljust(11), 16, current)
            directory += entry(b'..'.ljust(11), 16, parent)
        elif label:
            directory += raw[root:root+32]
        for name, data in contents.items():
            subdir = isinstance(data, dict)
            count = 1 if subdir else (len(data) + cluster_size - 1) // cluster_size
            first = next_cluster
            offset = data_start + (first - 2) * cluster_size
            if offset + count * cluster_size > limit:
                raise ValueError(f'volume full at {name}')
            next_cluster += count
            for cluster in range(first, next_cluster):
                fat12_set(fat, cluster, cluster + 1 if cluster + 1 < next_cluster else 0xfff)
            if subdir:
                data = folder(data, current, first)
                if len(data) > cluster_size:
                    raise ValueError(f'directory too large: {name}')
            raw[offset:offset+len(data)] = data
            attr = 16 if subdir else 7 if name in ('IO.SYS', 'MSDOS.SYS') else 32
            directory += entry(dos_name(name), attr, first if count else 0, 0 if subdir else len(data))
        return directory

    entries = folder(files)
    if root + len(entries) > data_start:
        raise ValueError('root directory full')
    raw[SECTOR:root] = fat * 2
    raw[root:root+len(entries)] = entries
    if label:
        return d88(raw, label)
    header = struct.pack('<8I', 0, 0, 4096, len(raw), 256, 33, 8, 615)
    return header.ljust(4096, b'\0') + raw


def text(*lines):
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


SAMPLES = {
    'HELLO.C': text('#include <stdio.h>', '#include <sys/types.h>',
                    'int main(void) { puts("Hello from VA!"); return 0; }'),
    'HELLOASM.ASM': text('CODE SEGMENT', 'ASSUME CS:CODE, DS:CODE', 'ORG 100H',
                         'START: MOV DX,OFFSET MSG', 'MOV AH,9', 'INT 21H',
                         'MOV AX,4C00H', 'INT 21H', "MSG DB 'MASM on VA!',13,10,'$'",
                         'CODE ENDS', 'END START'),
    'TEST.BAT': text('@ECHO OFF', 'CL /AS HELLO.C', 'IF ERRORLEVEL 1 GOTO END',
                     'HELLO', 'MASM HELLOASM;', 'IF ERRORLEVEL 1 GOTO END',
                     'LINK HELLOASM;', 'IF ERRORLEVEL 1 GOTO END',
                     'EXE2BIN HELLOASM.EXE HELLOASM.COM', 'IF ERRORLEVEL 1 GOTO END',
                     'HELLOASM.COM', ':END'),
}


def tools_tree():
    tools = ROOT / 'v4.0/src/TOOLS'
    verify_tools(tools)

    def files(path):
        result = {}
        for name in sorted(LOCK['tool_sha256']):
            source = tools / name
            if source.parent == path:
                data = source.read_bytes()
                result[source.name] = dos_text(data) if source.name.endswith(TEXT) else data
        return result

    programs = files(tools)
    inc = files(tools / 'BLD/INC')
    inc['SYS'] = files(tools / 'BLD/INC/SYS')
    return programs, inc, files(tools / 'BLD/LIB')


def development(raw, system, tools, inc, lib):
    extra = set('ASC2HLP.EXE BUILDIDX.EXE BUILDMSG.EXE CONVERT.EXE MENUBLD.EXE NOSRVBLD.EXE TOOLS.INI DBOF.EXE'.split())
    standard = {n for n in lib if n.endswith(('CE.LIB', '.OBJ'))}
    notices = {n: system[n] for n in ('DOS4LIC.TXT', 'LICENSE.TXT')}
    first = {n: system[n] for n in ('IO.SYS', 'MSDOS.SYS', 'COMMAND.COM', 'CONFIG.SYS',
                                    'JFP.COM', 'VA98.COM', 'VRAM.COM')}
    first['AUTOEXEC.BAT'] = text('@ECHO OFF', 'PATH A:\\;B:\\', 'PROMPT $P$G', 'JFP FEP', 'VA98 /R',
                                 'SET INCLUDE=B:\\INC', 'SET LIB=B:\\LIB', 'SET TMP=A:\\')
    first.update({n: v for n, v in tools.items() if n not in extra})
    first.update(SAMPLES)
    second = {'INC': inc, 'LIB': {n: v for n, v in lib.items() if n in standard},
              'NG.COM': system['NG.COM'], 'NGLIC.TXT': system['NGLIC.TXT']}
    third = {'INC': inc, 'LIB': {n: v for n, v in lib.items() if n not in standard}}
    third.update({n: v for n, v in tools.items() if n in extra})
    with zipfile.ZipFile(OUT / (KIT + '.zip'), 'w') as archive:
        for i, files in enumerate((first, second, third), 1):
            label = f'MSC510-{i}'
            files.update(notices)
            data = volume(files, raw[:SECTOR], label, 0x05100000 + i)
            info = zipfile.ZipInfo(label + '.d88', (YEAR, MONTH, DAY, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED)
        archive.writestr(zipfile.ZipInfo('README.TXT', (YEAR, MONTH, DAY, 0, 0, 0)),
                         text('Boot MSC510-1 in A: with MSC510-2 in B: (writable copies).',
                              'Type TEST to compile and run both C and MASM examples.',
                              'Disk 2 has Ng, headers and the S/M/C/L emulation libraries.',
                              'Disk 3 has alternate libraries, headers and build utilities.'))


def hard_disk(system, tools, inc, lib):
    root = {n: system[n] for n in ('IO.SYS', 'MSDOS.SYS', 'COMMAND.COM', 'CONFIG.SYS')}
    root['CONFIG.SYS'] = root['CONFIG.SYS'].replace(
        b'REM INSTALL=VRAM.COM', b'REM INSTALL=C:\\DOS\\VRAM.COM')
    root['AUTOEXEC.BAT'] = text('@ECHO OFF', 'PATH C:\\;C:\\DOS;C:\\MSC', 'PROMPT $P$G',
                                 'JFP FEP', 'VA98 /R', 'SET INCLUDE=C:\\MSC\\INC',
                                 'SET LIB=C:\\MSC\\LIB', 'SET TMP=C:\\WORK')
    root['DOS'] = {n: v for n, v in system.items() if n not in root}
    root['MSC'] = dict(tools, INC=inc, LIB=lib)
    root['WORK'] = SAMPLES
    boot = mz_image(expect(BUILD / 'va/VAHDBOOT.EXE'))
    image = volume(root, boot)
    (OUT / HDD).write_bytes(image)
    xz(OUT / (HDD + '.xz'), lambda stream: stream.write(image))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=['dev', 'hdd'])
    target = parser.parse_args().target
    image = (OUT / LOCK['disk']['image']).read_bytes()
    record = json.loads((BUILD / 'build-record.json').read_text())
    if digest(image) != record['image']['sha256']:
        raise SystemExit('disk and staged tools differ, run make again')
    raw = raw_image(image)
    system = {name: read_file(raw, name) for name in record['files']}
    if target == 'dev':
        development(raw, system, *tools_tree())
    else:
        hard_disk(system, *tools_tree())


if __name__ == '__main__':
    main()
