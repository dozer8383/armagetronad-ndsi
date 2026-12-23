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
  --lines NAME      time per source line of the function (part of its name), what
                    it calls included. From exact counts of the direct calls times
                    the average time of a call; virtual calls (marked *) are
                    not included
  --tree            functions by time with everything they call directly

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


def calls(elf, records):
    """call graph from the disassembly: {site: target}, {address: function start}, names, indirect call sites"""
    out = subprocess.run([NM[:-2] + 'objdump', '-d', '--no-show-raw-insn', elf], capture_output=True, text=True, check=True).stdout
    site, start, names, indirect, cur, veneer = {}, {}, {}, set(), 0, {}
    for line in out.splitlines():
        m = re.match(r'([0-9a-f]{8}) <(.*)>:', line)
        if m:
            cur = int(m[1], 16)
            names[cur] = m[2]
            continue
        m = re.match(r'\s*([0-9a-f]+):\t(\S+)\s*(.*)', line)
        if not m:
            continue
        a, op, arg = int(m[1], 16), m[2], m[3]
        start[a] = cur
        if a not in records and not names[cur].endswith('_veneer'):
            continue
        t = re.match(r'([0-9a-f]+) <([^+>]*)>', arg)
        if t and op.startswith('b'):
            site[a] = int(t[1], 16) # calls, tail calls and jumps to veneers
        elif op.startswith('blx') or (op.startswith('bx') and arg.strip() != 'lr'):
            indirect.add(a)
    by_name = {n: a for a, n in names.items()}
    for a, n in names.items():
        m = re.match(r'__(.*)_veneer$', n) or re.match(r'__(.*)_from_(?:thumb|arm)$', n)
        if m and m[1] in by_name:
            veneer[a] = by_name[m[1]]
    return {a: veneer.get(t, t) for a, t in site.items()}, start, names, indirect


def inclusive(elf, base, first, last):
    records, n = {}, 0
    for i in range(first or 0, files(base) if last is None else last + 1):
        for a, r in load(f'{base}.{i}')[0].items():
            t = records.setdefault(a, [0, 0, 0, 0])
            for j in range(4):
                t[j] += r[j]
        n += 1
    site, start, names, indirect = calls(elf, records)
    own, out = {}, {}
    for a, r in records.items():
        f = start.get(a)
        own[f] = own.get(f, 0) + r[1]
        if a in site and site[a] in names and site[a] != f:
            out.setdefault(f, []).append((site[a], r[0]))
    entries = {f: records[f][0] for f in names if f in records}
    total = dict(own)
    for _ in range(40): # (recursion converges or is cut off)
        total = {f: own[f] + sum(c * min(total.get(t, 0) / max(entries.get(t, 1), 1), 5e8) for t, c in out.get(f, [])) for f in own}
    return records, site, start, names, indirect, entries, own, total


def demangled(elf):
    return {a: n for a, _, n in symbols(elf)}


def lines(elf, base, first, last, name):
    records, site, start, names, indirect, entries, own, total = inclusive(elf, base, first, last)
    nice, everything = demangled(elf), sum(own.values())
    for f in sorted((f for f in own if f is not None and name in nice.get(f, '')), key=lambda f: -total[f])[:3]:
        code = [a for a in records if start.get(a) == f]
        out = subprocess.run([NM[:-2] + 'addr2line', '-e', elf, '-i', '-a', *map(hex, code)], capture_output=True, text=True, check=True).stdout
        where, cur = {}, None
        for l in out.splitlines():
            if l.startswith('0x') and ':' not in l:
                cur = int(l, 16)
            else:
                where[cur] = l.split(' (')[0] # the last one is the line in the function itself
        sums = {}
        for a in code:
            r, s = records[a], sums.setdefault(where[a], [0, 0, 0, {}])
            s[0] += r[1]
            s[2] = max(s[2], r[0])
            t = site.get(a)
            if t in names and t != f:
                c = r[0] * total.get(t, 0) / max(entries.get(t, 1), 1)
                s[1] += c
                k = nice.get(t, names[t]).split('(')[0]
                s[3][k] = s[3].get(k, 0) + c
            elif a in indirect:
                s[3]['*'] = 1
        print(f'{nice[f][:100]}: {100 * total[f] / everything:.2f}% of all cycles, {100 * own[f] / everything:.2f}% itself, '
              f'{entries.get(f, 0)} calls, {total[f] / max(entries.get(f, 1), 1):.0f} cycles each')
        text = {}
        for w, s in sorted(sums.items(), key=lambda x: -x[1][0] - x[1][1])[:45]:
            path, _, n = w.rpartition(':')
            if path not in text:
                text[path] = open(path, errors='replace').read().splitlines() if os.path.exists(path) else []
            n = int(re.match(r'\d*', n)[0] or 0)
            src = text[path][n - 1].strip()[:70] if 0 < n <= len(text[path]) else ''
            print(f'{100 * (s[0] + s[1]) / everything:6.2f}% {100 * s[0] / everything:5.2f}% {s[2]:8}x {os.path.basename(path)}:{n:<5} {src:70} '
                  + ' '.join(k[-34:] for k, _ in sorted(s[3].items(), key=lambda x: -x[1])[:3]))


def tree(elf, base, first, last, top):
    records, site, start, names, indirect, entries, own, total = inclusive(elf, base, first, last)
    nice, everything = demangled(elf), sum(own.values())
    print('with calls itself     calls  cycles each')
    for f in sorted((f for f in total if f is not None), key=lambda f: -total[f])[:top]:
        print(f'{100 * total[f] / everything:8.2f}% {100 * own[f] / everything:5.2f}% {entries.get(f, 0):9} {total[f] / max(entries.get(f, 1), 1):9.0f}  {nice.get(f, names.get(f, "?"))[:110]}')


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
    p.add_argument('--lines')
    p.add_argument('--tree', action='store_true')
    a = p.parse_args()
    if a.lines:
        return lines(a.elf, a.profile, a.first, a.last, a.lines)
    if a.tree:
        return tree(a.elf, a.profile, a.first, a.last, a.top)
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
