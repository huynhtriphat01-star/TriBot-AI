#!/usr/bin/env python3
"""Draw "Ú", the original TriBot mascot, as sprites and a manifest for pack_mascot.py.

    python scripts/draw_mascot.py mascots/banh_u

Ú is a rice dumpling (bánh ú): a rounded triangle in a leaf skirt. Everything is drawn here from
simple shapes; no picture from elsewhere is used.
"""
import argparse
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw

S = 8              # Drawn larger, then reduced, for smooth edges
W, H = 160, 140    # Sheet in pixels. The mascot stands on (OX, OY).
OX, OY = 80, 105

RICE, SHADE, LINE = "#FFE3A3", "#F2C271", "#4A2C1A"
LEAF, LEAF_DARK, STRING = "#4FA35B", "#2F7A43", "#E8574A"
MOUTH, TONGUE, WHITE, BLUSH = "#7A2230", "#FF7F8A", "#FFFFFF", "#FF9E8C"


class Sheet:
    def __init__(self):
        self.image = Image.new("RGBA", (W * S, H * S))
        self.draw = ImageDraw.Draw(self.image)

    @staticmethod
    def p(x, y):
        return ((OX + x) * S, (OY + y) * S)

    def ellipse(self, x, y, rx, ry, fill, line=None, width=0):
        a, b = self.p(x - rx, y - ry), self.p(x + rx, y + ry)
        self.draw.ellipse([a, b], fill=fill, outline=line, width=int(width * S))

    def path(self, points, color, width):
        scaled = [self.p(*q) for q in points]
        self.draw.line(scaled, fill=color, width=int(width * S), joint="curve")
        r = width * S / 2
        for x, y in (scaled[0], scaled[-1]):
            self.draw.ellipse([x - r, y - r, x + r, y + r], fill=color)

    def shape(self, points, fill, line=None, width=0):
        self.draw.polygon([self.p(*q) for q in points], fill=fill)
        if line:
            self.path(points + points[:2], line, width)

    def arc(self, x, y, rx, ry, start, end, color, width, steps=24):
        self.path([(x + rx * math.cos(math.radians(start + (end - start) * i / steps)),
                    y + ry * math.sin(math.radians(start + (end - start) * i / steps))) for i in range(steps + 1)],
                  color, width)


