#!/usr/bin/env python3
"""Prepare an OpenBOR game for the console in one go.

usage: prepare.py <game.pak> [--name NAME] [--out DIR] [--slim] [--drop PREFIX]... [--force]

Leaves in DIR (default: card), ready to be copied to the root of the SD card:

    roms/openbor/NAME.pak      the game: names normalised, Ogg music converted
    roms/openbor/NAME.gnw      its image
    covers/openbor/NAME.img    its cover for the launcher (needs Pillow)

NAME is what the launcher's list shows; the pack's own name unless given.
--slim leaves out what nothing in the game names, --drop what you choose
(both as in pakslim.py). A game the console cannot run (16/32-bit colour, a
screen bigger than 320x240) is refused unless --force. The original pack is
not changed.

Runs the other tools, from this folder or from a build of the repository."""
import os, shutil, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MODES = ('320x240', '480x272', '640x480', '720x480', '800x480', '800x600', '960x540')


def tool(name):
    for d in (HERE, os.path.join(HERE, '..', 'build', 'run', 'pc')):
        if os.path.isfile(os.path.join(d, name)):
            return os.path.join(d, name)
    raise SystemExit(f'{name} is not here: unzip the whole tools folder, or build it (make -f port/pc/Makefile mkimage pakmusic)')


def run(what, *cmd):
    """a tool's last line, or its last words if it fails"""
    print(what + '...', flush=True)
    p = subprocess.run([str(c) for c in cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = p.stdout.decode('utf-8', 'replace').strip().splitlines() or ['']
    if p.returncode:
        raise SystemExit('\n'.join(out[-8:]) + f'\n{what}: failed')
    return out[-1]


def entries(pak):
    """name -> (offset, size) of a pack"""
    with open(pak, 'rb') as f:
        if f.read(4) != b'PACK':
            raise SystemExit(f'{pak} is not an OpenBOR pack' + (': .spk packs are encrypted, the engine cannot read them' if pak.lower().endswith('.spk') else ''))
        end = f.seek(-4, 2)
        f.seek(struct.unpack('<I', f.read(4))[0])
        t = f.read(end - f.tell())
    r, p = {}, 0
    while p + 12 <= len(t):
        ln, start, size = struct.unpack_from('<III', t, p)
        if ln == 0:
            break
        r[t[p + 12:p + ln].split(b'\0')[0].decode('latin-1').lower().replace('\\', '/')] = (start, size)
        p += ln
    return r


def unfit(pak, files):
    """why the console cannot run it, by its data/video.txt"""
    if 'data/video.txt' not in files:
        return None                                     # the engine's default: 320x240, 8 bits
    start, size = files['data/video.txt']
    with open(pak, 'rb') as f:
        f.seek(start)
        text = f.read(size).decode('latin-1')
    for line in text.splitlines():
        w = line.split('#')[0].split()
        if w and w[0].lower() == 'colourdepth' and [x.lower() for x in w[1:2]] != ['8bit']:
            return f'{w[1] if len(w) > 1 else "32bit"} colour'
        if len(w) > 1 and w[0].lower() == 'video' and w[1] != '0':
            return 'a ' + (MODES[int(w[1])] if w[1].isdigit() and int(w[1]) < len(MODES) else w[1]) + ' screen'
    return None


def main(argv):
    src, name, out, slim, force, i = None, None, 'card', [], False, 0
    while i < len(argv):
        a = argv[i]
        if a in ('--name', '--out', '--drop'):
            if i + 1 == len(argv):
                raise SystemExit(__doc__)
            if a == '--name': name = argv[i + 1]
            elif a == '--out': out = argv[i + 1]
            else: slim += [a, argv[i + 1]]
            i += 1
        elif a == '--slim': slim.append('--unused')
        elif a == '--force': force = True
        elif a.startswith('-') or src: raise SystemExit(__doc__)
        else: src = a
        i += 1
    if not src:
        raise SystemExit(__doc__)
    name = name or os.path.splitext(os.path.basename(src))[0]
    if len(name) > 60 or name != name.strip(' .') or any(c in '\\/:*?"<>|' or c < ' ' for c in name):
        raise SystemExit(f'"{name}" cannot be a file name on the card: give another with --name')
    files = entries(src)
    why = unfit(src, files)
    if why:
        print(f'{name} uses {why}: the console only has memory for 320x240 in 8-bit colour.')
        if not force:
            raise SystemExit('Not prepared (--force to do it anyway).')
    roms, covers = (os.path.join(out, d, 'openbor') for d in ('roms', 'covers'))
    os.makedirs(roms, exist_ok=True)
    pak, gnw, img = os.path.join(roms, name + '.pak'), os.path.join(roms, name + '.gnw'), os.path.join(covers, name + '.img')
    if os.path.exists(pak) and os.path.samefile(src, pak):
        raise SystemExit(f'{pak} is the original pack: choose another folder with --out')
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        now, new = os.path.join(tmp, 'a.pak'), os.path.join(tmp, 'b.pak')
        run('Normalising the names', sys.executable, tool('paknorm.py'), src, now)
        if slim:
            print('  ' + run('Leaving out what is not needed', sys.executable, tool('pakslim.py'), now, new, *slim).split(' -> ')[0])
            os.replace(new, now)
        if any(n.endswith('.ogg') for n in entries(now)):
            print('  ' + run('Converting the Ogg music (it may take a minute)', tool('openbor_pakmusic'), now, new).rsplit(' -> ', 1)[0])
            os.replace(new, now)
        print('  ' + run('Making the image', tool('openbor_mkimage'), now, os.path.join(tmp, 'a.gnw')))
        shutil.move(now, pak)
        shutil.move(os.path.join(tmp, 'a.gnw'), gnw)
    made = [pak, gnw]
    try:
        import PIL                                      # noqa: F401 (pakcover.py needs it)
        os.makedirs(covers, exist_ok=True)
        run('Making the cover', sys.executable, tool('pakcover.py'), pak, img)
        made.append(img)
    except ImportError:
        print('No cover: it needs Pillow (python3 -m pip install pillow).')
    except SystemExit as e:
        print(f'No cover: {e}')
    print(f'\nReady. Copy what is in "{out}" to the root of the SD card:')
    for f in made:
        print(f'  {os.path.relpath(f, out)}  {os.path.getsize(f) / 1e6:.1f} MB' if not f.endswith('.img') else f'  {os.path.relpath(f, out)}')


if __name__ == '__main__':
    main(sys.argv[1:])
