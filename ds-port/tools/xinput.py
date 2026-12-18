#!/usr/bin/env python3
"""Drive melonDS under Xvfb through XTEST (no xdotool needed).

usage: xinput.py <script>    script: ';'-separated steps
  key:NAME[:HOLD_S]   press and release an X keysym (default hold 0.1 s)
  sleep:S
  move:X,Y            pointer to root coordinates
  down / up           left mouse button
  drag:X,Y            move while held (in 8 steps)
"""
import ctypes
import sys
import time

x11 = ctypes.CDLL('libX11.so.6')
xtst = ctypes.CDLL('libXtst.so.6')
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
x11.XKeysymToKeycode.restype = ctypes.c_ubyte
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
x11.XFlush.argtypes = [ctypes.c_void_p]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]

d = x11.XOpenDisplay(None)
if not d:
    sys.exit('cannot open display')

pos = [0, 0]


def move(x, y):
    pos[:] = [x, y]
    xtst.XTestFakeMotionEvent(d, -1, x, y, 0)
    x11.XFlush(d)


for step in sys.argv[1].split(';'):
    op, _, arg = step.strip().partition(':')
    if op == 'key':
        name, _, hold = arg.partition(':')
        code = x11.XKeysymToKeycode(d, x11.XStringToKeysym(name.encode()))
        xtst.XTestFakeKeyEvent(d, code, 1, 0)
        x11.XFlush(d)
        time.sleep(float(hold or 0.1))
        xtst.XTestFakeKeyEvent(d, code, 0, 0)
        x11.XFlush(d)
        time.sleep(0.15)
    elif op == 'sleep':
        time.sleep(float(arg))
    elif op == 'move':
        move(*map(int, arg.split(',')))
    elif op in ('down', 'up'):
        xtst.XTestFakeButtonEvent(d, 1, op == 'down', 0)
        x11.XFlush(d)
        time.sleep(0.1)
    elif op == 'drag':
        tx, ty = map(int, arg.split(','))
        sx, sy = pos
        for i in range(1, 9):
            move(sx + (tx - sx) * i // 8, sy + (ty - sy) * i // 8)
            time.sleep(0.03)
    else:
        sys.exit('bad step ' + step)
