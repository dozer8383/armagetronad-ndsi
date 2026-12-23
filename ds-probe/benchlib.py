"""Helpers for DS performance work: exact edits, DS builds, probe builds and
parallel melonDS benchmarks. Import into an execute_code kernel:

    import sys; sys.path.insert(0, '/home/jackm/Projects/armagetronad/ds-probe')
    from benchlib import *

R repo, G ROM directory, S scratch (pruned after 24 h), DD melonDS data.
"""
import os
import subprocess

R = '/home/jackm/Projects/armagetronad/'
G = R + 'ds-port/game'
S = '/home/jackm/.hermes/cache/scratch/'
DD = '/home/jackm/.local/share/melonDS-dsi'
ENV = 'BLOCKSDS=/opt/blocksds/core WONDERFUL_TOOLCHAIN=/opt/wonderful '
MC = '/home/jackm/tools/melonDS-cache/'  # melonDS with melonds-cache.patch
SZ = '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-'


def sh(cmd, timeout=60, cwd=R, n=9000):
    r = subprocess.run(cmd, shell=True, cwd=cwd, capture_output=True, text=True, timeout=timeout, errors='replace')
    return (r.stdout + r.stderr)[:n]


def edit(path, reps):
    """exact-once replacements, all or nothing; path relative to the repo"""
    s = open(R + path).read()
    for a, b in reps:
        assert s.count(a) == 1, (path, s.count(a), a[:100])
        s = s.replace(a, b)
    open(R + path, 'w').write(s)


def dsbuild(out):
    """DEBUG build of the ROM, copied to the scratch directory"""
    r = subprocess.run(ENV + 'make DEBUG=1 -j16 > build.log 2>&1', shell=True, cwd=G)
    assert r.returncode == 0, sh('grep -iE "error|undefined" build.log | head -12', 60, G)
    sh(f'cp armagetronad-dsi.nds {S}{out}', 60, G)
    return 'built, compiled files: ' + sh('grep -c CXX build.log', 60, G).strip()


PROBE_H = '''#ifndef AA_TRACE
#define AA_TRACE
unsigned long long NDS_GetMicroseconds( void );
struct aa_Acc { const char * n; unsigned us, count, depth; aa_Acc * next; aa_Acc( const char * n_ ); };
struct aa_Scope { aa_Acc & a; unsigned t; aa_Scope( aa_Acc & a_ ): a( a_ ) { if ( !a.depth++ ) t = NDS_GetMicroseconds(); } ~aa_Scope() { if ( !--a.depth ) { a.us += unsigned( NDS_GetMicroseconds() ) - t; } a.count++; } };
#define AA_CAT2( a, b ) a##b
#define AA_CAT( a, b ) AA_CAT2( a, b )
#define AA_S( name ) static aa_Acc AA_CAT( aa_acc_, __LINE__ )( name ); aa_Scope AA_CAT( aa_scope_, __LINE__ )( AA_CAT( aa_acc_, __LINE__ ) )
#endif
#ifndef NDS_PROF_H'''


