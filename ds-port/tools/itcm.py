#!/usr/bin/env python3
"""Puts functions into ITCM, the CPU's fast memory (32 KB, never misses).

  itcm.py pick KB ELF PROFILE... > ds-port/game/itcm.txt
      chooses the functions that lose the most time to code misses per byte.
      PROFILE: see cacheprof.py. ELF: the build the profiles are from, which
      should have been linked with an empty list, and has to be the one in
      ds-port/game/build. KB: size on top of what is in ITCM anyway.
  itcm.py apply LIST OBJECT...
      used by the Makefile: renames the code sections of the listed functions
      so that the linker puts them into ITCM, and those of others back.
"""
import collections
import os
import re
import subprocess
import sys

T = '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-'
HOT = '.itcm.text.'


def sections(objects):
    """(object, section, size) of all functions"""
    obj = None
    out = subprocess.run([T + 'objdump', '-h', *objects], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        m = re.match(r'(.*):\s+file format ', line)
        if m:
            obj = m[1]
            continue
        w = line.split()
        if len(w) > 2 and w[0].isdigit() and w[1].startswith(('.text.', HOT)):
            yield obj, w[1], int(w[2], 16)


def function(section):
    return section[len(HOT):] if section.startswith(HOT) else section[len('.text.'):]


def apply(path, objects):
    wanted = {line.split()[0] for line in open(path) if line.strip() and line[0] != '#'}
    seen = set()
    rename = collections.defaultdict(list)
    for obj, sec, _ in sections(objects):
        f = function(sec)
        hot = f in wanted
        if hot:
            seen.add(f)
        if hot != sec.startswith(HOT):
            rename[obj].append(f'{sec}={HOT if hot else ".text."}{f}')
    for obj, names in rename.items():
        args = [a for n in dict.fromkeys(names) for a in ('--rename-section', n)]
        subprocess.run([T + 'objcopy', *args, obj], check=True)
    for f in sorted(wanted - seen):
        print(f'itcm.py: warning: {path}: no function {f}', file=sys.stderr)


def pick(kb, elf, profiles):
    import cacheprof
    game = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../game')
    names = collections.defaultdict(list)
    for line in subprocess.run([T + 'nm', elf], capture_output=True, text=True, check=True).stdout.splitlines():
        m = re.match(r'([0-9a-f]{8}) [tTwW] (.*)', line)
        if m:
            names[int(m[1], 16) & ~1].append(m[2])
    syms = cacheprof.symbols(elf)
    loss, info = collections.Counter(), {}
    for p in profiles:
        fun, _, _ = cacheprof.collect(p, syms)
        total = sum(f[1] for f in fun.values())
        for k, f in fun.items():
            loss[f[5]] += f[2] / total / len(profiles)
            info[f[5]] = (f[4], k)
    objects = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(game, 'build')) for f in fs
               if f.endswith('.o') and 'softfloat' not in d]
    where = collections.defaultdict(list)
    for _, sec, size in sections(objects):
        where[function(sec)].append(size)
    size, chosen = 0, []
    for a, share in sorted(loss.items(), key=lambda x: -x[1] / max(info[x[0]][0], 1)):
        if 0x01ff0000 <= a < 0x02000000 or share < 0.0003:
            continue
        hits = [n for n in names[a] if n in where]
        # local copies in many files would all be moved
        if not hits or any(len(where[n]) > 1 and re.search(r'\.(isra|part|constprop)', n) for n in hits):
            continue
        s = max(max(where[n]) for n in hits)
        if size + s > kb * 1024:
            continue
        size += s + 4
        chosen.append((share, s, hits, info[a][1]))
    print('# Functions in ITCM, made by ds-port/tools/itcm.py pick. Name, then size and\n'
          '# share of the CPU time that waiting for their code cost in main RAM.')
    for share, s, hits, k in sorted(chosen, key=lambda x: -x[0]):
        for n in hits:
            print(f'{n}  # {s} {100 * share:.2f}% {k[:90]}')
    print(f'{len(chosen)} functions, {size} bytes, {100 * sum(c[0] for c in chosen):.1f}% of the time', file=sys.stderr)


if __name__ == '__main__':
    if len(sys.argv) > 3 and sys.argv[1] == 'apply':
        apply(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) > 4 and sys.argv[1] == 'pick':
        pick(float(sys.argv[2]), sys.argv[3], sys.argv[4:])
    else:
        sys.exit(__doc__)
