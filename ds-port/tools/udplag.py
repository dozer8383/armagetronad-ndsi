#!/usr/bin/env python3
"""UDP proxy that adds ping: udplag.py LISTEN_PORT SERVER_PORT PING_MS

Half of the ping each way, plus up to a third of that as random jitter
(packets can overtake each other, as on the internet). Local servers only.
"""
import heapq
import random
import select
import socket
import sys
import time

listen, server, ping = map(int, sys.argv[1:4])
delay = ping / 2000
front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
front.bind(('0.0.0.0', listen))
backs = {}  # client address -> socket towards the server
queue = []  # (time, number, socket, data, address)
n = 0
while True:
    now = time.monotonic()
    while queue and queue[0][0] <= now:
        _, _, sock, data, addr = heapq.heappop(queue)
        try:
            sock.sendto(data, addr)
        except OSError:
            pass
    wait = max(0, queue[0][0] - now) if queue else 1
    for sock in select.select([front, *backs.values()], [], [], wait)[0]:
        try:
            data, addr = sock.recvfrom(65536)
        except OSError:
            continue
        due = time.monotonic() + delay * (1 + random.random() / 3)
        n += 1
        if sock is front:
            if addr not in backs:
                backs[addr] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            heapq.heappush(queue, (due, n, backs[addr], data, ('127.0.0.1', server)))
        else:
            client = next(a for a, s in backs.items() if s is sock)
            heapq.heappush(queue, (due, n, front, data, client))
