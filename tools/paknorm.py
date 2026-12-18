#!/usr/bin/env python3
"""Normalise an OpenBOR .PAK name table for the rofl0r-based engine.

The engine sanitises every lookup to lower case with '/' and compares it
byte for byte, so old packs (BOR 1.0029, most 3.0 mods) with names like
DATA\\SPRITES\\FONT.GIF are not found. This rewrites each entry name in
place (same length, so no offset changes) and writes a new file.

usage: paknorm.py <in.pak> <out.pak>
"""
import struct, sys

def main(src, dst):
    with open(src, 'rb') as f:
        data = bytearray(f.read())
    if data[:4] != b'PACK':
        raise SystemExit('not a PACK file')
    p = struct.unpack_from('<I', data, len(data) - 4)[0]
    n = 0
    while p + 12 <= len(data) - 4:
        ln = struct.unpack_from('<I', data, p)[0]
        if ln == 0:
            break
        for i in range(p + 12, p + ln):
            c = data[i]
            if c == 0:
                break
            if c == 0x5C:
                data[i] = 0x2F
            elif 0x41 <= c <= 0x5A:
                data[i] = c + 0x20
        p += ln
        n += 1
    with open(dst, 'wb') as f:
        f.write(data)
    print(f'{n} names normalised -> {dst}')

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
