# Headless PC runner

SDL-free build of the engine with the port's platform layer: a virtual
60 Hz clock (one frame per `video_copy_screen`), scripted input, silent
sound and PPM frame dumps. Used to check the engine before gwemu.

    make -f port/pc/Makefile
    python3 -I tools/paknorm.py BOR.PAK build/run/pc/paks/bor/bor_norm.pak
    cd build/run/pc
    ./openbor_pc paks/bor/bor_norm.pak 1800 100 input.txt

Arguments: pack (file, or directory ending in `/`), frames to run, dump
every N frames to `frames/` (0 = none), input script. Script lines are
`<frame> <keys>`, keys held from that frame on: `u d l r a b x y`,
`s` = Start, `e` = Select, `-` = none.

Old packs (BOR 1.0029, most 3.0 mods) store names as `DATA\FOO.GIF`;
this engine looks them up as `data/foo.gif`, so run `tools/paknorm.py`
first. `tools/paklist.py` lists a pack's entries.
