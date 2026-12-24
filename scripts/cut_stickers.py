#!/usr/bin/env python3
"""Cut stickers out of their white background, for a mascot pack of your own.

    python scripts/cut_stickers.py pictures/*.png mascots/custom

White that touches the edge of a picture becomes transparent and the figure gets a thin white rim, so
that black outlines stay visible on the dark screen. A picture without a white edge is kept whole.
Then list the pictures in manifest.json and run pack_mascot.py. Only use pictures that you may use.
"""
import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HEIGHT = 78      # What the screen has room for
SCALE = 4        # Works on a larger copy, for smooth edges
RIM = 1.5        # Pixels
WHITE = 232


def cut(picture):
    picture = picture.convert("RGBA")
    flat = Image.new("RGB", picture.size, "white")
    flat.paste(picture, mask=picture.getchannel("A"))
    room = HEIGHT - 2 * RIM
    factor = min(room / flat.height, 146 / flat.width) * SCALE
    flat = flat.resize((round(flat.width * factor), round(flat.height * factor)), Image.LANCZOS)
    red, green, blue = flat.split()
    white = ImageChops.darker(ImageChops.darker(red, green), blue).point(lambda v: 255 if v > WHITE else 0)
    # Fill inwards from every white point of the edge.
    w, h = white.size
    border = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    share = sum(white.getpixel(p) == 255 for p in border) / len(border)
    mask = Image.new("L", (w, h), 255)
    if share > 0.4:
        for point in border:
            if white.getpixel(point) == 255:
                ImageDraw.floodfill(white, point, 128)
        mask = white.point(lambda v: 0 if v == 128 else 255)
    else:
        rounded = Image.new("L", (w, h))
        ImageDraw.Draw(rounded).rounded_rectangle((0, 0, w - 1, h - 1), 8 * SCALE, fill=255)
        mask = rounded
    pad = round(RIM * SCALE)
    size = (w + 2 * pad, h + 2 * pad)
    inner, rim = Image.new("L", size), Image.new("L", size)
    inner.paste(mask, (pad, pad))
    rim = inner.filter(ImageFilter.MaxFilter(2 * pad + 1))
    out = Image.new("RGBA", size, (255, 255, 255, 0))
    out.putalpha(rim)
    figure = Image.new("RGBA", size)
    figure.paste(flat, (pad, pad))
    out.paste(figure, mask=inner)
    out.putalpha(rim)
    return out.resize((round(size[0] / SCALE), round(size[1] / SCALE)), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("pictures", nargs="+", type=Path)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    args.folder.mkdir(parents=True, exist_ok=True)
    for path in args.pictures:
        with Image.open(path) as picture:
            cut(picture).save(args.folder / f"{path.stem}.png")


if __name__ == "__main__":
    main()
