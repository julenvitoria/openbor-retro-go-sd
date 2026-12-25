# Does Beats of Rage fit on the console?

**Level 1 now runs under gwemu.** With the console build (arm-none-eabi-gcc
15.2, `-Os`), BOR boots, plays its intro, shows the title and the character
select, loads level 1 and plays it: Kula walks right and fights the first
enemies. The heap peaks at **768,092 B of 819,728 B**, so about 50 KB is
left in level 1. Not yet tested: the other levels, a whole playthrough, and
the real console.

Runs of 2026-12-18/19 with firmware `8080bb1f` (DosAT's gwemu build). The
pack is `BOR.PAK` with names made lower case (`tools/paknorm.py`). The flash
image (3.9 MB) holds what level 1 uses: the five start-up characters, level
1's enemies and items, the street backgrounds, the fonts, every WAV and
every text file. How it was made is at the end.

## The memory there is

| Where | Size | What it holds |
|---|---:|---|
| RAM_EMU (AXI) | 724 KB | core code 8.2 K, data 5.9 K, bss 136.2 K; the rest is heap: **572 KB** |
| DTCM | 104 KB free | heap: **102 KB** |
| AHB SRAM | 79 KB free | heap: **67 KB** (12 K left for the firmware's flash-cache table) |
| ITCM | 64 KB | the sprite blitter and pixel copies, 5.6 KB; the rest is heap: **58 KB** |
| **Heap, total** | **819,728 B** | two TLSF heaps over the four regions (`ob_heap.c`) |
| Flash (cache) | 61.2 MB of 64 | engine code 333 KB (`openbor.ro`); the image (10.6 MB for all of BOR) |

The heap is split in two. Blocks of 16 KB or more go in the top 400 KB of
RAM_EMU: the screens, the level and the blend tables, 64–90 KB each.
Everything else goes in the rest of RAM_EMU, in DTCM, AHB and ITCM. When
one side is full, a block goes to the other. With one heap, the models'
thousands of small blocks cut the free space into pieces. Level 1 then
failed to get 88 KB in one block while 120 KB was free.

The flash cache is one ring shared by every core. A file takes one piece of
it, and the firmware never writes over a file it has handed out in the same
boot. So the image is cached first and `openbor.ro` after it. With
`openbor.ro` first, it could land in the middle of the ring and leave no piece
big enough for the 56.9 MB image of A Tale of Vengeance, which was then
refused with "bad sprite image" (console, 2026-12-24).

That is for an image in one piece. One cut by `tools/pakchunks.py` (format 5)
goes to the flash a piece at a time, 0.5 to 1 MB each, with `openbor.ro`
first; no big room is needed, and what a level lacks is found out before it
starts:

- `gnw_image_open` brings the first pieces when the game is opened;
  `gnw_image_want` those of a character (`load_cached_model`) or a level
  (`load_level`), from the list the image carries. `gnw_image_at`, which every
  use of the image goes through, brings what none of them foresaw, in the
  middle of the game if need be.
- Each piece is a blob of the firmware's cache (`store_data_begin`, `_append`,
  `_finish`) called `openbor/<image's id>/<piece>/<copy>`. The index does not
  say whether a copy was cut short by switching the console off, nor whether
  another one that was cut short went over it: so the CRC-32 of a piece is
  checked the first time it is used in each session (about 40 ms per MB), and a
  bad one is copied again under the next name.
- Pieces take whole 64 KB blocks, and start on one: the chip erases them in one
  go. What the last file of another core left of a block is passed over.
- A firmware without those calls gets the file whole, as before; the lookup
  works the same on it.
- A save slot carries the pieces it points into and those of its level. A load
  brings them first; then each word that pointed into a piece is moved to where
  that piece is now.
- On the PC each piece goes to a place of its own with nothing readable around
  it, so a read outside a piece stops the program (`port/pc/pc_platform.c`).

A game just copied to the flash can be read wrong at first. It happened three
times on 2026-12-24, in some fifty copies on the console. Night Slashers X was
refused although the flash, read back with the probe, held a right copy, and
the next start took it. The first read of Mortal Kombat Unlimited gave the
header of A Tale of Vengeance, and that of Splatterhouse 3 the header of
Battletoads: each time, the game that was at that address before. Once the
CPU's caches had been emptied, the same reads were right, and both games went
on. What leaves the old data there is not known yet: in gwemu no instruction
reads that place before the copy ends. The core empties both caches after every
file the firmware hands out, and looks at the image's header again before it
refuses it.

## On the console (2026-12-19, measured)

These figures are from the first runs on real hardware, made with
`tools/bor_console.py`. The pack was the slim one (title and level 1 only) and
the image was the level-1 image.

| Point | fps | Heap in use (peak) | Note |
|---|---:|---:|---|
| boot to the engine running | | | 26 s the first time (copying the cold code and the image to flash), then 1.5 s |
| title and menus | 46 | 737 KB (742 KB) | 8 sound underruns; one 8 KB block refused (see below) |
| level 1 loaded | | | 25 s from boot, with GAME pressed through the menus |
| level 1, walking and fighting | **55.6** | 737 KB (742 KB) | 2 underruns in 40 s; no card reads |

The level plays at nearly 60 fps with enemies on screen. Sampling the PC with
the CPU running, the time in level 1 goes to:

- outside the core, 37 %: firmware code, mostly the wait for the LCD swap;
- `memcpy`, 32 %: copying the 8-bit screen;
- `blit`, 10 %;
- `putsprite_8`, 9 %;
- `update_sample`, 2 %.

The first runs were reset by the firmware's watchdog (WWDG1, about 240 ms with
no refresh). The firmware shows the error and restarts BOR. Two places run
longer than that without drawing a frame or reading the card:

