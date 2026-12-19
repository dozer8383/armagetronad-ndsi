#!/usr/bin/env python3
"""Print the titles of top-level X windows (melonDS shows its FPS there)."""
import ctypes

x11 = ctypes.CDLL('libX11.so.6')
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
x11.XDefaultRootWindow.restype = ctypes.c_ulong
x11.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
x11.XQueryTree.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
                           ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.POINTER(ctypes.c_ulong)),
                           ctypes.POINTER(ctypes.c_uint)]
x11.XFetchName.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_char_p)]

d = x11.XOpenDisplay(None)


def walk(w, depth=0):
    name = ctypes.c_char_p()
    if x11.XFetchName(d, w, ctypes.byref(name)) and name.value:
        print(name.value.decode('utf-8', 'replace'))
    root, parent = ctypes.c_ulong(), ctypes.c_ulong()
    children = ctypes.POINTER(ctypes.c_ulong)()
    n = ctypes.c_uint()
    if depth < 3 and x11.XQueryTree(d, w, ctypes.byref(root), ctypes.byref(parent),
                                    ctypes.byref(children), ctypes.byref(n)):
        for i in range(n.value):
            walk(children[i], depth + 1)


walk(x11.XDefaultRootWindow(d))
