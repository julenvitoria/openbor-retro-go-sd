#!/usr/bin/env python3
"""bor_console.py OUT -- launch the pack on the REAL console, play into level 1, measure.

    CONFIG_SESION=<the card's /CONFIG saved when this session began> \\
        bor_console.py consola/run1 [--pak /roms/openbor/bor.pak] [--play 40] [--load 240]

Over the debug probe, through DosAT's gnwmanager and the shared probe rules
(DosAT build/run/informe-sonda-20261218/LEEME.md; nucleos-comun/sonda.py):
the probe is opened only when no openocd runs, the try comes right after the
open, the remote input word is set to 0 and the probe closed whatever happens.

1. /CONFIG = CONFIG_SESION with ONLY startup_file, volume (--volume) and backlight (--backlight)
   changed (the owner's rule), written and read back; /data/off.sav, if
   there, copied to OUT first and removed (it would resume another game).
2. A clean restart; the core's counters (ob_stage, ob_frames...) are read
   with the CPU running, a few times a second.
3. GAME (Start) every 2 s until the engine's `level` pointer is set (intro,
   title, menu, character select), then right held and A every second.
4. Windows: fps (ob_frames over time), heap in use and peak, refusals, sound
   underruns; a PC sample burst in the level (DWT_PCSR, CPU running) mapped
   to functions; panel captures (each one halts the CPU: not counted).
The card's /CONFIG is NOT put back here: tarjeta.py --escribe /CONFIG=<the
session copy> does that, after the last run."""
import shutil, argparse, collections, json, os, re, struct, subprocess, sys, time
ROOT = os.environ.get('DOSAT') or os.path.expanduser('~/DosAT-retro-go-sd')
sys.path[:0] = [ROOT + '/scripts', ROOT + '/build/run/nucleos-comun']
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ELF = os.environ.get('OB_ELF', REPO + '/port/gnw/build/openbor_core.elf')
TOOLS = os.path.expanduser('~/arm-gnu-toolchain-15.2.rel1-x86_64-arm-none-eabi/bin/arm-none-eabi-')
BITS = {'up': 0, 'down': 1, 'left': 2, 'right': 3, 'a': 4, 'b': 5, 'start': 6, 'select': 7, 'pause': 8, 'game': 9, 'time': 10}
CAFE = None   # the flash sidecar's link address: __ob_flash_start__ (set below)
FW_ELF = os.path.expanduser('~/game-and-watch-retro-go-sd/build/gw_retro_go.elf')

A = argparse.ArgumentParser()
A.add_argument('out')
A.add_argument('--pak', default='/roms/openbor/bor.pak')
A.add_argument('--load', type=float, default=240, help='seconds to wait for the engine to run')
A.add_argument('--volume', type=int, default=4, help='console volume for the run (the rule is 4; 0 checks the muted path)')
A.add_argument('--endgame', type=float, default=0, help='after the play, leave through the pause menu\'s End Game (lives to 0) and watch GAME OVER, the hall of fame and the title for this many seconds')
A.add_argument('--final-entero', action='store_true', help='with --endgame: press nothing after End Game, ten shots with 2.5 s of game in between of GAME OVER and the hall of fame until they leave by themselves')
A.add_argument('--segunda', type=float, default=0, help='after --endgame, start a new game (GAME every 2 s) and play this many seconds of level 1')
A.add_argument('--lr', type=int, default=0, help='in the level, this many halt samples of PC and LR, far apart: who calls memcpy and the other leaves')
A.add_argument('--parada', type=int, default=2, help='seconds without a frame that count as a stall in the level')
A.add_argument('--guarda-flash', action='store_true', help='gwemu: keep the emulated flash (the cached image) for the next run')
A.add_argument('--tramos', type=int, default=0, help='after the play, this many times: end the level (endgame=1 through the probe, as the pause menu does; with endless lives on, the game goes on to the next entry), then walk the next part for --por-tramo s; each part gets its own window, with the load as its longest stall')
A.add_argument('--desde', type=int, default=0, help='with --tramos: the first skip goes to this entry of the level order (current_level is set to one less first)')
A.add_argument('--menu', action='store_true', help="boot to the launcher (no game), find the OpenBOR tab by its header logo and save its screenshot as menu-openbor.png")
A.add_argument('--cargar', action='store_true', help="at the game's Choose Mode menu take Load Game, then Start Game: the run plays from the level the game saved (R['cargar'] = that level)")
A.add_argument('--modo', type=int, default=0, help="at Choose Mode take New Game, then go down this many lines in the game's list of modes; the mode the level belongs to is read back (current_set)")
A.add_argument('--ranura', default='', help="save states through the core's test hook (ob_ss_test), after the play: 'guarda:S' saves in slot S, jumps to the next level and loads S back (the level must come back and the game go on); 'carga:S:N' jumps a level, loads S and expects level index N; 'arranque:S:N' the same through the launch path (the next frame, the firmware's slot name); 'rechaza:S' expects S refused and the game going on")
A.add_argument('--tarjeta', type=int, default=0, help="a GNW_TIMING core: the card worked as before sd_onecmd and as now, in turn: its share of the time at the title and in the level, and this many saves (slot 3, read back against the memory) and loads each way, in ms; and 1 MB into the flash cache, twice: what the erase and the programming take")
A.add_argument('--lanzador', default='', help="TAB:CURSOR: the save slots as a user does them, all through the real menus: from the launcher's list (CURSOR games down from its top, or up if negative) New game, next level, Save & Quit; Resume game from the list; Quit; New game, Reload from the pause menu. The game must have no slot file yet. TAB:CURSOR:solo only resumes the game's one slot, made by another run (--ranura guarda:0 boots straight into the game: another heap and stack)")
A.add_argument('--parada-tramo', type=int, default=15, help='with --tramos: seconds without a frame that end the walk as a stall (gwemu loads slower)')
A.add_argument('--por-tramo', type=float, default=20, help='seconds walked in each part with --tramos')
A.add_argument('--elige', type=int, default=0,
               help='in the select screen, press RIGHT this many times before taking the character on it: '
                    'the longest frame of each change and the playable characters loaded after it')
A.add_argument('--continua', type=int, default=0,
               help='after the play: the player loses the last life (time over), GAME uses a credit, RIGHT this many times at '
                    'Select Hero, A joins: the longest frame of each change, the characters loaded and five seconds of play')
A.add_argument('--carpeta', default='', help="after the play, make this folder on the card (gnwmanager writes files but makes no folders): the core's own odroid_sdcard_mkdir, called by hand")
A.add_argument('--menus', type=float, default=90, help='seconds of GAME presses to reach the level')
A.add_argument('--teclas', default='', help="on the title, before anything else: buttons by name to press one after the other ('up down a b start select game time pause'), '.' a photo, 'k' player 1's buttons as the game has them, '=N' wait N s, '@N' wait for the core's frame N; with --play 0 the run ends there")
A.add_argument('--encima', action='store_true', help="in the level: photos with RETRO-GO's volume and brightness bars over the game (both turned down)")
A.add_argument('--backlight', type=int, choices=range(10), default=8, help='brightness of the screen, 0 to 9')
A.add_argument('--fps', action='store_true', help="RETRO-GO's own FPS counter on for the run (/CONFIG, show_fps)")
A.add_argument('--magia', default='', help="in the level, before the play: these presses one after the other, by name as in --teclas and at once ('start' is the special move; 'e' a wait of 1 s; '.' a photo; 'm' the late frames so far, and the magic bar full again), and the characters loaded by them")
A.add_argument('--botones', action='store_true', help='in the level: hold each button of the console and say which action the game takes it for')
A.add_argument('--play', type=float, default=40, help='seconds played in the level')
A.add_argument('--emu', action='store_true', help='rehearse under gwemu on build/run/gwemu (its fw and card), no gnwmanager')
a = A.parse_args()
OUT = os.path.join(REPO, 'build/run', a.out); os.makedirs(OUT, exist_ok=True)
CFG = os.environ.get('CONFIG_SESION', '')
if not os.path.isfile(CFG): raise SystemExit('CONFIG_SESION: the copy of the card\'s /CONFIG saved when this session began')
own = open(CFG, 'rb').read()
SYM = {}
for l in subprocess.run([TOOLS + 'nm', ELF], capture_output=True, text=True).stdout.splitlines():
    t = l.split()
    if len(t) == 3: SYM[t[2]] = int(t[0], 16)
NAMES = ['ob_stage', 'ob_frames', 'ob_heap_used', 'ob_heap_peak', 'ob_heap_fails', 'ob_heap_fail_size', 'ob_snd_under',
         'ob_io_opens', 'ob_io_bytes', 'level', 'ob_ro_flash']
CAFE = SYM['__ob_flash_start__']
CACHE = 20 if 'gnw_name_in_script' in SYM else 16     # sizeof(s_modelcache)
ATACA = 'b' if 'gnw_buttons' in SYM else 'a'   # attack 1: A up to v0.1.5
for n in NAMES + ['current_level', 'endgame', 'livescheat', 'healthcheat', 'vscreen', 'background']: assert n in SYM, n
LOG = open(OUT + '/run.log', 'a')


def say(*x):
    s = time.strftime('%H:%M:%S ') + ' '.join(map(str, x))
    print(s, flush=True); LOG.write(s + '\n'); LOG.flush()


