# Preparing a game

**English** | [Español](preparing.es.md)

Back to the [README](../README.md). Without installing anything, in the browser:
[G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/).

- [On a PC with Linux](#on-a-pc-with-linux)
- [Options](#options)
- [Step by step, one tool at a time](#step-by-step-one-tool-at-a-time)
- [Images from an older version](#images-from-an-older-version)

## On a PC with Linux

You need `openbor-tools-linux-x86_64.zip`, from the
[latest release](https://github.com/julenvitoria/openbor-retro-go-sd/releases), and a
PC with Linux (x86-64, with glibc 2.34 or later, as Ubuntu 22.04 has) and
Python 3, with libpng, libvorbisfile and zlib; and Python's Pillow, if you want
covers. On Ubuntu and Debian this installs what is missing:

    sudo apt install python3 libpng16-16 libvorbisfile3 zlib1g python3-pil

Unzip the tools and, from their folder:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

`--name` is what the console's list shows. It leaves a folder called `card`:
copy what is inside to the root of the SD card.

```
/roms/openbor/Beats of Rage.pak     the game
/roms/openbor/Beats of Rage.gnw     its image: always with that .pak
/covers/openbor/Beats of Rage.img   its cover
```

A game that cannot work on the console is refused, with the reason.

## Options

For when they are needed. The table of [games tried](games.md#the-table) says
which ones each game was prepared with; for one that is not there, begin with
`--slim --lazy`:

- `--slim` leaves out what the game carries and never uses: a smaller file.
- `--lazy`, if the game closes with "out of memory". Many read all their
  characters at the start; with it, those of a stage are read when it loads, as
  many as fit, and the rest when they first appear.
- `--tables`, if it still closes: the tables for shadows and transparencies go
  in the image, not in the console's memory.
- `--share`, for a game whose characters carry long scripts: they use one copy
  of them. It needs the core 0.1.11 or later.

A game whose effects were recorded so low that its music covers them (Sailor
Moon, Hyper Duel) gets them louder, with nothing to ask for, and so do its songs
much lower than the others.

## Step by step, one tool at a time

`prepare.py` does all of this in one go, as above; this is what
it does, one tool at a time. The tools are in the release's
`openbor-tools-linux-x86_64.zip`, or are built with
`make -f port/pc/Makefile mkimage pakmusic`.

1. Normalise the pack's names (old packs store `DATA\SPRITES\X.GIF`; the
   engine looks for `data/sprites/x.gif`):

       python3 paknorm.py BOR.PAK bor.pak

2. Optional: leave out what the console does not need, to save card space
   and copy time. `--unused` drops the music, scenes, characters and
   backgrounds that nothing in the game names: half of BoR Xtra's 132 MB
   belongs to another edition of it. `--drop` drops what you choose, for
   example the story scenes of Double Dragon Advance:

       python3 pakslim.py borx.pak borx_slim.pak --unused
       python3 pakslim.py dda.pak dda_slim.pak --drop data/scenes/

   Keep the original pack: `--unused` does not see a name that a script
   puts together while the game runs.

3. Only for games whose music is Ogg (`data/music/*.ogg`, as in Double
   Dragon 3): convert it to the engine's own format. The console has no
   memory for an Ogg decoder, so without this step the game has no music.
   Nothing else in the pack changes, and packs without Ogg do not need it:

       ./openbor_pakmusic dd3.pak dd3_music.pak

4. Only for games that run out of memory because their characters carry long
   scripts (Hyper Duel): make the characters share them. The game does the
   same; it needs the core 0.1.11 or later:

       python3 pakshare.py hyper.pak hyper_shared.pak

5. Make the sprite image from the pack you will copy (its directory holds
   that pack's offsets, so remake it whenever the pack changes):

       ./openbor_mkimage bor.pak bor.gnw

6. Cut the image in pieces, so that only what each stage needs is copied to
   the console's flash:

       python3 pakchunks.py bor.pak bor.gnw

7. Copy `bor.pak` and `bor.gnw` to `/roms/openbor/`.

8. Optional: a cover for the launcher, made from the game's title screen
   (needs Python's Pillow). Copy it to `/covers/openbor/`, with the pack's
   name:

       python3 pakcover.py bor.pak bor.img

## Images from an older version

An image made with the tools of an older version, in one piece, still works:
all of it is copied to the console's flash at the first launch ("Caching game
file"). To have it copied in pieces, do step 6 with the pack that is on the
card; it takes a second. A core before v0.1.8 does not know the images in
pieces, and says "bad sprite image".

In pieces or not, an image must be under what the firmware leaves free in the
flash: 61 MB on the console used for the tests, which has 64.
