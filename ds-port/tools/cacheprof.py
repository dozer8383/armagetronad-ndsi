#!/usr/bin/env python3
"""Reads the exact CPU profile of the cache simulating melonDS.

usage: cacheprof.py ELF PROFILE [options]
  PROFILE   the name given in MELON_PROFILE (files PROFILE.0, PROFILE.1, ...,
            5 emulated seconds each)
  --from N --to N   first and last file (default: all with gameplay)
  --top N           functions to list (default 40)
  --by code|data    sort by cycles lost to code or data misses (default: all)
  --itcm KB         which functions to put into KB of ITCM, best first
  --pages           data misses by 256 KB area of main RAM

Percentages are of all CPU cycles. See ds-probe/melonds-cache.patch.
"""
import argparse
import bisect
import os
import re
import struct
import subprocess

NM = '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm'


def symbols(elf):
    out = subprocess.run([NM, '-nSC', elf], capture_output=True, text=True, check=True).stdout
    syms = {}
    for line in out.splitlines():
        m = re.match(r'([0-9a-f]{8}) ([0-9a-f]{8}) [tTwWVi] (.*)', line)
        if m:
            syms[int(m[1], 16) & ~1] = (int(m[2], 16), m[3])
    return sorted((a, s, n) for a, (s, n) in syms.items())


def load(path):
    """{address: [count, cycles, code miss cycles, data miss cycles]}, data miss cycles per 4 KB page"""
    b = open(path, 'rb').read()
    k = len(b) - 4096 * 4 - 20
    a = struct.unpack(f'<{k // 4}I', b[:k])
    return ({a[i]: list(a[i + 1:i + 5]) for i in range(0, len(a), 5)},
            struct.unpack('<4096I', b[-16384:]))


def files(base):
    n = 0
    while os.path.exists(f'{base}.{n}'):
        n += 1
    return n


def by_function(records, syms):
    """{name: [count, cycles, code, data, size, address]}"""
    starts = [s[0] for s in syms]
    out = {}
    for a, r in records.items():
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and a < syms[i][0] + max(syms[i][1], 4):
            key, size, start = syms[i][2], syms[i][1], syms[i][0]
        else:
            key, size, start = f'(no symbol) {a:x}', 4, a
        f = out.setdefault(key, [0, 0, 0, 0, size, start])
        for j in range(4):
            f[j] += r[j]
    return out


def collect(base, syms, first=None, last=None):
    """adds up the files; without a range, those in which a game was running"""
    total, pages, used = {}, [0] * 4096, 0
    for n in range(first or 0, files(base) if last is None else last + 1):
        rec, pg = load(f'{base}.{n}')
        fun = by_function(rec, syms)
        if first is None and not any(k.startswith('gCycle::Render(') for k in fun):
            continue
        used += 1
        for k, f in fun.items():
            t = total.setdefault(k, [0, 0, 0, 0, f[4], f[5]])
            for j in range(4):
                t[j] += f[j]
        pages = [x + y for x, y in zip(pages, pg)]
    return total, pages, used


def main():
    p = argparse.ArgumentParser(usage=__doc__)
    p.add_argument('elf')
    p.add_argument('profile')
    p.add_argument('--from', dest='first', type=int)
    p.add_argument('--to', dest='last', type=int)
    p.add_argument('--top', type=int, default=40)
    p.add_argument('--by', choices=['all', 'code', 'data'], default='all')
    p.add_argument('--itcm', type=float)
    p.add_argument('--pages', action='store_true')
    a = p.parse_args()
    syms = symbols(a.elf)
    fun, pages, used = collect(a.profile, syms, a.first, a.last)
    t = [sum(f[j] for f in fun.values()) for j in range(4)]
    print(f'{used} files, {t[0] / 1e6:.0f} M instructions, {t[1] / t[0]:.2f} cycles each; '
          f'waiting for code {100 * t[2] / t[1]:.1f}%, for data {100 * t[3] / t[1]:.1f}%')
    if a.pages:
        for i in range(0, 4096, 64):
            s = sum(pages[i:i + 64])
            if s > t[1] / 1000:
                print(f'  {0x02000000 + (i << 12):08x}  {100 * s / t[1]:5.1f}%')
        return
    if a.itcm:
        cum = size = 0
        cand = [(k, f) for k, f in fun.items() if not 0x01ff0000 <= f[5] < 0x02000000 and f[4] > 0]
        for k, f in sorted(cand, key=lambda x: -x[1][2] / x[1][4]):
            if size + f[4] > a.itcm * 1024:
                continue
            size += f[4]
            cum += f[2]
            if f[2] > t[1] / 2000:
                print(f'{100 * f[2] / t[1]:5.2f}%  {f[4]:6}  {k[:120]}')
        print(f'{size} bytes save at most {100 * cum / t[1]:.1f}% of all cycles')
        return
    key = {'all': 1, 'code': 2, 'data': 3}[a.by]
    cum = 0
    print('   all    sum   code   data    size')
    for k, f in sorted(fun.items(), key=lambda x: -x[1][key])[:a.top]:
        cum += f[key]
        print(f'{100 * f[1] / t[1]:5.1f}% {100 * cum / t[1]:5.1f}% {100 * f[2] / t[1]:5.1f}% {100 * f[3] / t[1]:5.1f}%  {f[4]:6}  {k[:110]}')


if __name__ == '__main__':
    main()