def with_probes(out, extra):
    """Build a throwaway ROM with AA_S( "name" ) scopes (inclusive time, calls)
    put in by exact replacements {file: [(old, new)]}; restores the sources.
    Files need rNDSProfile.h. One AA_S per line."""
    files = ['src/render/rNDSProfile.h', 'src/render/rNDSSDL.cpp'] + list(extra)
    keep = {f: open(R + f).read() for f in dict.fromkeys(files)}

    def tmp(f, reps):
        s = open(R + f).read()
        for a, b in reps:
            assert s.count(a) == 1, (f, s.count(a), a[:90])
            s = s.replace(a, b)
        open(R + f, 'w').write(s)
    try:
        tmp('src/render/rNDSProfile.h', [('#ifndef NDS_PROF_H', PROBE_H)])
        tmp('src/render/rNDSSDL.cpp', [
            ('static bool sr_ndsProfileLog = false;', '''static aa_Acc * aa_first = 0;
aa_Acc::aa_Acc( const char * n_ ): n( n_ ), us( 0 ), count( 0 ), depth( 0 ), next( aa_first ) { aa_first = this; }
static bool sr_ndsProfileLog = false;'''),
            ('        if ( sr_ndsProfileLog )\n', '''        if ( sr_ndsProfileLog )
        {
            FILE * f = fopen( "sd:/trace.txt", "a" );
            if ( f ) { fprintf( f, "frames %d cycles %u", frames, nds_prof.count[NDS_PROF_SIM_CYCLES] ); for ( aa_Acc * a = aa_first; a; a = a->next ) fprintf( f, " %s %u:%u", a->n, a->us, a->count ); fputc( '\\n', f ); fclose( f ); }
        }
        for ( aa_Acc * a = aa_first; a; a = a->next ) a->us = a->count = 0;
        if ( sr_ndsProfileLog )
''')])
        for f, reps in extra.items():
            tmp(f, reps)
        return dsbuild(out)
    finally:
        for f, s in keep.items():
            open(R + f, 'w').write(s)


def envs(n=4):
    """separate melonDS config + NAND + SD per parallel run"""
    for i in range(n):
        e = f'{S}env{i}'
        os.makedirs(e + '/cfg/melonDS', exist_ok=True)
        sh(f'cp --reflink=auto {DD}/dsi_nand.bin {e}/nand.bin; cp {DD}/sd.img.bak {e}/sd.img.bak; cp {DD}/sd.img.bak {e}/sd.img')
        c = open(DD + '/cfg/melonDS.toml.good').read()
        c = c.replace(DD + '/dsi_nand.bin', e + '/nand.bin').replace(DD + '/sd.img', e + '/sd.img')
        c = c.replace('[Instance0.Gdb]\nEnabled = true', '[Instance0.Gdb]\nEnabled = false')
        # a DS runs at 59.8261 fps; at 60 its clock is 0.3% fast against the server
        c = c.replace('TargetFPS = 60.0', 'TargetFPS = 59.8261')
        open(e + '/cfg/melonDS.toml.good', 'w').write(c)