- building a blend table: 64 K `palette_find` calls, about 300 ms;
- loading a model from flash.

The fix: `palette.c` refreshes the watchdog once per table row, and
`malloc`/`calloc`/`realloc` and the flash read in `packfile.c` refresh it on
every call. The window is 127, so refreshing often is safe. PC frames are
unchanged.

Two messages are not problems of the port:

- `data/sounds/go.wav` and `block.wav` fail to load because the BOR pack
  does not have them. The engine loads a list of default sounds, and BOR
  ships neither file; OpenBOR on the PC prints the same message.
- The 8 KB refused in the menus was a music buffer (the intro music does not
  fit). Its error path leaked the buffers it had taken; it now frees them.

### Game over (fixed)

Two of five long runs restarted after a game over. The firmware's log showed
the title's 75 KB background refused (113 KB free, the largest piece 40 KB)
and then `loadscreen`'s assert. The heap was fragmented:

- the level block (88 KB) and the background's blend tables (64 KB each,
  two in level 1) stay allocated from one level to the next;
- after a game they sat where the menus had their full screens;
- a second game then found no 88 KB, then no 64 KB, in one piece.

Now, when a game ends, the level block and the blend tables are given back.
Before a level takes its big blocks, the menus' background and tables go
first. `loadscreen` reuses a screen of the same size instead of freeing it
first. In gwemu, End Game → GAME OVER → hall of fame → title → a new game
into level 1 refuses nothing; the heap is back to 550 KB at the title, as on
the first boot. (`bor_console.py --endgame 10 --segunda 5`.)

On the console (17:07–17:16, volume 0):

- 170 s of play: the game was lost, back to the title, and two new games
  started and loaded level 1. No restart; the heap went back to 711 KB.
- End Game → title → a second game: level 1 at 60 fps, no refusal but one.
- That one, in every game after the first: the level's music (8 KB) does
  not find a piece large enough (50 KB free, largest 6 KB), so those games
  play without music.
- PC and LR samples in the level (16, 0.4 s apart): 9 in the firmware's
  frame wait, `memcpy` called by `putsprite_8` 3 times and by `blit` once.
  The 30 % in `memcpy` is mostly sprites copied from the flash image, not
  the screen copy.
- Keeping the sound ring three frames ahead instead of two (branch
  `audio-3-frames`) gave 2 underruns in 120 s of level, as before: not
  merged.

### The other levels (PC, measured)

A test build can start a game at any level (`GNW_FIRST_LEVEL`). On the PC all
14 parts of the Easy set load and play with the full sprite image. Their
memory peak at load, against level 1 (the PC's heap is larger, so only the
difference counts):

| Level | Peak vs 1a | Fits the console's ~40 KB margin? |
|---|---:|---|
| 1b, 4b | −35 to −41 KB | yes |
| 2, 3a, 4a, 5a, 1c, 6b | −29 to +18 KB | yes |
| 3c | +61 KB | no |
| 6c | +93 KB | no |
| 5b | +169 KB | no |
| 6a | +206 KB | no |

