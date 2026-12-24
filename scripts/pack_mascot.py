#!/usr/bin/env python3
"""Pack a mascot folder into the sprite file that the TriBot animation engine reads.

    python scripts/pack_mascot.py mascots/banh_u

The folder holds `manifest.json` and PNG, WebP or GIF pictures. The short form needs one picture per
expression, standing on the bottom edge; the engine moves it as a whole:

    {"name": "...", "author": "...", "license": "...",
     "expressions": {"neutral": "neutral.png", "laugh": "laugh.gif"}}

The long form builds expressions from layers, which adds blinking, lip sync and moving arms. See
mascots/banh_u. `neutral` is required; an expression that is missing falls back to a similar one.
Only pack pictures that you may use. `license` is required for that reason.

File: header, sprites, expressions, layers, then the pictures. A picture has 16 RGBA colours and runs
of one byte each: length - 1 in the high half, colour in the low half.
"""
import argparse
import json
import struct
from pathlib import Path

from PIL import Image, ImageSequence

MAGIC = b"TRIMASC1"
ROLES = ["body", "eyes", "mouth", "arm_left", "arm_right", "prop", "shadow", "frames"]
MAX_WIDTH, MAX_HEIGHT = 150, 84
MAX_FRAMES = 24
NONE = 0xFFFF
HEADER = struct.Struct("<8sHHHH")
SPRITE = struct.Struct("<IIHHhh")
EXPRESSION = struct.Struct("<16sHH")
LAYER = struct.Struct("<HHHhhhBB")


def nearest(p, colors):
    return min(range(len(colors)), key=lambda i: sum((a - b) ** 2 for a, b in zip(p, colors[i])))


def on_screen(color):
    """The closest colour of a 16-bit screen (5, 6 and 5 bits), so that nothing is lost by cutting bits off."""
    red, green, blue = (round(v * m / 255) for v, m in zip(color, (31, 63, 31)))
    return red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2


def choose_colors(pixels, count):
    """k-means on the distinct colours. Rare ones, such as a pink cheek, count for more than their size."""
    groups = {}
    for p in pixels:
        groups.setdefault(tuple(v >> 3 for v in p), []).append(p)
    points = [(tuple(sum(p[k] for p in g) / len(g) for k in range(3)), len(g) ** 0.6) for g in groups.values()]
    if not points:
        return []
    centers = [max(points, key=lambda q: q[1])[0]]
    while len(centers) < min(count, len(points)):
        far = max(points, key=lambda q: q[1] * min(sum((a - b) ** 2 for a, b in zip(q[0], c)) for c in centers))
        if far[0] in centers:
            break
        centers.append(far[0])
    for _ in range(12):
        members = [[] for _ in centers]
        for q in points:
            members[nearest(q[0], centers)].append(q)
        centers = [tuple(sum(q[0][k] * q[1] for q in m) / sum(q[1] for q in m) for k in range(3)) if m else c
                   for m, c in zip(members, centers)]
    # The final colour is the true average, so that large areas keep their exact shade.
    sums = [[0, 0, 0, 0] for _ in centers]
    for g in groups.values():
        total = sums[nearest(tuple(sum(p[k] for p in g) / len(g) for k in range(3)), centers)]
        for p in g:
            for k in range(3):
                total[k] += p[k]
            total[3] += 1
    return [on_screen([v / t[3] for v in t[:3]]) for t in sums if t[3]]


