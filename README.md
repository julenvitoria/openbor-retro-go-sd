# OpenBOR for the Game & Watch (retro-go SD)

[Español](README.es.md)

An external core for the retro-go SD firmware that runs OpenBOR games
(modules, `.pak`) on the Nintendo Game & Watch. The engine is rofl0r's
"anallyst edition" of OpenBOR 3.0, based on the official SVN at r3318
(2011); see [docs/engine-base.md](docs/engine-base.md) for what that means
for mods made for later builds.

**Experimental.** Tested on the console with Beats of Rage and Double
Dragon Advance.

## What goes on the card

```
/cores/openbor.bin          the core
/cores/openbor.ro           its read-only data; always with openbor.bin
/roms/openbor/<game>.pak    the game, with normalised names (see below)
/roms/openbor/<game>.gnw    the game's sprite image, made from that .pak
```

The console has about 790 KB of RAM for the engine, so sprites, backgrounds,
fonts and the pack's text files are read from flash: the `.gnw` image holds them
already decoded. The first launch of a game copies its image into the
console's flash ("Caching game file"); later launches with the same image
start sooner.

## Preparing a game (PC, Linux)

The tools are in the release's `openbor-tools-linux-x86_64.zip` (or build
`openbor_mkimage` with `make -f port/pc/Makefile mkimage`; it needs
libpng, libvorbisfile and zlib).

1. Normalise the pack's names (old packs store `DATA\SPRITES\X.GIF`; the
   engine looks for `data/sprites/x.gif`):

       python3 paknorm.py BOR.PAK bor.pak

2. Optional: leave out what the console does not need, to save card space
   and copy time. For example, the story scenes of Double Dragon Advance:

       python3 pakslim.py dda.pak dda_slim.pak --drop data/scenes/

3. Make the sprite image from the pack you will copy (its directory holds
   that pack's offsets, so remake it whenever the pack changes):

       ./openbor_mkimage bor.pak bor.gnw

4. Copy `bor.pak` and `bor.gnw` to `/roms/openbor/`.

## What works and what does not

- Mods for 320×240, 8-bit colour, made for OpenBOR builds up to about
  3.0 build 3400 have the best chance.
- 16/32-bit colour mods (`colourdepth` in `data/video.txt`) and
  high-resolution mods do not fit.
- Encrypted `.spk` packs cannot be read.
- Mods that use script functions added after r3318 stop with an error on
  the screen ([docs/engine-base.md](docs/engine-base.md) lists them).

## Building

- Console core: `make -C port/gnw` (Arm GNU toolchain; the external-core
  SDK in `port/gnw/sdk`) gives `port/gnw/openbor.bin` and `openbor.ro`.
- PC runner and tools: `make -f port/pc/Makefile all`.

## License

The project as a whole is under the GNU General Public License, version 2
([COPYING](COPYING)), because the core links the firmware's external-core
bridge (`port/gnw/sdk`), which is GPL v2. Parts keep their own licences:

- OpenBOR (`third_party/openbor`): BSD 3-clause,
  [third_party/openbor/LICENSE](third_party/openbor/LICENSE).
- TLSF (`third_party/tlsf`): BSD 3-clause, notice in `tlsf.h`.

No game is included: packs, images and ROMs are not part of this
repository or its releases.
