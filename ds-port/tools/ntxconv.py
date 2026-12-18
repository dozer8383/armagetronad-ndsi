#!/usr/bin/env python3
"""Convert Armagetron textures to .ntx, a DS-native texture container.

The DS has 512 KB of texture VRAM, no filtering and a handful of formats, so
textures are resized, quantized and packed here instead of decoding PNGs on
the console.

.ntx layout (little endian):
    char[4]  'NTX1'
    u16      width, height       power of two, 8..1024
    u8       format              libnds GL_TEXTURE_TYPE_ENUM
                                 1 A3I5, 2 4-color, 3 16-color, 4 256-color,
                                 6 A5I3, 7 direct RGB15 + 1 bit alpha
    u8       flags               bit 0: palette color 0 is transparent
    u16      palette colors      0 for direct color
    u16      palette[colors]     RGB15
    texels

Format choice:
    partial alpha, gray   -> A5I3   (8 grays, 32 alpha levels; fonts)
    partial alpha, color  -> A3I5   (32 colors, 8 alpha levels)
    binary alpha          -> 16/256 colors with color 0 transparent
    opaque gray           -> 16 colors
    opaque color          -> 256 colors

Needs ImageMagick 7 ('magick') on the PATH.

Usage: ntxconv.py SRC_DIR OUT_DIR
"""

import os
import struct
import subprocess
import sys

MAX_DIM = 128            # default size cap; the DS screen is 256x192
SIZE_OVERRIDES = {       # path relative to SRC_DIR -> (max width, max height)
    'title.jpg': (256, 256),
}
SOURCE_OVERRIDES = {     # the 16 px font is far too big for 256x192: use the 8 px one
    'font.png': 'font_s.png',
}

FMT_A3I5, FMT_PAL4, FMT_PAL16, FMT_PAL256, FMT_A5I3, FMT_RGBA = 1, 2, 3, 4, 6, 7
FMT_NAMES = {1: 'A3I5', 2: 'pal4', 3: 'pal16', 4: 'pal256', 6: 'A5I3', 7: 'RGB15A1'}
BITS = {1: 8, 2: 2, 3: 4, 4: 8, 6: 8, 7: 16}


def magick(*args):
    return subprocess.run(['magick'] + list(args), check=True, capture_output=True).stdout


def pow2(n, lo, hi):
    p = lo
    while p < n and p < hi:
        p *= 2
    return p


def rgb15(r, g, b):
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


def quantize(src, w, h, colors):
    """palette (list of rgb tuples) and per-pixel index list, alpha ignored"""
    raw = magick(src, '-resize', f'{w}x{h}!', '-alpha', 'off', '-dither', 'None',
                 '-colors', str(colors), '-depth', '8', 'rgb:-')
    pix = [tuple(raw[i:i + 3]) for i in range(0, len(raw), 3)]
    palette = sorted(set(pix))
    lookup = {c: i for i, c in enumerate(palette)}
    return palette, [lookup[p] for p in pix]


def pack(values, bits):
    out = bytearray()
    per = 8 // bits if bits < 8 else 1
    if bits >= 8:
        fmt = '<B' if bits == 8 else '<H'
        for v in values:
            out += struct.pack(fmt, v)
        return bytes(out)
    for i in range(0, len(values), per):
        b = 0
        for j, v in enumerate(values[i:i + per]):
            b |= v << (j * bits)   # first pixel in the low bits
        out.append(b)
    return bytes(out)


def convert(src, rel, dst):
    w, h = (int(x) for x in magick('identify', '-format', '%w %h', src).split())
    mw, mh = SIZE_OVERRIDES.get(rel, (MAX_DIM, MAX_DIM))
    tw, th = pow2(w, 8, mw), pow2(h, 8, mh)

    rgba = magick(src, '-resize', f'{tw}x{th}!', '-depth', '8', 'rgba:-')
    px = [tuple(rgba[i:i + 4]) for i in range(0, len(rgba), 4)]
    alphas = {p[3] for p in px}
    gray = all(p[0] == p[1] == p[2] for p in px if p[3])
    partial = any(0 < a < 255 for a in alphas)
    binary = not partial and 0 in alphas

    flags, palette = 0, []
    if partial:
        fmt = FMT_A5I3 if gray else FMT_A3I5
        palette, idx = quantize(src, tw, th, 8 if gray else 32)
        abits = 5 if fmt == FMT_A5I3 else 3
        amax = (1 << abits) - 1
        ishift = 3 if fmt == FMT_A5I3 else 5
        texels = [((p[3] * amax + 127) // 255) << ishift | i for p, i in zip(px, idx)]
    elif binary:
        colors = 15 if gray else 255
        fmt = FMT_PAL16 if gray else FMT_PAL256
        pal, idx = quantize(src, tw, th, colors)
        palette = [(0, 0, 0)] + pal
        flags = 1
        texels = [0 if p[3] < 128 else i + 1 for p, i in zip(px, idx)]
    else:
        fmt = FMT_PAL16 if gray else FMT_PAL256
        palette, texels = quantize(src, tw, th, 16 if gray else 256)
        if len(palette) <= 4:
            fmt = FMT_PAL4

    data = pack(texels, BITS[fmt])
    # pad palettes to the format's natural size: libnds picks the palette
    # alignment unit from the size, and tiny palettes otherwise end up at
    # addresses a 16-byte-unit format can't express
    natural = {FMT_A3I5: 32, FMT_PAL4: 4, FMT_PAL16: 16, FMT_A5I3: 8}.get(fmt)
    if natural:
        palette = palette + [(0, 0, 0)] * (natural - len(palette))
    pal = b''.join(struct.pack('<H', rgb15(*c)) for c in palette)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(b'NTX1' + struct.pack('<HHBBH', tw, th, fmt, flags, len(palette)) + pal + data)
    return (w, h, tw, th, fmt, len(palette), len(data), len(pal))


def main():
    src_dir, out_dir = sys.argv[1], sys.argv[2]
    rows = []
    for root, _, files in os.walk(src_dir):
        for name in sorted(files):
            if not name.lower().endswith(('.png', '.jpg')):
                continue
            rel = os.path.relpath(os.path.join(root, name), src_dir)
            src = os.path.join(src_dir, SOURCE_OVERRIDES.get(rel, rel))
            dst = os.path.join(out_dir, os.path.splitext(rel)[0] + '.ntx')
            rows.append((rel,) + convert(src, rel, dst))

    rows.sort(key=lambda r: -r[7])
    print(f'{"texture":44} {"source":>9} {"DS":>9} {"format":7} {"texels":>7} {"pal":>5}')
    for rel, w, h, tw, th, fmt, ncol, nd, npal in rows:
        print(f'{rel:44} {w:4}x{h:<4} {tw:4}x{th:<4} {FMT_NAMES[fmt]:7} {nd:7} {npal:5}')
    game = [r for r in rows if not r[0].startswith('tutorials/')]
    print(f'\n{len(rows)} textures; all: {sum(r[7] for r in rows) // 1024} KB texels, '
          f'{sum(r[8] for r in rows)} B palettes')
    print(f'without tutorials: {sum(r[7] for r in game) // 1024} KB texels '
          f'(VRAM for textures: 384 KB with banks A, B, D)')


if __name__ == '__main__':
    main()
