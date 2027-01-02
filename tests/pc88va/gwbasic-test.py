"""Boot the distribution floppy and exercise the VA GW-BASIC text driver."""
import argparse
import struct
from pathlib import Path
from command_test import ROOT, boot, disk, inspect_disk, path, scratch_dir, system_files
from vram_takeover import inspect, probe, verify_trace

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('model', choices=('va', 'va2'))
parser.add_argument('output', type=Path)
parser.add_argument('--image', type=Path, default=ROOT / 'out/msdos4-pc88va-2hd.d88')
parser.add_argument('--native', action='store_true', help='activate VRAM and measure INT 83h')
args = parser.parse_args()
work = scratch_dir(args.output)
out = work / 'gw'
files, _ = inspect_disk(args.image)
for name in ('GWBASIC.EXE', 'GWLIC.TXT', 'BASIC.COM', 'VZ.COM'):
    if not files.get(path(name)):
        raise SystemExit(f'missing {name}')
commands = [
    (950, 'GWBASIC'), (1580, 'PRINT 6*7'), (1870, '10 PRINT 12345'),
    (2180, ('key-tap F2 3',)), (2510, 'SAVE "DEMO",A'),
    (2970, 'SCREEN 1'), (3260, 'SYSTEM'), (3660, 'GWBASIC DEMO'),
    (4320, 'FOR I=1 TO 30:PRINT I:NEXT I'), (5020, 'PRINT "IN=";INPUT$(1)'),
    (5450, ('key-tap Z 3',)), (5760, '10 A$=INKEY$:IF A$="" THEN 10'),
    (6250, '20 PRINT "KEY=";A$'), (6610, 'RUN'), (6930, ('key-tap X 3',)),
    (7260, 'KEY ON'), (7530, 'KEY OFF'), (7800, 'KEY ON'),
    (8070, ('key-tap SHIFT 3',)), (8260, 'SYSTEM'), (8710, ''),
]
media = args.image.read_bytes()
if args.native:
    sector, files = system_files(args.image, ['GWBASIC.EXE', 'VRAM.COM'])
    files += [probe(work), ('STREAM.BAS', b'10 PRINT "STREAM=";INPUT$(1):SYSTEM\r\n\x1a', 32),
              ('IN.TXT', b'X', 32)]
    media = disk(sector, files, ['SET COMSPEC=A:\\COMMAND.COM', 'TAKEOVER B',
                                'IF ERRORLEVEL 1 GOTO END', 'VRAM',
                                'IF ERRORLEVEL 1 GOTO END', 'TAKEOVER A',
                                'IF ERRORLEVEL 1 GOTO END', 'TAKEOVER C',
                                'TAKEOVER D', 'TAKEOVER L', 'IF ERRORLEVEL 43 GOTO END',
                                'IF ERRORLEVEL 42 ECHO LEASE-EXIT-OK', ':END'])
    commands[0] = (1450, commands[0][1])
    commands[1:] = [(frame + 500, cmd) for frame, cmd in commands[1:]]
    commands[-1] = (9210, 'GWBASIC')
    extra = [
        ('before_shell', 9690, 'SHELL'), ('child', 10190, 'TAKEOVER D'),
        ('child_scrolled', 10700, 'TAKEOVER T'), ('child_20', 11100, 'EXIT'),
        ('resumed', 11700, 'FOR I=1 TO 24:PRINT I:NEXT I'),
        ('scroll_20', 12200, 'SYSTEM'), ('dos_20', 12700, 'GWBASIC'),
        ('basic_20', 13200, 'PRINT 7*8'), ('arithmetic_20', 13500, 'LOCATE ,,0'),
        ('cursor_off', 13900, 'SYSTEM'), ('cursor_restored', 14400, 'CLS'),
        ('clean_dos', 14600, 'ECHO REDIRECT-SENTINEL'),
        ('before_redirect', 15000, 'GWBASIC >EDIT.TXT'),
        ('redirect_cli', 15400, 'CLS:PRINT 3*9'), ('redirect_wait', 15800, 'SYSTEM'),
        ('edited', 16200, 'GWBASIC STREAM <IN.TXT >OUT.TXT'),
        ('streamed', 16800, 'GWBASIC'),
        ('before_open', 17300, 'OPEN "RECORD.TXT" FOR OUTPUT AS #1'),
        ('opened', 17900, 'PRINT #1,"SHELL-RECORD"'),
        ('buffered', 18350, 'SHELL "TAKEOVER H"'),
        ('shell_refused', 18950, 'IF ERRORLEVEL 1 ECHO SHELL-REFUSED'),
        ('shell_status', 19550, 'GWBASIC'),
        ('refused', 20100, 'IF ERRORLEVEL 1 ECHO HIDDEN-REFUSED'),
        ('refusal_status', 20700, 'TAKEOVER E'), ('end', 21300, ''),
    ]
    marks = {name: i for i, (name, _, _) in enumerate(extra, len(commands))}
    commands += [(frame, cmd) for _, frame, cmd in extra]
_, screens = boot(out, args.model, media, commands, ram=640, fdctrace=args.native,
                  screenshots=([2990, 5500, 8740, 12200, 21302] if args.native
                               else [2490, 5000, 7780, 8240, 8712]))
for idx, expected in [(1, 'GW-BASIC for PC-88VA'), (2, '\n 42\n'), (4, '\n 12345\n'),
                      (6, 'Illegal function call'), (8, ' 12345\nOk'), (9, '\n 29\n 30\nOk'),
                      (11, '\nIN=z\nOk'), (15, '\nKEY=x\nOk')]:
    if expected not in screens[idx]:
        raise SystemExit(f'{out}: missing {expected!r} at frame {commands[idx][0]}')


