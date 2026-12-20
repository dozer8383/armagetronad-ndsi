#!/usr/bin/env python3
"""Writes lower-polygon versions of the cycle wheel models for the DS.

The desktop wheels (models/cycle_front.mod, cycle_rear.mod) are 10-segment
tyres: a middle ring (the tyre's widest point), two side rings, two hub caps;
the rear wheel also has a double-sided disc inside the tyre that can't be
seen. That's 60 + 80 of a cycle's 180 triangles. This measures each wheel
(radii, width) and writes the same shape with fewer segments, using the same
vertex layout, face winding and box texture mapping (.mod texture
coordinates come from the vertex positions).

usage: lowpoly_wheels.py SRC_DIR DST_DIR [SEGMENTS]   (default 6 segments)
"""
import math
import os
import sys


def read_vertices(path):
    verts = []
    with open(path) as f:
        for line in f:
            p = line.split()
            if p and p[0] == 'v':
                verts.append((float(p[2]), float(p[3]), float(p[4])))
    return verts


def measure(verts):
    """middle ring radius, side ring radius, half width (y)"""
    mid = [math.hypot(x, z) for x, y, z in verts if abs(y) < 1e-2]
    side = [math.hypot(x, z) for x, y, z in verts if abs(y) > 1e-2]
    width = max(abs(y) for x, y, z in verts)
    return max(mid), max(side), width


def wheel(n, big, small, w):
    """vertices and faces (1-based) in the desktop models' layout"""
    def ring(radius, y):
        # starts at -x and runs towards +z, like the originals
        return [(-radius * math.cos(2 * math.pi * k / n), y, radius * math.sin(2 * math.pi * k / n))
                for k in range(n)]
    verts = ring(big, 0.0) + ring(small, w) + [(0.0, w, 0.0)] + ring(small, -w) + [(0.0, -w, 0.0)]
    r0 = lambda i: 1 + i % n
    rp = lambda i: n + 1 + i % n
    cp = 2 * n + 1
    rm = lambda i: 2 * n + 2 + i % n
    cm = 3 * n + 2
    faces = []
    for i in range(n):
        faces += [(r0(i), rp(i + 1), rp(i)), (r0(i), r0(i + 1), rp(i + 1))]   # tyre, upper half
        faces += [(cp, rp(i), rp(i + 1))]                                      # hub cap
        faces += [(rm(i), rm(i + 1), r0(i)), (rm(i + 1), r0(i + 1), r0(i))]   # tyre, lower half
        faces += [(rm(i + 1), rm(i), cm)]                                      # hub cap
    return verts, faces


def write(path, verts, faces, note):
    with open(path, 'w') as f:
        for i, (x, y, z) in enumerate(verts):
            f.write(f'v {i + 1}\t{x:.6f}\t{y:.6f}\t{z:.6f}\n')
        for a, b, c in faces:
            f.write(f'f \t{a}\t{b}\t{c}\n')
    print(f'{os.path.basename(path)}: {note}, {len(faces)} triangles')


def main():
    src, dst = sys.argv[1], sys.argv[2]
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    for name in ('cycle_front.mod', 'cycle_rear.mod'):
        verts = read_vertices(os.path.join(src, name))
        big, small, w = measure(verts)
        v, f = wheel(n, big, small, w)
        write(os.path.join(dst, name), v, f, f'R {big:.3f} r {small:.3f} w {w:.3f}')


if __name__ == '__main__':
    main()
