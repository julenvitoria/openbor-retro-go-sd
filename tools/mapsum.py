#!/usr/bin/env python3
"""Sum a GNU ld map's kept input sections by origin and kind.

Usage: mapsum.py file.map
Prints code (text+rodata), data and bss in bytes for: engine objects,
each static library (libpng, libz, libtremor, libc, libm, libgcc).
"""
import re
import sys
from collections import defaultdict

LINE = re.compile(r"^ (\S+)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$")


def kind(sec):
    if sec.startswith((".text", ".rodata", ".glue")):
        return "code"
    if sec.startswith(".data"):
        return "data"
    if sec.startswith((".bss", "COMMON")):
        return "bss"
    return None


def origin(path):
    m = re.search(r"lib([A-Za-z_]+)\.a\(", path)
    if m:
        return "lib" + m.group(1)
    if "crt" in path or path.endswith("platform_stubs.o"):
        return "platform stubs"
    return "engine"


def main():
    totals = defaultdict(lambda: defaultdict(int))
    in_memmap = False
    pending = None
    with open(sys.argv[1], errors="replace") as f:
        for raw in f:
            line = raw.rstrip("\n")
            if line.startswith("Linker script and memory map"):
                in_memmap = True
                continue
            if not in_memmap or line.startswith("OUTPUT("):
                continue
            # A long section name sits alone on its line; its numbers follow.
            m = re.match(r"^ (\S+)$", line)
            if m:
                pending = m.group(1)
                continue
            m = LINE.match(line)
            if not m:
                pending = None
                continue
            sec = m.group(1) or pending
            pending = None
            if not sec:
                continue
            k = kind(sec)
            size = int(m.group(3), 16)
            if k and size and int(m.group(2), 16):
                totals[origin(m.group(4))][k] += size
    order = sorted(totals, key=lambda o: -totals[o]["code"])
    print(f"  {'origin':16} {'code':>9} {'data':>8} {'bss':>9}")
    t = defaultdict(int)
    for o in order:
        v = totals[o]
        print(f"  {o:16} {v['code']:9d} {v['data']:8d} {v['bss']:9d}")
        for k in ("code", "data", "bss"):
            t[k] += v[k]
    print(f"  {'total':16} {t['code']:9d} {t['data']:8d} {t['bss']:9d}")


if __name__ == "__main__":
    main()
