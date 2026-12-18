# Heap use of Beats of Rage on the PC runner (2026-12-18)

Engine: rofl0r 3.0 fork as vendored. Pack: BOR 1.0029 `BOR.PAK`
(normalised with `tools/paknorm.py`). Run: `openbor_pc_heapprof`
(`make -f port/pc/Makefile HEAPPROF=1`), 5000 frames through the menus,
character select and level 1 (`build/run/pc/input_play2.txt`).
x86-64, so pointer-heavy structures are larger than on the Cortex-M7.

Peak live heap: 7.77 MB counted by the profiler. (The plain build's
mallinfo figure, 4.44 MB, misses glibc's mmap'd large blocks: use the
profiler.) Top call sites at the profiler's peak:

| Bytes | Site | What it is | On the console |
|---:|---|---|---|
| 3,145,792 | `filecache_init` | read-ahead cache for packs on CD/SD | drop: pack data lives in flash |
| 1,977,728 | `loadsprite` | decoded 8-bit sprites | pre-decode into flash, keep pointers |
| 345,000 | `alloc_ent` | entity pool (MAX_ENTS × sizeof(entity)) | lower MAX_ENTS; ~1.8 K each on ARM |
| 311,208 | `loadwave` | sound effects (PCM) | play from flash |
| 283,888 | `load_level` | level background/layers | flash if 8-bit, else RAM per level |
| 262,144 | `sound_init` | mixer buffers | size for 1 channel group at 32 kHz |
| 255,075 | `loadsprite2` | sprites loaded as bitmaps (icons, panels) | flash |
| 154,858 | `font_load` | fonts | flash |
| 131,072 | `sound_open_adpcm` | music stream buffer | smaller buffer |
| 114,688 | `Script_Global_Init` | script globals table | shrink (BOR has no scripts) |
| 99,068 | `allocscreen` | 320×240 8-bit screens | RAM (needed) |
| 82,656 | `alloc_script` | per-entity script slots | shrink / lazy |
| 71,680 | `pak_init` | pack read buffers | drop with flash packs |
| 131,072 | `palette_table_*` | blend tables (2 × 64 K) | flash or on demand |

Everything above the line of "needed in RAM" is either a cache we do not
need, asset data that can be pre-decoded into flash by the PC pack tool,
or a fixed pool that can be sized down. What must stay in RAM for BOR is
roughly: screens (~100 K), entities (~100-150 K on ARM with a smaller
pool), models/animations metadata (tens of K), level state and mixer
buffers. That supports the plan in `version-study.md`: a PC tool that
turns the pack into a flash image, and the engine reading sprites,
sounds and fonts from flash.

## Update: pack read cache dropped (same day)

`openpackfile()` always switches back to the uncached readers, so the
3 MB `filecache` that `pak_init()` sets up is never read from. The GNW
build now skips `pak_init()` (marked `GNW` edit in packfile.c). BOR still
plays the same; profiler peak 7.77 MB -> 4.55 MB. Next largest: decoded
sprites (~2.2 MB with `loadsprite2`), which the flash pack tool will
take out of RAM.

Next RAM cuts, not done yet because the PC runner does not check sound
output: `mixbuf` in soundmix.c is `SB_BUFFER_SIZE*8` (256 K here) and
music is `MUSIC_NUM_BUFFERS` (4) × `MUSIC_BUF_SIZE` (16 K samples) × 2 B
plus an 8 K ADPCM input buffer. Both can shrink once the console's audio
callback size is fixed; verify by dumping the mixed PCM on the PC first.

## Update: sound buffers (2026-12-18, evening)

The PC runner now pulls one frame of sound per flip through
`update_sample()`, as the console will, and `OPENBOR_WAV=<file>` writes
it out (44.1 kHz 16-bit stereo, BOR's default). With that as the check:

- `mixbuf`: 256 K -> 8 K (`GNW_MIX_MAX_VALUES` 2048; a frame is 1470).
- music: 4 × 16 K samples -> 4 × 4 K (`GNW_MUSIC_BUF_SIZE`), 128 K + 8 K
  -> 32 K + 2 K. The WAV of 5000 frames of BOR (`input_play3.txt`) is
  byte-identical at 16 K, 4 K, 2 K and 1 K; 4 K keeps ~11 frames ahead
  for frames that run late on the console.

Profiler peak: 4.55 MB -> 4.19 MB.
