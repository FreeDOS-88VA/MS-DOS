"""Boot a disposable 2HD image with vaeg and capture the text screen."""
import os
import subprocess
import sys


def boot(out, model, disk, commands, second=None, *, ram=None, td=None, sasi=None,
         ndp=False, screenshots=(), fdctrace=False):
    """Capture before each input line or tuple of vaeg keyboard commands."""
    sys.path.insert(0, os.environ['VAEG_QA'])
    from m75_scsi_harness import decode_screen
    out.mkdir()
    path = out / 'boot.d88'
    path.write_bytes(disk)
    if second is not None:
        (out / 'second.d88').write_bytes(second)
    script = ['debug-script 1', 'limit-frame ' + str(commands[-1][0] + 400)]
    for n, (frame, cmd) in enumerate(commands):
        script += [f'wait-frame {frame}', f'capture-tvram s{n}']
        if isinstance(cmd, tuple):
            script.extend(cmd)
        elif cmd:
            script.append('input-line ' + cmd)
    if screenshots:
        script.append(f'wait-frame {commands[-1][0]+20}')
    (out / 'run.debug').write_text('\n'.join(script + ['exit', '']))
    cfg = ['--no-cfg']
    if ram is not None or ndp:
        config = '[NekoProjectII]\n'
        if ram is not None:
            config += f'Main_RAM={ram}\nMain_RAM_Auto=true\n'
        if ndp:
            config += 'NDP8087=true\nNDP8087Hz=10000000\n'
        (out / 'run.ini').write_text(config)
        cfg = ['--cfg', 'run.ini']
    args = [os.environ['VAEG'], '--model', model, '--roms', os.environ['VAEG_ROMS'],
            *cfg, '--no-bkupmem', '--debug', '--nowait', '--frameskip', 'full',
            '--debug-output-dir', '.', '--debug-script', 'run.debug',
            '--fdd1', 'boot.d88', '--fdd2', 'second.d88' if second is not None else 'none',
            '--2td-drives', '0' if td is None else '1']
    if fdctrace:
        args.append('--fdctrace')
    for frame in screenshots:
        args.extend(['--screenshot', f'{frame}:{out.resolve()}/{frame}.png'])
    if sasi is not None:
        (out / 'disk.hdi').write_bytes(sasi)
        args.extend(['--sasi1', 'disk.hdi'])
    if td is not None:
        (out / 'td.d88').write_bytes(td)
        args.extend(['--2td1', 'td.d88'])
    env = dict(os.environ, TMPDIR=str(out), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    with (out / 'vaeg.log').open('wb') as log:
        subprocess.run(args, cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT,
                       check=True, timeout=480)
    screens = []
    for n in range(len(commands)):
        lines = decode_screen(out / f's{n}.tvram.bin')['lines']
        screens.append('\n'.join(s.rstrip('? ') for s in lines).rstrip())
    (out / 'screens.txt').write_text('\n====\n'.join(screens) + '\n')
    return path.read_bytes(), screens
