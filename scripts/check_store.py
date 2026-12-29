#!/usr/bin/env python3
"""Checks that the store page (store/README.md) stays within Google Play's limits.

    scripts/check_store.py
"""

import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STORE = ROOT / "store"
LANGUAGES = ["en", "nl"]
# Each text's most characters. The full description's holds with the ads'
# paragraph under it too, as it is in the build that shows ads.
TEXTS = {
    ("title.txt",): 30,
    ("short_description.txt",): 80,
    ("full_description.txt", "ads_paragraph.txt"): 4000,
}
ICON = ROOT / "app/godot/icons/icon.png"
SCREENSHOTS = range(2, 9)
SCREENSHOT_SIZE = (1920, 1080)


def png_size(path):
    """A PNG's (width, height), from its header."""
    return struct.unpack(">II", path.read_bytes()[16:24])


def jpg_size(path):
    """A JPEG's (width, height), from its frame header."""
    data, at = path.read_bytes(), 2
    while at + 9 <= len(data) and data[at] == 0xFF:
        if data[at + 1] in (0xC0, 0xC1, 0xC2):
            height, width = struct.unpack(">HH", data[at + 5 : at + 9])
            return width, height
        at += 2 + struct.unpack(">H", data[at + 2 : at + 4])[0]
    return None


def text(path):
    """A text as it is pasted, "" if the file is not there."""
    return path.read_text(encoding="utf-8").strip() if path.is_file() else ""


def picture_problems(path, size):
    """Whether the picture is there, a .jpg of `size` (width, height).

    Not a .png: Godot saves those with transparency, which Play refuses.
    """
    actual = jpg_size(path) if path.is_file() else "missing"
    return [] if actual == size else [f"{path.relative_to(ROOT)} is {actual}, not {size}"]


def problems():
    found = []
    for language in LANGUAGES:
        for names, most in TEXTS.items():
            texts = [text(STORE / language / name) for name in names]
            found += [f"store/{language}/{n}: missing or empty" for n, t in zip(names, texts) if not t]
            length = len("\n\n".join(texts))
            if length > most:
                found.append(
                    f"store/{language}/{' + '.join(names)}: {length} characters, at most {most}"
                )
        shots = sorted((STORE / language / "screenshots").glob("*.jpg"))
        if len(shots) not in SCREENSHOTS:
            found.append(f"store/{language}/screenshots: {len(shots)} pictures, not 2 to 8")
        for shot in shots:
            found += picture_problems(shot, SCREENSHOT_SIZE)
    found += picture_problems(STORE / "feature_graphic.jpg", (1024, 500))
    if png_size(ICON) != (512, 512):
        found.append(f"{ICON.relative_to(ROOT)} is not 512 x 512")
    return found


def main():
    found = problems()
    for problem in found:
        print(problem, file=sys.stderr)
    if not found:
        print("the store page is within Google Play's limits")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
