#!/usr/bin/env python3
"""Render the Desk logo with librsvg, DejaVu Sans Bold and Pillow."""

import io
from pathlib import Path
import subprocess
import sys

from PIL import Image


def main():
    svg = Path(__file__).with_suffix(".svg")
    png = subprocess.check_output(["rsvg-convert", svg])
    with Image.open(io.BytesIO(png)) as image:
        if image.size != (320, 172):
            raise ValueError("expected a 320 x 172 canvas")
        panel = image.convert("RGB").transpose(Image.Transpose.ROTATE_90)

    pixels = bytearray()
    for y in range(panel.height):
        for x in range(panel.width):
            r, g, b = panel.getpixel((x, y))
            rgb565 = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
            pixels.extend(rgb565.to_bytes(2, "big"))
    sys.stdout.buffer.write(pixels)


if __name__ == "__main__":
    main()
