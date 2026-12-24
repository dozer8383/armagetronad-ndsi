#!/usr/bin/env python3
"""Summarises profile.txt (NDS_PROFILE_LOG 1, one line per second).

usage: profstat.py FILE [FILE...] [--all]
  Per file: a line for all gameplay seconds and one for the busiest quarter
  (by frame time). ms per frame; sim includes its parts; move is
  microseconds per eGameObject::Move call without PassEdge callbacks.
  --all also prints every second.
Seconds without simulation (menus) and with loading pauses are left out of
these; frames over 250 ms from the first gameplay on are counted separately.
The game appends to its log, so a file from the console has several sessions,
each starting with a line of one frame of 7-8 s (loading). They are listed with
their free heap: read each one to its end, "low, then high again" across two of
them is a crash and a restart, not a recovery.
"""
import sys

PARTS = ['floor', 'rim', 'cyclemodels', 'trails', 'names', 'effects', 'gpuwait', 'hud', 'bottom']
SIM = ['sim', 'walls', 'cycles', 'ai', 'camera', 'sensor', 'move', 'findface', 'passedge']


def load(path):
    rows, freezes = [], []
    for line in open(path):
        w = line.split()
        if len(w) % 2 or 'passedge' not in w or w[0] != 'frames':
            continue
        r = {}
        for k, v in zip(w[::2], w[1::2]):
            v, _, n = v.partition(':')
            r[k] = int(v)
            if n:
                r['n_' + k] = int(n)
        r['allsim'] = sum(r[k] for k in SIM)
        r['ms'] = r['period'] / 1000 / r['frames']
        # gameplay: cycles are simulated, no long pause within the second
        if r['cycles'] > 0 and r['period'] < 1500000 and r['worst'] < 700000:
            rows.append(r)
        if rows and r['worst'] > 250000:
            freezes.append(r['worst'] / 1000)
    return rows, freezes


def sessions(path):
    """[(first line, last line, seconds, heap values)] of each run of the game"""
    runs = []
    for n, line in enumerate(open(path), 1):
        w = line.split()
        if len(w) % 2 or 'heap' not in w or w[0] != 'frames':
            continue
        r = {k: int(v.partition(':')[0]) for k, v in zip(w[::2], w[1::2])}
        # loading: a single frame of seconds, before anything was simulated or received
        if not runs or (r['frames'] == 1 and r['worst'] > 3000000 and not r['sim'] and not r['net']):
            runs.append([n, n, 0, []])
        runs[-1][1] = n
        runs[-1][2] += r['period'] / 1e6
        runs[-1][3].append(r['heap'] // 1024)
    return runs


def show_sessions(name, runs):
    for i, (first, last, secs, heap) in enumerate(runs, 1):
        print(f'{name} session {i}/{len(runs)}: lines {first}-{last}, {secs:.0f} s, free heap {heap[0]} K first, '
              f'{min(heap)} K lowest, {heap[-1]} K last' + ('   <-- OUT OF MEMORY?' if heap[-1] < 1500 else ''))


def show(name, rows):
    if not rows:
        print(f'{name}: no gameplay')
        return
    t = {k: sum(r[k] for r in rows) for k in rows[0]}
    f = t['frames']

    def ms(k):
        return t[k] / 1000 / f
    print(f'{name:28} {len(rows):3} s  {f / t["period"] * 1e6:5.1f} fps  slowest second {min(1000 / r["ms"] for r in rows):4.1f}'
          f'  worst frame {max(r["worst"] for r in rows) / 1000:4.0f} ms | net {ms("net"):5.1f}  sim {ms("allsim"):5.1f}'
          f'  draw {ms("draw"):5.1f}  wait {ms("wait"):4.1f}  other {ms("other"):4.1f}'
          f' | {t["polygons"] / f:5.0f} polygons  {t["n_sensor"] / f:4.0f} casts  move {t["move"] / max(1, t["n_move"]):4.0f} us')


def show_parts(rows):
    if not rows or 'effects' not in rows[0]:
        return
    f = sum(r['frames'] for r in rows)
    print('    picture, ms (polygons): ' + '  '.join(
        f'{p} {sum(r[p] for r in rows) / 1000 / f:.1f} ({sum(r["n_" + p] for r in rows) / f:.0f})' for p in PARTS))
    if 'kept' in rows[0]:
        print(f'    hardware kept at most {max(r["kept"] for r in rows)} of 2048 polygons, '
              f'{max(r["keptvertices"] for r in rows)} of 6144 vertices; full in {sum(r["kept"] >= 2048 or r["keptvertices"] >= 6144 for r in rows)} of {len(rows)} seconds')
    if 'lag' in rows[0]:
        lag = [r['lag'] for r in rows if r['lag'] > 0] or [0]
        print(f'    lag of other players {sum(lag) / len(lag):.0f} ms, at most {max(lag)}; ping {rows[-1]["ping"]} ms; '
              f'{rows[-1]["rxlost"] - rows[0]["rxlost"]} packets lost to a full queue')


def main():
    args = [a for a in sys.argv[1:] if a != '--all']
    if not args:
        sys.exit(__doc__)
    for path in args:
        rows, freezes = load(path)
        name = path.rsplit('/', 1)[-1]
        if '--all' in sys.argv:
            for i, r in enumerate(rows):
                show(f'{name} #{i}', [r])
        show(name, rows)
        if freezes:
            print(f'{name + " freezes":28} {len(freezes)} seconds with a frame over 250 ms, longest {max(freezes):.0f} ms')
        show_sessions(name, sessions(path))
        busiest = sorted(rows, key=lambda r: -r['ms'])[:max(1, len(rows) // 4)]
        show_parts(rows)
        show(name + ' busiest 1/4', busiest)
        show_parts(busiest)


if __name__ == '__main__':
    main()
