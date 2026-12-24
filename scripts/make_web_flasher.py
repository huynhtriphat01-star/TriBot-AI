"""Collects a finished build and docs/flash into a folder that installs TriBot from a browser.

    python scripts/make_web_flasher.py [build] [build/web-flasher]

The parts stay separate, so an update leaves Wi-Fi settings, memories and songs alone.
"""
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def make(build: Path, out: Path) -> dict:
    description = json.loads((build / "project_description.json").read_text(encoding="utf-8"))
    files = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))["flash_files"]
    shutil.copytree(ROOT / "docs" / "flash", out, dirs_exist_ok=True)
    parts = []
    for offset, name in sorted(files.items(), key=lambda item: int(item[0], 0)):
        shutil.copyfile(build / name, out / Path(name).name)
        parts.append({"path": Path(name).name, "offset": int(offset, 0)})
    manifest = {
        "name": "TriBot AI",
        "version": description["project_version"],
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": parts}],
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


if __name__ == "__main__":
    build = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "build")
    print(json.dumps(make(build, Path(sys.argv[2]) if len(sys.argv) > 2 else build / "web-flasher"), indent=2))
