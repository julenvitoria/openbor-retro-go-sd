# Preparing a game, step by step

[Español](preparing.es.md)

`prepare.py` does all of this in one go (see the [README](../README.md)); this
is what it does, one tool at a time. The tools are in the release's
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
