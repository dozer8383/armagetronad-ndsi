"""Helpers for the DS port work: exact-match source edits and DS compile checks."""
import re
import subprocess
import sys

ROOT = '/home/jackm/Projects/armagetronad'
SRC = ROOT + '/src/'


def edit(path, reps):
    """replace each (old, new) exactly once in src/<path> (or an absolute path)"""
    p = path if path.startswith('/') else SRC + path
    s = open(p).read()
    for a, b in reps:
        n = s.count(a)
        assert n == 1, (path, a[:80], n)
        s = s.replace(a, b)
    open(p, 'w').write(s)


def probe_flags(mode='shim', variant='client'):
    sys.argv = ['probe', mode, variant]
    src = open(ROOT + '/ds-probe/probe.py').read()
    ns = {}
    exec(src.split('CATS = [')[0], ns)
    return ns['CXX'], ns['flags']


def ds_errors(path, mode='shim'):
    """syntax-only DS compile of src/<path>; returns the error lines"""
    cxx, flags = probe_flags(mode)
    p = subprocess.run([cxx] + flags + ['-fmax-errors=50', SRC + path],
                       capture_output=True, text=True)
    return [re.sub(r'^.*?/src/', '', l) for l in p.stderr.splitlines() if ' error: ' in l]


def ds_check(paths, show=8):
    for f in paths:
        es = ds_errors(f)
        print(('OK  ' if not es else f'{len(es):3d} ') + f)
        for e in es[:show]:
            print('     ' + e[:170])
