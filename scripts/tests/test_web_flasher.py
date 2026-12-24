import csv
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from make_web_flasher import make, notices, version  # noqa: E402


class WebFlasherTest(unittest.TestCase):
    def test_parts_never_touch_the_owners_data(self):
        rows = [[cell.strip() for cell in row] for row in csv.reader(
            line for line in (ROOT / "partitions/v2/16m_tribot.csv").read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.startswith("#"))]
        start = {row[0]: int(row[3], 0) for row in rows}
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder) / "build"
            build.mkdir()
            files = {hex(start["ota_0"]): "app.bin", "0x0": "bootloader.bin", hex(start["assets"]): "assets.bin"}
            for name in files.values():
                (build / name).write_bytes(b"x")
            (build / "flasher_args.json").write_text(json.dumps({"flash_files": files}))
            (build / "xiaozhi.map").write_text("")
            (build / "merged-binary.bin").write_bytes(b"x")
            (ROOT / "managed_components").mkdir(exist_ok=True)
            out = Path(folder) / "out"
            parts = make(build, out)["builds"][0]["parts"]
            self.assertTrue((out / f"tribot-ai-{version()}.bin").exists())
            self.assertIn("MIT License", (out / "LICENSES.txt").read_text(encoding="utf-8"))
            self.assertEqual([part["path"] for part in parts], ["bootloader.bin", "app.bin", "assets.bin"])
            self.assertTrue((out / "index.html").exists() and (out / "app.bin").exists())
            for name in ("nvs", "songs", "user"):
                self.assertNotIn(start[name], [part["offset"] for part in parts])

    def test_only_linked_components_are_credited(self):
        with tempfile.TemporaryDirectory() as folder:
            for name, file, text in (("a__used", "LICENSE", "Terms of A"), ("b__used", "idf_component.yml", "license: MIT\n"),
                                     ("c__unused", "LICENSE", "Terms of C")):
                (Path(folder) / name).mkdir()
                (Path(folder) / name / file).write_text(text)
            text = notices(Path(folder), "esp-idf/a__used/x.a esp-idf/b__used/y.a")
        self.assertIn("a/used\n\nTerms of A", text)
        self.assertIn("b/used\n\nLicence: MIT", text)
        self.assertNotIn("Terms of C", text)

    def test_guides_name_the_right_addresses(self):
        for guide in ("mascots/README.md", "main/boards/tribot-ai/README.md"):
            text = (ROOT / guide).read_text(encoding="utf-8")
            self.assertIn("0x3e0000", text, guide)
            self.assertNotIn("0x800000", text, guide)


if __name__ == "__main__":
    unittest.main()