def capture(idx):
    return out / f's{idx}.tvram.bin'


def system_row(idx):
    # vaeg's normal screen decoder covers only the main split.
    if args.native:
        mem, _, _, _, start, _ = inspect(capture(idx))
        return mem[start:start+160:2]
    data = capture(idx).read_bytes()
    start = 44 + struct.unpack_from('<I', data, 12)[0] + 25 * 160
    return data[start:start+160:2]


def basic_labels(idx):
    return system_row(idx).startswith(b'1LIST   2RUN') and '1LIST' not in screens[idx]


for idx in (1, 4, 16, 18, 19):
    if not basic_labels(idx):
        raise SystemExit(f'{out}: GW-BASIC keys missing or duplicated at frame {commands[idx][0]}')
if system_row(19) != system_row(18):
    raise SystemExit(f'{out}: SHIFT altered BASIC labels')
if system_row(17).strip(b' \0'):
    raise SystemExit(f'{out}: KEY OFF left labels visible')
for idx in (7, 20):
    if system_row(idx) != system_row(0):
        raise SystemExit(f'{out}: SYSTEM did not restore DOS labels')
    if not screens[idx].endswith('A:\\>'):
        raise SystemExit(f'{out}: SYSTEM did not return to DOS')
saved, _ = inspect_disk(out / 'boot.d88')
if saved.get(path('DEMO.BAS')) != b'10 PRINT 12345\r\n\x1a':
    raise SystemExit(f'{out}: incorrect ASCII program')
if args.native:
    def expect(condition, message):
        if not condition:
            raise SystemExit(f'{out}: {message}')

    def native_state(name):
        return inspect(capture(marks[name]))

    def text(name):
        return screens[marks[name]]

    def visible(name):
        return bool(struct.unpack_from('<H', native_state(name)[0], 0x7ef8)[0] & 0x200)

    mem, rsa, height, raster, label, label_height = inspect(capture(0))
    expect(rsa > 0 and 'RSあ' in screens[0] and (height, raster, label, label_height) == (384, 16, 0x7d00, 16),
           'DOS did not scroll before BASIC entered the native 24+1 split')
    expect('LEASE-EXIT-OK' in screens[0] and b'C1' in system_row(0) and not system_row(0).startswith(b'!'),
           'lease identity, misdirected/child exit, or DOS label recovery failed')
    expect(struct.unpack_from('<H', mem, 0x7ef8)[0] & 0x200,
           'DOS cursor stayed hidden after the F8 client exited without releasing')
    expect(inspect(capture(9))[1] >= rsa, 'BASIC scroll lost the DOS RSA origin')
    expect(system_row(marks['child']) == system_row(0) and text('child').endswith('A:\\>'),
           'SHELL did not give the DOS child control of the console')
    expect(native_state('child_scrolled')[1] > native_state('child')[1], 'SHELL child did not scroll DOS')
    for name in ('resumed', 'scroll_20', 'basic_20', 'arithmetic_20'):
        _, _, height, raster, label, label_height = native_state(name)
        expect((height, raster, label, label_height) == (380, 20, 0x7d00, 20) and basic_labels(marks[name]),
               f'wrong BASIC 19+1 layout or labels: {name}')
    expect('\n 23\n 24\nOk' in text('scroll_20') and '\n 56\nOk' in text('arithmetic_20'),
           '80x20 scroll or arithmetic failed')
    expect(not visible('cursor_off') and visible('cursor_restored'), 'SYSTEM did not restore DOS cursor')
    for name in ('dos_20', 'cursor_restored', 'edited', 'streamed'):
        expect(system_row(marks[name]) == system_row(0), f'DOS labels not restored: {name}')
    before = text('before_redirect')
    expect('GW-BASIC for PC-88VA' not in before and 'REDIRECT-SENTINEL' in before,
           'redirection fixture did not start with a clean DOS display')
    for name in ('redirect_wait', 'edited', 'streamed'):
        expect(text(name).startswith(before) and 'GW-BASIC for PC-88VA' not in text(name)
               and '\n 27' not in text(name) and 'STREAM=X' not in text(name)
               and system_row(marks[name]) == system_row(0), f'redirection disturbed DOS screen: {name}')
    expect(b' 27 \r\n' in saved.get(path('EDIT.TXT'), b''), 'redirected BASIC lost typed input')
    expect(b'STREAM=X' in saved.get(path('OUT.TXT'), b''), 'redirected INPUT$ or PRINT failed')
    diagnostic = 'GW-BASIC needs a free native DOS key row.'
    expect(diagnostic in text('shell_refused') and text('shell_refused').endswith('A:\\>')
           and 'SHELL-REFUSED' in text('shell_status') and native_state('shell_status')[2] == 400,
           'SHELL did not terminate safely when the child hid the key row')
    expect(saved.get(path('RECORD.TXT')) == b'SHELL-RECORD\r\n\x1a',
           'SHELL refusal lost the buffered sequential record')
    expect(text('refused').count(diagnostic) > text('shell_status').count(diagnostic)
           and 'HIDDEN-REFUSED' in text('refusal_status') and native_state('refusal_status')[2] == 400,
           'hidden labels did not cause a safe startup refusal')
    expect('M24-NOROM-OK' in screens[-1] and screens[-1].endswith('A:\\>'),
           'DOS console or trace control failed after BASIC')
    verify_trace(out / 'vaeg.log')
    print('PASS', args.model, 'native RSA, abandoned lease, SHELL cleanup, 80x20, cursor restore, redirection, startup refusal')
print('PASS', args.model, 'GW-BASIC prompt, arithmetic, F2, SAVE, SCREEN guard, reload, scroll, INPUT$, INKEY$, key row, SYSTEM')
