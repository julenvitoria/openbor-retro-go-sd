#!/usr/bin/env python3
"""List the entries of an OpenBOR/BOR .PAK file (name, offset, size)."""
import struct, sys

def entries(path):
    with open(path, 'rb') as f:
        data = f.read()
    if data[:4] != b'PACK':
        raise SystemExit('not a PACK file')
    p = struct.unpack_from('<I', data, len(data) - 4)[0]
    while p + 12 <= len(data) - 4:
        ln, start, size = struct.unpack_from('<III', data, p)
        if ln == 0:
            break
        name = data[p + 12:p + ln].split(b'\0')[0].decode('latin-1')
        yield name, start, size
        p += ln

if __name__ == '__main__':
    for name, start, size in entries(sys.argv[1]):
        print(f'{size:9d} {start:10d} {name}')
