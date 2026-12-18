# Does Beats of Rage fit on the console?

**Not yet.** Measured under gwemu with the console build (arm-none-eabi-gcc
15.2, `-Os`), BOR boots, draws its first frame and then runs out of heap
while it loads the five characters it keeps loaded from the start. That is
before the title screen and before any level. The plan below finds about
1.1 MB of cuts. That would bring level 1 to roughly 650–700 KB against an
800 KB heap. The plan is not done yet, and that estimate is not measured.

Run of 2026-12-18, firmware `8080bb1f` (DosAT's gwemu build). The pack is
`BOR.PAK` with names made lower case (`tools/paknorm.py`). The sprite image
holds the characters level 1 uses (2.4 MB; how it was made is at the end).

## The memory there is

| Where | Size | What it holds |
|---|---:|---|
| RAM_EMU (AXI) | 724 KB | core code 8.2 K, data 5.9 K, bss 136.2 K; the rest is heap: **572 KB** |
| DTCM | 104 KB free | heap: **102 KB** |
| AHB SRAM | 79 KB free | heap: **67 KB** (12 K left for the firmware's flash-cache table) |
| ITCM | 64 KB | the sprite blitter and pixel copies, 5.6 KB; the rest is heap: **58 KB** |
| **Heap, total** | **819,728 B** | TLSF over the four regions (`ob_heap.c`) |
| Flash (cache) | – | engine code 330 KB (`openbor.ro`); sprite image (5.9 MB for all of BOR) |

The firmware reports these numbers itself at start (`openbor: heap 572 KB +
DTCM 102 KB ...`). The heap is four separate regions, and the largest is
572 KB. The 77 KB screen and any larger block must fit in that one.

The biggest items in `.bss` (136 KB in all) are `queue` 36,000 (the sprite
queue), `fonts` 16,416, `sampledata` 10,240, two script code stacks of
8,192, the sound ring 8,192, and several of 4,096.

## What happened (gwemu, measured)

| Time | Heap in use | Engine |
|---:|---:|---|
| t+8 s | 330–385 KB | menu.txt, fonts, sounds loaded |
| t+12 s | 541 KB (peak 596 KB) | first frame drawn; "Loading models" |
| t+16 s | 691–697 KB | Flash loaded, Kula loading |
| t+20 s | **793 KB** | out of memory: 12,288 B asked; 25 KB free, but the largest free block is 1.4 KB |

The normal build fails in `setDrawMethod` (`assert m != NULL`) while it
loads Max, the third character. Its peak is 794,108 B.

### Live heap by caller when it failed (ARM, measured)

These numbers are from the measuring build (`make EXTRA_DEFS=-DOB_HEAP_SITES`),
which keeps a table of live bytes per calling function. Its own 8-byte header
on each block makes it fail one model earlier.

| Live bytes | Blocks | Caller | What it is |
|---:|---:|---|---|
| 274,782 | 19 | `sound_alloc_sample` | sound effects, PCM in RAM |
| 145,570 | 1,024 | `font_load` | 4 fonts × 256 glyphs, decoded to RAM sprites |
| 106,496 | 1 | `Script_Global_Init` | script global variable table (BOR has no scripts) |
| 76,822 | 1 | `allocscreen` | the 320×240 8-bit screen |
| 15,223 | 1 | `load_cached_model` | the model being read (text) |
| ~45,000 | ~2,200 | `List_*`, `strdup` | name lists, hash tables, sprite file names |
| ~40,000 | ~700 | `addframe`, `alloc_anim`, `loadsprite`, `init_model` | 2–3 models' animations and sprite headers |
| ~45,000 | – | the rest | |
| **749,262** | **5,134** | | |

## What level 1 would add (not reached)

These sizes come from the ARM compiler (`sizeof` in an ARM build), not from
a run. The background bitmaps use the PC profile's figure, which is pixel
data and so the same size on ARM.

| Item | ARM size | Note |
|---|---:|---|
| entity pool: `MAX_ENTS` 150 × 1,780 B | ~270 KB | allocated all at once at the first level |
| `s_level` | 265,040 | `spawnpoints[600]` × 348 B = 208,800; `palettes[40]` × 1 K = 40,960 |
| level backgrounds and panels (`loadsprite2`, `loadfrontpanel`) | ~290 KB | data/bgs is not in the sprite image yet |
| blend tables | 131,072 | two 64 K palette tables |
| the 2 other start-up models and level 1's enemies | ~60 KB | headers and lists; their pixels are in flash |

Level 1 would need roughly **1.75 MB** as things are, against **0.8 MB**.

## What to take out or move, and what each saves

| # | Change | Saves | How |
|---|---|---:|---|
| 1 | Sound effects into the flash image | **~275 KB** (measured) | `mkimage` stores each WAV's PCM. `loadwave` points `sampleptr` into flash instead of `malloc` + read. The mixer only reads it. |
| 2 | Fonts into the flash image | **~140 KB** (measured 146) | `mkimage` encodes the glyph sprites as `font_load` cuts them. `font_load` takes them from flash like `loadsprite` does. |
| 3 | Script globals only when a mod has scripts | **~105 KB** (measured 106) | Allocate on first use, or size the table from the mod's scripts. BOR has none. |
| 4 | `LEVEL_MAX_SPAWNS` 600 → 200 | **139 KB** (computed) | BOR's largest level has 166 spawns (`data/extra.txt`). Better still, allocate `spawnpoints` per level for the count read. |
| 5 | `LEVEL_MAX_PALETTES` 40 → 4 | **36 KB** (computed) | BOR's levels use none. |
| 6 | `MAX_ENTS` 150 → 64 | **~150 KB** (computed) | BOR rarely has more than ~30 at once. Watch for the limit in `spawn` instead of silently dropping. |
| 7 | Backgrounds and panels into the flash image | **~250 KB** (PC profile) | `mkimage` without `-x data/bgs/`: the background is drawn from a sprite or bitmap in flash. The image grows by about 1 MB. |
| 8 | Blend tables on demand | **up to 128 KB** | BOR draws no alpha in most scenes. Build a table on its first use, or precompute it into the image (palettes are fixed per mod). |
| 9 | Sprite names from the image | ~10–20 KB | `strdup` of the file name in `loadsprite`: point at the image's name instead. |
| | **Total** | **~1.1–1.2 MB** | |

1–5 are small changes and give back 695 KB. That alone takes the start-up
phase from 794 KB to about 100 KB plus the models. 6–8 are needed for the
first level. After all of them, level 1 is around 650–700 KB against
800 KB. That leaves a margin that fragmentation across the four regions
will eat into. It has to be measured again in gwemu once the changes are
in.

## Other findings from this run

- **Opening a file in the pack read the pack's whole directory off the
  card, every time.** That is about 1,750 entries of 268 bytes each through
  FatFs. The sprite image now carries the pack's directory: 1,753 entries,
  76 KB of flash. `openPackfile` looks a file up there and seeks straight to
  it. The 200 PC frames compared are identical with and without it.
- **Every open seeks into a 62 MB file.** FatFs then walks the file's
  cluster chain from its first cluster. On a card with 1 KB clusters
  (mformat's FAT32 default at 128 MB) that is 61,000 links per open, and
  loading crawled. With 16 KB clusters it is 3,900. A real card has 16–32 KB
  clusters. The test card is now FAT16 with 16 KB clusters
  (`tools/gwemu_card.py`).
- **Caching the sprite image into flash** takes the firmware longer than a
  60-second gwemu run for the full 5.9 MB image. A 2.4 MB image (level 1's
  characters) caches in about 30 s. The run directory then keeps the
  flash and the card, so the next run starts with the cache in place.
- `putchar` was calling itself: GCC turns `printf("%c", c)` into
  `putchar(c)`. It is fixed.

## How this was measured

```
# PC: the image for level 1 (the 5 start-up characters and level 1's)
build/run/pc/openbor_mkimage bor.pak bor_l1.gnw -x data/scenes/ -x data/bgs/ \
    -x data/chars/<each other character>/ ...
# the card: core, openbor.ro, the pack, its image, a CONFIG that starts it
tools/gwemu_card.py build/run/gwemu/sd_bor.img bor.pak bor_l1.gnw
# gwemu, DosAT's probe (58 s timeline)
probe.py --target gwemu --retrogo --keep-temp --firmware-dir <fw with the cached extflash> \
    --sd <card> --elf port/gnw/build/openbor_core.elf --timeline timelines/boot-title.tl \
    --watch ob_stage,ob_frames,ob_heap_used,ob_heap_peak,ob_heap_fails,ob_heap_fail_size \
    --bytes-save ob_heap_sites:1536:sites.bin
```

Probe globals:

- `ob_stage`: the step last finished: 1 entry, 2 heap set up (the code is being cached), 3 code cached (the image is being cached), 4 image attached, 5 the engine is running.
- `ob_frames`.
- `ob_heap_*`: kept live on every allocation.
- `ob_io_opens`, `ob_io_reads`, `ob_io_bytes`, `ob_io_seeks`.
- `ob_heap_sites`: the measuring build only.
