"""check_cafe.py ELF -- the words gnw_flash_ro.c would rebase by mistake.

At start the loader rebases every aligned word whose value (bit 0 aside)
falls in the flash sidecar's link range [__ob_flash_start__, +size), in
the whole RAM_EMU image, the ITCM code and openbor.ro. In code, such a word
may be two Thumb halfwords (an LDM is 0xC8xx-0xCFxx): rebasing it breaks
the instruction. This lists the words in range that lie in code (between a
$t mapping symbol and the next $d), which the loader would corrupt.
Exit 1 if there is any."""
import os, subprocess, sys, struct
TOOLS = os.path.join(os.environ.get('GCC_PATH') or os.path.expanduser('~/arm-gnu-toolchain-15.2.rel1-x86_64-arm-none-eabi/bin'), 'arm-none-eabi-')
elf = sys.argv[1]
def run(*a): return subprocess.run([TOOLS + a[0]] + list(a[1:]), capture_output=True, text=True, check=True).stdout
sym = {}
maps = []                     # (addr, kind) for $t/$a/$d
for l in run('nm', '-n', '--special-syms', elf).splitlines():
    t = l.split()
    if len(t) != 3: continue
    a = int(t[0], 16)
    if t[2] in ('$t', '$a', '$d') or t[2].startswith(('$t.', '$d.', '$a.')): maps.append((a, t[2][1]))
    else: sym[t[2]] = a
lo = sym['__ob_flash_start__']; hi = sym['__ob_flash_end__']
# sections that are loaded
secs = []
for l in run('objdump', '-h', '-w', elf).splitlines():
    t = l.split()
    if len(t) >= 7 and t[0].isdigit() and 'LOAD' in l:
        secs.append((t[1], int(t[3], 16), int(t[2], 16), int(t[5], 16)))
data = open(elf, 'rb').read()
maps.sort()
import bisect
keys = [m[0] for m in maps]
def kind(a):
    i = bisect.bisect_right(keys, a) - 1
    return maps[i][1] if i >= 0 else 'd'
bad = 0
for name, vma, size, off in secs:
    for k in range(0, size - 3, 4):
        a = vma + k
        if a & 3: continue
        w = struct.unpack_from('<I', data, off + k)[0]
        if lo <= (w & ~1) < hi and kind(a) == 't' and kind(a + 2) == 't':
            bad += 1
            print('%-14s 0x%08x 0x%08x %s' % (name, a, w, run('addr2line', '-f', '-e', elf, hex(a)).split()[0]))
print('rango 0x%08x-0x%08x: %d palabras de código en el rango' % (lo, hi, bad))
sys.exit(1 if bad else 0)
