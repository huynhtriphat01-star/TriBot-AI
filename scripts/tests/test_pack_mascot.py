"""Tests for scripts/pack_mascot.py."""
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

try:
    from PIL import Image
    import pack_mascot
except ImportError:
    Image = None


@unittest.skipIf(Image is None, "Pillow is not installed")
class PackMascotTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.folder = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def pack(self, expressions, **more):
        manifest = {"name": "x", "license": "own work", "expressions": expressions, **more}
        (self.folder / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
        packer = pack_mascot.Packer(self.folder)
        return packer, packer.pack()

    @staticmethod
    def decode(data, index):
        offset, size, width, height, _, _ = pack_mascot.SPRITE.unpack_from(data, pack_mascot.HEADER.size + index * 16)
        palette = [tuple(data[offset + i * 4:offset + i * 4 + 4]) for i in range(16)]
        pixels = [palette[b & 15] for b in data[offset + 64:offset + size] for _ in range((b >> 4) + 1)]
        assert len(pixels) == width * height
        return width, height, pixels

    def test_whole_pictures_and_animations(self):
        picture = Image.new("RGBA", (300, 400))
        picture.paste((10, 200, 30, 255), (50, 100, 250, 400))
        picture.save(self.folder / "still.png")
        frames = [Image.new("RGBA", (60, 60), color) for color in ((255, 0, 0, 255), (0, 0, 255, 255), (0, 255, 0, 255))]
        frames[0].save(self.folder / "move.gif", save_all=True, append_images=frames[1:], duration=120)
        packer, data = self.pack({"neutral": "still.png", "laugh": "move.gif"})
        self.assertEqual(struct.unpack_from("<HHH", data, 8), (4, 2, 2))
        width, height, pixels = self.decode(data, 0)
        self.assertEqual((width, height), (72, 108))  # Cropped, then reduced to fit
        self.assertEqual(pixels[len(pixels) // 2 + 20], (8, 199, 33, 255))
        self.assertEqual(self.decode(data, 2)[2][0], (0, 0, 255, 255))

    def test_refuses_what_it_should(self):
        Image.new("RGBA", (10, 10), "red").save(self.folder / "a.png")
        with self.assertRaisesRegex(ValueError, "license"):
            self.pack({"neutral": "a.png"}, license="")
        with self.assertRaisesRegex(ValueError, "neutral"):
            self.pack({"happy": "a.png"})
        with self.assertRaisesRegex(ValueError, "outside"):
            self.pack({"neutral": "../a.png"})

    def test_original_mascot_fits(self):
        packer = pack_mascot.Packer(ROOT / "mascots" / "banh_u")
        data = packer.pack()
        self.assertLess(len(data), 40 * 1024)
        self.assertEqual(data[:16], (packer.folder / "mascot.pack").read_bytes()[:16], "run pack_mascot.py again")
        self.assertGreaterEqual(len(packer.manifest["expressions"]), 30)


if __name__ == "__main__":
    unittest.main()
