#!/usr/bin/env python3
"""Compare DOS 4 MEM with independent arena snapshots on disposable 2HD disks."""
import argparse
from collections import Counter
from pathlib import Path
import re
import struct
import subprocess

from command_test import disk, path, run, scratch_dir, system_files


def check(ok, what):
    if not ok:
        raise SystemExit(what)


def probe(out, name, mode, *options):
    target = out / name
    subprocess.run(['nasm', '-f', 'bin', '-D' + mode, *options,
                    '-o', target, Path(__file__).with_name('MEMCHECK.NAS')], check=True)
    return name, target.read_bytes(), 32


def snapshot(data, size, loaded):
    """Use DOS MCB sizes, device file names and program owners from MCBVIEW."""
    psp, segment = struct.unpack_from('<HH', data)
    pos = 4
    system = segment * 16
    free = 0
    modules, programs = Counter(), Counter()
    names = {}
    dictionary = False
    while True:
        sig, owner, paragraphs, name = struct.unpack_from('<cHH3x8s', data, pos)
        pos += 16
        check(sig in (b'M', b'Z'), 'bad MCB signature')
        end = segment + paragraphs + 1
        length = (end - segment) * 16
        if owner == 8:
            system += length
            mark = segment + 1
            while mark < end:
                kind, _, count, driver = struct.unpack_from('<cHH3x8s', data, pos)
                pos += 16
                if kind in (b'D', b'I'):
                    check(driver.rstrip() == b'TESTDEV', 'unexpected driver')
                    modules['TESTDEV'] += (count + 1) * 16
                    system -= (count + 1) * 16
                if kind == b'T' and sig == b'M':
                    dictionary = True
                mark += count + 1
            check(mark == end, 'system subarena length')
        elif owner in (0, psp):
            free += length
        else:
            programs[owner] += length
            if owner == segment + 1:
                # The KEEP fixture puts an incomplete lead at byte eight.
                label = name.partition(b'\0')[0].decode('cp932', 'ignore').rstrip()
                names[owner] = ''.join(c.upper() if 'a' <= c <= 'z' else c for c in label)
        segment = end
        if sig == b'Z':
            break
    check(pos == len(data) and segment * 16 == size, 'MCB end')
    for owner, length in programs.items():
        modules[names[owner]] += length
    check(sum(modules.values()) + system + free == size, 'probe sum')
    if loaded:
        check(dictionary and modules['TESTDEV'] == 96 and modules['SYSTEM'] == 608
              and modules['表ＢABC'] == 1216 and modules['LOAD'] == 944,
              f'missing driver, dictionary or program blocks {modules}')
    else:
        check(list(modules) == ['COMMAND'], f'unexpected module {modules}')
    return system, modules, free


def report(raw, expected, size, summary):
    data = raw.decode('cp932')
    check(raw.endswith(summary), 'missing summary after /C')
    head = data.split('\r\n\r\n')[0].splitlines()
    check(head[2] == '------------ ----------', data)
    rows = [s.split() for s in head[3:]]
    check(all(len(pair) == 2 for pair in rows), rows)
    amounts = [int(row[1]) for row in rows]
    japanese = rows[0][0] == 'システム'
    labels = ['システム', '空き', '合計'] if japanese else ['SYSTEM', 'Free', 'Total']
    check([rows[i][0] for i in (0, -2, -1)] == labels, 'missing summary rows')
    check(sum(amounts[:-1]) == amounts[-1] == size, 'classification sum')
    modules = {name: int(count) for name, count in rows[1:-2]}
    check(len(modules) == len(rows) - 3, 'duplicate module')
    actual = amounts[0], modules, amounts[-2]
    check(actual == expected, f'got {actual}, probe returned {expected}')
    print(f'  system {amounts[0]}, modules {modules}, free {amounts[-2]}, total {size}')


