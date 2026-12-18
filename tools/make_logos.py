#!/usr/bin/env python3
"""Draw the core's two launcher logos: port/gnw/assets/header.png and pad.png.

    python3 tools/make_logos.py

pack_core.py takes every DARK pixel as the drawing, so both are black on
white. Placeholders in a 3x5 pixel font: "OPENBOR" in the header (138x17,
each font pixel 3x3), "BOR" in the pad (32x22, each font pixel 2x2).
Needs Pillow.
"""
import os
from PIL import Image

FONT = {
    "O": ["###", "#.#", "#.#", "#.#", "###"],
    "P": ["###", "#.#", "###", "#..", "#.."],
    "E": ["###", "#..", "##.", "#..", "###"],
    "N": ["#.#", "###", "###", "###", "#.#"],
    "B": ["##.", "#.#", "##.", "#.#", "##."],
    "R": ["##.", "#.#", "##.", "#.#", "#.#"],
}


def draw(text, size, scale, x0):
    img = Image.new("RGB", size, (255, 255, 255))
    y0 = (size[1] - 5 * scale) // 2
    x = x0
    for ch in text:
        for r, row in enumerate(FONT[ch]):
            for c, px in enumerate(row):
                if px == "#":
                    for dy in range(scale):
                        for dx in range(scale):
                            img.putpixel((x + c * scale + dx, y0 + r * scale + dy), (0, 0, 0))
        x += 4 * scale
    return img


def main():
    out = os.path.join(os.path.dirname(__file__), "..", "port", "gnw", "assets")
    os.makedirs(out, exist_ok=True)
    draw("OPENBOR", (138, 17), 3, 0).save(os.path.join(out, "header.png"))
    w = 3 * 4 * 2 - 2
    draw("BOR", (32, 22), 2, (32 - w) // 2).save(os.path.join(out, "pad.png"))


if __name__ == "__main__":
    main()
