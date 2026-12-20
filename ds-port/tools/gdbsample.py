#!/usr/bin/env python3
"""Statistical profiler for the game in melonDS (ARM9 GDB stub, port 3333).

Talks the GDB remote protocol to melonDS directly: let the game run for a
moment, break, read the registers and the top of the stack, repeat
(about 4 samples a second). Reports
  - self time: the function the pc is in,
  - callers: the function the lr points into,
  - inclusive time: functions found on the stack (return addresses picked
    out of 128 stack words that point into code; heuristic, stale words
    can add noise).
Samples are appended to gdbsample.txt as they come.

usage: gdbsample.py ELF [SAMPLES] [RUN_S]   (defaults 300, 0.03 s per sample)
       gdbsample.py ELF report             report from gdbsample.txt only
Start the game first (e.g. melonrun.py ... in the background). If the
stub stops answering (game left halted), pkill -9 -x melonDS and restart.
"""
import collections
import socket
import struct
import subprocess
import sys
import time

ADDR2LINE = '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-addr2line'
NM = '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm'
STORE = 'gdbsample.txt'
STACK_WORDS = 128


class Stub:
    def __init__(self, port=3333):
        self.s = socket.create_connection(('localhost', port), timeout=10)
        self.s.sendall(b'+')  # melonDS expects gdb's initial ack
        self.buf = b''

    def send(self, data):
        cs = sum(data.encode()) & 0xff
        self.s.sendall(f'${data}#{cs:02x}'.encode())

    def wait_ack(self):
        """waits for the stub's '+' for the last command"""
        while b'+' not in self.buf:
            self.recv()
        self.buf = self.buf.replace(b'+', b'', 1)

    def recv(self):
        chunk = self.s.recv(4096)
        if not chunk:
            raise ConnectionError('stub closed the connection')
        self.buf += chunk

    def packet(self):
        """next packet payload (acknowledged); skips '+' acks"""
        while True:
            start = self.buf.find(b'$')
            if start >= 0:
                end = self.buf.find(b'#', start)
                if end >= 0 and len(self.buf) >= end + 3:
                    data = self.buf[start + 1:end].decode(errors='replace')
                    self.buf = self.buf[end + 3:]
                    self.s.sendall(b'+')
                    return data
            self.recv()

    def reply(self, command):
        """sends a command and returns its reply (skipping repeated stop replies)"""
        self.send(command)
        data = self.packet()
        while data[:1] in ('S', 'T'):
            data = self.packet()
        return data

    def stop(self):
        self.s.sendall(b'\x03')
        while self.packet()[:1] not in ('T', 'S'):
            pass


def words(hexdata):
    raw = bytes.fromhex(hexdata)
    return [struct.unpack('<I', raw[i:i + 4])[0] for i in range(0, len(raw) - 3, 4)]


def sample(n, run, code_lo, code_hi):
    stub = Stub()
    try:
        stub.send('?')
        if stub.packet()[:1] not in ('T', 'S'):
            stub.stop()
        with open(STORE, 'a') as out:
            for _ in range(n):
                stub.buf = b''
                stub.send('c')
                stub.wait_ack()   # a break sent before the stub resumed is lost
                time.sleep(run)
                stub.stop()
                regs = words(stub.reply('g')[:16 * 8])
                pc, lr, sp = regs[15], regs[14], regs[13]
                stack = words(stub.reply(f'm{sp:x},{STACK_WORDS * 4:x}'))
                # return addresses: code range; Thumb ones are odd
                calls = [w for w in stack if code_lo <= w < code_hi]
                out.write(' '.join(f'0x{v:x}' for v in [pc, lr] + calls) + '\n')
                out.flush()
    finally:
        # always resume and let go, or melonDS stays halted and its stub
        # stops answering
        stub.send('D')


def code_range(elf):
    lo, hi = None, None
    for line in subprocess.run([NM, '-n', elf], capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) == 3 and p[1] in 'Tt':
            a = int(p[0], 16)
            if a >= 0x02000000:
                lo = a if lo is None else min(lo, a)
                hi = a if hi is None else max(hi, a)
    return lo, hi + 0x1000


def names(elf, addrs):
    if not addrs:
        return {}
    out = subprocess.run([ADDR2LINE, '-f', '-C', '-e', elf] + [hex(a & ~1) for a in addrs],
                         capture_output=True, text=True).stdout.splitlines()
    return {a: out[2 * i] for i, a in enumerate(addrs)}


def report(elf):
    with open(STORE) as f:
        samples = [[int(v, 16) for v in line.split()] for line in f if len(line.split()) >= 2]
    lookup = names(elf, sorted({a for s in samples for a in s}))
    n = len(samples)
    hist_self = collections.Counter(lookup[s[0]] for s in samples)
    hist_lr = collections.Counter(lookup[s[1]] for s in samples)
    hist_incl = collections.Counter()
    for s in samples:
        hist_incl.update({lookup[a] for a in s if lookup[a] != '??'})
    for title, hist, rows in (('self (pc)', hist_self, 25), ('callers (lr)', hist_lr, 20),
                              ('inclusive (on the stack)', hist_incl, 45)):
        print(f'== {title}, {n} samples')
        for name, count in hist.most_common(rows):
            print(f'{100 * count / n:5.1f}%  {name[:110]}')


def main():
    elf = sys.argv[1]
    if sys.argv[2:3] != ['report']:
        n = int(sys.argv[2]) if len(sys.argv) > 2 else 300
        run = float(sys.argv[3]) if len(sys.argv) > 3 else 0.03
        sample(n, run, *code_range(elf))
    report(elf)


if __name__ == '__main__':
    main()
