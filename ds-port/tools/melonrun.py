#!/usr/bin/env python3
"""Runs the game ROM in melonDS (git build, DSi mode) under Xvfb and drives it.

usage: melonrun.py STEP [STEP ...]
  sleep:S               wait
  key:NAME[:HOLD]       X keysym through ds-port/tools/xinput.py (melonDS
                        mapping in the test config: A=x, B=z, Select=BackSpace,
                        Start=Return, L=q, R=w, D-pad = arrow keys)
  tap:X,Y[:HOLD]        stylus on the bottom screen (256x192)
  shot:NAME             screenshot -> NAME.png in ds-port/game; also writes
                        NAME-top.png / NAME-bottom.png (256x192 each)
  boot                  wait for the title menu (fixed delay)

Options (before the steps):
  --cfg TEXT            write TEXT as autoexec.cfg into the user dir on the SD
                        image (e.g. --cfg "NUM_AIS 10" for a heavy local game)

Environment: MELONDS (binary), MELON_CFG (XDG_CONFIG_HOME with a DSi-mode
melonDS.toml; restored from MELON_CFG/melonDS.toml.good first), MELON_SD (SD
image; restored from MELON_SD.bak first), defaults in ~/.local/share/melonDS-dsi;
MELON_ROM (another ROM to run, e.g. an older build to compare with);
MELON_PACE (factor for the waits in the macros, 2 for the cache simulation);
MELON_LOG (where melonDS's own output goes, melon.log).
Example (into a local game):
  melonrun.py boot nav-local sleep:4 shot:g
"""
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.join(HERE, '..', 'game')
MELON = os.environ.get('MELONDS', os.path.expanduser('~/tools/melonDS-git/build/melonDS'))
# console dumps, config and SD image: outside the repo and the (pruned) scratch dir
DSI = os.path.expanduser('~/.local/share/melonDS-dsi')
CFG = os.environ.get('MELON_CFG', os.path.join(DSI, 'cfg'))
SD = os.environ.get('MELON_SD', os.path.join(DSI, 'sd.img'))
ROM = os.environ.get('MELON_ROM', 'armagetronad-dsi.nds')
# stretches the waits in the macros, for an emulator with realistic (slow) loading
PACE = float(os.environ.get('MELON_PACE', '1'))

# screen areas in the Xvfb root window (melonDS window at 0,0, menu bar above)
TOP = '256x192+0+22'
BOTTOM = '256x192+0+214'

# named step sequences
MACROS = {
    'boot': ['sleep:7'],
    # language and first setup (the SD backup is from before first setup)
    'setup': ['key:x', 'sleep:2', 'key:x', 'sleep:2'],
    # title menu -> Play Game -> Multiplayer (A on its first item: Online Multiplayer)
    'nav-multi': ['key:x', 'sleep:2', 'key:Down', 'sleep:0.5', 'key:x', 'sleep:2'],
    # title menu -> local game against the AI
    'nav-local': ['key:x', 'sleep:1.5', 'key:Down', 'sleep:0.4', 'key:Down', 'sleep:0.4',
                  'key:x', 'sleep:1.5'],
    # title menu -> Multiplayer -> Server Bookmarks (has CUSTOM_SERVER_NAME from --cfg)
    'nav-bookmarks': ['nav-multi'] + ['key:Down', 'sleep:0.5'] * 4 + ['key:x', 'sleep:2'],
    # server browser (after nav-multi + A, wait for pings) -> first server
    'join-first': ['key:Down', 'sleep:0.5', 'key:x'],
}


def expand(steps, pace=1.0):
    for s in steps:
        if s in MACROS:
            yield from expand(MACROS[s], PACE)
        elif s.startswith('sleep:'):
            yield f'sleep:{float(s[6:]) * pace:g}'
        else:
            yield s


def script(steps):
    lines = ['set -m', f'cd {shlex.quote(GAME)}',
             f'LIBGL_ALWAYS_SOFTWARE=1 {shlex.quote(MELON)} {shlex.quote(ROM)} > {shlex.quote(os.environ.get("MELON_LOG", "melon.log"))} 2>&1 &',
             'MPID=$!',
             # no window manager: keyboard focus follows the pointer
             f'sleep 2; python3 {shlex.quote(os.path.join(HERE, "xinput.py"))} "move:128,200"']
    keys = []

    def flush():
        if keys:
            # (pointer onto the window first: focus follows the pointer)
            lines.append(f'python3 {shlex.quote(os.path.join(HERE, "xinput.py"))} '
                         f'{shlex.quote(";".join(["move:128,200"] + keys))}')
            keys.clear()

    for s in expand(steps):
        op, _, arg = s.partition(':')
        if op in ('key', 'sleep'):
            keys.append(s)
        elif op == 'tap':
            pos, _, hold = arg.partition(':')
            x, y = map(int, pos.split(','))
            keys.extend([f'move:{x},{y + 214}', 'down', f'sleep:{hold or 0.05}', 'up', 'sleep:0.05'])
        elif op == 'shot':
            flush()
            n = shlex.quote(arg)
            lines.append(f'import -window root {n}.png && magick {n}.png -crop {TOP} +repage {n}-top.png'
                         f' && magick {n}.png -crop {BOTTOM} +repage {n}-bottom.png')
        else:
            sys.exit(f'unknown step {s}')
    flush()
    lines += ['kill $MPID 2>/dev/null', 'sleep 0.5', 'kill -9 $MPID 2>/dev/null', 'true']
    return '\n'.join(lines)


def main():
    args = sys.argv[1:]
    cfg = None
    if args[:1] == ['--cfg']:
        cfg, args = args[1], args[2:]
    # melonDS can rewrite its config with defaults after a crash
    good = os.path.join(CFG, 'melonDS.toml.good')
    if os.path.exists(good):
        subprocess.run(['cp', good, os.path.join(CFG, 'melonDS', 'melonDS.toml')], check=True)
    if os.path.exists(SD + '.bak'):
        subprocess.run(['cp', SD + '.bak', SD], check=True)
    if cfg is not None:
        # (next to the SD image: runs in parallel each have their own)
        path = SD + '.autoexec.cfg'
        with open(path, 'w') as f:
            f.write(cfg.replace(';', '\n') + '\n')
        # (the backup is a blank image: make the user dir)
        subprocess.run(['mmd', '-D', 's', '-i', SD, '::/data', '::/data/armagetronad'],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(['mcopy', '-o', '-i', SD, path, '::/data/armagetronad/autoexec.cfg'], check=True)
    env = dict(os.environ, XDG_CONFIG_HOME=CFG, QT_QPA_PLATFORM='xcb')
    env.pop('WAYLAND_DISPLAY', None)
    # silent, or the emulator's sound as raw samples into a file (it is recreated by the run)
    if env.get('MELON_AUDIO'):
        env.update(SDL_AUDIO_DRIVER='disk', SDL_AUDIO_DISK_OUTPUT_FILE=os.path.abspath(env['MELON_AUDIO']))
    else:
        env.setdefault('SDL_AUDIO_DRIVER', 'dummy')
    body = script(args)
    # (xvfb-run -a isn't safe against several starting at once: different first numbers)
    display = 100 + int(os.environ.get('PORT', '4600')) % 100 * 10
    r = subprocess.run(['xvfb-run', '-a', '-n', str(display), '-s', '-screen 0 640x480x24', 'bash', '-c', body], env=env)
    sys.exit(r.returncode)


if __name__ == '__main__':
    main()
