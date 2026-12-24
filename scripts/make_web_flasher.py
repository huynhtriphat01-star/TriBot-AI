"""Collects a finished build and docs/flash into a folder that installs TriBot from a browser.

    python scripts/make_web_flasher.py [build] [build/web-flasher]

The parts stay separate, so an update leaves Wi-Fi settings, memories and songs alone. The folder also
gets the whole firmware as one file, for esptool, and the licences of the libraries inside it.
"""
import json
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def version() -> str:
    """The newest version in the changelog. The firmware itself reports the XiaoZhi version it is based on."""
    return re.search(r"^## (\d+\.\d+\.\d+)", (ROOT / "CHANGELOG.md").read_text(encoding="utf-8"), re.M)[1]


def notices(components: Path, linked: str) -> str:
    """The licence of every component from the registry that the linker map mentions."""
    texts = [
        "TriBot AI contains the software below. It also contains parts of ESP-IDF, whose licences are listed at\n"
        "https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/COPYRIGHT.html\n",
        "TriBot AI and XiaoZhi ESP32\n\n" + (ROOT / "LICENSE").read_text(encoding="utf-8"),
    ]
    for folder in sorted(components.iterdir()):
        if not folder.is_dir() or folder.name not in linked:
            continue
        files = sorted(f for f in folder.iterdir() if f.is_file() and re.match(r"licen[cs]e|copying", f.name, re.I))
        text = "\n".join(f.read_text(encoding="utf-8", errors="replace") for f in files)
        if not text:
            about = (folder / "idf_component.yml").read_text(encoding="utf-8")
            name = re.search(r"^license:\s*(.+)$", about, re.M)
            text = f"Licence: {name[1].strip()}\n" if name else "No licence file; see its page in the ESP Component Registry.\n"
        texts.append(folder.name.replace("__", "/", 1) + "\n\n" + text)
    return ("\n" + "=" * 80 + "\n").join(texts)


def make(build: Path, out: Path) -> dict:
    files = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))["flash_files"]
    shutil.copytree(ROOT / "docs" / "flash", out, dirs_exist_ok=True)
    parts = []
    for offset, name in sorted(files.items(), key=lambda item: int(item[0], 0)):
        shutil.copyfile(build / name, out / Path(name).name)
        parts.append({"path": Path(name).name, "offset": int(offset, 0)})
    manifest = {
        "name": "TriBot AI",
        "version": version(),
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": parts}],
    }
    if (build / "merged-binary.bin").exists():
        shutil.copyfile(build / "merged-binary.bin", out / f"tribot-ai-{version()}.bin")
    linked = (build / "xiaozhi.map").read_text(encoding="utf-8", errors="replace")
    (out / "LICENSES.txt").write_text(notices(ROOT / "managed_components", linked), encoding="utf-8")
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


if __name__ == "__main__":
    build = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "build")
    print(json.dumps(make(build, Path(sys.argv[2]) if len(sys.argv) > 2 else build / "web-flasher"), indent=2))
