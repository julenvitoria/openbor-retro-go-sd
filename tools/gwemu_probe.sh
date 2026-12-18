#!/bin/bash
# One gwemu run of the core on the cached card, through DosAT's probe.py.
#
#   tools/gwemu_probe.sh NAME [probe.py options...]
#
# Uses build/run/gwemu/fw (firmware, with the flash cache in extflash.bin)
# and build/run/gwemu/sd_bor_cached.img; after the run puts the run's
# extflash.bin and sdcard.img back there, so the flash cache carries over to
# the next run, and the screenshots in build/run/gwemu/shots-NAME. The log
# is build/run/gwemu/NAME.log. TL=name picks timelines/name.tl (default
# boot-title). Watches the core's probe globals unless --watch is given.
set -e
G=$(cd "$(dirname "$0")/.." && pwd)/build/run/gwemu
NAME=$1; shift
export PATH=$HOME/.local/opt/mtools/usr/bin:$HOME/gwemu/build:$PATH
WATCH=(--watch ob_stage,ob_frames,ob_heap_used,ob_heap_peak,ob_heap_fails,ob_heap_fail_size)
for a in "$@"; do [ "$a" = --watch ] && WATCH=(); done
cd "$G"
timeout 240 ~/.venvs/dosat/bin/python ~/DosAT-retro-go-sd/scripts/probe.py --target gwemu --retrogo \
    --keep-temp --firmware-dir "$G/fw" --sd "$G/sd_bor_cached.img" \
    --elf "$G/../../../port/gnw/build/openbor_core.elf" \
    --timeline "$G/../../../timelines/${TL:-boot-title}.tl" \
    --samples 11 --interval 5 "${WATCH[@]}" "$@" > "$NAME.log" 2>&1 || true
R=$(sed -n 's/^kept run dir: //p' "$NAME.log")
if [ -n "$R" ] && [ -d "$R" ]; then
    mv "$R/extflash.bin" "$G/fw/extflash.bin"
    mv "$R/sdcard.img" "$G/sd_bor_cached.img"
    mkdir -p "$G/shots-$NAME"
    mv "$R"/*.png "$G/shots-$NAME/" 2>/dev/null || true
    mv "$R"/qemu_bank1.bin "$R"/qemu_bank2.bin "$G/shots-$NAME/" 2>/dev/null || true
    rm -f "$G/shots-$NAME"/qemu_bank*.bin
    rmdir "$R"
fi
grep -E 't\+|out of memory|ssert|Loading .*from|FATAL|Level Loaded' "$NAME.log" | tail -16