def curve(points, steps=10):
    """A closed smooth line through the points (Catmull-Rom)."""
    out, n = [], len(points)
    for i in range(n):
        a, b, c, d = (points[(i + k) % n] for k in (-1, 0, 1, 2))
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t +
                                    (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    return out


BODY = curve([(0, -70), (10, -65), (24, -42), (38, -16), (36, -4), (20, -1), (0, 0), (-20, -1), (-36, -4), (-38, -16),
              (-24, -42), (-10, -65)])


def body(s):
    s.shape(BODY, RICE)
    mask = Image.new("L", s.image.size)
    ImageDraw.Draw(mask).polygon([s.p(*q) for q in BODY], fill=255)
    over = Sheet()
    over.ellipse(30, -30, 16, 46, SHADE)                                   # Shaded side
    over.shape([(-50, -13), (-26, -19), (-12, -12), (0, -20), (12, -12), (26, -19), (50, -13), (50, 5), (-50, 5)], LEAF,
               LEAF_DARK, 1.4)
    for x in (-24, 0, 24):
        over.path([(x, -13), (x * 0.9, 0)], LEAF_DARK, 1)
    over.path([(-45, -9), (0, -6), (45, -9)], STRING, 2)
    s.image.paste(Image.composite(over.image, s.image, Image.composite(over.image.getchannel("A"), Image.new("L", mask.size), mask)))
    s.draw = ImageDraw.Draw(s.image)
    s.path(BODY + BODY[:2], LINE, 2.2)
    s.shape(curve([(0, -7), (-9, -12), (-9, -2)]), STRING, LINE, 1)        # Bow
    s.shape(curve([(0, -7), (9, -12), (9, -2)]), STRING, LINE, 1)
    s.ellipse(0, -7, 2.4, 2.4, STRING, LINE, 0.8)


def shadow(s):
    s.ellipse(0, 0, 32, 4, "#00000060")


def arm(s):
    s.path([(0, 0), (4, 8), (4, 17)], LINE, 10.5)
    s.path([(0, 0), (4, 8), (4, 17)], RICE, 6.5)


def thumb(s):
    arm(s)
    s.path([(4, 18), (5, 27)], LINE, 7.5)
    s.ellipse(4, 17, 7.5, 7, RICE, LINE, 2)
    s.path([(4, 18), (5, 27)], RICE, 3.8)


def eyes(kind):
    def draw(s):
        for side in (-1, 1):
            x = 11 * side
            if kind == "open":
                s.ellipse(x, 0, 4.6, 6, LINE); s.ellipse(x - 1.4, -2.4, 1.7, 2, WHITE); s.ellipse(x + 1.6, 2, .9, 1, WHITE)
            elif kind == "closed":
                s.arc(x, -2, 5, 3.6, 15, 165, LINE, 2)
            elif kind == "happy":
                s.arc(x, 3, 5, 6.5, 200, 340, LINE, 2.4)
            elif kind == "wide":
                s.ellipse(x, 0, 7.4, 8.2, WHITE, LINE, 1.8); s.ellipse(x, 0, 2.6, 3, LINE)
            elif kind == "sad":
                s.ellipse(x, 1, 4.6, 5.4, LINE); s.ellipse(x - 1.4, -1, 1.9, 2.1, WHITE); s.ellipse(x + 1.5, 3, 1.1, 1.1, WHITE)
                s.path([(x - 5 * side, -10), (x + 5 * side, -7)], LINE, 2)
            elif kind == "soft":
                s.ellipse(x, 1, 4.6, 5.2, LINE); s.ellipse(x - 1.4, -1, 1.8, 1.9, WHITE)
                s.path([(x - 4 * side, -9), (x, -9.8), (x + 5 * side, -7.6)], LINE, 1.5)
            elif kind == "angry":
                s.ellipse(x, 1, 4.4, 4.8, LINE); s.ellipse(x - 1.2, 0, 1.3, 1.4, WHITE)
                s.path([(x - 5.5 * side, -4), (x + 5.5 * side, -9)], LINE, 2.6)
            elif kind == "heart":
                s.shape(curve([(x, 7), (x - 6.5, 0), (x - 5.5, -5), (x - 2, -5.5), (x, -2.5), (x + 2, -5.5), (x + 5.5, -5),
                               (x + 6.5, 0)], 6), "#F2415A", LINE, 1)
            elif kind == "star":
                pts = [(x + r * math.sin(math.pi * i / 5), -r * math.cos(math.pi * i / 5))
                       for i in range(10) for r in ((8,) if i % 2 == 0 else (3.6,))]
                s.shape(pts, "#FFB400", LINE, 1)
            elif kind == "sleepy":
                s.ellipse(x, 1, 4.6, 4.6, LINE); s.draw.rectangle([s.p(x - 6, -5), s.p(x + 6, 0)], fill=RICE)
                s.path([(x - 5.4, 0), (x + 5.4, 0)], LINE, 1.8)
            elif kind == "up":
                s.ellipse(x, 0, 6, 6.6, WHITE, LINE, 1.6); s.ellipse(x + 1.6, -3, 2.6, 2.8, LINE)
            elif kind == "dizzy":
                s.path([(x + r * math.cos(r * 1.75), r * math.sin(r * 1.75)) for r in [i / 5 for i in range(33)]], LINE, 1.5)
            elif kind == "wink":
                if side < 0:
                    s.ellipse(x, 0, 4.6, 6, LINE); s.ellipse(x - 1.4, -2.4, 1.7, 2, WHITE)
                else:
                    s.arc(x, 3, 5, 5.5, 200, 340, LINE, 2.4)
            elif kind == "cool":
                s.shape([(x - 9, -5), (x + 9, -5), (x + 7, 5), (x - 7, 5)], "#20232E", LINE, 1.6)
                s.path([(x - 5, -2), (x - 2, 2)], "#8FA3C8", 1.6)
        if kind == "cool":
            s.path([(-4, -4), (4, -4)], LINE, 2)
    return draw


def mouth(kind):
    def draw(s):
        if kind == "smile":
            s.arc(0, -3, 5.5, 5, 25, 155, LINE, 2)
        elif kind == "soft":
            s.arc(0, -3, 4, 3.4, 30, 150, LINE, 1.8)
        elif kind == "flat":
            s.path([(-4, 0), (4, 0)], LINE, 2)
        elif kind == "sad":
            s.arc(0, 4, 5, 4.4, 205, 335, LINE, 2)
        elif kind == "wavy":
            s.path([(i / 2 - 7, 1.6 * math.sin(i * .9)) for i in range(29)], LINE, 1.8)
        elif kind == "small":
            s.ellipse(0, 0, 3, 3, MOUTH, LINE, 1.4)
        elif kind == "half":
            s.ellipse(0, 0, 5, 3.8, MOUTH, LINE, 1.6); s.ellipse(0, 1.6, 2.6, 1.3, TONGUE)
        elif kind == "open":
            s.ellipse(0, 1, 6, 6.2, MOUTH, LINE, 1.7); s.ellipse(0, 4, 3.6, 2, TONGUE)
        elif kind == "grin":
            pts = [(-9, -4), (9, -4), (8, 2), (4, 6.5), (0, 7.5), (-4, 6.5), (-8, 2)]
            s.shape(pts, MOUTH, LINE, 1.8); s.draw.rectangle([s.p(-7, -3), s.p(7, -.8)], fill=WHITE)
            s.ellipse(0, 4.4, 3.8, 2, TONGUE)
        elif kind == "tongue":
            s.arc(0, -3, 6, 5, 15, 165, LINE, 2); s.ellipse(2.6, 4, 3, 4, TONGUE, LINE, 1.3)
        elif kind == "kiss":
            s.arc(0, -2, 2.6, 2, -90, 90, LINE, 1.8); s.arc(0, 2, 2.6, 2, -90, 90, LINE, 1.8)
        elif kind == "smirk":
            s.path([(-5, 1), (0, 1.6), (4, 0), (7, -3)], LINE, 2)
    return draw


def text(s, x, y, glyph, scale, color):
    lines = {"z": [(0, 0), (6, 0), (0, 7), (6, 7)], "?": [(0, 2), (1, 0), (4, -1), (6, 1), (5, 4), (3, 6), (3, 8)],
             "!": [(3, -1), (3, 7)]}[glyph]
    s.path([(x + a * scale, y + b * scale) for a, b in lines], LINE, 2.1 * scale + 2)
    s.path([(x + a * scale, y + b * scale) for a, b in lines], color, 2.1 * scale)
    if glyph in "?!":
        s.ellipse(x + 3 * scale, y + 11.5 * scale, 1.5 * scale + 1, 1.5 * scale + 1, LINE)
        s.ellipse(x + 3 * scale, y + 11.5 * scale, 1.5 * scale, 1.5 * scale, color)


def prop(kind):
    def draw(s):
        if kind == "blush":
            s.ellipse(-20, 0, 4.4, 2.6, BLUSH); s.ellipse(20, 0, 4.4, 2.6, BLUSH)
        elif kind == "tears":
            for x in (-12, 12):
                s.shape(curve([(x, -5), (x + 3.4, 2), (x, 5), (x - 3.4, 2)], 8), "#8FD3FF", "#3A7FB5", 1)
        elif kind == "sweat":
            s.shape(curve([(0, -7), (4.4, 2), (0, 6), (-4.4, 2)], 8), "#8FD3FF", "#3A7FB5", 1.2)
        elif kind == "zzz":
            text(s, 0, 0, "z", 1.3, WHITE); text(s, 11, -11, "z", .9, WHITE)
        elif kind == "question":
            text(s, -4, -8, "?", 1.5, "#FFD23C")
        elif kind == "alert":
            text(s, -4, -8, "!", 1.5, "#FF6B4A")
        elif kind == "bulb":
            s.ellipse(0, -3, 7, 7, "#FFE14D", LINE, 1.6); s.shape([(-3, 4), (3, 4), (2.4, 9), (-2.4, 9)], "#B8C0CC", LINE, 1.4)
        elif kind == "note":
            s.path([(-4, 7), (-4, -6), (6, -9), (6, 4)], LINE, 4.4); s.ellipse(-6.5, 7, 4.6, 3.8, LINE); s.ellipse(3.5, 4, 4.6, 3.8, LINE)
            s.path([(-4, 7), (-4, -6), (6, -9), (6, 4)], "#7FE0FF", 2); s.ellipse(-6.5, 7, 3.4, 2.6, "#7FE0FF"); s.ellipse(3.5, 4, 3.4, 2.6, "#7FE0FF")
        elif kind == "heart":
            s.shape(curve([(0, 8), (-8, 0), (-6.5, -6), (-2.4, -6.5), (0, -3), (2.4, -6.5), (6.5, -6), (8, 0)], 6), "#F2415A", LINE, 1.5)
        elif kind == "sparkle":
            for x, y, r in ((0, 0, 7), (11, -8, 4.4), (-9, 8, 3.6)):
                s.shape([(x, y - r), (x + r * .25, y - r * .25), (x + r, y), (x + r * .25, y + r * .25), (x, y + r),
                         (x - r * .25, y + r * .25), (x - r, y), (x - r * .25, y - r * .25)], "#FFF2A8", "#C98A1B", .8)
        elif kind == "headphones":
            s.arc(0, 8, 25, 27, 195, 345, "#2B2F45", 4)
            for x in (-25, 25):
                s.ellipse(x, 4, 6, 9, "#FF6B8B", "#2B2F45", 2.2)
        elif kind == "nightcap":
            s.shape(curve([(-12, 6), (-6, -8), (10, -14), (24, -4), (14, -4), (12, 7)], 8), "#6C7BD9", LINE, 1.8)
            s.path([(-13, 7), (13, 8)], WHITE, 5); s.ellipse(24, -2, 4.4, 4.4, WHITE, LINE, 1.2)
        elif kind == "party":
            s.shape([(-9, 7), (1, -15), (10, 7)], "#FF6B8B", LINE, 1.8)
            s.path([(-6, 1), (7, 3)], "#FFE14D", 2.4); s.ellipse(1, -15, 3.6, 3.6, "#FFE14D", LINE, 1.2)
        elif kind == "steam":
            for x in (-28, 28):
                for r, d in ((4, 0), (3, 5)):
                    s.ellipse(x + d * (1 if x > 0 else -1), -d, r, r, "#E8EDF5", "#8A93A3", 1)
        elif kind == "mic":
            s.path([(0, 10), (0, 0)], LINE, 5); s.path([(0, 10), (0, 0)], "#5A6275", 2.6); s.ellipse(0, -4, 5, 5.4, "#C9D2E0", LINE, 1.6)
    return draw


SPRITES = {"body": body, "shadow": shadow, "arm": arm, "thumb": thumb}
SPRITES.update({"eyes_" + k: eyes(k) for k in "open closed happy wide sad soft angry heart star sleepy up dizzy wink cool".split()})
SPRITES.update({"mouth_" + k: mouth(k) for k in "smile soft flat sad wavy small half open grin tongue kiss smirk".split()})
SPRITES.update({"prop_" + k: prop(k) for k in ("blush tears sweat zzz question alert bulb note heart sparkle headphones nightcap "
                                               "party steam mic").split()})

# name: eyes, mouth, props with their place, arms (degrees from hanging down, left and right)
UP, OUT = 140, 70
FACES = {
    "neutral": ("open", "smile", [], (0, 0)),
    "happy": ("happy", "smile", ["blush"], (20, 20)),
    "laugh": ("happy", "grin", ["blush"], (50, 50)),
    "sad": ("sad", "sad", [], (0, 0)),
    "cry": ("sad", "wavy", ["tears"], (0, 0)),
    "angry": ("angry", "wavy", ["steam"], (35, 35)),
    "love": ("heart", "smile", ["blush", "heart"], (60, 60)),
    "shy": ("closed", "wavy", ["blush", "sweat"], (100, 100)),
    "surprised": ("wide", "small", ["alert"], (OUT, OUT)),
    "shocked": ("wide", "open", ["alert"], (UP, UP)),
    "think": ("up", "flat", ["question"], (0, 125)),
    "idea": ("star", "grin", ["bulb"], (0, UP)),
    "wink": ("wink", "smirk", ["blush"], (0, OUT)),
    "cool": ("cool", "smirk", [], (30, 30)),
    "relaxed": ("closed", "soft", ["blush"], (0, 0)),
    "yummy": ("happy", "tongue", ["blush"], (90, 90)),
    "kiss": ("closed", "kiss", ["blush", "heart"], (40, 40)),
    "proud": ("closed", "smirk", ["sparkle"], (45, 45)),
    "sleepy": ("sleepy", "flat", ["nightcap"], (0, 0)),
    "sleep": ("closed", "small", ["nightcap", "zzz"], (0, 0)),
    "silly": ("dizzy", "tongue", [], (UP, 30)),
    "confused": ("up", "wavy", ["question"], (30, 60)),
    "listen": ("open", "soft", [], (0, 120)),
    "care": ("soft", "soft", [], (55, 55)),
    "cheer": ("star", "grin", ["party", "sparkle"], (UP, UP)),
    "encourage": ("soft", "smile", ["sparkle"], (20, "thumb")),
    "greet": ("open", "grin", ["blush"], (10, UP)),
    "sing": ("happy", "half", ["mic", "note"], (30, 80)),
    "groove": ("happy", "smile", ["headphones", "note"], (40, 40)),
    "vibe": ("closed", "soft", ["headphones", "note"], (15, 15)),
    "worry": ("sad", "flat", ["sweat"], (20, 20)),
    "dizzy": ("dizzy", "wavy", ["sweat"], (30, 30)),
}
PLACES = {"blush": (0, -28), "tears": (0, -25), "sweat": (30, -52), "zzz": (30, -52), "question": (34, -58), "alert": (34, -58),
          "bulb": (33, -60), "note": (38, -56), "heart": (34, -58), "sparkle": (36, -56), "headphones": (0, -44),
          "nightcap": (3, -66), "party": (0, -72), "steam": (0, -56), "mic": (31, -30)}
ON_BODY = {"blush", "tears", "headphones", "nightcap", "party"}


def expression(face):
    eye, lips, props, (left, right) = face
    calm = eye in ("open", "wide", "sad", "soft", "angry", "sleepy", "up")
    layers = [{"sprite": "shadow", "at": [0, 0], "role": "shadow"}, {"sprite": "body", "at": [0, 0], "role": "body"},
              {"sprite": "arm", "at": [-31, -25], "role": "arm_left", "angle": left}]
    right_arm = "arm"
    if right == "thumb":
        right_arm, right = "thumb", 150
    layers.append({"sprite": right_arm, "at": [31, -25], "role": "arm_right", "angle": right})
    layers += [{"sprite": "prop_" + p, "at": list(PLACES[p]), "role": "body"} for p in props if p in ON_BODY]
    eyes_layer = {"sprite": "eyes_" + eye, "at": [0, -38], "role": "eyes"}
    if calm:
        eyes_layer["blink"] = "eyes_closed"
    layers.append(eyes_layer)
    layers.append({"sprite": "mouth_" + lips, "at": [0, -26], "role": "mouth", "talk": ["mouth_half", "mouth_open"]})
    layers += [{"sprite": "prop_" + p, "at": list(PLACES[p]), "role": "prop"} for p in props if p not in ON_BODY]
    return layers


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    folder = parser.parse_args().folder
    folder.mkdir(parents=True, exist_ok=True)
    sprites = {}
    for name, draw in SPRITES.items():
        sheet = Sheet()
        draw(sheet)
        image = sheet.image.resize((W, H), Image.LANCZOS)
        left, top, right, bottom = image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
        image.crop((left, top, right, bottom)).save(folder / f"{name}.png", optimize=True)
        sprites[name] = {"file": f"{name}.png", "pivot": [OX - left, OY - top]}
    manifest = {
        "name": "Ú",
        "author": "TriBot AI",
        "license": "MIT, original artwork generated by scripts/draw_mascot.py",
        "sprites": sprites,
        "expressions": {name: expression(face) for name, face in FACES.items()},
    }
    (folder / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