def encode(image):
    """16 colours with transparency, run-length coded."""
    image = image.convert("RGBA")
    pixels = [tuple(p) for p in zip(*[iter(image.tobytes())] * 4)]
    # Colour 0 is empty, 1 to 3 are the soft edge in one colour, the others are solid.
    edge = [p for p in pixels if 24 < p[3] < 224]
    average = [sum(p[k] * p[3] for p in edge) // max(1, sum(p[3] for p in edge)) for k in range(3)]
    palette = [(0, 0, 0, 0)] + [(*average, alpha) for alpha in (64, 128, 192)]
    solid = [p[:3] for p in pixels if p[3] >= 224]
    colors = choose_colors(solid, 12)
    palette += [(*color, 255) for color in colors]
    index = {p: 4 + nearest(p, colors) for p in set(solid)}
    data = [index[p[:3]] if p[3] >= 224 else 0 if p[3] <= 24 else min(3, max(1, round(p[3] / 64))) for p in pixels]
    palette = b"".join(bytes(color) for color in palette).ljust(64, b"\0")
    out, i = bytearray(palette), 0
    while i < len(data):
        run = 1
        while run < 16 and i + run < len(data) and data[i + run] == data[i]:
            run += 1
        out.append((run - 1) << 4 | data[i])
        i += run
    return bytes(out)


class Packer:
    def __init__(self, folder):
        self.folder = folder
        self.sprites = []  # (image, pivot)
        self.names = {}

    def open(self, file):
        path = (self.folder / file).resolve()
        if self.folder.resolve() not in path.parents:
            raise ValueError(f"{file} is outside the mascot folder")
        with Image.open(path) as image:
            image.load()
            return [(f.convert("RGBA"), f.info.get("duration", 100) or 100) for f in ImageSequence.Iterator(image)]

    def add(self, image, pivot):
        if image.width > MAX_WIDTH or image.height > MAX_HEIGHT:
            raise ValueError(f"a sprite of {image.width}x{image.height} is larger than {MAX_WIDTH}x{MAX_HEIGHT}")
        self.sprites.append((image, pivot))
        return len(self.sprites) - 1

    def sprite(self, name):
        if name not in self.names:
            info = self.manifest["sprites"][name]
            self.names[name] = self.add(self.open(info["file"])[0][0], info["pivot"])
        return self.names[name]

    def whole_picture(self, file):
        """One layer for a still picture, or for all frames of an animation."""
        if file in self.names:
            return self.names[file]
        frames, delays = zip(*self.open(file))
        step = -(-len(frames) // MAX_FRAMES)
        delay = min(max(sum(delays) // len(delays) * step, 40), 1000)
        frames = frames[::step]
        # The same crop for every frame, so that the picture does not jump.
        boxes = [f.getchannel("A").getbbox() for f in frames]
        boxes = [b for b in boxes if b]
        if not boxes:
            raise ValueError(f"{file} is empty")
        box = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
        scale = min(MAX_WIDTH / (box[2] - box[0]), (MAX_HEIGHT - 6) / (box[3] - box[1]), 1)
        size = (max(1, round((box[2] - box[0]) * scale)), max(1, round((box[3] - box[1]) * scale)))
        first = len(self.sprites)
        for frame in frames:
            self.add(frame.crop(box).resize(size, Image.LANCZOS), (size[0] // 2, size[1]))
        layer = (first, len(frames), delay, 0, 0, 0, ROLES.index("frames"), 0)
        self.names[file] = layer
        return layer

    def pack(self):
        self.manifest = json.loads((self.folder / "manifest.json").read_text(encoding="utf-8"))
        if not self.manifest.get("license"):
            raise ValueError("manifest.json must say under which `license` the pictures are used")
        if "neutral" not in self.manifest["expressions"]:
            raise ValueError("the expression `neutral` is required")
        layers, expressions = [], []
        for name, value in self.manifest["expressions"].items():
            if len(name.encode()) > 15:
                raise ValueError(f"expression name too long: {name}")
            start = len(layers)
            if isinstance(value, str):
                layers.append(self.whole_picture(value))
            else:
                for layer in value:
                    role = layer.get("role", "body")
                    talk = layer.get("talk", [])
                    second = layer["blink"] if "blink" in layer else talk[0] if talk else None
                    third = talk[1] if len(talk) > 1 else None
                    layers.append((self.sprite(layer["sprite"]), self.sprite(second) if second else NONE,
                                   self.sprite(third) if third else NONE, *layer["at"], layer.get("angle", 0),
                                   ROLES.index(role), 0))
            expressions.append((name.encode(), start, len(layers) - start))

        offset = (HEADER.size + SPRITE.size * len(self.sprites) + EXPRESSION.size * len(expressions) +
                  LAYER.size * len(layers))
        table, pictures = b"", b""
        for image, (x, y) in self.sprites:
            data = encode(image)
            table += SPRITE.pack(offset + len(pictures), len(data), *image.size, x, y)
            pictures += data
        return (HEADER.pack(MAGIC, len(self.sprites), len(expressions), len(layers), 0) + table +
                b"".join(EXPRESSION.pack(*e) for e in expressions) + b"".join(LAYER.pack(*l) for l in layers) + pictures)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path, nargs="?", help="default: mascot.pack in the folder, which the build uses")
    parser.add_argument("--max-size", type=lambda text: int(text, 0), default=128 * 1024)
    args = parser.parse_args()
    packer = Packer(args.folder)
    data = packer.pack()
    if len(data) > args.max_size:
        raise SystemExit(f"The pack has {len(data)} bytes, {args.max_size} are allowed. Use fewer or smaller pictures.")
    output = args.output or args.folder / "mascot.pack"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data)
    print(f"{packer.manifest['name']}: {len(packer.sprites)} sprites, {len(packer.manifest['expressions'])} expressions, "
          f"{len(data)} bytes")


if __name__ == "__main__":
    main()