def suite(image, out, model, ram):
    sector, files = system_files(image, ['MEM.EXE', 'JFP.COM', 'CHKDSK.COM'])
    loaded = ram == 256
    size = ram * 1024
    mem = files[4][1]
    header, minimum = struct.unpack_from('<HH', mem, 8)
    minimum += (len(mem) + 15) // 16 - header + 16
    files += [probe(out, 'MCBVIEW.COM', 'PROBE'), probe(out, 'TAIL.COM', 'TAIL'),
              probe(out, 'OOM.COM', 'OOM', f'-DMINPARA={minimum}')]
    commands, expected = [], []

    def case(cmd, filename, success=True):
        label = f'R{len(expected):02}'
        test = 'IF NOT ERRORLEVEL 1' if success else 'IF ERRORLEVEL 1'
        commands.extend([cmd + ' >' + filename + '.LOG', test + ' ECHO ' + label + '>>OK.TXT'])
        expected.append((label, cmd))

    if loaded:
        files[3] = ('CONFIG.SYS', files[3][1] + b'DEVICE=TESTDEV.SYS\r\nBIOSAREA=1000\r\n', 32)
        files += [probe(out, 'TESTDEV.SYS', 'DEVICE'), probe(out, 'KEEP.COM', 'KEEP'),
                  probe(out, 'LOAD.COM', 'LOAD')]
        for i, cmd in enumerate(['LOAD', 'JFP ADD かな 仮名', 'JFP ON', 'KEEP S', 'KEEP D', 'KEEP D']):
            case(cmd, f'PRE{i}')
    case('MCBVIEW', 'ARENA')
    case('MEM', 'SUM')
    case('MEM /C', 'CLASS')
    case('MEM /classify', 'ALIAS')
    case('MEM /D', 'D')
    case('MEM /DEBUG', 'DEBUG')
    case('MEM /PROGRAM', 'PROGRAM')
    case('MEM /?', 'HELP')
    if loaded:
        case('JFP OFF', 'OFF')
        case('MEM /C', 'AFTER')
    case('MEM /BAD', 'BAD', False)
    case('MEM /C /PROGRAM', 'EXTRA', False)
    case('TAIL', 'TAIL')
    case('OOM', 'OOM')
    case('MEM /C', 'END')
    case('CHKDSK A:', 'CHECK')
    commands.append('ECHO MEM CHECK OK')
    _, result, _ = run(out / 'run', model, disk(sector, files, commands),
                       5400 if loaded else 4400, 'MEM CHECK OK', ram=ram)
    observed = result[path('OK.TXT')].decode().splitlines()
    check(observed == [label for label, _ in expected],
          f'bad return codes {[(l, cmd) for l, cmd in expected if l not in observed]}')
    logs = {n[0][:-4].decode(): data for n, data in result.items() if n[0].endswith(b'.LOG')}
    for name, data in logs.items():
        (out / (name + '.LOG')).write_bytes(data)
    summary = logs['SUM']
    check(re.findall(rb'(?m)^ *(\d+)', summary)[:2] == [str(size).encode()] * 2, summary)
    check(len(re.findall(rb'(?m)^ *(\d+)', summary)) == 3, summary)
    check(logs['CLASS'] == logs['ALIAS'] and logs['D'] == logs['DEBUG'], 'alias mismatch')
    expected_rows = snapshot(logs['ARENA'], size, loaded)
    report(logs['CLASS'], expected_rows, size, summary)
    for name in ('DEBUG', 'PROGRAM'):
        data = logs[name]
        check(data.endswith(summary) and b'COMMAND ' in data and b'MEM ' in data, name)
        check((b'CLOCK$' in data) == (name == 'DEBUG'), 'built-in device detail')
        if loaded:
            check(b'TESTDEV ' in data and data.count(b'KEEP ') == 6 and b'INSTALL=' in data,
                  'D mark, PSP environment or JFP T mark missing')
            check((b'VADEV ' in data) == (name == 'DEBUG'), 'external device detail')
    if loaded:
        system, modules, free = expected_rows
        # Releasing this one-entry dictionary frees the T mark, payload and MCB.
        after = logs['AFTER']
        largest = int(re.findall(rb'(?m)^ *(\d+)', summary)[-1])
        new_summary = summary.replace(str(largest).encode(), str(largest + 48).encode())
        report(after, (system - 48, modules, free + 48), size, new_summary)
    check(b'/CLASSIFY' in logs['HELP'] and b'/DEBUG' in logs['HELP'], 'help')
    check(not logs['BAD'] and not logs['EXTRA'], 'diagnostic on stdout')
    check(logs['TAIL'].count(b'------------ ----------') == 2 and
          logs['TAIL'].count(str(size).encode()) == 6, 'tail parsing or invalid arena')
    check(logs['OOM'].count(str(size).encode()) == 2 and
          len(logs['OOM']) == len(summary) and b'---' not in logs['OOM'], 'OOM summary')
    screen = (out / 'run/screens.txt').read_text()
    check(screen.count('MEM: ') == 7, 'expected seven diagnostics on stderr')
    check(logs['END'] == logs['AFTER' if loaded else 'CLASS'], 'child altered parent allocations')
    print(f'PASS {model} {ram} KiB, {len(expected)} commands, MCB totals, PSP tails and heap limit',
          flush=True)


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('image', type=Path)
    args.add_argument('scratch', type=Path)
    args.add_argument('model', choices=('va', 'va2'))
    cfg = args.parse_args()
    root = scratch_dir(cfg.scratch)
    for ram in (640, 256):
        suite(cfg.image, scratch_dir(root / str(ram)), cfg.model, ram)


if __name__ == '__main__':
    main()
