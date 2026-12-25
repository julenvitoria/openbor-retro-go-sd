# OpenBOR for the Game & Watch (Retro-Go SD)

**English** | [Español](README.es.md)

[OpenBOR](https://github.com/DCurrent/openbor) is the engine that grew out of
Beats of Rage, Senile Team's 2D beat 'em up, and hundreds of games have been
made with it. This is that engine as a core for the Nintendo Game & Watch with
sylverb's **Retro-Go SD** firmware: you prepare a game on a PC, copy it to the
SD card, and it opens from RETRO-GO's menu like any other.

It is **experimental**. [26 games](#games-tried) have been tried on the console.
Not every OpenBOR game fits: see [what does not work](#what-works-and-what-does-not).

**No game is included**, here or in the releases. You bring the `.pak`.

## What you need

- A Game & Watch with an SD card and the
  [Retro-Go SD firmware](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 or later. The tests were made on a console with 64 MB of flash and
  the buttons of the Zelda one; those of the Mario one were only checked in an
  emulator.
- The two files of the [latest release](https://github.com/julenvitoria/openbor-retro-go-sd/releases):
  `openbor-sd.zip`, for the card, and `openbor-tools-linux-x86_64.zip`, to
  prepare the games.
- A PC with Linux (x86-64) and Python 3, with libpng, libvorbisfile and zlib;
  and Python's Pillow, if you want covers.
- An OpenBOR game: its `.pak` file.

## Installing

1. Unzip `openbor-sd.zip` at the root of the SD card. It puts `openbor.bin` and
   `openbor.ro` in `/cores/`. They always go together: when you update, replace
   both.
2. Prepare each game, as below, and copy it to the card.
3. The games are in RETRO-GO's **OpenBOR** tab.

## Preparing a game

Unzip the tools on the PC and, from their folder:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

`--name` is what the console's list shows. It leaves a folder called `card`:
copy what is inside to the root of the SD card.

```
/roms/openbor/Beats of Rage.pak     the game
/roms/openbor/Beats of Rage.gnw     its image: always with that .pak
/covers/openbor/Beats of Rage.img   its cover
```

Options, for when they are needed:

- `--slim` leaves out what the game carries and never uses: a smaller file.
- `--lazy`, if the game closes with "out of memory". Many read all their
  characters at the start; with it, each is read when it first appears.
- `--tables`, if it still closes: the tables for shadows and transparencies go
  in the image, not in the console's memory.

A game that cannot work on the console is refused, with the reason. The same,
one tool at a time: [docs/preparing.md](docs/preparing.md).

## The first time takes longer

The console has about 940 KB of memory for the engine, so a game's drawings,
backgrounds and fonts are read from its flash. They are copied there from the
card in pieces, when they are first needed, with a bar on the screen: on opening
the game, on choosing a character and on entering a new stage. On average it is
13 seconds to the game's menu and 46 to its first stage.

What was copied stays, also with the console off, so the next times there is no
wait. When other games need the room, the oldest is written over, and only that
is copied again.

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

## Saving

There are two ways, and they are not alike:

- **RETRO-GO's slots** (PAUSE/SET) save at any moment. **They belong to the
  version of the core that made them:** after you update it they do not load, and
  the game starts from the beginning. Before updating, go on to the start of a
  stage, where the game itself saves.
- **The game's own save** ("Load Game" in its menu) is made at the start of each
  stage. It goes on working after an update, and so do the records.

## Games tried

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

- Games for 320×240 in 8-bit colour, made for OpenBOR up to about 3.0 build
  3400, have the best chance.
- Those in 16 or 32-bit colour (`colourdepth` in `data/video.txt`) and those in
  high resolution do not fit in the console.
- Encrypted `.spk` packs cannot be read.
- The engine is that of 2011 (r3318). A game whose scripts use functions added
  later stops with an error on the screen:
  [docs/engine-base.md](docs/engine-base.md) lists them.
- The first time a character appears, the game may stop for an instant while it
  is read.
- RETRO-GO's slots cannot be used while the game records or plays a film (Movie
  Mode).

## Building it

- The core: `make -C port/gnw`, with the Arm GNU toolchain (15.2 is the one
  used; `GCC_PATH=` says where it is). It gives `openbor.bin` and `openbor.ro`.
- The PC tools: `make -f port/pc/Makefile all`.

How it was made to fit: [docs/console-fit.md](docs/console-fit.md).

## Credits

- [Senile Team](http://www.senileteam.com): Beats of Rage, and the engine where
  it all began.
- The [OpenBOR](https://github.com/DCurrent/openbor) team, who have kept it going
  since, and [rofl0r](https://github.com/rofl0r/openbor), whose lighter version of
  OpenBOR 3.0 is the one used here.
- [sylverb](https://github.com/sylverb/game-and-watch-retro-go-sd): the Retro-Go
  SD firmware and the kit to make cores for it. The way this core runs from the
  flash comes from two files of sylverb's
  [Neo Geo core](https://github.com/sylverb/gngeo-retro-go-sd).
- [Matthew Conte](https://github.com/mattconte/tlsf): TLSF, which shares out the
  memory.
- The authors of each game.

## License

GNU General Public License, version 2 ([COPYING](COPYING)), as the Retro-Go SD
firmware. Parts keep licences of their own, all of them compatible:
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) says which, and goes with
every download.

The games, their characters and their names belong to their owners. This project
has no connection with them, nor with Nintendo.
