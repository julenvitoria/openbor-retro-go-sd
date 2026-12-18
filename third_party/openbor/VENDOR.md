# Vendored OpenBOR

Source: https://github.com/rofl0r/openbor ("anallyst edition", a debloated
fork of OpenBOR 3.0 SVN r3233-3318), commit
14f5881bf89410e3d72d1630ffba14081e4e3bc4. Licence: BSD-3 (see LICENSE).

Left out: `resources/` (icons, packaging), `tools/` (borpak etc.) and
`darwin.sh`. Changes for the Game & Watch port are kept as small, marked
edits (`GNW`) so they can be listed against the commit above.

## The GNW edits

- `openbor.c`: `loadsprite`, `loadsprite2` (panels) and `loadfrontpanel`
  take a sprite listed in the flash image (`port/common/gnw_image.h`) from
  there, with a RAM header pointing at it. The level's `s_level` block is
  kept for the next level; blend tables are rebuilt in their old buffers.
  `borShutdown` with an error shows it on the screen (`GNW_CONSOLE`).
- `openbor.h`, `openborscript.h`: smaller limits under `GNW`: `MAX_ENTS` 48,
  `LEVEL_MAX_SPAWNS` 200, `LEVEL_MAX_PALETTES` 4, `MAX_GLOBAL_VAR` 64
  (docs/console-fit.md).
- `source/gamelib/font.c`: a font in the flash image is used from there.
- `source/gamelib/palette.c`: a blend table can be built in a given buffer.
- `source/gamelib/types.h`, `spritef.c`: `s_sprite.data` is a pointer under
  `GNW`, so the pixel data can live in flash.
- `source/gamelib/packfile.c`: `openPackfile` looks a file up in the flash
  image's copy of the pack directory instead of reading the directory from
  the card, and reads a file the image holds whole (text) from there.
- `source/gamelib/soundmix.c`: smaller mixer and music buffers; Ogg Vorbis
  can be left out (`GNW_NO_VORBIS`); a WAV in the flash image is played
  from there.
- `source/gamelib/loadimg.c`: PNG can be left out (`GNW_NO_PNG`).
- `source/utils.c`: `getSaveFileName`'s definition matches its declaration
  (an enum is one byte on ARM EABI).
- `source/globals.h`: the port's headers instead of SDL's.
