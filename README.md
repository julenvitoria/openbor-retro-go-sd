# OpenBOR for the Game & Watch (retro-go SD)

[Español](README.es.md)

An external core for the retro-go SD firmware that runs OpenBOR games
(modules, `.pak`) on the Nintendo Game & Watch. The engine is rofl0r's
"anallyst edition" of OpenBOR 3.0, based on the official SVN at r3318
(2011); see [docs/engine-base.md](docs/engine-base.md) for what that means
for mods made for later builds.

**Experimental.** The [games tried](#games-tried) so far are listed below.

## What goes on the card

```
/cores/openbor.bin          the core
/cores/openbor.ro           its read-only data; always with openbor.bin
/roms/openbor/<game>.pak    the game, with normalised names (see below)
/roms/openbor/<game>.gnw    the game's sprite image, made from that .pak
/covers/openbor/<game>.img  optional: its cover for the launcher's cover themes
```

The console has about 940 KB of RAM for the engine, so sprites, backgrounds,
fonts and the pack's text files are read from flash: the `.gnw` image holds them
already decoded, cut in pieces of up to 1 MB. Each piece is copied to the
console's flash the first time it is needed, with a bar on the screen: what
every stage uses when the game is opened, a character when you choose it, and
what a stage brings before it starts. What was copied stays there, also with
the console off, and that wait does not come back until other games need the
room: then the oldest is written over, and only that is copied again. Loading
one of RETRO-GO's slots copies first what that moment of the game needs.

An image made with the tools of an older version, in one piece, still works:
all of it is copied at the first launch ("Caching game file"). An older core
does not know the new images. In pieces or not, keep the image under what the
firmware leaves free in the flash: 61 MB on the console used for the tests,
which has 64.

## Buttons

The same in every game until you change them:

| Button | In the game |
| --- | --- |
| Pad | move |
| B | attack 1 |
| A | jump |
| SELECT | attack 2 |
| TIME | attack 3 |
| START | special |
| GAME | Start: begin, continue, and the game's own pause |
| PAUSE/SET | RETRO-GO's menu: its save slots, volume, brightness |

Attack 4 has no button. Many games use only attack 1, jump and special: there
the other attacks do nothing. The Mario console has no START and no SELECT, so
on it the special is TIME, and attacks 2 and 3 have no button either.

In the game's own menus any of them accepts, and GAME closes the pause it
opened.

To change them, in the game's main menu go to Options, Control Options, Setup
Player 1. Choose an action: it says "Press button", and the next button you
press is the one it gets (if another action had it, the two change places). OK
keeps the changes, Cancel leaves them as they were. Each game has its own,
kept on the card. To go back to the table: Options, System Options, Config
Settings, Restore OpenBoR Defaults (it also resets the game's volumes and
other options).

The slots of RETRO-GO's menu belong to the version of the core that made them:
after changing it they do not load, and the game starts from the beginning.
The game's own saves ("Load Game") and records go on.

Up to v0.1.5 the buttons were others. Games you had already played change to
the table by themselves, also those whose buttons you had changed: set them
again if you want them back.

## Preparing a game (PC, Linux)

The tools are in the release's `openbor-tools-linux-x86_64.zip` (or build
`openbor_mkimage` and `openbor_pakmusic` with
`make -f port/pc/Makefile mkimage pakmusic`; they need libpng, libvorbisfile
and zlib). One command does it all:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

It leaves in the folder `card` the game, its image and its cover, in the
folders where they go on the card: copy what is inside to the root of the SD
card. `--name` is what the launcher's list shows. `--slim` also leaves out
what the game carries and never uses (step 2 below). `--lazy` is for a game
that closes with "out of memory": many read all their characters at the start,
and with it each one is read when it first appears. If it still closes, add
`--tables`: the tables for shadows and transparencies go in the image, not in
RAM. A game that does not fit in the console (high resolution, 16/32-bit
colour) is refused with the reason.
The cover needs Python's Pillow; without it, everything else is made.

### Step by step

What `prepare.py` does, one tool at a time:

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

4. Make the sprite image from the pack you will copy (its directory holds
   that pack's offsets, so remake it whenever the pack changes):

       ./openbor_mkimage bor.pak bor.gnw

5. Cut the image in pieces, so that only what each stage needs is copied to
   the console's flash:

       python3 pakchunks.py bor.pak bor.gnw

6. Copy `bor.pak` and `bor.gnw` to `/roms/openbor/`.

7. Optional: a cover for the launcher, made from the game's title screen
   (needs Python's Pillow). Copy it to `/covers/openbor/`, with the pack's
   name:

       python3 pakcover.py bor.pak bor.img

## Games tried

None is included, here or in the releases: look for the `.pak` yourself.

| Game | PC and emulator | Console |
| --- | --- | --- |
| Beats of Rage | whole | whole |
| Double Dragon Advance | whole | whole |
| Double Dragon 3 | whole | whole, music included |
| Rhythm of Destruction | whole | several stages, music included; whole without it |
| Rage of the Streets (Streets of Rage) | whole | whole |
| Teenage Mutant Ninja Turtles | whole | whole |
| Xenozoic Tales (Cadillacs and Dinosaurs) | whole | whole |
| Night Slashers X | whole | whole |
| BoR Xtra | whole | whole |
| Battletoads | whole | whole |
| Knights & Dragons (Tower of Doom, Shadow over Karameikos) | whole | whole |
| Strider | whole | whole |
| Megaman Forever (2022) | whole | whole |
| Golden Axe (remake: nine versions of the story and a duel) | whole | several stages |
| He-Man (Masters of the Universe; a demo with two stages) | whole | whole |
| A Tale of Vengeance | whole | several stages |
| Final Fight Apocalypse | whole | several stages of both its modes |
| Captain Commando and the Avengers | whole | several stages of both its modes |
| Double Dragon Gaiden | whole | several stages |
| Double Dragon Extreme (Double Dragon 1, 2 and X, three versions of each) | whole | several stages |
| Hyper Final Fight 2 | whole | several stages |
| Mortal Kombat Trilogy | whole | several stages of two of its three modes |
| Mortal Kombat Unlimited | whole | several stages |
| Splatterhouse 1, 2 and 3 (three games) | whole | several stages of each |
| Golden Axe: The Curse of Death Adder 3.0, He-Man (2020), TMNT Rescue Palooza | no: 32-bit colour | no |
| Ghosts'n Demons | no: 480×272 screen | no |

"Whole" is every stage entered and walked for a while, up to the ending, by
the test tools: nobody has played them all from start to finish. Rage of the
Streets, Teenage Mutant Ninja Turtles, Xenozoic Tales, Night Slashers X,
Battletoads, Knights & Dragons, Strider and Megaman Forever are the versions
cut down for OpenBOR on the PS2.

Some of these games have more than one mode, up to ten in Golden Axe and in
Double Dragon Extreme, and some modes stay locked until you finish the game.
The table is about the first one; the others were gone through whole on the
PC, and only some of them in the emulator.

## What works and what does not

- Mods for 320×240, 8-bit colour, made for OpenBOR builds up to about
  3.0 build 3400 have the best chance.
- Enemies are loaded when they appear and playable characters when they are
  chosen, so mods with many of them fit (BoR Xtra has nine, two of them
  secret).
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
- sd_onecmd (`port/gnw/sd_onecmd`), whole transfers on the SD card: MIT,
  [port/gnw/sd_onecmd/LICENSE](port/gnw/sd_onecmd/LICENSE).

No game is included: packs, images and ROMs are not part of this
repository or its releases.
