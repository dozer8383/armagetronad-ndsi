#!/usr/bin/env python3
"""Converts the game's sounds for the DS (read by Mix_LoadWAV in nds_sound.cpp).

usage: sndconv.py SOUND_DIR OUT_DIR     (needs ffmpeg)

Mono PCM with a 16 byte header: "NSND", u16 bits per sample, u16 looped, u32 rate,
u32 bytes of data. The files keep the names the game asks for (expl.ogg), whatever
is in them. Effects: 16 bit, 22050 Hz at most. The engine: 8 bit like the original,
11025 Hz, because the DS plays at 65535 Hz at most and a cycle's pitch goes up with
its speed. A looped sound is stored twice in a row, so it can start anywhere.
"""
import os
import struct
import subprocess
import sys

# (grind.ogg and cyclrun.ogg aren't used by the game)
EFFECTS = ['cycle_turn', 'expl', '1voicemale', '2voicemale', '3voicemale', 'announcerGO', 'zone_spawn']


def decode(path, bits, rate):
    fmt = {8: 's8', 16: 's16le'}[bits]
    data = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-ac', '1', '-ar', str(rate), '-f', fmt, '-'],
                          check=True, stdout=subprocess.PIPE).stdout
    return data[:len(data) & ~3]  # the hardware counts in words


def source_rate(path):
    return int(subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=sample_rate', '-of', 'csv=p=0', path],
                              check=True, stdout=subprocess.PIPE, text=True).stdout.split()[0])


def write(path, data, bits, rate, looped):
    with open(path, 'wb') as f:
        f.write(struct.pack('<4sHHII', b'NSND', bits, looped, rate, len(data)) + data)


def main():
    src, out = sys.argv[1:3]
    os.makedirs(out, exist_ok=True)
    for name in EFFECTS:
        path = f'{src}/{name}.ogg'
        rate = min(source_rate(path), 22050)
        write(f'{out}/{name}.ogg', decode(path, 16, rate), 16, rate, 0)
    write(f'{out}/cyclrun.wav', decode(f'{src}/cyclrun.wav', 8, 11025) * 2, 8, 11025, 1)


if __name__ == '__main__':
    main()