**Since then:** each enemy's model is loaded when it
first appears and freed when nothing uses it. Up to 10 unused ones stay
loaded, and the one spawned least recently goes first. Its sprites go with it
unless another model shares them. Walking each Easy part whole on the PC
(`OB_LEVEL`, `OB_KILL=240`, `OB_CHEATS=1`, heap profiler), the peak is at most
925 KiB (3c). Before, level 1a alone needed 988 KiB at load by the same
measure, and that fits on the console:

| Part | 1a | 1b | 1c | 2 | 3a | 3b | 3c | 4a | 4b | 5a | 5b | 6a | 6b | 6c |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Peak, KiB | 911 | 870 | 870 | 862 | 905 | 910 | 925 | 855 | 859 | 873 | 876 | 897 | 903 | 846 |

In gwemu, level 1,
End Game, the title and a second game refuse nothing, and the title needs
491 KB instead of 550. On the console (20:04–20:11, volume 0, level-1 image):

- 170 s of level 1 to the game over and the hall of fame: 58.5 fps, no
  refusal. The menus' 8 KB music refusal is gone too (676 KB in use there
  instead of 711).
- End Game, the title, then 60 s of a second game: 60 fps, its enemies
  loaded as they came, no refusal (the level music no longer fails to load
  in a later game; at volume 0 it was not heard).
- No stretch without a frame in the level as long as the sampling's 0.25 s:
  loading a model mid-level does not show at that resolution. A model loaded in the middle of a level stops the
picture until it is in; gwemu cannot say for how long. Level 6a was not run
in gwemu: its 6.6 MB image takes the emulated firmware about 100 s to cache,
and the cache starts again from zero on every run.

The difference is the characters, not the scenery: the backgrounds and
panels are sprites read from flash. Level 6a brings more kinds of enemy, and
their models grow `addframe` (+28 KB), `loadsprite` (+25 KB +12 KB),
`alloc_anim` (+23 KB), `prepare_sprite_map` (+16 KB) and `init_model`
(+29 KB). Those levels need the model data made smaller, or models unloaded
between levels.

## Where it stands (gwemu, measured)

| Point | Heap in use | Note |
|---|---:|---|
| start-up models loaded | 486 KB | 5 characters, fonts, sounds |
| title and menus | 521–598 KB | intro scenes play (`playgif` takes a third screen) |
| level 1 loaded, playing | **763 KB** (peak **768 KB**) | no refusals; enemies fought |

Before tonight's cuts, the engine ran out of heap at 794 KB. That happened
while it loaded the third of its five start-up characters, before the title.

### Live heap by caller in level 1 (ARM, measured)

These figures come from the measuring build (`make EXTRA_DEFS=-DOB_HEAP_SITES`),
taken while level 1 loads. Its own 8-byte header on each of 7,547 blocks
adds about 60 KB to the total.

| Live bytes | Blocks | Caller | What it is |
|---:|---:|---|---|
| 153,644 | 2 | `allocscreen` | the 320×240 screen and the level background |
| 88,112 | 1 | `load_level` | `s_level` (200 spawn points × 348 B) |
| 85,440 | 48 | `alloc_ent` | the entity pool, plus ~512 B of arrays per entity |
| 65,536 | 1 | `palette_table_multiply` | shadows' blend table (level 1 adds a second one, *screen*) |
| 32,768 | 4 | `font_load_image` | 4 × 256 glyph headers; the pixels are in flash |
| 22,320 | 93 | `alloc_anim` | animations of the loaded models |
| 20,832 | 1,302 | `alloc_script` | per-entity script slots |
| 20,016 | 556 | `addframe` | frame data |
| 19,306 | 850 | `strdup` | names |
| 18,432 | 1 | `prepare_sprite_map` | |
| 16,768 | 524 | `loadsprite` | sprite headers; the pixels are in flash |
| ~170,000 | ~3,600 | the rest | lists, hash tables, models |
| **715,306** | **7,547** | | |

## What was done, and what each gave back

