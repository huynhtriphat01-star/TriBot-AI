#!/usr/bin/env python3
"""Pack "Title - Artist.opus" (or .mp3) files into an image for the TriBot "songs" flash partition."""

import argparse
import json
import struct
import sys
from pathlib import Path


def strip_id3(data):
    """Drop the leading ID3v2 tag, which often holds a large cover picture."""
    if data[:3] != b"ID3" or len(data) < 10:
        return data
    size = data[6] << 21 | data[7] << 14 | data[8] << 7 | data[9]
    return data[10 + size + (10 if data[5] & 0x10 else 0):]


def opus_seconds(data):
    """Length of an Ogg Opus file: the sample count in its last page, less the samples to skip."""
    last, head = data.rfind(b"OggS"), data.find(b"OpusHead")
    if data[:4] != b"OggS" or head < 0 or last + 14 > len(data):
        raise ValueError("not an Ogg Opus file")
    skip = struct.unpack_from("<H", data, head + 10)[0]
    return round((struct.unpack_from("<q", data, last + 6)[0] - skip) / 48000)


def pack(files, capacity):
    songs = []
    for path in files:
        title, _, artist = path.stem.partition(" - ")
        data = path.read_bytes()
        extra = {}
        if path.suffix == ".opus":
            try:
                extra["seconds"] = opus_seconds(data)
            except ValueError as error:
                raise ValueError(f"{path.name}: {error}") from None
        songs.append((title.strip(), artist.strip(), strip_id3(data), extra))
    # Offsets are part of the index, so repeat until its size settles.
    start = 0
    while True:
        offset, index = start, []
        for title, artist, data, extra in songs:
            index.append({"title": title, "artist": artist, "offset": offset, "size": len(data), **extra})
            offset += len(data)
        text = json.dumps(index, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        if 12 + len(text) <= start:
            break
        start = 12 + len(text) + 16
    image = b"TRISONG1" + struct.pack("<I", len(text)) + text
    image += b"\0" * (start - len(image)) + b"".join(data for _, _, data, _ in songs)
    if len(image) > capacity:
        raise ValueError(f"{len(image)} bytes do not fit in {capacity}")
    return image, index


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--capacity", type=lambda v: int(v, 0), default=0xB10000)
    args = parser.parse_args()
    files = sorted(path for path in args.folder.iterdir() if path.suffix in (".mp3", ".opus"))
    if not files:
        sys.exit(f"No .opus or .mp3 files in {args.folder}")
    try:
        image, index = pack(files, args.capacity)
    except ValueError as error:
        sys.exit(f"Error: {error}")
    args.output.write_bytes(image)
    for song in index:
        print(f"{song['title']} - {song['artist']}: {song['size']} bytes")
    print(f"{len(image)} of {args.capacity} bytes used")


if __name__ == "__main__":
    main()
