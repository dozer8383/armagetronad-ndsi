#!/usr/bin/env python3
"""Puts code into the DSi's NWRAM (0x03700000, see ds-port/src/nds_nwram.cpp).

A cache miss costs 11 bus cycles there instead of 23 in main RAM. It is the next
best place after ITCM: chosen the same way, but 256 KB instead of 32.

  nwram.py pick KB ELF MAP PROFILE... > ds-port/game/nwram.txt
      chooses the code sections that lose the most time to code misses per byte,
      libraries included. PROFILE: see cacheprof.py; ELF and MAP: from the build
      the profiles are from. What itcm.txt lists is already gone from there.
  nwram.py script LIST OUT
      used by the Makefile: writes OUT.ld, the linker script that places them, and
      OUT.specs, which makes gcc use it.
  nwram.py check LIST MAP
      used by the Makefile: warns about sections that no longer exist.
"""
import bisect
import collections
import os
import re
import sys

# runs before the code has been copied
KEEP_OUT = re.compile(r'crt0|nds_nwram')
START, SIZE = 0x03700000, 512 # address, KB
DSI = 4096 # bytes for libnds' own DSi code (760 now)


def input_sections(path):
    """[(address, size, section, object)] of the code, from the link map"""
    out, name, on = [], None, False
    for line in open(path, errors='replace'):
        on = on or line.startswith('Linker script and memory map')
        if not on:
            continue
        m = re.match(r' (\.\S+)$', line)
        if m:
            name = m[1]
            continue
        m = re.match(r' (\.\S+)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S.*)$', line)
        if m:
            n, size = m[1] or name, int(m[3], 16)
            if n and size and n.startswith(('.text', '.itcm.text')):
                out.append((int(m[2], 16) & 0xffffffff, size, n, m[4]))
        name = None
    return sorted(out)


def wanted(path):
    return [line.split()[0] for line in open(path) if line.strip() and line[0] != '#']


def pick(kb, elf, path, profiles):
    import cacheprof
    syms, sec = cacheprof.symbols(elf), input_sections(path)
    starts, loss = [s[0] for s in sec], collections.Counter()
    for p in profiles:
        total, own = 0, collections.Counter()
        for n in range(cacheprof.files(p)):
            rec, _ = cacheprof.load(f'{p}.{n}')
            if not any(k.startswith('gCycle::Render(') for k in cacheprof.by_function(rec, syms)):
                continue
            for a, r in rec.items():
                total += r[1]
                i = bisect.bisect_right(starts, a) - 1
                if i >= 0 and a < sec[i][0] + sec[i][1]:
                    own[i] += r[2]
        for i, v in own.items():
            loss[i] += v / total / len(profiles)
    many = collections.Counter(s[2] for s in sec)
    size, chosen = 0, []
    for i in sorted(loss, key=lambda i: -loss[i] / sec[i][1]):
        a, s, name, obj = sec[i]
        # (unnamed sections and local functions that exist in several files can't be told apart by name)
        if name == '.text' or name.startswith('.itcm') or many[name] > 1 or KEEP_OUT.search(obj) or size + s + 4 > kb * 1024:
            continue
        size += s + 4
        chosen.append((loss[i], s, name))
    print('# Code sections in NWRAM, made by ds-port/tools/nwram.py pick. Name, then size and\n'
          '# share of the CPU time that waiting for their code cost in main RAM.')
    for v, s, name in sorted(chosen, key=lambda x: (-x[0], x[2])):
        print(f'{name}  # {s} {100 * v:.3f}%')
    print(f'{len(chosen)} sections, {size} bytes, {100 * sum(c[0] for c in chosen):.1f}% of the time', file=sys.stderr)


def script(path, out):
    """BlocksDS' linker script with our section, and the specs file that uses it.
    (INSERT in a script of our own doesn't work with this linker.)"""
    crts = os.environ.get('BLOCKSDS', '/opt/blocksds/core') + '/sys/crts/'

    def edit(text, *changes):
        for old, new in changes:
            assert text.count(old) == 1, f'nwram.py: {crts} has changed, look at script(): {old.strip()}'
            text = text.replace(old, new)
        return text

    names = '\n'.join(f'        *({name})' for name in wanted(path))
    # Before .text, to get its sections first. In the file it is behind the DSi part of
    # the binary, which the loader puts at 0x02400000, where the heap will be; copied
    # before anything uses that. The address in the file also orders the exception
    # tables, and this is the highest in both.
    text, twl = '    .text :   /* ALIGN (4): */\n', '    twl     PT_LOAD FLAGS(0x100007); /* (DSi flag for ndstool | 7) */\n'
    end = '        *.twl*(.gnu.linkonce.d*)\n        . = ALIGN(4);\n'
    ld = edit(open(crts + 'ds_arm9.ld').read(),
              (twl, twl + '    nwram   PT_LOAD FLAGS(0x100007);\n'),
              (end, end + f'        . = {DSI}; /* (fixed size: the address after it has to be known earlier) */\n'),
              (text, f"""    .nwram {START:#x} : AT({0x02400000 + DSI:#x})
    {{
        __nwram_lma = LOADADDR(.nwram);
        __nwram_start = ABSOLUTE(.);
{names}
        . = ALIGN(32);
        __nwram_end = ABSOLUTE(.);
    }} >nwram :nwram = 0xff

""" + text))
    open(out + '.ld', 'w').write(f'/* made by ds-port/tools/nwram.py from {path} and {crts}ds_arm9.ld */\n'
                                 f'MEMORY {{ nwram : ORIGIN = {START:#x}, LENGTH = {SIZE}K }}\n' + ld)
    specs = '%:getenv(BLOCKSDS /sys/crts/ds_arm9.ld)'
    open(out + '.specs', 'w').write(edit(open(crts + 'ds_arm9.specs').read(), (specs, os.path.abspath(out + '.ld'))))


def check(path, link_map):
    there = {s[2] for s in input_sections(link_map) if START <= s[0] < START + SIZE * 1024}
    missing = [n for n in wanted(path) if n not in there]
    if missing:
        print(f'nwram.py: warning: {len(missing)} of {len(there) + len(missing)} sections in {path} no longer exist, e.g. {missing[0]}', file=sys.stderr)


if __name__ == '__main__':
    a = sys.argv
    if len(a) > 5 and a[1] == 'pick':
        pick(float(a[2]), a[3], a[4], a[5:])
    elif len(a) == 4 and a[1] == 'script':
        script(a[2], a[3])
    elif len(a) == 4 and a[1] == 'check':
        check(a[2], a[3])
    else:
        sys.exit(__doc__)