def counters(b, tries=6):
    """The counters, CPU running. On the console a read now and then loses the target for a moment
    ("OpenOCD lost contact"): try again rather than end the run."""
    for k in range(tries):
        try:
            r = {n: b.read_uint32(SYM[n]) for n in NAMES}; r['t'] = time.monotonic()
            if 'ob_cyc' in SYM: r['cyc'] = [b.read_uint32(SYM['ob_cyc'] + 4 * i) for i in range(16)]; b.write_uint32(SYM['ob_cyc'] + 48, 0)
            if 'ob_late' in SYM: r['late'] = [b.read_uint32(SYM['ob_late'] + 4 * i) for i in range(13)]
            if 'ob_hitch' in SYM:
                r['hitch'] = b.read_uint32(SYM['ob_hitch'])
                for k in range(max(max(HITCHES, default=-1) + 1, r['hitch'] - 64), r['hitch']): HITCHES[k] = b.read_uint32(SYM['ob_hitch'] + 4 + 4 * (k & 63))
            if 'ob_vblanks' in SYM: r['vbl'] = b.read_uint32(SYM['ob_vblanks'])
            if 'ob_lz' in SYM:     # a measuring core: each character read, the boss's song and the changes of palette
                n = b.read_uint32(SYM['ob_lz_n'])
                for k in range(max(len(LEIDOS), n - 64), n):
                    v = struct.unpack('<6i', bytes(b.read_memory(SYM['ob_lz'] + 24 * (k & 63), 24))); LEIDOS.append(v)
                    w = {-1: 'MUSICA', -2: 'COLORES'}.get(v[0]) or bytes(b.read_memory(b.read_uint32(b.read_uint32(SYM['model_cache']) + CACHE * v[0]), 24)).split(b'\0')[0].decode('latin1')
                    say('leido %-14s entrada %2d: %4d ms, sitio %d -> %d, cuadro %d' % ((w,) + v[1:]))
            if 'ob_fade_log' in SYM:     # a measuring core: what the sound took in each fade
                n = b.read_uint32(SYM['ob_fade_n'])
                for k in range(max(len(FUNDIDOS), n - 16), n):
                    v = [b.read_uint32(SYM['ob_fade_log'] + 16 * (k & 15) + 4 * i) for i in range(4)]; FUNDIDOS.append(v)
                    say('fundido %d: %d ms, muestras %d de %d, espera mayor %d ms, miradas %d' % (k + 1, v[0], v[1], v[0] * 44100 // 1000, v[2], v[3]))
            if 'ob_heap_sites' in SYM and r['ob_stage'] == 5:     # a core that counts the memory of each caller (OB_HEAP_SITES)
                with open(OUT + '/sitios.bin', 'ab') as g: g.write(struct.pack('<4I', r['ob_heap_used'], r['level'], r['ob_frames'], r['ob_heap_fails']) + bytes(b.read_memory(SYM['ob_heap_sites'], 1536)))
            if 'ob_pc' in SYM:
                v = r['trozos'] = [b.read_uint32(SYM['ob_pc'] + 4 * i) for i in range(10)]
                if 0 < v[9] < 100 and r['ob_stage'] < 6 and v[0] not in BARRAS and len(BARRAS) < 8:     # one picture of the bar for each piece
                    BARRAS.append(v[0]); shot(b, 'copia-%02d' % len(BARRAS))
            return r
        except Exception as e:
            say('lectura perdida (%d): %s' % (k + 1, str(e)[:80])); time.sleep(0.5)
    raise SystemExit('the target does not answer')


BARRAS = []; FUNDIDOS = []; LEIDOS = []
COPIA = 1 if 'ob_pc' not in SYM else 4 if a.emu else 2     # the waits that may have a copy in them, so many times longer: the console writes 1 MB of its flash in 5 s, gwemu in 15
def trozos(v):      # the image's pieces (ob_pc)
    return dict(copiados=v[0], kb=v[1], ms=v[2], estaban=v[3], ms_buscar=v[4], mal_leidos=v[5], sin_sitio=v[6], ultimo='%d en 0x%08x' % (v[7], v[8]))


TABLA = [None]   # where the firmware keeps the palette the panel has (active_clut)
F_TABLA = REPO + '/build/run/consola/active_clut.txt'   # found once, kept: before the game sets its colours there is nothing to find it by


def paleta(b):
    """L8: the 256 colours on the panel, 0x00RRGGBB. The firmware's own table, which has its menu's colours
    while the menu is up: by its symbol in gwemu; on the console, whose firmware has no ELF here, found by
    the colours the core sent. Without it, the core's copy (the menu then shows in the game's colours)."""
    mia = bytes(b.read_memory(SYM['clut'], 1024)) if 'clut' in SYM else None
    if TABLA[0] is None and a.emu and os.path.exists(G + '/fw/gw_retro_go.elf'):
        for l in subprocess.run([TOOLS + 'nm', G + '/fw/gw_retro_go.elf'], capture_output=True, text=True).stdout.splitlines():
            if l.split()[-1] == 'active_clut': TABLA[0] = int(l.split()[0], 16)
    if TABLA[0] is None and mia:
        ram = bytes(b.read_memory(0x30000000, 0xC000)); k = ram.find(struct.pack('<6I', 0, 0x00FA00, 0xDE2800, 0x00FF00, 0xFF0000, 0xFFA500))   # the core's own start
        if k < 0 and len(set(mia[:256])) > 8: k = ram.find(mia[:256])
        if k >= 0: TABLA[0] = 0x30000000 + k; say('paleta del firmware en', hex(TABLA[0])); open(F_TABLA, 'w').write(hex(TABLA[0]))
    if TABLA[0] is None and os.path.exists(F_TABLA): return bytes(b.read_memory(int(open(F_TABLA).read(), 16), 1024))
    return bytes(b.read_memory(TABLA[0], 1024)) if TABLA[0] else mia


def shot(b, name):
    from PIL import Image
    b.halt()
    try:
        fb = b.read_uint32(0x500010AC); pf = b.read_uint32(0x50001094) & 7
        pix = bytes(b.read_memory(fb, 76800 * (1 if pf == 5 else 2)))
        pal = paleta(b) if pf == 5 else None
    finally: b.resume()
    if pf == 5:
        im = Image.frombytes('P', (320, 240), pix)
        if pal: im.putpalette(bytes(c for k in range(256) for c in (pal[4 * k + 2], pal[4 * k + 1], pal[4 * k])))
        im = im.convert('RGB')
    else:
        im = Image.new('RGB', (320, 240))
        im.putdata([((v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3) for v in struct.unpack('<76800H', pix)])
    im.save(f'{OUT}/{name}.png'); say('captura', name)


# OB_PAK=the pack on this PC: the song playing, named by the size of the file the music handle has open
CANCIONES = {}
if os.environ.get('OB_PAK'):
    with open(os.environ['OB_PAK'], 'rb') as f:
        f.seek(-4, 2); o = struct.unpack('<I', f.read(4))[0]; end = f.seek(0, 2) - 4; f.seek(o)
        while f.tell() < end:
            sz, st, n = struct.unpack('<III', f.read(12)); nm = f.read(sz - 12).split(b'\0')[0].decode('latin1')
            if nm.lower().endswith(('.bor', '.ogg')): CANCIONES[n] = nm


def pista(b):
    # the pack's entry that plays as music: its handle and size, where its reader is, and when
    h = int.from_bytes(bytes(b.read_memory(SYM['adpcm_handle'], 4)), 'little', signed=True)
    if 0 <= h < 8: return h, b.read_uint32(SYM['packfilesize'] + 4 * h), b.read_uint32(SYM['packfilepointer'] + 4 * h), time.monotonic()


def musica(b, donde, antes=None):
    # `antes`: where it was at least 2.5 s ago (the buffers are read one at a time, 0.2 s of sound each)
    if not CANCIONES: return
    try:
        m = None; ya = pista(b)
        if not antes or not ya or ya[:2] != antes[:2] or ya[3] - antes[3] < 2.4: antes = ya; time.sleep(2.5); ya = pista(b)
        if antes and ya and ya[:2] == antes[:2]:
            _, n, q, t = ya
            m = {'cancion': CANCIONES.get(n, '? %d B' % n), 'suena': b.read_uint32(SYM['musicchannel']), 'segundo': round(q * 2 / 22050), 'kb_s': round((q - antes[2]) / 1024 / (t - antes[3]), 1)}
        say('música en', donde + ':', m or 'ninguna'); R.setdefault('musica', {})[donde] = m
    except Exception as e: say('música en', donde + ': no se puede leer', repr(e))


def rato(b, viejo, s=10):
    # the card's share of s seconds of the game as it is, worked as before sd_onecmd (viejo=1) or as now
    N = [SYM[n] for n in ('ob_frames', 'ob_io_reads', 'ob_io_seeks', 'ob_io_bytes')] + [SYM['ob_cyc'] + 32]
    b.write_uint32(SYM['ob_sd_stdio'], viejo); time.sleep(.5)
    x = [b.read_uint32(n) for n in N]; t = time.monotonic(); time.sleep(s); y = [b.read_uint32(n) for n in N]; t = time.monotonic() - t
    d = [(q - p) & 0xFFFFFFFF for p, q in zip(x, y)]; ms = d[4] / 280000
    return {'img_s': round(d[0] / t, 1), 'lecturas': d[1], 'saltos': d[2], 'kb': round(d[3] / 1024), 'tarjeta_ms_por_s': round(ms / t, 1), 'ms_por_lectura': round(ms / max(d[1], 1), 2)}


def jugables(b):
    # the playable characters in memory (s_modelcache: name, path, model, then loadflag, selectable, gnw_player, gnw_secret)
    p, v = b.read_uint32(SYM['model_cache']), []
    for i in range(b.read_uint32(SYM['models_cached'])):
        n, _, m, fl = (b.read_uint32(p + CACHE * i + 4 * k) for k in range(4))
        if m and (fl >> 16) & 255: v.append(bytes(b.read_memory(n, 24)).split(b'\0')[0].decode('latin1'))
    return v


def cargados(b):
    # the names of the models in memory
    p, v = b.read_uint32(SYM['model_cache']), []
    for i in range(b.read_uint32(SYM['models_cached'])):
        if b.read_uint32(p + CACHE * i + 8): v.append(bytes(b.read_memory(b.read_uint32(p + CACHE * i), 24)).split(b'\0')[0].decode('latin1'))
    return v


def magia(b, teclas):
    # entity.health 288, .mp 292, .modeldata.mp 960: a game may ask for magic the player has not picked up yet
    e = b.read_uint32(SYM['player'] + 48); mp, tope = b.read_uint32(e + 292), b.read_uint32(e + 960); vida = b.read_uint32(e + 288)
    if vida <= 1000 and mp <= tope <= 1000: b.write_uint32(e + 292, tope); say('barra de magia', mp, '->', tope, '| vida', vida)
    else: say('barra de magia: no la reconozco', vida, mp, tope)
    c0, m0, k = cargados(b), counters(b), 0; c2, n, h0 = c0, 1, max(HITCHES, default=-1) + 1
    for x in teclas.split():
        if x == 'e': time.sleep(1); continue
        if x == '.': shot(b, 'magia-%02d' % k); k += 1; continue
        if x == 'm':        # what has happened since the last one: characters loaded, late frames; and the bar full again
            c = cargados(b); counters(b); h = [HITCHES[i] & 0xFFFF for i in sorted(HITCHES) if i >= h0]; h0 = max(HITCHES, default=-1) + 1
            say('magia', '%d:' % n, 'nuevos', [y for y in c if y not in c2], 'tirones', h, 'barra', b.read_uint32(b.read_uint32(SYM['player'] + 48) + 292)); c2 = c; n += 1
            if tope <= 1000: b.write_uint32(b.read_uint32(SYM['player'] + 48) + 292, tope)
            continue
        f = b.read_uint32(SYM['ob_frames']); press(b, 1 << BITS[x]); t = time.monotonic()
        while b.read_uint32(SYM['ob_frames']) < f + 5 and time.monotonic() - t < 20: time.sleep(0.02)
        press(b, 0); f = b.read_uint32(SYM['ob_frames']); t = time.monotonic()
        while b.read_uint32(SYM['ob_frames']) < f + 3 and time.monotonic() - t < 20: time.sleep(0.02)
    c1, m1 = cargados(b), counters(b)
    R['magia'] = {'nuevos': [x for x in c1 if x not in c0], 'rechazos': m1['ob_heap_fails'] - m0['ob_heap_fails']}; say('MAGIA', R['magia'], '| antes:', ' '.join(c0))


def menu_shot(b, t0, tabs=24):
    # the launcher: step through its tabs (RIGHT) and keep the one whose
    # bottom band shows the core's header logo where gui.c draws it (8, 200)
    from PIL import Image
    logo = Image.open(REPO + '/port/gnw/assets/header.png').convert('L')
    ink = [(x, y) for y in range(logo.height) for x in range(logo.width) if logo.getpixel((x, y)) < 128]
    inkset = set(ink)
    rest = [(x, y) for y in range(logo.height) for x in range(logo.width) if (x, y) not in inkset]
    time.sleep(max(0, (25 if a.emu else 12) - (time.monotonic() - t0)))
    best = (-1e9, None)
    for k in range(tabs):
        name = 'menu-%02d' % k
        shot(b, name)
        im = Image.open(f'{OUT}/{name}.png').convert('L')
        lum = lambda pts: sum(im.getpixel((8 + x, 200 + y)) for x, y in pts) / len(pts)
        sc = abs(lum(ink) - lum(rest))
        if sc > best[0]: best = (sc, name)
        press(b, 1 << BITS['right']); time.sleep(0.25); press(b, 0); time.sleep(1.5 if a.emu else 0.8)
    say('pestaña de OpenBOR:', best[1], 'contraste %.0f' % best[0])
    shutil.copy(f'{OUT}/{best[1]}.png', f'{OUT}/menu-openbor.png')
    R['menu'] = best[1]


ACCIONES = ('arriba', 'abajo', 'izquierda', 'derecha', 'ataque 1', 'ataque 2', 'ataque 3', 'ataque 4', 'salto', 'especial', 'Start', 'foto')
BANDERAS = ('ESC', 'Start', 'izquierda', 'derecha', 'arriba', 'abajo', 'ataque 1', 'salto', 'especial', 'foto', 'ataque 2', 'ataque 3', 'ataque 4')   # FLAG_*
CODIGOS = {0: '-', 1: 'arriba', 2: 'abajo', 3: 'izquierda', 4: 'derecha', 5: 'A', 6: 'B', 14: 'GAME', 15: 'TIME', 16: 'START', 17: 'SELECT', 18: 'ninguno'}


def imagenes(b, n, tope=8, mira=None):
    """wait for n frames of the game, however slow it runs (gwemu); mira() is called all along"""
    f0 = b.read_uint32(SYM['ob_frames']); t = time.monotonic()
    while b.read_uint32(SYM['ob_frames']) - f0 < n and time.monotonic() - t < tope:
        if mira: mira()
        time.sleep(0.01)


def toque(b, x, pulsa=6, suelta=14):
    """a tap counted in frames, as port/pc's scripts do"""
    press(b, 1 << BITS[x]); imagenes(b, pulsa); press(b, 0); imagenes(b, suelta)


def teclas(b, pasos):
    n = 0; R['teclas'] = []
    for p in pasos.split():
        if p == '.': n += 1; shot(b, 'tecla-%02d' % n)
        elif p == 'k':
            v = struct.unpack('<12i', bytes(b.read_memory(SYM['savedata'] + 24, 48))); R['teclas'].append(v)
            say('botones:', ', '.join('%s %s' % (x, CODIGOS.get(c, c)) for x, c in zip(ACCIONES, v)))
        elif p[0] == '=': time.sleep(float(p[1:]))
        elif p[0] == '@':
            t = time.monotonic()
            while b.read_uint32(SYM['ob_frames']) < int(p[1:]) and time.monotonic() - t < 120: time.sleep(0.3)
        else: toque(b, p)


def botones(b):
    p0 = b.read_uint32(SYM['playercontrolpointers']); L = R['botones'] = {}
    for x in ('up', 'down', 'left', 'right', 'a', 'b', 'start', 'select', 'time', 'game'):
        v = [0]
        def mira(): v[0] |= b.read_uint32(p0 + 128)
        press(b, 1 << BITS[x]); imagenes(b, 12, mira=mira); press(b, 0); imagenes(b, 45)
        if x == 'game':     # the game's own pause: closed with the same button
            L['pausa'] = b.read_uint32(SYM['borPause']); shot(b, 'pausa-juego'); toque(b, x, suelta=45); L['pausa_despues'] = b.read_uint32(SYM['borPause'])
        L[x] = [BANDERAS[k] for k in range(13) if v[0] >> k & 1]; say('botón', x, '->', ', '.join(L[x]) or 'nada')
    say('pausa del juego con GAME:', L['pausa'], '| al volver a pulsar:', L['pausa_despues'])


def encima(b):
    shot(b, 'encima-antes')
    for n, x in (('volumen', 'left'), ('brillo', 'down')):
        press(b, 1 << BITS['pause']); imagenes(b, 4); press(b, 1 << BITS['pause'] | 1 << BITS[x]); imagenes(b, 8)
        shot(b, 'encima-' + n); press(b, 0); imagenes(b, 100)
    shot(b, 'encima-despues')


def lanzador(b, t0, solo=''):
    # every boot of the core is a new launch: the firmware's heap and stack are where the launcher left them
    slow = 1.6 if a.emu else 1.0
    n = [0]
    def tap(btn, wait=1.2):
        press(b, 1 << BITS[btn]); time.sleep(0.25); press(b, 0); time.sleep(wait * slow)
    def foto(name):
        n[0] += 1; shot(b, 'lz%02d-%s' % (n[0], name))
    L = R['lanzador'] = {}
    DIALOGO = []
    def igual(f, g):
        from PIL import Image, ImageChops
        return sum(v > 24 for v in ImageChops.difference(Image.open(f'{OUT}/{f}.png'), Image.open(f'{OUT}/{g}.png')).convert('L').crop((60, 40, 260, 180)).getdata()) < 300
    def en_openbor():   # the bar at the bottom is OpenBOR's: OB_PESTANA names a picture of its list (the tabs' numbers change with the cores and games on the card: 28-12-2026, a Mega-CD game was opened)
        from PIL import Image, ImageChops
        shot(b, 'lz-pestana'); pie = lambda f: Image.open(f).convert('L').crop((0, 196, 230, 238))
        return sum(v > 40 for v in ImageChops.difference(pie(OUT + '/lz-pestana.png'), pie(os.environ['OB_PESTANA'])).getdata()) < 300
    def pestana():
        if a.emu and 'OB_PESTANA' not in os.environ: return
        for d in [None] + ['right'] * 3 + ['left'] * 8:
            if d: tap(d, 1.5)
            if en_openbor(): return
        raise SystemExit('no encuentro la pestaña de OpenBOR: no pulso nada')
    def abre():     # the game's dialog in the list: a tap may get lost while the launcher draws
        from PIL import Image, ImageChops
        for k in range(4):
            if not a.emu and not en_openbor(): raise SystemExit('esta no es la pestaña de OpenBOR: no pulso nada')
            foto('lista'); x = Image.open(f'{OUT}/lz{n[0]:02d}-lista.png'); tap('a'); foto('dialogo')
            y = Image.open(f'{OUT}/lz{n[0]:02d}-dialogo.png')
            d = ImageChops.difference(x, y).convert('L').crop((60, 40, 260, 180))
            if sum(v > 24 for v in d.getdata()) > 2500: DIALOGO.append('lz%02d-dialogo' % n[0]); return
        raise SystemExit('el diálogo del juego no se abre')
    def bandas():   # the top of each marked line on the screen: 14 rows of the menus' colour, some of them cut by its text
        from PIL import Image
        shot(b, 'lz-linea'); im = Image.open(OUT + '/lz-linea.png').convert('RGB'); px = im.load()
        n = [sum(1 for x in range(320) if px[x, y][0] > 180 and 90 < px[x, y][1] < 180 and px[x, y][2] < 90) for y in range(240)]
        return [y for y in range(30, 225) if n[y] > 90 and n[y + 13] > 90 and n[y - 1] <= 90 and n[y + 14] <= 90 and min(n[y:y + 14]) > 20]
    def ranura():   # the slot marked, if RETRO-GO's list of slots is on the screen
        q = bandas(); return next((i for i in range(4) if any(abs(103 + 14 * i - y) < 3 for y in q)), None)
    def elige(n):   # that slot of the list, if there is one: a single slot is opened without asking
        for k in range(12):
            m = ranura()
            if m is None: return
            if m == n: tap('a', 0); return
            tap('down' if m < n else 'up', .7)
    def nuevo():    # New game: the line chosen in the game's dialog when it has no slots, and the one below with them
        for k in range(8):
            q = bandas()
            if any(abs(110 - y) < 3 for y in q): break
            tap('down', .7) if any(abs(96 - y) < 3 for y in q) else time.sleep(.5)
        tap('a')
    def vuelta():   # out of the game: the list is back when the bar at the bottom looks as it did at first (a save may take long)
        from PIL import Image, ImageChops
        time.sleep(25 if a.emu else 14); pie = lambda f: Image.open(f'{OUT}/{f}.png').convert('L').crop((0, 196, 320, 238))
        for k in range(30):
            shot(b, 'espera')
            if sum(v > 40 for v in ImageChops.difference(pie('espera'), pie('lz01-lista')).getdata()) < 300: return
            time.sleep(3)
        raise SystemExit('no vuelve a la lista de juegos')
    def rd(name): return b.read_uint32(SYM[name])
    def rd_at(at): return b.read_uint32(at)
    def motor(espera=None):
        # the launcher's RAM is not the core's: wait for its counters to be plausible and moving
        t = ta = time.monotonic(); cache = van = 0
        while time.monotonic() - t < a.load:
            time.sleep(0.5)
            if time.monotonic() - ta > (2 if van else 6) and cache < 9:
                foto('cargando'); cache += 1; ta = time.monotonic()
                if not van and igual(DIALOGO[-1], 'lz%02d-cargando' % n[0]): say('el diálogo sigue ahí: se perdió el toque'); tap('a', 0)
                elif not van and ranura() is not None: say('la lista de ranuras sigue ahí: se perdió el toque'); elige(0)
                else:
                    van += 1            # some in a row: with the charger in, the battery goes from its stripes to the bolt and back
                    if van == 5: cache = 9
            try:
                if rd('ob_ro_flash') >> 24 not in range(0x90, 0xA0) or rd('ob_stage') != 5: continue
                f = rd('ob_frames'); time.sleep(0.7)
                if 3 < f < rd('ob_frames') < 10 ** 6: break
            except Exception: continue
        else: raise SystemExit('el juego no arranca desde el lanzador')
        say('código frío en', hex(rd('ob_ro_flash'))); juego = bytes(b.read_memory(SYM['packfile'], 64)).split(b'\0')[0].decode('latin1')
        L.setdefault('juegos', []).append(juego); say('juego', juego)
        if juego.lower() != a.pak.lower(): raise SystemExit('no es el juego pedido (%s)' % a.pak)
        say('juego en marcha a los %.1f s | pila libre' % (time.monotonic() - t), pila())
    def pila():
        lo, k = 0x2001A020, 0
        w = b.read_memory(lo, 0x4000)
        while k < len(w) and w[k:k + 4] == (0x5AFE57AC).to_bytes(4, 'little'): k += 4
        return k
    def nivel():
        t = time.monotonic()
        while time.monotonic() - t < a.menus:
            if rd('level'): break
            tap('game', 1.0)
        else: raise SystemExit('no llega al nivel')
        time.sleep(6 * slow)
        for k in range(3):      # the last tap may have opened the game's own pause menu: Continue
            if not rd('borPause'): break
            tap('game', 1.5)
        say('nivel', rd('current_level'))
    def salta(n0):
        for v in ('livescheat', 'healthcheat', 'endgame'): b.write_uint32(SYM[v], 1)
        t = time.monotonic()
        while time.monotonic() - t < 60 and rd('current_level') == n0: time.sleep(0.5)
        time.sleep(8 * slow); say('nivel', n0, '->', rd('current_level'))
    def ss(): return {k: rd('ob_ss_' + k) for k in ('saves', 'loads', 'refused', 'errors')}
    def cargada():   # the load is over when its counter moves and the game draws again (halfway the counters are the saved game's)
        t = time.monotonic()
        while time.monotonic() - t < 45 * COPIA:
            c = ss(); f0 = rd('ob_frames'); time.sleep(1)
            if (c['loads'] or c['refused'] or c['errors']) and ss() == c and rd('ob_frames') - f0 > 5: break
        L.setdefault('carga_s', []).append(round(time.monotonic() - t, 1)); return ss()
    def guardada(n):    # the n-th save is over and the game goes on (a slow gwemu takes half a minute)
        t = time.monotonic()
        while time.monotonic() - t < 90:
            f0 = rd('ob_frames'); time.sleep(1)
            if rd('ob_ss_saves') >= n and rd('ob_frames') - f0 > 3: break
        L.setdefault('guarda_s', []).append(round(time.monotonic() - t, 1))
    def sigue():
        f0 = rd('ob_frames'); time.sleep(6); return rd('ob_frames') - f0
    # the top of each line of RETRO-GO's menu when it is the one marked: Save & Continue, Save & Quit, Reload, Options, Info, Power off, Quit to menu
    FILAS = (71, 85, 106, 120, 134, 155, 176)
    def marcada():   # the line marked now, or None with no menu on the screen
        q = bandas(); return next((i for i in range(7) if any(abs(FILAS[i] - y) < 3 for y in q)), None)      # a game's own picture may have a band of that colour
    def menu():      # a tap may get lost, or come while a level loads: seen open, or tapped again once the game runs
        for k in range(12):
            f0 = rd('ob_frames'); time.sleep(.7); m = marcada(); van = rd('ob_frames') != f0
            if m is not None and not van: return m
            if van: tap('pause', 2)
        foto('sin-menu'); raise SystemExit('el menú de RETRO-GO no se abre')
    def linea(q):    # down or up until line q is the one marked
        for k in range(14):
            m = menu()
            if m == q: return
            tap('down' if m < q else 'up', .7)
        foto('sin-linea'); raise SystemExit('no llego a la línea %d del menú' % q)
    time.sleep(max(0, (25 if a.emu else 12) - (time.monotonic() - t0)))
    # CONFIG's cursor is not always taken: walk to the game. The launcher repeats a key held for 30 turns of its loop: 0.25 s was sometimes two games (24-12-2026)
    pestana(); cursor = int(a.lanzador.split(':')[1])
    for k in range(abs(cursor)): press(b, 1 << BITS['down' if cursor > 0 else 'up']); time.sleep(.45 if a.emu else .13); press(b, 0); time.sleep(1.5 if a.emu else .6)
    if solo == 'solo':                                                   # a slot made by a run that booted straight into the game
        abre(); tap('a', 1.5); elige(0); motor(); L['reanudar'] = cargada(); L['reanudar_nivel'] = rd('current_level'); L['reanudar_img'] = sigue(); foto('reanudado')
        L['ok'] = L['reanudar']['loads'] == 1 and L['reanudar']['refused'] == 0 and L['reanudar_img'] > 60
        say('LANZADOR (ranura de otro arranque)', 'BIEN' if L['ok'] else 'MAL', L); return
    abre(); nuevo()
    if solo == 'fotos':              # two slots, for the launcher to show its list with their pictures behind
        motor(); nivel(); foto('antes'); menu(); foto('pausa'); linea(1); foto('pausa-abajo'); linea(0)
        tap('a', 2); foto('ranuras'); tap('a', 0); guardada(1); time.sleep(2 * slow); L['ss'] = ss(); foto('sigue')
        if 'ob_ss_pic' in SYM:      # GNW_TIMING: the game's memory before and after its picture was made over, the ms, done
            p = [rd_at(SYM['ob_ss_pic'] + 4 * i) for i in range(4)]; L['foto16'] = {'memoria igual': p[0] == p[1], 'ms': p[2], 'hecha': p[3]}
        L['sigue_img'] = sigue(); foto('sigue-luego')
             # Save & Continue, slot 0
        press(b, 1 << BITS['right']); time.sleep(3 * slow); press(b, 0)
        linea(1); tap('a', 2); tap('down', .6); foto('ranuras-2'); L['pila'] = pila(); tap('a', 0)   # Save & Quit, slot 1
        vuelta(); abre(); tap('a', 2.5); foto('continuar-a'); tap('down', 1.5); foto('continuar-b'); tap('up', 1.5); foto('continuar-c')
        tap('a', 0); motor(); L['reanudar'] = cargada(); L['reanudar_img'] = sigue(); foto('reanudado')
        linea(2); foto('recargar'); tap('a', 8); foto('dentro-a'); tap('down', 8); foto('dentro-b'); tap('up', 8); foto('dentro-c')   # the same two inside the game: Reload; no key is read while a picture is drawn
        tap('a', 0); L['recargar'] = cargada(); L['recargar_img'] = sigue(); foto('recargado')
        L['ok'] = L['sigue_img'] > 60 and L['recargar']['refused'] == 0 and L['recargar_img'] > 60 and L.get('foto16', {}).get('memoria igual', True) and L['ss']['saves'] == 1 and L['reanudar']['loads'] == 1 and L['reanudar']['refused'] == 0 and L['reanudar_img'] > 60
        say('FOTOS', 'BIEN' if L['ok'] else 'MAL', L); return
    motor(); nivel(); salta(0); L['guardado_en'] = rd('current_level'); foto('antes')
    menu(); foto('pausa'); linea(1); tap('a', 2); foto('ranuras'); elige(0)      # Save & Quit, slot 0
    vuelta(); abre(); tap('a', 1.5); elige(0)          # Resume game: with more slots than that one, their list
    motor(); L['reanudar'] = cargada(); L['reanudar_nivel'] = rd('current_level'); L['reanudar_img'] = sigue(); foto('reanudado')
    say('desde la lista:', L['reanudar'], 'nivel', L['reanudar_nivel'], 'imágenes', L['reanudar_img'])
    linea(6); foto('salir'); tap('a', 0)         # Quit to menu, the last line
    vuelta(); abre(); nuevo()
    motor(); nivel(); L['nueva_nivel'] = rd('current_level'); foto('nueva')
    linea(2); foto('recargar'); tap('a', 1.5); elige(0)                # Reload
    L['recargar'] = cargada(); L['recargar_nivel'] = rd('current_level'); L['recargar_img'] = sigue(); foto('recargado')
    say('desde la pausa:', L['recargar'], 'nivel', L['recargar_nivel'], 'imágenes', L['recargar_img'], '| pila libre', pila())
    ok = all(L[k]['refused'] == 0 and L[k]['loads'] == 1 and L[k + '_nivel'] == L['guardado_en'] != 0 and L[k + '_img'] > 60 for k in ('reanudar', 'recargar'))
    L['ok'] = ok; say('LANZADOR', 'BIEN' if ok else 'MAL', L)


def carpeta(b, path):
    """calls the core's odroid_sdcard_mkdir(path) with the CPU halted while it draws a sprite, never inside
    FatFs: string and stack below the drawing's own, the return into a `b .` of the core, then all back."""
    import sonda
    def lee(r):          # xPSR has its own number (25) in QEMU's stub
        if r != 'xpsr' or not a.emu: return b.read_register(r)
        return int.from_bytes(bytes.fromhex(b._send_command(b'p19').decode()), 'little')
    def pon(r, v):
        if r != 'xpsr' or not a.emu: b.write_register(r, v)
        else: b._send_command(b'P19=' + v.to_bytes(4, 'little').hex().encode())
    dibuja = sonda.rangos(ELF, 'putsprite_8'); lo, n = sonda.rangos(ELF, 'core_assert_func')[0]
    code = bytes(b.read_memory(lo, max(n, 68))); k = next(i for i in range(0, n, 2) if code[i:i + 2] == b'\xfe\xe7'); fin = lo + k
    fn = sonda.rangos(ELF, 'core_odroid_sdcard_mkdir')[0][0]
    for _ in range(600):
        b.halt(); pc = lee('pc') & ~1
        if any(x <= pc < x + m for x, m in dibuja) and not lee('xpsr') & 0x0600FDFF: break     # thread mode, no IT block
        b.resume(); time.sleep(.004)
    else: raise SystemExit('no se deja parar mientras dibuja')
    antes = {r: lee(r) for r in ('r0', 'r1', 'r2', 'r3', 'r12', 'sp', 'lr', 'pc', 'xpsr')}
    sp = (antes['sp'] - 256) & ~7
    b.write_memory(sp + 8, path.encode() + b'\0')
    for r, v in (('r0', sp + 8), ('sp', sp), ('lr', fin | 1), ('pc', fn)): pon(r, v)
    b.resume(); ok = False
    for _ in range(50):
        time.sleep(.1); b.halt()
        if lee('pc') & ~1 == fin: ok = True; break
        b.resume()
    if not ok: raise SystemExit('la llamada no vuelve')
    res = lee('r0')
    for r, v in antes.items(): pon(r, v)
    b.resume(); say('carpeta', path, '->', res, '| parado en 0x%08x' % antes['pc']); return res


def press(b, mask):
    for k in range(6):
        try: b.write_uint32(sonda.REMOTO, mask); return
        except Exception as e: say('pulsación perdida (%d): %s' % (k + 1, str(e)[:80])); time.sleep(0.5)
    raise SystemExit('the target does not answer')


HITCHES = {}
def HITCH(k): return HITCHES.get(k, 0)


def window(rows, name, R):
    q = [r for r in rows if not r.get('cap')]
    if len(q) < 2: return
    x, y = q[0], q[-1]; dt = y['t'] - x['t']
    if dt <= 0: return
    v = dict(segundos=round(dt, 1), fps=round((y['ob_frames'] - x['ob_frames']) / dt, 1),
             heap_kb=y['ob_heap_used'] >> 10, pico_kb=y['ob_heap_peak'] >> 10, fallos=y['ob_heap_fails'],
             fallo_b=y['ob_heap_fail_size'], cortes_sonido=y['ob_snd_under'] - x['ob_snd_under'],
             aperturas=y['ob_io_opens'] - x['ob_io_opens'], bytes_sd=y['ob_io_bytes'] - x['ob_io_bytes'])
    # the longest stretch with no new frame (a model loaded mid-level), to
    # the sampling's resolution (rows about 0.25 s apart)
    gap, last = 0.0, x
    for r in q[1:]:
        if r['ob_frames'] != last['ob_frames']:
            last = r
        else:
            gap = max(gap, r['t'] - last['t'])
    v['parada_max_s'] = round(gap, 2)
    if 'trozos' in y: v['trozos'] = trozos(y['trozos'])
    if 'hitch' in x:                                    # the frames of 60 ms or more: ms each, and its number in the window
        n = y['hitch'] - x['hitch']; h = [HITCH(k) for k in range(max(x['hitch'], y['hitch'] - 64), y['hitch'])]
        v['tirones'] = dict(n=n, ms=sorted((a & 0xFFFF for a in h), reverse=True)[:20], cuadro=[(a >> 16) - (x['ob_frames'] & 0xFFFF) for a in h][:20])
    if 'cyc' in x:
        # GNW_TIMING: ms per frame of each kind of work (counters wrap: sum
        # the steps between reads, each well under a wrap)
        tot = [0] * 16
        for r0, r1 in zip(q, q[1:]):
            for i in list(range(12)) + [13, 14, 15]: tot[i] += (r1['cyc'][i] - r0['cyc'][i]) & 0xFFFFFFFF
        nf = max(1, y['ob_frames'] - x['ob_frames']); ms = lambda c: round(c / 280e3 / nf, 2)
        v['ms_imagen'] = dict(copia_flash=ms(tot[0]), kb_flash=round(tot[1] / 1024 / nf, 1), copia_ram=ms(tot[2]),
                              blit=ms(tot[3]), espera_lcd=ms(tot[4]), putsprite=ms(tot[5]), putscreen=ms(tot[6]),
                              imagen=ms(tot[7]), sd=ms(tot[8]), sonido=ms(tot[9]),
                              pierden_1=round(100 * tot[10] / nf, 1), pierden_2=round(100 * tot[11] / nf, 1),
                              mas_larga=round(max(r['cyc'][12] for r in q[1:]) / 280e3, 1),
                              # by the core's ms tick: probe halts left out
                              fps_nucleo=round(1000 * nf / max(1, tot[13]), 1),
                              tarde_1=round(100 * tot[14] / nf, 1), tarde_2=round(100 * tot[15] / nf, 1))
        m = v['ms_imagen']; m['resto'] = round(m['imagen'] - m['espera_lcd'] - m['blit'] - m['putsprite'] - m['putscreen'] - m['sd'] - m['sonido'], 2)
        if 'late' in x:
            lt = [0] * 13
            for r0, r1 in zip(q, q[1:]):
                for i in range(13): lt[i] += (r1['late'][i] - r0['late'][i]) & 0xFFFFFFFF
            nl = max(1, tot[14]); ml = lambda c: round(c / 280e3 / nl, 2)
            v['ms_tardia'] = dict(n=tot[14], copia_flash=ml(lt[0]), kb_flash=round(lt[1] / 1024 / nl, 1), blit=ml(lt[3]),
                                  espera_lcd=ml(lt[4]), putsprite=ml(lt[5]), putscreen=ml(lt[6]), imagen=ml(lt[7]),
                                  sd=ml(lt[8]), sonido=ml(lt[9]), pasos=round(lt[11] / nl, 2),
                                  pasos_media=round(lt[12] / nf, 2))
            m = v['ms_tardia']; m['resto'] = round(m['imagen'] - m['espera_lcd'] - m['blit'] - m['putsprite'] - m['putscreen'] - m['sd'] - m['sonido'], 2)
        if 'vbl' in x: v['lcd_hz'] = round(((y['vbl'] - x['vbl']) & 0xFFFFFFFF) / dt, 1)
    R['ventanas'][name] = v; say('VENTANA', name, json.dumps(v, ensure_ascii=False))


def pcs_to_names(pcs, ro):
    """addresses -> function names, one per address (cold code through ob_ro_flash)"""
    addrs = []
    for p in pcs:
        p &= ~1
        if ro and ro <= p < ro + 0x100000: p = p - ro + CAFE
        addrs.append(p)
    out = subprocess.run([TOOLS + 'addr2line', '-f', '-e', ELF] + ['0x%x' % x for x in addrs],
                         capture_output=True, text=True).stdout.splitlines()[::2]
    names = [out[i] if i < len(out) else '?' for i in range(len(addrs))]
    # what the core does not know is the firmware's (the LCD wait, the audio)
    fw = [i for i, n in enumerate(names) if n == '??']
    if fw and os.path.exists(FW_ELF):
        out = subprocess.run([TOOLS + 'addr2line', '-f', '-e', FW_ELF] + ['0x%x' % addrs[i] for i in fw],
                             capture_output=True, text=True).stdout.splitlines()[::2]
        for j, i in enumerate(fw):
            if j < len(out) and out[j] != '??': names[i] = 'fw:' + out[j]
            else: names[i] = '??%08x' % addrs[i]
    return names


def pcs_to_funcs(pcs, ro):
    """PC samples -> function names: the cold code in flash maps back through ob_ro_flash."""
    addrs = []
    for p in pcs:
        p &= ~1
        if ro and ro <= p < ro + 0x100000: p = p - ro + CAFE
        addrs.append(p)
    out = subprocess.run([TOOLS + 'addr2line', '-f', '-e', ELF] + ['0x%x' % x for x in addrs],
                         capture_output=True, text=True).stdout.splitlines()[::2]
    def name(i):
        f = out[i] if i < len(out) else '?'
        if f in ('??', '?'):
            # outside the core: say where (firmware flash, its RAM, ...)
            p = addrs[i]
            f = '?? ' + ('fw-flash' if 0x08000000 <= p < 0x08200000 else 'itcm' if p < 0x10000 else
                         'dtcm' if 0x20000000 <= p < 0x20020000 else 'axi' if 0x24000000 <= p < 0x24100000 else
                         'qspi' if 0x90000000 <= p < 0xA0000000 else 'otra') + ' %08x' % (p & ~0xFF)
        return f
    c = collections.Counter(name(i) for i in range(len(addrs)))
    return [(f, n, round(100 * n / len(addrs), 1)) for f, n in c.most_common(25)]


import sonda
from common.retrogo_config import patch
from gnwmanager.gnw import GnW
R = {'arranca': False, 'ventanas': {}, 'fases': {}}
tgt = None
LZ = {'selected_tab': int(a.lanzador.split(':')[0]), 'cursor': 0, 'browse_subpath': b''} if a.lanzador else {}
if a.fps: LZ['reserved_app'] = own[380:381] + b'\1' + own[382:412]     # persistent_config_t.show_fps
if a.emu:
    from common.target import GwemuTarget, Image, linked_bank
    if os.environ.get('GWEMU_RUN'):   # the folder for the emulator's own copies of the card and the flash (335 MB a run), on another disk
        import common.target; common.target.RUN_ROOT = os.environ['GWEMU_RUN']
    G = os.environ.get('GWEMU_DIR', REPO + '/build/run/gwemu'); fw = G + '/fw'; card = G + '/sd_bor_cached.img'
    blob = patch(own, startup_file='' if a.menu or a.lanzador else a.pak, volume=a.volume, backlight=a.backlight, **LZ); assert blob
    open(OUT + '/CONFIG.emu', 'wb').write(blob)
    env = dict(os.environ, PATH=os.path.expanduser('~/.local/opt/mtools/usr/bin:') + os.environ['PATH'])
    subprocess.run(['mcopy', '-o', '-i', card + '@@1M', OUT + '/CONFIG.emu', '::/CONFIG'], check=True, env=env)
    tgt = GwemuTarget(Image(bank1=fw + '/qemu_bank1.bin', bank2=fw + '/qemu_bank2.bin', extflash=fw + '/extflash.bin',
                            sdcard=card, elf=ELF, intflash_bank=linked_bank(fw + '/gw_retro_go_intflash.bin')), keep_temp=a.guarda_flash)
    tgt.start(); b = tgt.backend
else:
    b = sonda.abre()
fase = 'sin tocar'
try:
  if a.emu:
    fase = 'lanzado'; t0 = time.monotonic()
  else:
    b.halt(); fase = 'parada'
    fase = 'gnwmanager'; g = GnW(b); g.start_gnwmanager()
    if any(l.strip() == 'off.sav' for l in g.sd_list_dir('/data').splitlines()):
        d = bytes(g.sd_read_file('/data/off.sav')); k = f'{OUT}/off.sav.{int(time.time())}'
        open(k, 'wb').write(d); assert open(k, 'rb').read() == d
        g.sd_unlink('/data/off.sav'); say('off.sav copiado a', k, 'y quitado')
    blob = patch(own, startup_file='' if a.menu or a.lanzador else a.pak, volume=a.volume, backlight=a.backlight, **LZ); assert blob, 'CONFIG not recognised'
    g.sd_write_file('/CONFIG', blob); assert bytes(g.sd_read_file('/CONFIG')) == blob
    say('CONFIG de prueba escrito: inicio', a.pak, 'volumen', a.volume, 'brillo', a.backlight)
    sonda.reinicia(b); fase = 'lanzado'; t0 = time.monotonic()
  if a.menu:
    menu_shot(b, t0)
  elif a.lanzador:
    try: lanzador(b, t0, (a.lanzador.split(':') + [''])[2])
    except SystemExit as e:   # where it stood: in the firmware before any core (gwemu now and then hangs at power-on), or in the core
        try:
            shot(b, 'no-sigue'); b.halt(); x = {n: hex(b.read_register(n)) for n in ('pc', 'lr', 'sp')}; b.resume()
            say('LANZADOR PARADO:', e, '| paso del núcleo', b.read_uint32(SYM['ob_stage']), '| imágenes', b.read_uint32(SYM['ob_frames']), '|', x)
        except Exception as f: say('LANZADOR PARADO:', e, '| sin leer la CPU:', repr(f))
        raise
  else:
    last = None; rows = []
    while time.monotonic() - t0 < a.load:
        time.sleep(0.5)
        try: c = counters(b)
        except Exception as e: say('lectura', repr(e)); continue
        if c['ob_stage'] != last and c['ob_stage'] in (1, 2, 3, 4, 5):
            say('fase', c['ob_stage'], 'a los %.1f s' % (c['t'] - t0)); R['fases'][c['ob_stage']] = round(c['t'] - t0, 1)
            last = c['ob_stage']
        if last == 5 and c['ob_frames'] > 3: R['arranca'] = True; break
        if a.emu and b.read_uint32(0xE000ED28): break      # CFSR: it has faulted
    R['carga_s'] = round(time.monotonic() - t0, 1)
    if not R['arranca']:
        say('NO ARRANCA, fase', last); shot(b, 'noarranca')
        try:   # a fault: its status and address, and the screens' headers
            fx = {n: hex(b.read_uint32(v)) for n, v in (('CFSR', 0xE000ED28), ('HFSR', 0xE000ED2C), ('MMFAR', 0xE000ED34), ('BFAR', 0xE000ED38))}
            for n in ('vscreen', 'background'):
                ptr = b.read_uint32(SYM[n]); fx[n] = hex(ptr)
                if ptr: fx[n + '_hdr'] = [hex(b.read_uint32(ptr + 4 * i)) for i in range(5)]
            try:   # the stack: the exception frame (r0-r3, r12, lr, pc, xpsr) is in it
                b.halt(); sp = b.read_register('sp')
                k = min(48, (0x20020000 - sp) // 4) if 0x20000000 <= sp < 0x20020000 else 48   # not past the end of the DTCM
                fx['sp'] = hex(sp); fx['pc'] = hex(b.read_register('pc')); fx['pila'] = [hex(b.read_uint32(sp + 4 * i)) for i in range(k)]
                b.resume()
            except Exception as e: fx['pila'] = repr(e)
            try: open(OUT + '/logbuf-fallo.txt', 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
            except Exception as e: say('log', repr(e))
            say('fallo', fx); R['fallo'] = fx
            if a.emu:      # all its memory, to look into afterwards (1.3 MB)
                b.halt()
                for n, at, size in (('itcm', 0, 0x10000), ('dtcm', 0x20000000, 0x20000), ('axi', 0x24000000, 0x100000), ('ahb', 0x30000000, 0x20000)):
                    with open(f'{OUT}/fallo-{n}.bin', 'wb') as g:
                        for k in range(0, size, 0x1000): g.write(bytes(b.read_memory(at + k, 0x1000)))
            json.dump(R, open(OUT + '/run.json', 'w'), indent=1)
        except Exception as e: say('lectura del fallo', repr(e))
        sys.exit(3)
    if not tgt: b.write_uint32(0x58024530, 1 << 16)   # RCC_RSR.RMVF: from here on, the reset flags are this run's
    ro = b.read_uint32(SYM['ob_ro_flash']); say('código frío en', hex(ro))
    if 'ob_image_looks' in SYM:   # the looks the image's header took to be one: 2, the CPU's caches held something else there; more, the flash was not ready
        v = b.read_uint32(SYM['ob_image_looks']); w = ' '.join('%08x' % b.read_uint32(SYM['ob_image_first'] + 4 * i) for i in range(4)); R['cabecera'] = [v, w]
        if v: say('cabecera de la imagen:', 'bien a la primera' if v == 1 else 'MAL A LA PRIMERA, bien a la %d; al principio había %s' % (v, w))
        else: say('imagen en trozos')
    if a.emu:      # the firmware's log of a good boot, to compare with that of a bad one
        try: open(OUT + '/logbuf.txt', 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
        except Exception as e: say('log', repr(e))
    if a.teclas:
        teclas(b, a.teclas)
        if not a.play: say('fin de las teclas'); sys.exit(0)
    if a.tarjeta:
        assert 'ob_sd_stdio' in SYM, 'not a GNW_TIMING core'
        # sd_fwrite sends whole pieces only with the card on SPI1 (RCC APB2ENR, bit 12)
        spi1 = b.read_uint32(0x58024550) >> 12 & 1; say('tarjeta en SPI1:', 'sí, escritura rápida' if spi1 else 'no: escribe como antes')
        time.sleep(3); R['tarjeta'] = {'spi1': spi1, 'título': {q: rato(b, v) for v, q in ((1, 'antes'), (0, 'ahora'))}}
        for q, x in R['tarjeta']['título'].items(): say('tarjeta en el título,', q + ':', x)
    # menus: GAME every 2 s until a level is loaded and drawing
    t1 = time.monotonic(); rows = [counters(b)]; lv0 = None; shots = {6: 'menus-06', 20: 'menus-20'}
    while time.monotonic() - t1 < a.menus:
        s = time.monotonic() - t1
        # no presses once the level exists: one landing as it starts opens the pause menu
        if a.cargar and lv0 is None and 'cargar' not in R:
            m = b.read_uint32(SYM['ob_menu'])
            if m & 15 in (1, 2):   # Choose Mode: Load Game (line 1); Load Game: Start Game (line 1); then GAME
                press(b, 0); time.sleep(0.5)
                for k in range(8):
                    if (b.read_uint32(SYM['ob_menu']) >> 4) == 1: break
                    press(b, 1 << BITS['down']); time.sleep(0.3); press(b, 0); time.sleep(0.7)
                mm = b.read_uint32(SYM['ob_menu'])
                if m & 15 == 2 and (mm >> 4) != 1:
                    say('Load Game: no llega a Start Game, ob_menu', hex(mm)); R['cargar'] = 'no encontrada %s' % hex(mm); shot(b, 'sin-partida'); continue
                if (mm >> 4) == 1:
                    press(b, 1 << BITS['game']); time.sleep(0.3); press(b, 0); time.sleep(1.5)
                    say('menú', {1: 'Choose Mode -> Load Game', 2: 'Load Game -> Start Game'}[m & 15])
                    if m & 15 == 2: R['cargar'] = 'pedida'
                continue
        if a.modo and lv0 is None and 'modo' not in R and b.read_uint32(SYM['ob_menu']) & 15 == 1:
            # Choose Mode, on New Game: the list of modes opens over it (ob_menu stays as it is), its first line lit
            # (taps counted in frames: at gwemu's worst one frame lasts longer than a timed press, and the press was lost)
            press(b, 0); imagenes(b, 14)
            for x in ['game'] + ['down'] * a.modo: toque(b, x)
            shot(b, 'modo-elegido'); toque(b, 'game')
            R['modo'] = {'pedido': a.modo}; say('modo pedido', a.modo); continue
        if a.elige and lv0 is None and 'elige' not in R and b.read_uint32(SYM['selectScreen']):
            press(b, 0); time.sleep(3); shot(b, 'elige-00'); R['elige'] = []
            for k in range(a.elige):
                time.sleep(1.2); f0 = b.read_uint32(SYM['ob_frames']); t = tl = time.monotonic(); peor = 0; press(b, 1 << BITS['right'])
                while time.monotonic() - t < 1.8:
                    f = b.read_uint32(SYM['ob_frames']); now = time.monotonic()
                    if f != f0: peor = max(peor, now - tl); f0, tl = f, now
                    if now - t > 0.2: press(b, 0)
                R['elige'].append({'parada_s': round(peor, 2), 'cargados': jugables(b), 'heap_kb': counters(b)['ob_heap_used'] // 1024})
                say('elige', k + 1, R['elige'][-1])
                if k in (1, a.elige - 1): shot(b, 'elige-%02d' % (k + 1))
            rows.append(dict(counters(b), cap=1)); continue
        press(b, 1 << BITS['game'] if lv0 is None and int(s * 2) % 4 == 0 else 0)
        for at in list(shots):
            if s >= at: press(b, 0); shot(b, shots.pop(at)); rows.append(dict(counters(b), cap=1))
        c = counters(b); rows.append(c)
        if c['level'] and lv0 is None: lv0 = c['ob_frames']      # set when the level starts loading
        if lv0 is not None and c['ob_frames'] > lv0 + 30: break  # drawing again: loaded
        time.sleep(0.25)
    press(b, 0)
    window(rows, 'menus', R)
    c = counters(b)
    if not c['level']:
        say('no llega al nivel en', a.menus, 's'); shot(b, 'sin-nivel'); sys.exit(4)
    R['nivel_a_los_s'] = round(time.monotonic() - t0, 1); say('nivel cargado a los', R['nivel_a_los_s'], 's')
    if a.modo:
        R.setdefault('modo', {'pedido': a.modo})['visto'] = b.read_uint32(SYM['current_set']); say('modo de la fase:', R['modo']['visto'], '(pedido %d)' % a.modo)
        if R['modo']['visto'] != a.modo: say('PARADA: no es el modo pedido'); R['incidente'] = {'tipo': 'modo', 's': 0}
    R['nivel_inicial'] = b.read_uint32(SYM['current_level']); say('nivel inicial (índice)', R['nivel_inicial'], '| cargar:', R.get('cargar', 'no'))
    time.sleep(3)
    for k in range(3):   # the last press of the menus may land as the level starts, and pause it
        if not b.read_uint32(SYM['borPause']): break
        say('en pausa: Continue'); press(b, 1 << BITS['game']); time.sleep(0.25); press(b, 0); time.sleep(1.5)     # the engine's pause menu takes Start only
    shot(b, 'nivel-entra'); musica(b, 'nivel-entra')
    if a.botones: botones(b)
    if a.encima: encima(b)
    if a.magia: magia(b, a.magia)
    # level: walk right, an attack every second
    t2 = time.monotonic(); rows = [counters(b)]; pcs = []; shots = {15: 'nivel-15', a.play - 2: 'nivel-fin'}
    while time.monotonic() - t2 < a.play:
        s = time.monotonic() - t2
        press(b, (1 << BITS['right']) | ((1 << BITS[ATACA]) if int(s * 4) % 4 == 0 else 0))
        for at in list(shots):
            if s >= at: shot(b, shots.pop(at)); rows.append(dict(counters(b), cap=1))
        if 8 <= s < 11:                       # 3 s of PC samples, CPU running
            e = time.monotonic() + 0.25
            while time.monotonic() < e:
                try: pcs.append(b.read_uint32(0xE000101C))
                except Exception: time.sleep(0.2)
                time.sleep(0.003)
        else: time.sleep(0.25)
        rows.append(counters(b))
        # a stop or a restart: keep what shows why (the firmware's error
        # screen, its log ring, the reset flags), then end the play
        r0, r1 = rows[-2], rows[-1]
        if not tgt and r1['ob_heap_fails'] > r0['ob_heap_fails']:
            # a refused block during play: stop the CPU before anything that
            # follows (an assert, a reset) rewrites the log ring
            b.halt()
            try:
                open(OUT + '/logbuf-fallo%d.txt' % r1['ob_heap_fails'], 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                say('reserva rechazada de', r1['ob_heap_fail_size'], 'B: log guardado')
            finally: b.resume()
        reset = r1['ob_io_bytes'] < r0['ob_io_bytes'] or r1['ob_frames'] < r0['ob_frames']
        nst = 4 * a.parada   # rows are about 0.25 s apart
        stalled = len(rows) > nst and rows[-nst]['ob_frames'] == r1['ob_frames']   # a.parada s without a frame
        if reset or stalled:
            press(b, 0)
            say('PARADA' if stalled else 'REINICIO', 'a los %.1f s de juego' % s); R['incidente'] = {'tipo': 'parada' if stalled else 'reinicio', 's': round(s, 1)}
            shot(b, 'incidente')
            try:
                open(OUT + '/logbuf.txt', 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                R['incidente']['rcc_rsr'] = hex(b.read_uint32(0x58024530))
            except Exception as e: say('log:', repr(e))
            rows.pop(); break
    press(b, 0)
    window(rows, 'nivel', R)
    if 'incidente' not in R: musica(b, 'nivel')
    if a.carpeta and 'incidente' not in R:
        R['carpeta'] = carpeta(b, a.carpeta); f0 = b.read_uint32(SYM['ob_frames']); time.sleep(4)
        say('tras la carpeta:', b.read_uint32(SYM['ob_frames']) - f0, 'imágenes en 4 s')
    if a.continua and 'incidente' not in R:
        P = SYM['player']       # s_player as the core lays it out: name, lives 46, credits 47, ent 48, joining 76; 80 bytes
        def jugador():
            d = bytes(b.read_memory(P, 80))
            return {'personaje': d[:41].split(b'\0')[0].decode('latin1'), 'vidas': d[46], 'creditos': b.read_uint32(SYM['credits']), 'elige': d[76], 'ent': int.from_bytes(d[48:52], 'little')}
        def hasta(ok, secs):
            t = time.monotonic()
            while time.monotonic() - t < secs:
                j = jugador()
                if ok(j): return j
                time.sleep(.3)
            return jugador()
        def toca(x): press(b, 1 << BITS[x]); time.sleep(.3); press(b, 0)
        press(b, 0); C = R['continua'] = {'antes': jugador(), 'cambios': []}; pico0 = counters(b)['ob_heap_peak']
        for n in ('livescheat', 'healthcheat'): b.write_uint32(SYM[n], 0)
        reloj = b.read_uint32(SYM['level']) + 87892      # s_level.settime: a stage without a clock gets one, or the time is never over
        if not b.read_uint32(reloj): b.write_uint32(reloj, 99); C['sin_reloj'] = True
        b.write_memory(P + 46, b'\1'); b.write_uint32(SYM['timeleft'], 1)
        C['muere'] = hasta(lambda j: not j['vidas'] and not j['ent'], 20); time.sleep(1); shot(b, 'continua-00')
        for _ in range(4):
            toca('game'); j = hasta(lambda j: j['elige'], 1.5)
            if j['elige']: break
        C['entra'] = j; shot(b, 'continua-01')
        for k in range(a.continua):
            time.sleep(1.0); f0 = b.read_uint32(SYM['ob_frames']); t = tl = time.monotonic(); peor = 0; press(b, 1 << BITS['right'])
            while time.monotonic() - t < 1.8:
                f = b.read_uint32(SYM['ob_frames']); now = time.monotonic()
                if f != f0: peor = max(peor, now - tl); f0, tl = f, now
                if now - t > 0.2: press(b, 0)
            C['cambios'].append({'parada_s': round(peor, 2), 'personaje': jugador()['personaje'], 'cargados': jugables(b), 'heap_kb': counters(b)['ob_heap_used'] // 1024})
            say('continúa', k + 1, C['cambios'][-1])
        shot(b, 'continua-02'); toca('a'); C['vuelve'] = hasta(lambda j: j['vidas'] and j['ent'], 6)
        f0 = b.read_uint32(SYM['ob_frames']); t = time.monotonic()
        while time.monotonic() - t < 5: press(b, (1 << BITS['right']) | ((1 << BITS[ATACA]) if int((time.monotonic() - t) * 4) % 4 == 0 else 0)); time.sleep(.1)
        press(b, 0); C['imagenes_5s'] = b.read_uint32(SYM['ob_frames']) - f0; shot(b, 'continua-03'); c = counters(b)
        C.update(pico_kb=[pico0 // 1024, c['ob_heap_peak'] // 1024], fallos=c['ob_heap_fails'], cargados=jugables(b))
        C['ok'] = bool(not C['muere']['vidas'] and C['entra']['elige'] and C['vuelve']['vidas'] and C['vuelve']['ent'] and C['imagenes_5s'] > 100 and not c['ob_heap_fails'])
        say('CONTINUAR', 'BIEN' if C['ok'] else 'MAL', C)
    if a.tarjeta and 'incidente' not in R:
        T = R['tarjeta']; T['nivel'] = {}; T['ranura'] = {'antes': [], 'ahora': []}; mal = 0
        for n in ('livescheat', 'healthcheat'): b.write_uint32(SYM[n], 1)
        press(b, 0); shot(b, 'tarjeta-0')
        for v, q in ((1, 'antes'), (0, 'ahora')): T['nivel'][q] = rato(b, v, 20); say('tarjeta en el nivel,', q + ':', T['nivel'][q])
        def cuenta(n): return b.read_uint32(SYM['ob_ss_' + n])
        for k in range(a.tarjeta):
            for v, q in ((1, 'antes'), (0, 'ahora')):
                b.write_uint32(SYM['ob_sd_stdio'], v); r = {}
                for que, n in ((1, 'saves'), (2, 'loads')):
                    c = [cuenta(x) for x in (n, 'refused', 'errors')]; b.write_uint32(SYM['ob_ss_test_slot'], 3); b.write_uint32(SYM['ob_ss_test'], que); t = time.monotonic()
                    while time.monotonic() - t < (200 if a.emu else 60):
                        time.sleep(.5)
                        try: d = [cuenta(x) for x in (n, 'refused', 'errors')]
                        except Exception: continue
                        if d != c: break
                    r[n] = d[0] == c[0] + 1 and d[1:] == c[1:]; r[n + '_ms'] = b.read_uint32(SYM['ob_ss_ms'] + (0 if que == 1 else 4))
                    if que == 1: r['distintos'], r['de'], r['a'] = b.read_uint32(SYM['ob_ss_dif']), hex(b.read_uint32(SYM['ob_ss_dif'] + 4)), hex(b.read_uint32(SYM['ob_ss_dif'] + 8))
                f = b.read_uint32(SYM['ob_frames']); time.sleep(2); r['img_s'] = round((b.read_uint32(SYM['ob_frames']) - f) / 2)
                r['ok'] = bool(r['saves'] and r['loads'] and r['distintos'] < 256 and r['img_s'] > 10); mal += not r['ok']
                T['ranura'][q].append(r); say('ranura', k + 1, q + ':', r)
        b.write_uint32(SYM['ob_sd_stdio'], 0)
        if 'ob_fl_test' in SYM:     # the flash cache: 1 MB, 16 KB at a time; the first of each 64 KB is the one that erases
            for k in range(2):
                b.write_uint32(SYM['ob_fl_test'], int(time.time()) & 0x7FFFFFFF); t = time.monotonic()
                while time.monotonic() - t < 90:
                    time.sleep(1)
                    try:
                        if not b.read_uint32(SYM['ob_fl_test']): break
                    except Exception: continue
                us = [b.read_uint32(SYM['ob_fl_us'] + 4 * i) for i in range(64)]; at = b.read_uint32(SYM['ob_fl_at']); g = sorted(us)[:48]
                lento = [i for i in range(64) if us[i] > 2 * g[24]]; r = {'en': hex(at), 'bien': b.read_uint32(SYM['ob_fl_ok']), 'graba_16k_ms': round(sum(g) / 48000, 1), 'borra_64k_ms': round((sum(us) - sum(g) / 48 * 64) / 16000, 1), 's_por_MB': round(sum(us) / 1e6, 2), 'lentos': lento}
                T.setdefault('flash', []).append(dict(r, us=us)); say('flash', k + 1, r); mal += r['bien'] != 64
                time.sleep(1)
        shot(b, 'tarjeta-1')
        for q, l in T['ranura'].items(): say('ranura,', q + ': guardar', sorted(x['saves_ms'] for x in l), 'ms, cargar', sorted(x['loads_ms'] for x in l), 'ms')
        say('TARJETA', 'MAL (%d)' % mal if mal else 'BIEN')
    if a.ranura and 'incidente' not in R:
        def ss(what, slot):
            k = {1: 'ob_ss_saves', 2: 'ob_ss_loads', 3: 'ob_ss_loads'}[what]
            c0 = {n: b.read_uint32(SYM[n]) for n in ('ob_ss_saves', 'ob_ss_loads', 'ob_ss_refused', 'ob_ss_errors')}
            b.write_uint32(SYM['ob_ss_test_slot'], slot); b.write_uint32(SYM['ob_ss_test'], what)
            t = time.monotonic()
            while time.monotonic() - t < 60 * COPIA:
                time.sleep(0.5)
                try: c1 = {n: b.read_uint32(SYM[n]) for n in c0}
                except Exception: continue
                if c1[k] == c0[k] + 1 or c1['ob_ss_refused'] > c0['ob_ss_refused'] or c1['ob_ss_errors'] > c0['ob_ss_errors']: break
            dt = round(time.monotonic() - t, 1)
            ok = c1[k] == c0[k] + 1
            say({1: 'guardado', 2: 'cargado', 3: 'cargado (como al arrancar)'}[what], 'en la ranura', slot, 'OK' if ok else 'NO', 'en %.1f s' % dt, {n: c1[n] - c0[n] for n in c0})
            return ok, dt
        def sigue(name, secs=8):
            f0 = b.read_uint32(SYM['ob_frames']); time.sleep(secs); f1 = b.read_uint32(SYM['ob_frames'])
            shot(b, name); say(name, ': %d imágenes en %d s' % (f1 - f0, secs)); return f1 - f0
        parts = a.ranura.split(':'); slot = int(parts[1]); RR = R['ranura'] = {}
        def salta():
            b.write_uint32(SYM['livescheat'], 1); b.write_uint32(SYM['healthcheat'], 1); b.write_uint32(SYM['endgame'], 1)
            t = time.monotonic()
            while time.monotonic() - t < 40 and b.read_uint32(SYM['current_level']) == RR['nivel_guardado']: time.sleep(0.5)
            time.sleep(6); RR['nivel_otro'] = b.read_uint32(SYM['current_level']); shot(b, 'otro-nivel')
            say('nivel', RR['nivel_guardado'], '-> ahora', RR['nivel_otro'])
        if parts[0] == 'guarda':
            RR['nivel_guardado'] = b.read_uint32(SYM['current_level']); shot(b, 'antes-de-guardar')
            RR['guarda_ok'], RR['guarda_s'] = ss(1, slot)
            RR['tras_guardar_fps'] = sigue('tras-guardar')
            want = RR['nivel_guardado']
            if a.botones:       # attacks 1 and 3 change places after the save: the load must not bring the old ones back
                k1, k3 = b.read_uint32(SYM['savedata'] + 40), b.read_uint32(SYM['savedata'] + 48)
                b.write_uint32(SYM['savedata'] + 40, k3); b.write_uint32(SYM['savedata'] + 48, k1); say('ataques 1 y 3 cambiados después de guardar')
        elif parts[0] == 'rechaza':
            want = None   # the slot holds another game's or another core's file: refused, the game goes on
        else:
            want = RR['nivel_guardado'] = int(parts[2])
        if want is not None: salta()   # somewhere else, so the load has to show
        RR['carga_ok'], RR['carga_s'] = ss(3 if parts[0] == 'arranque' else 2, slot)
        time.sleep(1); RR['nivel_cargado'] = b.read_uint32(SYM['current_level'])
        RR['tras_cargar_imagenes'] = sigue('tras-cargar', 10)
        RR['tras_cargar_imagenes_2'] = sigue('tras-cargar-2', 10)
        if want is None: RR['ok'] = bool(not RR['carga_ok'] and RR['tras_cargar_imagenes'] > 100 and RR['tras_cargar_imagenes_2'] > 100)
        else: RR['ok'] = bool(RR['carga_ok'] and RR['nivel_cargado'] == want and RR['tras_cargar_imagenes'] > 100)
        say('RANURA', 'BIEN' if RR['ok'] else 'MAL', RR)
        if a.botones: teclas(b, 'k'); botones(b)          # those set now, not the slot's
    if a.tramos and 'incidente' not in R:
        # each part: endgame=1 ends playlevel() at once (level_completed would
        # wait for no enemy on screen and stops damage); with lives > 0 the
        # game goes on to the next entry. Then walk and fight; the cheats keep
        # the player alive
        for n in ('livescheat', 'healthcheat'): b.write_uint32(SYM[n], 1)
        R['tramos'] = []
        for k in range(a.tramos):
            if k == 0 and a.desde: b.write_uint32(SYM['current_level'], a.desde - 1)
            lv = b.read_uint32(SYM['current_level'])
            b.write_uint32(SYM['endgame'], 1)
            t6 = time.monotonic(); rows = [counters(b)]; nuevo = None; op0 = None; suena = None
            while time.monotonic() - t6 < a.por_tramo + 45 * COPIA:
                s = time.monotonic() - t6
                if nuevo is None:
                    # the next part has begun once it has opened its files
                    # and then drawn for 2 s without opening more
                    # (a part whose files are all open already opens none:
                    # 8 s after the change, drawing for 2 s is enough)
                    if b.read_uint32(SYM['current_level']) != lv and op0 is None: op0 = rows[-1]['ob_io_opens']; tc = s
                    if op0 is not None and len(rows) > 9 and (rows[-9]['ob_io_opens'] > op0 or s - tc > 8) \
                       and rows[-9]['ob_io_opens'] == rows[-1]['ob_io_opens'] \
                       and all(rows[i]['ob_frames'] < rows[i + 1]['ob_frames'] for i in range(-9, -1)):
                        nuevo = s; i_nuevo = len(rows) - 1; suena = pista(b) if CANCIONES else None
                    if s > 45 * COPIA: break
                elif s - nuevo >= a.por_tramo: break
                press(b, (1 << BITS['right']) | ((1 << BITS[ATACA]) if int(s * 4) % 4 == 0 else 0))
                time.sleep(0.25); rows.append(counters(b))
                r0, r1 = rows[-2], rows[-1]
                if r1['ob_frames'] < r0['ob_frames'] or r1['ob_io_bytes'] < r0['ob_io_bytes']:
                    say('REINICIO en el tramo', k + 1); R['incidente'] = {'tipo': 'reinicio-tramo', 'tramo': k + 1, 'rcc_rsr': hex(b.read_uint32(0x58024530))}
                    if a.emu: open(OUT + '/logbuf-reinicio.txt', 'wb').write(antes[1]); say('antes:', antes[0]); say('contadores', r0)
                    break
                if a.emu:      # the log and where it was, from just before a reset
                    b.halt()
                    try: antes = ([hex(b.read_register(x)) for x in ('pc', 'lr', 'sp')] + [hex(b.read_uint32(0xE000ED28))], bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                    finally: b.resume()
                if len(rows) > 4 * a.parada_tramo and rows[-4 * a.parada_tramo]['ob_frames'] == r1['ob_frames']:
                    say('PARADA de %d s en el tramo' % a.parada_tramo, k + 1); R['incidente'] = {'tipo': 'parada-tramo', 'tramo': k + 1}; shot(b, 'incidente'); break
                if r1['ob_heap_fails'] > r0['ob_heap_fails']:
                    # stop the CPU and keep the log ring (who asked, the
                    # largest free block of each heap) before it is rewritten
                    b.halt()
                    try:
                        open(OUT + '/logbuf-tramo%d.txt' % (k + 1), 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                    finally: b.resume()
                    say('reserva rechazada de', r1['ob_heap_fail_size'], 'B en el tramo', k + 1, '(log guardado)')
            press(b, 0)
            name = 'tramo%02d' % (k + 2)
            window(rows, name, R)
            # the play alone, after the part's load and fades: the frame rate
            if nuevo is not None: window(rows[i_nuevo:], name + '-juego', R)
            v = R['ventanas'].get(name, {})
            v['nivel'] = b.read_uint32(SYM['current_level']); v['entra_s'] = None if nuevo is None else round(nuevo, 1)
            R['tramos'].append(v); say('tramo', k + 2, 'índice', v['nivel'], 'entra a los', v['entra_s'], 's')
            musica(b, name, suena); shot(b, name)
            if 'incidente' in R or nuevo is None: break
        for n in ('livescheat', 'healthcheat'): b.write_uint32(SYM[n], 0)
    if a.lr and 'incidente' not in R:
        # PC and LR together need a halt: few samples, far apart (the probe
        # perturbs the target). LR names the caller of a leaf like memcpy.
        pl = []
        for k in range(a.lr):
            press(b, (1 << BITS['right']) | ((1 << BITS[ATACA]) if k % 4 == 0 else 0))
            time.sleep(0.4)   # well apart: each halt stops the game
            b.halt()
            try: pl.append((b.read_register('pc'), b.read_register('lr')))
            finally: b.resume()
        press(b, 0)
        names = pcs_to_names([x for x, _ in pl], ro)
        callers = pcs_to_names([y for _, y in pl], ro)
        c = collections.Counter('%s <- %s' % (n, m) for n, m in zip(names, callers))
        R['pc_lr'] = c.most_common(25)
        for k, n in R['pc_lr'][:15]: say('  %3d  %s' % (n, k))
    if a.endgame and 'incidente' not in R:
        # pause, End Game, then skip GAME OVER (A) and the hall of fame (GAME)
        for at, m in ((0.5, 'game'), (2.0, 'down'), (3.5, 'game'), (6.0, 'a'), (9.0, 'game'))[:3 if a.final_entero else 5]:
            time.sleep(max(0, at - (time.monotonic() - t2 - a.play)))
            if at in (6.0, 9.0): shot(b, 'fin-gameover' if at == 6.0 else 'fin-records')
            press(b, 1 << BITS[m]); time.sleep(0.3); press(b, 0)
        for k in range(10 if a.final_entero else 0):
            time.sleep(2.5); shot(b, 'final-%02d' % k)   # a shot halts the game: let it run in between
        t3 = time.monotonic(); rows = [counters(b)]; shots = {1: 'fin-01', 6: 'fin-06', a.endgame - 1: 'fin-ultima'}
        while time.monotonic() - t3 < a.endgame:
            s = time.monotonic() - t3
            for at in list(shots):
                if s >= at: shot(b, shots.pop(at))
            time.sleep(0.25); rows.append(counters(b))
            r0, r1 = rows[-2], rows[-1]
            if r1['ob_frames'] < r0['ob_frames'] or r1['ob_io_bytes'] < r0['ob_io_bytes']:
                say('REINICIO tras End Game a los %.1f s' % s); R['incidente'] = {'tipo': 'reinicio-endgame', 's': round(s, 1)}; rows.pop(); break
            if r1['ob_heap_fails'] > r0['ob_heap_fails']:
                say('reserva rechazada de', r1['ob_heap_fail_size'], 'B tras End Game')
                b.halt()
                try: open(OUT + '/logbuf-endgame%d.txt' % r1['ob_heap_fails'], 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                finally: b.resume()
        window(rows, 'endgame', R)
        if a.segunda and 'incidente' not in R:
            t4 = time.monotonic(); rows = [counters(b)]; lv0 = None
            while time.monotonic() - t4 < 90:
                s = time.monotonic() - t4
                press(b, 1 << BITS['game'] if lv0 is None and int(s * 2) % 4 == 0 else 0)
                time.sleep(0.25); c = counters(b); rows.append(c)
                if c['ob_heap_fails'] > rows[-2]['ob_heap_fails']:
                    say('reserva rechazada de', c['ob_heap_fail_size'], 'B en la segunda partida')
                    b.halt()
                    try: open(OUT + '/logbuf-segunda%d.txt' % c['ob_heap_fails'], 'wb').write(bytes(b.read_memory(0x30000008, 0x1000)).replace(b'\0', b''))
                    finally: b.resume()
                # (no stall check here: a menu waiting for a key draws no frames)
                if c['ob_frames'] < rows[-2]['ob_frames']: say('REINICIO en la segunda partida'); R['incidente'] = {'tipo': 'reinicio-segunda'}; break
                if c['level'] and lv0 is None: lv0 = c['ob_frames']
                if lv0 is not None and c['ob_frames'] > lv0 + 30: break
            press(b, 0); window(rows, 'segunda-carga', R)
            if lv0 is not None and 'incidente' not in R:
                say('segunda partida: nivel cargado a los %.1f s' % (time.monotonic() - t4))
                t5 = time.monotonic(); rows = [counters(b)]
                while time.monotonic() - t5 < a.segunda:
                    s = time.monotonic() - t5
                    press(b, (1 << BITS['right']) | ((1 << BITS[ATACA]) if int(s * 4) % 4 == 0 else 0))
                    time.sleep(0.25); rows.append(counters(b))
                press(b, 0); shot(b, 'segunda-fin'); window(rows, 'segunda', R)
            else: say('la segunda partida no llega al nivel'); shot(b, 'segunda-sin-nivel')
    w = bytes(b.read_memory(0x2001A020, 0x4000)); k = 0         # the stack, painted at the start: how much of it was never reached
    while k < len(w) and w[k:k + 4] == (0x5AFE57AC).to_bytes(4, 'little'): k += 4
    R['pila_libre'] = k; say('pila que no se ha usado nunca:', k, 'B')
    if 'ob_ahb' in SYM:     # the firmware's own heap: how much of what the core left it was never used
        at, n = (b.read_uint32(SYM['ob_ahb'] + 4 * i) for i in (0, 1)); w = bytes(b.read_memory(at, n)); k = n
        while k and w[k - 4:k] == (0x5AFE57AC).to_bytes(4, 'little'): k -= 4
        R['memoria_firmware'] = [n, n - k]; say('memoria que se deja a RETRO-GO:', n, 'B en', hex(at), '| sin usar nunca', n - k, 'B')
    R['pcs'] = len(pcs); R['funciones'] = pcs_to_funcs(pcs, ro) if pcs else []
    for f, n, p in R['funciones'][:15]: say('  %5.1f%%  %s' % (p, f))
finally:
    json.dump(R, open(OUT + '/run.json', 'w'), ensure_ascii=False, indent=1)
    try:
        b.write_uint32(sonda.REMOTO, 0)
        if fase == 'parada': b.resume()
        if fase == 'gnwmanager': say('la preparación falló con gnwmanager en la consola: reinicio limpio'); sonda.reinicia(b)
    except Exception as e: say('cierre:', repr(e))
    if tgt:
        d = tgt.tmpdir
        tgt.stop()
        if a.guarda_flash and d:
            # gwemu wrote the flash in its run dir; the next run starts from it
            src = os.path.join(d, 'extflash.bin')
            if os.path.exists(src):
                same = open(src, 'rb').read() == open(fw + '/extflash.bin', 'rb').read()
                if not same: shutil.copy(src, fw + '/extflash.bin')
                say('flash de gwemu', 'sin cambios' if same else 'guardada para la siguiente pasada')
            # and the card: the firmware's index of what it cached
            # (saves/flashcachedata.bin) is there; without it the next run
            # caches the image again from the start
            sd = os.path.join(d, 'sdcard.img')
            if os.path.exists(sd): shutil.copy(sd, card); say('tarjeta de gwemu guardada (índice de la caché)')
            shutil.rmtree(d, ignore_errors=True)
    else: sonda.cierra(b, reiniciar=False, decir=say)
