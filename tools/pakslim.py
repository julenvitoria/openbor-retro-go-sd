#!/usr/bin/env python3
"""Write a smaller copy of an OpenBOR .PAK for a first console test.

usage: pakslim.py <in.pak> <out.pak> [--drop PREFIX]... [--keep NAME]...

Every entry whose lower-case name starts with a --drop prefix is left out,
unless it is named by a --keep. Writing the whole BOR pack (63 MB, 43 of
them music) to the console's card over the debug probe takes most of a
test slot; a title-and-level-1 test needs a few tracks and scenes.
The flash image must then be made from the slim pack (its directory holds
the pack's offsets)."""
import struct, sys

def main(argv):
    src, dst = argv[0], argv[1]
    drop, keep, i = [], set(), 2
    while i < len(argv):
        if argv[i] == '--drop': drop.append(argv[i + 1].lower())
        elif argv[i] == '--keep': keep.add(argv[i + 1].lower())
        else: raise SystemExit('unknown option ' + argv[i])
        i += 2
    data = open(src, 'rb').read()
    if data[:4] != b'PACK':
        raise SystemExit('not a PACK file')
    out = bytearray(data[:8])                  # magic, version
    table = bytearray()
    p = struct.unpack_from('<I', data, len(data) - 4)[0]
    kept = left = 0
    while p + 12 <= len(data) - 4:
        ln, start, size = struct.unpack_from('<III', data, p)
        if ln == 0:
            break
        raw = data[p + 12:p + ln]
        name = raw.split(b'\0')[0].decode('latin-1').lower().replace('\\', '/')
        if any(name.startswith(d) for d in drop) and name not in keep:
            left += size
        else:
            table += struct.pack('<III', ln, len(out), size) + raw
            out += data[start:start + size]
            kept += 1
        p += ln
    head = len(out)
    out += table + struct.pack("<I", head)   # no end record: the table runs to the last 4 bytes
    open(dst, 'wb').write(out)
    print(f'{kept} files, {len(out)} bytes -> {dst} ({left} bytes left out)')

if __name__ == '__main__':
    main(sys.argv[1:])