| # | Change | Saves | How |
|---|---|---:|---|
| 1 | Sound effects into the flash image | **275 KB** | `mkimage` keeps each WAV whole. `loadwave` points `sampleptr` at it; the mixer only reads it. |
| 2 | Fonts into the flash image | **113 KB** (146 → 33) | `mkimage` cuts and encodes the glyphs as `font_load` does. `font_load` builds 256 headers in one block that point into flash. |
| 3 | `MAX_GLOBAL_VAR` 2048 → 64 | **103 KB** | BOR has no scripts. A mod that needs more sets `maxglobalvars` in `data/script.txt`. |
| 4 | `LEVEL_MAX_SPAWNS` 600 → 200 | **139 KB** | BOR's largest level has 166 spawns. |
| 5 | `LEVEL_MAX_PALETTES` 40 → 4 | **36 KB** | BOR's levels use none. |
| 6 | `MAX_ENTS` 150 → 48 | **~250 KB** | About 2.5 KB each with their arrays and script slots. BOR rarely has 30 at once. |
| 7 | Panels and front panels into the flash image | **~250 KB** (PC profile) | `loadsprite2` and `loadfrontpanel` take them from the image, like `loadsprite`. |
| 8 | Blend tables rebuilt in place | fragmentation | The tables are no longer freed and asked for again at each level. Each is still 64 KB of RAM. |
| 9 | `s_level` kept for the next level | fragmentation | It is one 88 KB block (20 KB without the spawn entries, see engine-base.md). |
| 10 | Two heaps, big and small blocks apart | fragmentation | See above. |

Two more changes were needed to reach the level:

- **Text from the flash image.** `mkimage` also keeps every `.txt` whole
  (272 KB for BOR). `openPackfile` reads such a file with `memcpy` from
  flash instead of from the card. Loading level 1 dropped from more than
  15 s to a few seconds in gwemu. That will also help on the console.
- **`-fsigned-char`.** The engine was written for x86, where `char` is
  signed. On ARM it is not, so the -1 in `spawnplayer_count` (a `char`)
  became 255. The player was then never spawned: "unable to spawn player".
  The whole core is now built with signed `char`.

The PC runner checks every change. 5,000 frames of BOR with the same input
give the same picture with and without the image, frame for frame. The
audio matches too.

## What is left, if more room is needed

| Change | Would save | Note |
|---|---:|---|
| Blend tables precomputed into the image | 64–128 KB per level | A table depends on the palette, and BOR has about 16 background palettes. At 2 tables each that is about 2 MB of flash. |
| Level background bitmap in flash | 77 KB | The engine writes to that screen (`clearscreen`, `loadscreen`), so a flash copy needs care. |
| Sprite names from the image | 10–20 KB | `strdup` of each file name in `loadsprite`. |

Other levels load other enemies. A boss level with larger models may need
more than the 50 KB that level 1 leaves free.

## Other findings

- **gwemu runs in real time.** When the PC is busy, the run gets further
  in 58 s or less far. `timelines/boot-level1.tl` presses GAME every 2 s
  until 20 s, then walks right and attacks.
- **Engine errors are shown on the screen.** `borShutdown` with an error
  prints the message and shows it, and waits for B. Before, the engine went
  back to the launcher, and the warm reset wiped the log.
- **Opening a file in the pack** read the pack's whole directory off the
  card each time. The image now carries the directory (1,753 entries,
  76 KB), and `openPackfile` seeks straight to the file.
- **Cluster size.** On a card with 1 KB clusters, every open walked 61,000
  FAT links. The test card is FAT16 with 16 KB clusters
  (`tools/gwemu_card.py`). A real card has 16–32 KB clusters.
- **Caching the image into flash** goes at about 60 KB/s in gwemu. A
  3.9 MB image takes two 58-second runs. The run directory then keeps the
  flash and the card, so the next run starts with the cache in place.

## How this was measured

```
# PC: the image for level 1: the start-up characters, level 1's, the street
build/run/pc/openbor_mkimage bor.pak bor_gw2.gnw -x data/scenes/ \
    -x data/chars/<each other character>/ -x data/bgs/<each other set>/ ...
# the card: core, openbor.ro, the pack, its image, a CONFIG that starts it
tools/gwemu_card.py build/run/gwemu/sd_bor.img bor.pak bor_gw2.gnw
# gwemu, DosAT's probe (58 s): tools/gwemu_probe.sh wraps probe.py
TL=boot-level1 tools/gwemu_probe.sh NAME [--bytes-save ob_heap_sites:1536:sites.bin]
```

Probe globals:

- `ob_stage`: the step last finished: 1 entry, 2 heap set up (the code is being cached), 3 code cached (the image is being cached), 4 image attached, 5 the engine is running.
- `ob_frames`.
- `ob_heap_*`: kept live on every allocation.
- `ob_io_opens`, `ob_io_reads`, `ob_io_bytes`, `ob_io_seeks`.
- `ob_heap_sites`: the measuring build only.

A refused allocation prints who asked for it, along with the largest free
block in each heap.
