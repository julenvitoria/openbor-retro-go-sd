# OpenBOR for the Game & Watch (Retro-Go SD)

**English** | [Español](README.es.md)

[OpenBOR](https://github.com/DCurrent/openbor) is the engine that grew out of
Beats of Rage, Senile Team's 2D beat 'em up, and hundreds of games have been
made with it. This is that engine as a core for the Nintendo Game & Watch with
sylverb's **Retro-Go SD** firmware: you prepare a game, copy it to the SD card,
and it opens from RETRO-GO's menu like any other.

It is **experimental**, and **no game is included**, here or in the releases:
you bring the `.pak`. Not every OpenBOR game fits:
see [what does not work](#what-works-and-what-does-not).

- [What you need](#what-you-need)
- [Installing](#installing)
- [Preparing a game](#preparing-a-game)
- [Buttons](#buttons)
- [Saving](#saving)
- [Games tried](#games-tried)
- [What works and what does not](#what-works-and-what-does-not)
- [Known details](#known-details)
- [Building it](#building-it)
- [Credits](#credits) and [license](#license)

## What you need

- A Game & Watch with an SD card and the
  [Retro-Go SD firmware](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 or later. The tests were made on a console with 64 MB of flash and
  the buttons of the Zelda one; those of the Mario one were only checked in an
  emulator.
- `openbor-sd.zip`, from the
  [latest release](https://github.com/julenvitoria/openbor-retro-go-sd/releases).
- An OpenBOR game: its `.pak` file. In a game downloaded for the PC it is
  usually in the folder `Paks`.

## Installing

1. Unzip `openbor-sd.zip` at the root of the SD card. It puts `openbor.bin` and
   `openbor.ro` in `/cores/`. They always go together: when you update, replace
   both.
2. Prepare each game, as below, and copy it to the card.
3. The games are in RETRO-GO's **OpenBOR** tab.

## Preparing a game

Open [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/) in
the browser, give it the game's `.pak` and unzip what it returns at the root of
the SD card. There is nothing to install, and your files do not leave your
computer. It knows several of the games tried and chooses their options.

On a PC with Linux there are also tools that do it without the page:
[docs/preparing.md](docs/preparing.md).

## Buttons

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

What changes on the Mario console, and how to choose other buttons:
[docs/playing.md](docs/playing.md#buttons).

## Saving

- **RETRO-GO's slots** (PAUSE/SET) save at any moment, but **they do not load
  after you update the core**.
- **The game's own save** ("Load Game" in its menu) is made at the start of each
  stage, and goes on working after an update.

More about both: [docs/playing.md](docs/playing.md#saving).

## Games tried

31 games have been tried on the console. The author, version, options, speed and
state of each one: **[docs/games.md](docs/games.md)**.

- **Whole:** Beats of Rage, Double Dragon Advance, Double Dragon 3, Rhythm of
  Destruction (without its music), Rage of the Streets, Teenage Mutant Ninja
  Turtles, Xenozoic Tales, Night Slashers X, BoR Xtra, Battletoads, Knights &
  Dragons, Strider, Megaman Forever, He-Man [*](#he-man).
- **Several stages:** Golden Axe Remake, A Tale of Vengeance, Final Fight
  Apocalypse, Captain Commando and the Avengers, Double Dragon Gaiden, Double
  Dragon Extreme, Hyper Final Fight 2, Mortal Kombat Trilogy, Mortal Kombat
  Unlimited, Splatterhouse 1, 2 and 3, Hyper Duel, Castlevania: Moonlit Nocturne
  [*](#he-man), Sailor Moon, X-Men vs Street Fighter, Crime Buster.
- <a id="do-not-work"></a>**They do not work:** Golden Axe: The Curse of Death
  Adder 3.0, He-Man (2020), TMNT Rescue Palooza, X-Men: Hunter for Mutants,
  Ghosts'n Demons, Contra: Locked 'N' Loaded, Castlevania: Vampire Hunters.
  [Why](docs/games.md#games-that-do-not-work).

<a id="he-man"></a>\* Tried in a converted copy; the originals cannot be prepared
with these tools. [Why](docs/games.md#he-man-and-moonlit-nocturne).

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

## Known details

- <a id="the-first-time-takes-longer"></a>**The first time takes longer.** Each
  part of a game is copied to the console's flash when it is first needed, with a
  bar on the screen: on average, 13 seconds to the game's menu and 46 to its
  first stage. What was copied stays.
  [How it works](docs/playing.md#the-first-time-takes-longer).
- Some games stop for an instant in the middle of a stage. What has been seen,
  game by game: [docs/games.md](docs/games.md#known-details).

Have you found a problem? [Open an issue](https://github.com/julenvitoria/openbor-retro-go-sd/issues/new?template=bug_report.yml):
the form asks for what is needed. Please do not attach games.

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