def par(cmds, timeout=900):
    """run up to 4 onl()/loca() commands at once, each in its own env"""
    ps = []
    for i, c in enumerate(cmds):
        e = f'{S}env{i}'
        env = dict(os.environ, MELON_CFG=e + '/cfg', MELON_SD=e + '/sd.img', PORT=str(4601 + i), OUT=S)
        ps.append(subprocess.Popen(c, shell=True, cwd=G, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace'))
    return [p.communicate(timeout=timeout)[0] for p in ps]


# Settings for onl()'s pre: sparks off like the user; and two servers where
# everybody survives for long and trails pile up, like on the user's deathmatch
# server (reaches the hardware's vertex limit with builds before the split fix)
NS = "CLIENT='SPARKS 0'"
HEAVY = NS + " EXTRA='CYCLE_RUBBER 200;SP_WALLS_LENGTH -1;WALLS_LENGTH -1;SP_WALLS_STAY_UP_DELAY 8;WALLS_STAY_UP_DELAY 8'"
# everybody comes back after dying, rounds of several minutes (needs "onlinebench.sh build-dm")
DM = 'SERVER=dm ' + NS + " EXTRA='SP_GAME_TYPE 0;GAME_TYPE 0;SP_FINISH_TYPE 0;FINISH_TYPE 0;CYCLE_RUBBER 5;SP_WALLS_LENGTH 400;WALLS_LENGTH 400;SP_WALLS_STAY_UP_DELAY 2;WALLS_STAY_UP_DELAY 2'"
HEAVY2 = NS + " EXTRA='CYCLE_RUBBER 1000;SP_WALLS_LENGTH -1;WALLS_LENGTH -1;SP_SIZE_FACTOR -2;SIZE_FACTOR -2'"


# in front of NS/HEAVY: run in the cache simulating melonDS, close to the speed
# of a console; add MELON_PROFILE=... for cacheprof.py
CACHE = f'MELON_PACE=2.2 MELONDS={MC}build/melonDS '


def onl(rom, name, secs=100, pre=''):
    """online benchmark command (onlinebench.sh), pre: e.g. "CLIENT='SPARKS 0'" """
    return f'{pre} timeout {secs + 220} ../tools/onlinebench.sh {S}{rom} {name} {secs}'


def loca(rom, name, secs=100, cfg=''):
    """local game with 10 AIs"""
    return (f'MELON_ROM={S}{rom} timeout {secs + 100} python3 ../tools/melonrun.py '
            f'--cfg "NDS_PROFILE_LOG 1;SP_NUM_AIS 10;SP_AUTO_AIS 0;SP_MIN_PLAYERS 11;{cfg}" boot setup nav-local sleep:{secs} shot:{name}; '
            f'mcopy -o -i $MELON_SD ::/data/armagetronad/profile.txt {S}{name}.txt; mv {name}.png {S}; rm -f {name}-*.png')


def stat(*names):
    return sh(f'python3 {R}ds-port/tools/profstat.py ' + ' '.join(n + '.txt' for n in names) + ' | grep -v heap', 60, S, 14000)


def percall(path):
    """profile.txt -> frames, microseconds, {bucket: [us, calls]} during gameplay"""
    t, f, p = {}, 0, 0
    for line in open(path):
        w = line.split()
        if len(w) % 2 or not w or w[0] != 'frames':
            continue
        d = dict(zip(w[::2], w[1::2]))
        if int(d['cycles'].split(':')[0]) <= 0 or int(d['draw'].split(':')[0]) == 0:
            continue
        f += int(d['frames'])
        p += int(d['period'])
        for k, v in d.items():
            if ':' in v:
                a, b = map(int, v.split(':'))
                x = t.setdefault(k, [0, 0])
                x[0] += a
                x[1] += b
    return f, p, t


def compare(paths):
    """time per call side by side, {title: profile.txt}; works across different games"""
    r = {n: percall(p) for n, p in paths.items()}
    print(f'{"":12}' + ''.join(f'{n:>22}' for n in r))
    print(f'{"ms/frame":12}' + ''.join(f'{p / f / 1000 if f else 0:22.1f}' for f, p, t in r.values()))
    for k in ('move', 'findface', 'passedge', 'sensor', 'cycles', 'walls', 'net', 'camera', 'cyclemodels', 'trails', 'names', 'hud', 'draw'):
        print(f'{k:12}' + ''.join(f'{t[k][0] / max(1, t[k][1]):9.1f}us {t[k][1] / f:6.0f}/fr' if f else ' ' * 22 for f, p, t in r.values()))


def trace(i):
    """probe times of run i (gameplay seconds)"""
    rows = []
    for l in sh(f'mtype -i {S}env{i}/sd.img ::/trace.txt', 60, R, 1000000).splitlines():
        w = l.split()
        if len(w) < 6 or w[0] != 'frames':
            continue
        d = {k: tuple(map(int, (v + ':0').split(':')[:2])) for k, v in zip(w[::2], w[1::2])}
        if d['cycles'][0] > 0:
            rows.append(d)
    return rows


def tshow(rows, frac=1.0):
    rows = sorted(rows, key=lambda d: d['frames'][0])[:max(1, int(len(rows) * frac))]
    f = sum(d['frames'][0] for d in rows)
    keys = list(dict.fromkeys(k for r in rows for k in r if k not in ('frames', 'cycles')))
    print(f'{len(rows)} s, {f / len(rows):.1f} fps')
    for k in keys:
        us, c = (sum(d.get(k, (0, 0))[j] for d in rows) for j in (0, 1))
        print(f'    {k:14} {us / 1000 / f:6.2f} ms/frame  {c / f:6.1f} calls/frame  {us / max(1, c):7.1f} us each')
