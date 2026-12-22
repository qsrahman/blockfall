#!/usr/bin/env python3
"""Generate the macOS app icon from Blockfall's own Pixel Gem palette.

Usage: python3 packaging/macos/make_icon.py [output.icns]

Renders a 1024x1024 icon at 4x and downsamples for the .iconset. Also writes
assets/icon.png (512x512), which non-bundle runs use for their window/Dock
icon. Requires Pillow and macOS `iconutil`. The generated files are committed,
so this only needs to run when the icon design changes.
"""

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw

SIZE = 1024
SCALE = 4
BG_TOP = (21, 29, 49)
BG_BOTTOM = (11, 16, 32)
BORDER = (53, 69, 99)
T_PURPLE = (181, 140, 255)
T_CELLS = ((0, 0), (1, 0), (2, 0), (1, 1))


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def draw_cell(draw, left, top, size, fill):
    right, bottom = left + size, top + size
    corner = size * 0.62
    shade = size * 0.55
    draw.rectangle([left, top, right, bottom], fill=fill)
    draw.polygon([(left, top), (right, top), (left, bottom)], fill=mix(fill, (255, 255, 255), 0.20))
    draw.polygon(
        [(left, top), (left + corner, top), (left, top + corner)],
        fill=mix(fill, (255, 255, 255), 0.48),
    )
    draw.polygon(
        [(right, bottom), (right - shade, bottom), (right, bottom - shade)],
        fill=mix(fill, (0, 0, 0), 0.36),
    )
    draw.line(
        [(left, bottom), (right, top)],
        fill=mix(fill, (0, 0, 0), 0.22),
        width=max(2, round(size * 0.008)),
    )
    draw.rectangle(
        [left, top, right - 1, bottom - 1],
        outline=mix(fill, (0, 0, 0), 0.50),
        width=max(2, round(size * 0.012)),
    )


def render_icon():
    canvas = SIZE * SCALE
    gradient = Image.new("RGB", (1, canvas))
    for y in range(canvas):
        gradient.putpixel((0, y), mix(BG_TOP, BG_BOTTOM, y / (canvas - 1)))
    gradient = gradient.resize((canvas, canvas))

    margin = 100 * SCALE
    plate = canvas - 2 * margin
    mask = Image.new("L", (canvas, canvas), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        [margin, margin, margin + plate, margin + plate],
        radius=185 * SCALE,
        fill=255,
    )

    icon = Image.new("RGBA", (canvas, canvas), (0, 0, 0, 0))
    icon.paste(gradient, (0, 0), mask)
    draw = ImageDraw.Draw(icon)
    draw.rounded_rectangle(
        [margin, margin, margin + plate, margin + plate],
        radius=185 * SCALE,
        outline=BORDER,
        width=4 * SCALE,
    )

    cell = 224 * SCALE
    gap = 4 * SCALE
    piece_w = 3 * cell
    piece_h = 2 * cell
    origin_x = (canvas - piece_w) // 2
    # The T's mass sits in the top row, so nudge the bounding box down to keep
    # the piece visually centred inside the plate.
    origin_y = (canvas - piece_h) // 2 + 56 * SCALE
    for cx, cy in T_CELLS:
        draw_cell(
            draw,
            origin_x + cx * cell + gap,
            origin_y + cy * cell + gap,
            cell - 2 * gap,
            T_PURPLE,
        )

    return icon.resize((SIZE, SIZE), Image.LANCZOS)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name("Blockfall.icns")
    png = Path(__file__).resolve().parents[2] / "assets" / "icon.png"
    icon = render_icon()
    icon.resize((512, 512), Image.LANCZOS).save(png)
    iconset = Path(tempfile.mkdtemp(prefix="blockfall-iconset-")) / "Blockfall.iconset"
    iconset.mkdir()
    for points in (16, 32, 128, 256, 512):
        for scale, suffix in ((1, ""), (2, "@2x")):
            px = points * scale
            icon.resize((px, px), Image.LANCZOS).save(iconset / f"icon_{points}x{points}{suffix}.png")
    subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", str(out)], check=True)
    shutil.rmtree(iconset.parent, ignore_errors=True)
    print(f"wrote {out} and {png}")


if __name__ == "__main__":
    main()
