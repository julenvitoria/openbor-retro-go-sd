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

### Double Dragon Advance on the console (2026-12-20)

A level-1 cut (`tools/pakslim.py`: no scenes, only level 1's backgrounds
and five music tracks; image without the other characters): pack 4.6 MB,
image 2.2 MB. On the PC the whole of level 1 plays, boss included, heap
peak 818 KiB. In gwemu the level loads and plays, 625 KB peak, no refusal.

Console, 09:42–09:45, volume 0, same core as the card's (5bf85408…):

| Window | fps | heap (peak) | refusals |
| --- | --- | --- | --- |
| menus, character select | 46.5 | 596 KB (625) | 0 |
| level 1, 90 s | 58.1 | 596 KB (625) | 0 |
| End Game, title | 39.2 | 458 KB | 0 |
| second game, 30 s | 60.1 | 596 KB | 0 |

The level loaded 28 s after launch. No stretch without a frame in the
level. The first mod other than Beats of Rage to run on the console.

### Double Dragon Advance, the whole game on the console (2026-12-20)

The full pack without the story scenes (`--drop data/scenes/`: 14 MB of
animations between stages, left out for now): pack 17.5 MB, image 8.3 MB
(1917 sprites). The 18 parts:

- **PC:** each part walked whole (`OB_LEVEL`, `OB_KILL`), no error; heap
  peak at most 908 KiB (Beats of Rage's worst part: 925).
- **gwemu:** the whole image takes longer than the 2-minute limit to
  cache, so each group of parts got its own image from the same pack (only
  that group's characters and backgrounds) and the run jumped to the group
  (`--desde`). All 18 parts entered and played, no refusal, peak 682 KB.
- **Console** (10:29–10:37, volume 0, core 5bf85408…): one run through all
  the parts with `bor_console.py --tramos 18 --por-tramo 15`: each part
  ended through the probe (`endgame=1`, as the pause menu's End Game does,
  with endless lives on) and the next walked for 15 s.

| Part | enters after | fps | heap peak so far, KB | refusals | longest stall s |
| --- | --- | --- | --- | --- | --- |
| 1-1 | 61.9 s from launch | 51.3 | 625 | 0 | 0.00 |
| 2-1 | 4.5 s | 57.1 | 626 | 0 | 0.52 |
| 2-2 | 4.5 s | 56.8 | 658 | 0 | 0.78 |
| 3-1 | 4.4 s | 56.7 | 658 | 0 | 0.52 |
| 3-2 | 4.4 s | 56.8 | 658 | 0 | 0.78 |
| 4-1 | 4.2 s | 56.0 | 714 | 0 | 0.26 |
| 4-2 | 4.2 s | 56.4 | 724 | 0 | 0.52 |
| 5-1 | 4.2 s | 57.2 | 724 | 0 | 0.52 |
| 5-2 | 4.4 s | 56.5 | 724 | 0 | 0.77 |
| 5-3 | 4.4 s | 56.8 | 724 | 0 | 0.79 |
| 6-1 | 4.8 s | 56.8 | 724 | 0 | 0.85 |
| 6-2 | 4.1 s | 57.1 | 724 | 0 | 0.52 |
| 7-1 | 4.4 s | 56.4 | 724 | 0 | 0.77 |
| 8-1 | 4.4 s | 56.4 | 724 | 0 | 0.77 |
| 8-2 | 4.4 s | 56.6 | 724 | 0 | 0.77 |
| 9-1 | 4.4 s | 56.4 | 724 | 0 | 0.77 |
| 9-2 | 4.2 s | 57.0 | 724 | 0 | 0.54 |
| 10 | 4.4 s | 56.4 | 724 | 0 | 0.77 |

"Enters after" is from the end of the previous part to the new one drawing
steadily (fade out, load, fade in); the load itself is the longest stall,
under a second. After part 10 the game ended, went back to the title and a
new game began: no error. Heap peak 724 KB of about 790.

Not done: the story scenes between stages (14 MB of GIF animations) are
not on the card yet; their memory use on the console is unknown.

### v0.1.0: backgrounds and remaps from flash (2026-12-20)

Beats of Rage 1c stopped in gwemu: its alley background (752×162, 122 KB)
needed one block bigger than any the heap had left. Two changes take that
kind of allocation out of the heap:

- **Backgrounds** (`background`, and `bglayer`/`fglayer` without
  transparency) are stored in the image as raw pixels plus palette (entries
  `"=" + name`); `loadscreen()` gives a 20-byte header pointing into
  flash.
- **Remaps**: `load_colourmap()` decoded both images of a model's `remap`
  to build a 256-byte map. On the console the heap refused 16 KB for one
  of them in 4a (Angel). `openbor_mkimage` now builds each map as the
  engine does (entry `"%" + image1 + "|" + image2`); on the PC, a build
  with `OB_CHECK_REMAP` compared both ways: equal.

On the way, the core hard-faulted on its first frame: the loader rebases
every word in the flash sidecar's link range, and with the sidecar at
0xCAFE0000 a Thumb `strh.w` in `blit()` read as such a word. The sidecar
now links at 0xDE000000 (0xDExx is UDF, never emitted) and
`tools/check_cafe.py` fails the build if any code word falls in range.

Core v0.1.0: `openbor.bin` sha256 a2ec0822fdc6fe8d…, `openbor.ro`
e592d3ea3a9119e3…. Results:

- **PC:** every part of both games walked whole: no error; heap peak
  787–906 KiB for Beats of Rage, 835–860 KiB for Double Dragon Advance.
- **gwemu** (a small image per part, as above): all 14 Beats of Rage parts
  and all 18 Double Dragon Advance parts entered and played, no refusal,
  peak 655–695 KB and 573–645 KB.
- **Console** (15:24–15:42, volume 0, brightness 8), whole images,
  `--tramos` with 15 s (BOR) and 12 s (DDA) per part:

| Beats of Rage part | enters after | fps | heap peak so far, KB | refusals | longest stall s |
| --- | --- | --- | --- | --- | --- |
| 1a | 86.0 s from launch | 50.7 | 679 | 0 | 0.00 |
| 1b | 10.7 s | 53.7 | 679 | 0 | 1.04 |
| 1c | 10.7 s | 53.4 | 679 | 0 | 1.04 |
| 2 | 11.6 s | 53.7 | 691 | 0 | 1.05 |
| 3a | 11.6 s | 53.9 | 713 | 0 | 0.85 |
| 3b | 5.7 s | 51.7 | 713 | 0 | 0.78 |
| 3c | 10.9 s | 53.3 | 713 | 0 | 1.04 |
| 4a | 11.5 s | 53.9 | 713 | 0 | 1.04 |
| 4b | 10.7 s | 53.6 | 713 | 0 | 1.04 |
| 5a | 11.5 s | 53.9 | 713 | 0 | 1.05 |
| 5b | 10.7 s | 53.5 | 713 | 0 | 1.04 |
| 6a | 11.4 s | 54.0 | 713 | 0 | 1.05 |
| 6b | 5.7 s | 52.2 | 713 | 0 | 0.78 |
| 6c | 10.8 s | 53.4 | 713 | 0 | 1.30 |

After 6c the ending (scenes left out of this pack) led back to the title
and a new game began at 1a: no error.

Double Dragon Advance: all 18 parts, the ending, and a second game through
7-1 (30 parts in all), each entering 4.2 s after the previous one ended
(9.4 s for the new game), 55.6–57.1 fps, heap peak 671 KB, no refusal,
longest stall 0.53 s.

Sound was not listened to (volume 0).

## Playable characters on demand, and more mods (2026-12-23, v0.1.5)

Until v0.1.4 every playable character was loaded at start-up and stayed.
Now a character is loaded when the select screen shows it, the last eight
stay loaded there, and a level keeps those that play (two while a dead
player chooses another one). Heap peak of a run through every entry of the
level order on the PC (`openbor_pc_heapprof`; the console's is about
220 KB less, of about 940 KB):

| Mod | Entries | v0.1.4, KiB | v0.1.5, KiB |
| --- | --- | --- | --- |
| Beats of Rage | 14 | 883 | 795 |
| Double Dragon Advance | 18 | 822 | 768 |
| Double Dragon 3 | 16 | 981 | 886 |
| Rhythm of Destruction | 21 | 988 | 823 |
| BoR Xtra | 16 | 1099 in the first level: refused on the console | 830 |

Eight more mods, from archive.org (`ps2bor-games-revisados-para-openbor`:
mods cut down for OpenBOR's PS2 port), prepared with `prepare.py --slim`.
All are 320×240 in 8-bit colour with the engine's own music. On the PC every
entry of every game mode (the first mode only in Strider and Megaman Forever)
was walked with the address sanitizer: no error.

| Mod | Pack | Image | Entries | Heap on the PC, KiB | gwemu | Console |
| --- | --- | --- | --- | --- | --- | --- |
| Rage of the Streets (Streets of Rage) | 42.8 MB | 12.6 MB | 34 | 872 | whole, peak 715 KB | whole, peak 717 KB, 59–60 fps |
| Teenage Mutant Ninja Turtles | 10.4 MB | 7.2 MB | 17 | 801 | whole, peak 639 KB | whole, peak 640 KB, 52–60 fps |
| Xenozoic Tales (Cadillacs and Dinosaurs) | 19.0 MB | 9.6 MB | 28 | 813 | whole, peak 639 KB | not yet |
| Night Slashers X | 21.6 MB | 15.0 MB | 50 | 799 | whole, peak 632 KB | not yet |
| Battletoads | 25.3 MB | 17.2 MB | 63, four modes | 749 | first mode whole, peak 630 KB | not yet |
| Knights & Dragons (Tower of Doom, Shadow over Karameikos) | 31.3 MB | 14.7 MB | 68, and arenas | 760 | first mode whole, peak 614 KB | not yet |
| Strider | 26.1 MB | 12.6 MB | 24, five modes | 895 | first mode whole, peak 718 KB | not yet |
| Megaman Forever (2022) | 21.1 MB | 10.1 MB | 22, three modes | 782 | first mode whole, peak 628 KB | not yet |

TMNT Rescue Palooza (lite) needs 32-bit colour: not possible.

On the console, at volume 0 and with the released core: Beats of Rage (7
stages, peak 671 KB), Double Dragon 3 with its music (4 stages, peak 663 KB)
and Rhythm of Destruction (4 stages, peak 615 KB) at 57–60 frames a second
while playing, no allocation refused; BoR Xtra whole (every entry, the ending
and another game, peak 686 KB, 58–60 frames a second). Loading a character
that the select screen shows for the first time stops the game for 0.03–0.38 s
(the longest, in BoR Xtra). The save slots were tried through the launcher's
own menus with Double Dragon Advance on the console and Rage of the Streets
in gwemu: save and quit, resume from the list, reload from the pause menu.

### Going on with another character (v0.1.5's limit in BoR Xtra)

`bor_console --elige 8 --play 7 --continua 7`: look at every character, play,
lose the last life, use a credit and look at others in Select Hero. Never more
than two characters stay loaded and the game goes on:

| Mod, with v0.1.5 | Where | In use while changing, KB |
| --- | --- | --- |
| Beats of Rage | gwemu | 614–618 |
| Rage of the Streets | gwemu, console | 616–620 |
| Teenage Mutant Ninja Turtles | console | 544–547 |
| BoR Xtra | gwemu, two tries of three | 636–696 |

But BoR Xtra closed on the console, and in the third try in gwemu, when Rock
came up: 35,643 bytes refused with 641 KB in use, that is, no free block of
36 KB in some 300 KB free.

That block is `load_cached_model`'s script buffer, twice the text of the model
plus one byte, asked for every model and used only by those with `@script` or
`@cmd` in their text: none in the packs above. Rock's text is the longest of
all of them (17.8 KB; the others' longest, 6 to 13 KB). The fix, on the branch
`model-script-buffer`, asks for it at the first script: the largest block that
loading a character needs is then its text. With it the same run passed on the
console (seven changes and three stages, up to 703 KB in use, peak 716 KB) and
twice in gwemu; Beats of Rage, Double Dragon 3 and the save slots passed in
gwemu; every entry of BoR Xtra, Rage of the Streets and Teenage Mutant Ninja
Turtles was walked on the PC with the address sanitizer, and a pack with
scripts written for the test ran them there. The next release waits for the
whole round on the console.

## Scripts in less memory (branch `script-memory`, 2026-12-24)

Games with long scripts (Masters of the Universe, the Golden Axe remakes) ran
out of memory while a character's script was being compiled. With some 4,000
instructions loaded, there were at the same time: the model's text and
twice that for its script's; for each instruction its token (148 bytes, used or
not) and, for a jump, a label of 129; the list with its nodes, a hash of names
and an index; and the compiled script. Now:

- each text of a script is kept once while it is compiled (`TextPool`), and an
  instruction without one takes nothing;
- `Instruction` is 24 bytes on the console instead of 44: what is only used to
  compile it shares its place with what is only there afterwards;
- the instructions go to an array function by function, so the list only holds
  the one being parsed; a table of the labels alone finds the jumps;
- a constant is copied before each use only for who may change it (a unary
  operator, or a function that translates a name on each call); the others read
  the constant itself. Once the names are translated, each value is kept once
  per script, in one array, and its instructions go (`Interpreter_Finish()`);
- the instructions that do nothing once compiled (scopes, empty ones, values
  dropped: about a third) are left out, and the jumps moved to match;
- a call's parameters are one block, not a list and an array;
- the parser (1 KB per script) goes when its script is compiled;
- the model's text goes before its script is parsed, and the text its script is
  made in grows with it (it took twice the model's text, 34 KB in one block,
  for 1 or 2 KB of script).

A level's spawn entries (348 bytes each) are now asked for one by one: the
level's block kept room for 200, 68 of its 88 KB, and most levels have 30 or
40. With that, `LEVEL_MAX_SPAWNS` is 600 again, as in OpenBOR.

Highest heap on the PC (64 bits: the pointers weigh double):

| Game | Before | After |
| --- | --- | --- |
| Masters of the Universe, first part | 1,848 KB | 1,122 KB |
| Golden Axe remake, first level (blend tables in the image) | 2,179 KB | 1,200 KB |

Between two levels the heap has room but not in one piece. Three changes:

- a scene is drawn right on the screen, not on a second one of 75 KB
  (`playgif()`): the same pictures, checked against the released engine;
- the small blocks that spill into the big blocks' heap take the end of a free
  block, so its room stays in one piece (`ob_heap.c`, `take_end()`);
- TLSF rounds a request up to its next size class and did not see that the 75 KB
  one screen had left was enough for the next (`take_same_class()`).

## Blend tables in the image (branch `script-memory`)

Each palette's shadows and transparencies need a table of 64 KB for every kind
of blending used: the Golden Axe remake had three in RAM, two of them for
palettes its first level may change to. `openbor_mkimage -t` (`prepare.py
--tables`) makes them on the PC, one per palette (backgrounds and `palette`
lines) and kind (`blendfx`, or the alphas the texts name), and
`create_blending_tables()` takes a table from the image when it is there, by
two hashes of the palette. It also saves the 300 ms each one takes to make.
Older cores ignore these entries; images made without `-t` do not change.

Address Sanitizer found, on the way, an old fault of the engine: the default
animations of the attack types (`data.c`) had one entry less than `MAX_ATKS`,
so 60 bytes were given and 64 read. The missing one, `ATK_ITEM`, is there now.

Masters of the Universe found another: `openborconstant("ANI_FREESPECIAL")`,
the first special without its number, was not understood (OpenBOR takes it),
so the script's next call failed and the game closed when Skeletor tried that
attack. `openbor_transconst()` takes it now.

And a third: `saveScriptFile()` wrote the indexed variables starting after as
many as there were global ones, reading past their block, and `loadScriptFile()`
read one global too many and took a text or a pointer of another run as good.

The same pictures as the released engine in twelve games (every 150 frames of
3,000), with 28 to 82 KB less at the peak on the PC; Address Sanitizer finds
nothing in Golden Axe from its first level to the castle.

Two faults that only the console shows, found with the Golden Axe remake:

- `defense all`, `defense normalN` and `offense` the same: the command's number
  was kept in an enum, which is one unsigned byte on ARM, so "not found" (-1)
  was 255 and passed for good. The console wrote about 1 KB past the
  character's tables, over whatever was there, and the order had no effect.
  `-Wtype-limits` names such comparisons; there were no others that matter.
- Unloading a character called itself once per animation in the game's list, 16
  bytes of stack each. It is one loop now.
