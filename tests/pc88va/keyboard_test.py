"""Pace physical VA keyboard events and capture selected text screens in vaeg."""
from vaeg_test import boot


class Keyboard:
    def __init__(self, frame=1000):
        self.frame = frame
        self.actions = []
        self.shot('boot')

    def shot(self, name):
        self.actions.append((name, self.frame, []))

    def event(self, action, delay):
        self.actions[-1][2].extend((f'wait-frame {self.frame}', action))
        self.frame += delay

    def line(self, command, delay=500):
        self.event('input-line ' + command, delay)

    def keys(self, *keys, delay=24):
        for key in keys:
            if '+' in key:
                mod, key = key.split('+')
                event = f'key-down {mod}\nkey-tap {key} 3\nkey-up {mod}'
            else:
                event = f'key-tap {key} 3'
            self.event(event, delay)

    def run(self, out, model, media, *args, **kwargs):
        self.shot('end')
        names = [name for name, _, _ in self.actions]
        if len(names) != len(set(names)):
            raise ValueError('duplicate screen name')
        script = [(frame, tuple(keys)) for _, frame, keys in self.actions]
        result, screens = boot(out, model, media, script, *args, **kwargs)
        (out / 'shots.txt').write_text('\n'.join(f'{i} {n}' for i, n in enumerate(names)) + '\n')
        return result, dict(zip(names, screens))
