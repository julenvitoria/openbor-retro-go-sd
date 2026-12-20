# Which OpenBOR the core runs

The vendored engine is rofl0r's "anallyst edition": a fork of the official
OpenBOR 3.0 SVN at r3233 (2011-03-18), kept in sync up to r3318
(2011-03-30). Its `version.h` still says "Build 3016"; that number is stale.

Many older mods were made for 3.0 build 3711 (r3711, 2012-07-04), 387 SVN
commits later. rofl0r's repository keeps that history in its `svn` branch,
so the two can be compared from source (no binaries run):

| What a mod can use | r3318 (ours) | r3711 |
| --- | --- | --- |
| Script functions | 101 | 132 |
| models.txt commands | 29 | 41 |
| levels.txt commands | 110 | 112 |
| level commands | 90 | 94 |
| model commands | 282 | 277 (10 fewer attack names, 5 new) |

Missing here, used by mods made for 3711:

- script functions: `array`, `get`, `set`, `size`, `getgfxproperty`,
  `changedrawmethod`, `drawspriteq`, `clearspriteq`, `getlayerproperty`,
  `changelayerproperty`, `loadscript`, `compilescript`, `executescript`,
  `allocscript`, `finditem`, `pickup`, `waypoints`, `strwidth`, `options`,
  `shutdown`, `closefilestream`, `adjustwalkanimation`, `settexture`,
  `setvertex`, `trianglelist` and the `aicheck*` family;
- models.txt: `jumpheight`, `jumpspeed`, `dropv`, `grabdistance`,
  `nodropspawn` and the enemy-attack-chance settings (`*_noatk_*`);
- levels.txt: `gravity`, `skiptoset`; level: `layer`, `scrollspeed`,
  `nosave`, `nofadeout`; model: `attackthrottle`, `grabflip`, `nokill`,
  `pfstep`;
- `@include` in model and level files, `combostyle 2`, `palette none`,
  `fontmbs`, the dynamic entity list and level sets without a fixed limit.

Behaviour changed too between them (enemy attack chance, hit pause, combo
input matching), so a 3711 mod that loads may still play differently.

Neither source build reads the encrypted `.spk` packs (3711 has the code
behind `SPK_SUPPORTED`, which the public source leaves undefined); mods
shipped only as `.spk` cannot be used.

## Mods tried on the PC runner (2026-12-20)

Downloaded from archive.org, only the `.pak` taken out of each archive
(nothing bundled was run), names normalised with `tools/paknorm.py`.

| Mod | Made for | Pack | Screen | Result |
| --- | --- | --- | --- | --- |
| Double Dragon Advance | 3.0 build 3366 | 32 MB | 320×240, 8-bit | Plays: all 16 parts in a skip run, no error. Flash image 9.8 MB (1944 sprites). Heap peak 908 KiB (profiler), at the load of 8-2; Beats of Rage 1a is 911. |
| Golden Axe The Curse of Death Adder 3.0 | 3.0 build 3342 | 101 MB | 320×240, 32-bit colour | Plays level 1 on the PC, but in 32-bit colour: 25 MB of heap. The console port draws 8-bit only. |
| He-Man and the Masters of the Universe (bWWd, 2020 pack) | a late 3.0 build | 187 MB | 960×480, 32-bit | Not tried: needs script functions this engine lacks (`changedrawmethod`, `strwidth`, `drawspriteq`, `size`…), `basemap`, WebM video. The 2013 nine-stage demo is not on archive.org. |

A run through Double Dragon Advance needs its own input: its Start in a
level pauses, so the scripted taps stop before the level begins
(`build/run/pc/input_dd.txt`).
