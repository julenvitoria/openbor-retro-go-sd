#!/usr/bin/env python3
"""Make an SD image for gwemu that boots straight into a pack.

    tools/gwemu_card.py OUT.img PACK.pak [IMAGE.gnw]

The card is 128 MB of FAT16 with 16 KB clusters. mformat's FAT32 default
here is 1 KB clusters, and a seek into a 60 MB pack then walks 60,000 FAT
links (a real card's FAT32 has 16-32 KB clusters); the engine seeks on every
open. FAT32 cannot have big clusters on a card this size, and the firmware
under gwemu did not take a 1 GB card (it went to standby before its log).

Puts the firmware's sd_content, the packed core and its flash blob
(port/gnw/openbor.bin, openbor.ro -> /cores/), the pack and its sprite image
(-> /roms/openbor/<pack>.pak and <pack>.gnw) and a /CONFIG that launches the
pack at boot. Uses DosAT's SD helpers (DOSAT, default ~/DosAT-retro-go-sd) and
the firmware build next to them; needs mtools on PATH.
"""
import os
import subprocess
import sys

DOSAT = os.environ.get("DOSAT", os.path.expanduser("~/DosAT-retro-go-sd"))
sys.path.insert(0, os.path.join(DOSAT, "scripts"))
from common import retrogo_config, sdcard  # noqa: E402

FW = os.path.join(DOSAT, "references", "game-and-watch-retro-go-sd")
HERE = os.path.dirname(os.path.abspath(__file__))
GNW = os.path.join(HERE, "..", "port", "gnw")


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    out, pak = sys.argv[1], sys.argv[2]
    image = sys.argv[3] if len(sys.argv) == 4 else None
    stem = os.path.splitext(os.path.basename(pak))[0].lower()

    if os.path.exists(out):
        os.remove(out)
    size_mb, cluster_sectors = 128, 32
    subprocess.run([sys.executable, os.path.join(DOSAT, "scripts", "make_sdcard_image.py"),
                    out, "--size-mb", str(size_mb)], check=True)
    subprocess.run(["mformat", "-i", out + sdcard.MTOOLS_PARTITION_OFFSET,
                    "-c", str(cluster_sectors), "-v", "RETROGO", "::"], check=True)
    m = sdcard.QemuSDCardManager(out)
    cfg = os.path.join(os.path.dirname(os.path.abspath(out)), "CONFIG")
    with open(cfg, "wb") as fh:
        fh.write(retrogo_config.build(
            startup_file=retrogo_config.rom_path("openbor", stem + ".pak"),
            backlight=8, volume=4))
    sdcard.compose(m, content_dir=os.path.join(FW, "sd_content"),
                   core_bin=os.path.join(GNW, "openbor.bin"), core_name="openbor",
                   rom=None, rom_dir="openbor", config=cfg)
    m.push_file(os.path.join(GNW, "openbor.ro"), "cores/openbor.ro")
    m.push_file(pak, f"roms/openbor/{stem}.pak")
    if image:
        m.push_file(image, f"roms/openbor/{stem}.gnw")


if __name__ == "__main__":
    main()
