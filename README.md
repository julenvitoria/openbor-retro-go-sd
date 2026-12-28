# OpenBOR for the Game & Watch (Retro-Go SD)

**English** | [Español](README.es.md)

[OpenBOR](https://github.com/DCurrent/openbor) is the engine that grew out of
Beats of Rage, Senile Team's 2D beat 'em up, and hundreds of games have been
made with it. This is that engine as a core for the Nintendo Game & Watch with
sylverb's **Retro-Go SD** firmware: you prepare a game on a PC, copy it to the
SD card, and it opens from RETRO-GO's menu like any other.

It is **experimental**. [31 games](#games-tried) have been tried on the console.
Not every OpenBOR game fits: see [what does not work](#what-works-and-what-does-not).

**No game is included**, here or in the releases. You bring the `.pak`.

Have you found a problem? [Open an issue](https://github.com/julenvitoria/openbor-retro-go-sd/issues/new?template=bug_report.yml):
the form asks for what is needed. Please do not attach games.

## What you need

- A Game & Watch with an SD card and the
  [Retro-Go SD firmware](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 or later. The tests were made on a console with 64 MB of flash and
  the buttons of the Zelda one; those of the Mario one were only checked in an
  emulator.
- `openbor-sd.zip`, for the card, from the
  [latest release](https://github.com/julenvitoria/openbor-retro-go-sd/releases).
- To prepare the games, a browser: the [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/)
  page does it without installing anything, and your files do not leave your
  computer.
- Or, to prepare them without the page, `openbor-tools-linux-x86_64.zip`, from
  the same release, and a PC with Linux (x86-64, with glibc 2.34 or later, as Ubuntu 22.04 has) and
  Python 3, with libpng, libvorbisfile and zlib; and Python's Pillow, if you
  want covers. On Ubuntu and Debian
  this installs what is missing:

      sudo apt install python3 libpng16-16 libvorbisfile3 zlib1g python3-pil

- An OpenBOR game: its `.pak` file. In a game downloaded for the PC it is
  usually in the folder `Paks`.

## Installing

1. Unzip `openbor-sd.zip` at the root of the SD card. It puts `openbor.bin` and
   `openbor.ro` in `/cores/`. They always go together: when you update, replace
   both.
2. Prepare each game, as below, and copy it to the card.
3. The games are in RETRO-GO's **OpenBOR** tab.

## Preparing a game

In the browser: open [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/),
give it the game's `.pak` and unzip what it returns at the root of the SD card.
It knows several of the games tried and chooses their options.

On a PC with Linux: unzip the tools and, from their folder:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

`--name` is what the console's list shows. It leaves a folder called `card`:
copy what is inside to the root of the SD card.

```
/roms/openbor/Beats of Rage.pak     the game
/roms/openbor/Beats of Rage.gnw     its image: always with that .pak
/covers/openbor/Beats of Rage.img   its cover
```

Options, for when they are needed. The table of [games tried](#games-tried) says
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

All of these were gone through whole on the PC and in an emulator of the
console (of the last three, only a few stages in the emulator); "On the
console" is what was tried on the console itself. The size and SHA-1 of each
file, to know if yours is the same one: [docs/games-tried.md](docs/games-tried.md).

| Game | Author | Version | Prepared with | On the console | Frames per second | Last tried with |
| --- | --- | --- | --- | --- | --- | --- |
| Beats of Rage | Senile Team | the original | no options | whole | 58-60 | 0.1.11 |
| Double Dragon Advance | Hungryman | 3.0 build 3366 | no options | whole | 59-60 | 0.1.11 |
| Double Dragon 3: The Rosetta Stone | M-Impact | November 2015 | no options | whole, music included | 60 | 0.1.11 |
| Rhythm of Destruction | Mr.Q | 3.0 build 3366 | no options | several stages, music included; whole without it | 59-60 | 0.1.11 |
| Rage of the Streets (Streets of Rage) | not stated | PS2 edition by Adriano_Oliveira, 2017/2023 | `--slim` | whole | 60 | 0.1.11 |
| Teenage Mutant Ninja Turtles | not stated | PS2 edition | `--slim` | whole | 58-60 | 0.1.11 |
| Xenozoic Tales (Cadillacs and Dinosaurs) | not stated | PS2 edition | `--slim` | whole | 59-60 | 0.1.11 |
| Night Slashers X | BonusJZ | 2008, PS2 edition | `--slim` | whole | 59-60 | 0.1.11 |
| BoR Xtra | Senile Team, DCEvolution.net | Xtra DC, 3.0 build 3366 | `--slim` | whole | 58-60 | 0.1.11 |
| Battletoads | bWWd | PS2 edition | `--slim` | whole | 58-60 | 0.1.11 |
| Knights & Dragons (Tower of Doom, Shadow over Karameikos) | not stated | PS2 edition by Adriano_Oliveira, 2026 | `--slim` | whole | 59-60 | 0.1.11 |
| Strider | not stated | PS2 edition | `--slim` | whole | 59-60 | 0.1.11 |
| Megaman Forever | not stated | V. 2022, PS2 edition | `--slim` | whole | 58-60 | 0.1.11 |
| Golden Axe Remake (nine versions of the story and a duel) | utunnels | Special Edition 1.0, 3.0 build 3366 | `--slim --lazy --tables` | several stages | 35-60 | 0.1.11 |
| He-Man (Masters of the Universe; a demo with two stages) [*](#he-man) | not stated | not stated | converted to 8 bits | whole | 60 | 0.1.11 |
| A Tale of Vengeance | AlexDC22 | not stated | `--slim --lazy` | several stages | 41-60 | 0.1.11 |
| Final Fight Apocalypse | Mr.Q | 2nd Edition | `--slim --lazy` | several stages of both its modes | 35-60 | 0.1.11 |
| Captain Commando and the Avengers | Gabo-Hanzo | 2008 | `--slim --lazy` | several stages of both its modes | 44-60 | 0.1.11 |
| Double Dragon Gaiden | Gabo-Hanzo | 2007-2009, US version | `--slim --lazy` | several stages | 47-60 | 0.1.11 |
| Double Dragon Extreme (Double Dragon 1, 2 and X, three versions of each) | Mr.Q | not stated | `--slim --lazy` | several stages | 46-60 | 0.1.11 |
| Hyper Final Fight 2 | Mr.Q | not stated | `--slim --lazy` | several stages | 58-60 | 0.1.11 |
| Mortal Kombat Trilogy | bWWd | not stated | `--slim --lazy` | several stages of two of its three modes | 59-60 | 0.1.11 |
| Mortal Kombat Unlimited | Magggas | 2009 | `--slim --lazy` | several stages | 57-60 | 0.1.11 |
| Splatterhouse 1: Deception of the Mask | Krauser | 2007-2008 | `--slim --lazy` | several stages | 45-60 | 0.1.11 |
| Splatterhouse 2: Journey Through Hell | Krauser | 2007-2008 | `--slim --lazy` | several stages | 45-60 | 0.1.11 |
| Splatterhouse 3: Back to Light | Krauser | 2007-2008 | `--slim --lazy` | several stages | 45-60 | 0.1.11 |
| Hyper Duel | BonusJZ | 1.0 | `--lazy --tables --share` | several stages | 59-60 | 0.1.11 |
| Castlevania: Moonlit Nocturne [*](#he-man) | not stated | not stated | converted to 8 bits | several stages | 60 | 0.1.11 |
| Sailor Moon | Kung Pow Productions | not stated | `--slim --lazy` | several stages | 58-60 | 0.1.11 |
| X-Men vs Street Fighter: Galaxy Clash | not stated | not stated | `--slim --lazy` | several stages | 58-60 | 0.1.11 |
| Crime Buster | Bloodbane | not stated | `--slim --lazy` | several stages | 60 | 0.1.11 |

The frames per second are the slowest and the fastest part measured on the
console since 24 December 2026, of a few seconds each, out of the 60 the console
can show. The last column is the last release each game was tried with **on the
console**: one without 0.1.11 has not been tried there again with it.

What is not quite right yet in some of them: [Known details](#known-details).

Authors and versions are those the game itself shows or, when it shows none,
those given where it was published; "not stated" is that neither was found.
"3.0 build 3366" is the version of OpenBOR the pack was published for.
"PS2 edition" is a version cut down for OpenBOR on the PS2.

<a id="he-man"></a>**He-Man and Moonlit Nocturne cannot be prepared with these
tools.** The originals are in 32 and 16-bit colour and `prepare.py` refuses
them. What was tried is a copy of each converted to 8-bit colour for these
tests; neither the copies nor the converter are published.

<a id="do-not-work"></a>These do not work:

| Game | Why |
| --- | --- |
| Golden Axe: The Curse of Death Adder 3.0 | 32-bit colour |
| He-Man (2020) | 32-bit colour |
| TMNT Rescue Palooza | 32-bit colour, and scripts for a newer OpenBOR |
| X-Men: Hunter for Mutants | 32-bit colour and a 480×272 screen |
| Ghosts'n Demons | a 480×272 screen |
| Contra: Locked 'N' Loaded | 16-bit colour |
| Castlevania: Vampire Hunters | the engine closes it: a script asks for something this version does not have |

"Whole" is every stage entered and walked for a while, up to the ending, by
the test tools: nobody has played them all from start to finish.

Some of these games have more than one mode, up to ten in Golden Axe and in
Double Dragon Extreme, and some modes stay locked until you finish the game.
The table is about the first one; the others were gone through whole on the
PC, and only some of them in the emulator.

## Known details

What has been seen on the console that is not quite right yet. None of it closes
the game.

With 0.1.11:

| Game | What happens |
| --- | --- |
| Golden Axe Remake | a short stop just before the first boss |
| Captain Commando | a stop of half a second in the first stage |
| Final Fight Apocalypse | a stop of 0.3 seconds in one of its late stages |
| A Tale of Vengeance | a stop of 0.6 seconds in one of its late stages |

Seen with earlier releases, and not looked at again with 0.1.11:

| Game | What happens |
| --- | --- |
| Double Dragon Gaiden | stops of 0.3 and 0.5 seconds in two of its late stages |
| BoR Xtra | up to half a second the first time you choose a character; one or two tenths in most of the other games |

**Waits on entering a stage for the first time.** They are the pieces being
copied, with their bar. Playing in order, most new stages take 5 to 10 seconds
and the longest about 20, worked out from what each one brings and the speed
measured on the console. Going straight to a late stage takes longer, as nothing
of the earlier ones is there: almost a minute in Splatterhouse 1, A Tale of
Vengeance and Crime Buster, timed on the console.

Hyper Duel's bosses were only reached by the tests in the emulator.

**These tests are short:** a few seconds in each stage, and with 0.1.11 only in
two to four stages of most games. There may be more stops like these in the
stages that were not visited.

## What works and what does not

- Games for 320×240 in 8-bit colour, made for OpenBOR up to about 3.0 build
  3400, have the best chance.
- Those in 16 or 32-bit colour (`colourdepth` in `data/video.txt`) and those in
  high resolution do not fit in the console.
- Encrypted `.spk` packs cannot be read.
- The engine is that of 2011 (r3318). A game whose scripts use functions added
  later stops with an error on the screen:
  [docs/engine-base.md](docs/engine-base.md) lists them.
- A stage's characters are read while it loads, as many as fit in the memory.
  The game may stop for an instant when one of the rest first appears.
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
- The OpenBOR name and emblem that RETRO-GO's menu shows are those of OpenBOR.
- The authors of each game.

## License

GNU General Public License, version 2 ([COPYING](COPYING)), as the Retro-Go SD
firmware. Parts keep licences of their own:
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) says which, and goes with
every download.

The games, their characters and their names belong to their owners. This project
has no connection with them, nor with Nintendo.
