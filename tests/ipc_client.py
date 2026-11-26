#!/usr/bin/env python3
"""Example custom client: python3 tests/ipc_client.py ARCHIVE DESTINATION [SOCKET]."""
import os
import socket
import struct
import sys

if len(sys.argv) not in (3, 4):
    raise SystemExit(__doc__)
source, dest = map(os.fsencode, sys.argv[1:3])
socket_path = sys.argv[3] if len(sys.argv) == 4 else '/tmp/wfm-7zip-helper.sock'
u32 = lambda n: struct.pack('>I', n)
def tlv(field, value): return u32(field) + u32(len(value)) + value
# Continue enabled, decoder threads = 2; omit fields for legacy defaults.
extensions = tlv(2, b'\x01') + tlv(3, u32(2))
payload = struct.pack('>IIIIII', 0, 0, 1, 0, len(source), len(dest)) + source + dest + extensions
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); s.connect(socket_path)
s.sendall(struct.pack('>4sHHIQ', b'W7HP', 10, 0, len(payload), 1) + payload)
def readn(n):
    result = b''
    while len(result) < n:
        part = s.recv(n - len(result))
        if not part: raise RuntimeError('connection closed')
        result += part
    return result
while True:
    magic, kind, flags, length, request = struct.unpack('>4sHHIQ', readn(20))
    body = readn(length)
    print('event', kind, 'request', request)
    if kind == 25:
        n, m = struct.unpack('>II', body[:8])
        print(body[8:8+n].decode(), body[8+n:8+n+m].decode())
        raise SystemExit(1)
    if kind == 24: break
