import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import pack_songs  # noqa: E402


class PackSongsTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)

    def write(self, name, data):
        path = Path(self.folder.name) / name
        path.write_bytes(data)
        return path

    def test_entries_point_at_the_audio_without_its_tag(self):
        first = self.write("Sóng Gió - Jack, K-ICM.mp3", b"ID3\x03\0\0\0\0\0\x05cover" + b"\xff\xfbAAAA")
        second = self.write("Khong Ten.mp3", b"\xff\xfbBB")
        image, _ = pack_songs.pack([first, second], 4096)
        self.assertEqual(image[:8], b"TRISONG1")
        size = struct.unpack_from("<I", image, 8)[0]
        index = json.loads(image[12:12 + size])
        audio = [image[s["offset"]:s["offset"] + s["size"]] for s in index]
        self.assertEqual(audio, [b"\xff\xfbAAAA", b"\xff\xfbBB"])
        self.assertEqual((index[0]["title"], index[0]["artist"]), ("Sóng Gió", "Jack, K-ICM"))
        self.assertEqual(index[1]["artist"], "")

    def test_opus_length_is_stored(self):
        head = b"OggS" + bytes(24) + b"OpusHead" + struct.pack("<BBHIhB", 1, 1, 312, 48000, 0, 0)
        last = b"OggS\0\4" + struct.pack("<q", 48000 * 200 + 312) + bytes(14)
        _, index = pack_songs.pack([self.write("Lạc Trôi - Sơn Tùng M-TP.opus", head + last)], 4096)
        self.assertEqual(index[0]["seconds"], 200)
        with self.assertRaises(ValueError):
            pack_songs.pack([self.write("a - b.opus", b"not audio")], 4096)

    def test_too_large(self):
        with self.assertRaises(ValueError):
            pack_songs.pack([self.write("a - b.mp3", b"x" * 500)], 400)


if __name__ == "__main__":
    unittest.main()
