# Playing: buttons, saving and waits

**English** | [Español](playing.es.md)

Back to the [README](../README.md).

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

## The first time takes longer

The console has about 940 KB of memory for the engine, so a game's drawings,
backgrounds and fonts are read from its flash. They are copied there from the
card in pieces, when they are first needed, with a bar on the screen: on opening
the game, on choosing a character and on entering a new stage. On average it is
13 seconds to the game's menu and 46 to its first stage.

What was copied stays, also with the console off, so the next times there is no
wait. When other games need the room, the oldest is written over, and only that
is copied again.
