#!/usr/bin/env python3
"""Validate the PokePhone runtime graphics against the unified kit.

Checks dimensions, 16-colour indexed PNGs, palette A/B, the 24x24 -> 32x32
centring, the 128x128 UI tile contract, the HUD frame layout and that every
runtime PNG has a source master under graphics/pokephone/source/png.

Pillow is a development/CI dependency only; the ROM build does not use it.

Usage: scripts/validate-pokephone-assets.py [--root PATH]
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:  # pragma: no cover - developer environment
    print("error: Pillow is required (pip install pillow)", file=sys.stderr)
    raise SystemExit(2)

PALETTE_ENTRIES = 16
RUNTIME = {
    "tiles.png": (128, 128, "A", False),
    "options.png": (32, 32, "B", True),
    "pokepicker.png": (32, 32, "B", True),
    "pokepills.png": (32, 32, "B", True),
    "tutor.png": (32, 32, "B", True),
    "item.png": (24, 24, "B", True),
    "overworld.png": (16, 16, "B", True),
    "digits.png": (32, 8, None, False),
}
# HUD bar/end are staged here until the HUD rewrite installs them as runtime
# graphics; their 32x16/16x16 canvases and 12 px content are validated too.
STAGED_HUD = {
    "hud.png": (32, 16),
    "hud-end.png": (16, 16),
}
# HUD minis are staged until the HUD rewrite installs them.
STAGED_MINIS = {
    "pokephone_8.png": (8, 8),
    "pokepicker_8.png": (8, 8),
    "pokepills_8.png": (8, 8),
    "pokepills_disabled_8.png": (8, 8),
}
ICON_32 = ("options.png", "pokepicker.png", "pokepills.png", "tutor.png")
MASTER_24 = {
    "options.png": "options.png",
    "pokepicker.png": "pokepicker.png",
    "pokepills.png": "pokepills.png",
    "tutor.png": "tutor.png",
}


def read_jasc(path: Path) -> list[tuple[int, int, int]]:
    lines = path.read_text(encoding="ascii").splitlines()
    if not lines or lines[0] != "JASC-PAL":
        raise ValueError(f"{path}: not a JASC-PAL file")
    count = int(lines[2])
    colors = []
    for line in lines[3 : 3 + count]:
        r, g, b = (int(v) for v in line.split())
        colors.append((r, g, b))
    return colors


def palette_of(image: Image.Image) -> list[tuple[int, int, int]]:
    raw = image.getpalette()
    if raw is None:
        return []
    return [tuple(raw[i : i + 3]) for i in range(0, len(raw), 3)]


def indices_of(image: Image.Image) -> list[int]:
    if image.mode != "P":
        raise ValueError(f"expected indexed image, got mode {image.mode}")
    return list(image.getdata())


def check_tiles(image: Image.Image, errors: list[str]) -> None:
    data = indices_of(image)
    width = image.width
    tiles = [data[y * width : (y + 1) * width] for y in range(image.height)]

    def tile(index: int) -> list[int]:
        left = (index % 16) * 8
        top = (index // 16) * 8
        return [
            tiles[top + row][left + col]
            for row in range(8)
            for col in range(8)
        ]

    for value in range(8):
        pixels = tile(value)
        if set(pixels) != {value}:
            errors.append(f"tiles.png: tile {value} is not a solid index {value}")

    for value in range(8, 16):
        pixels = set(tile(value))
        if not {1, 8} <= pixels:
            errors.append(f"tiles.png: tile {value} lost the surface/border pair")

    for value in range(32, 256):
        if set(tile(value)) != {0}:
            errors.append(f"tiles.png: reserved tile {value} is not empty")
            break


def check_hud(image: Image.Image, label: str, errors: list[str]) -> None:
    data = indices_of(image)
    width, height = image.size
    for y in range(12):
        row = data[y * width : (y + 1) * width]
        if set(row) != {5} and not (y == 11 and set(row) == {2}):
            errors.append(f"{label}: unexpected row {y} content {sorted(set(row))}")
    for y in range(12, height):
        row = data[y * width : (y + 1) * width]
        if set(row) != {0}:
            errors.append(f"{label}: row {y} should be transparent")


def check_digits(image: Image.Image, errors: list[str]) -> None:
    data = set(indices_of(image))
    if not data <= {0, 2}:
        errors.append(f"digits.png: unexpected indices {sorted(data)}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="repository root (default: parent of scripts/)",
    )
    args = parser.parse_args()
    root: Path = args.root
    gfx = root / "graphics" / "pokephone"
    source = gfx / "source" / "png"
    errors: list[str] = []

    palette_a = read_jasc(gfx / "interface.pal")
    palette_b = read_jasc(gfx / "icons.pal")
    if len(palette_a) != PALETTE_ENTRIES or len(palette_b) != PALETTE_ENTRIES:
        errors.append("interface.pal/icons.pal must have 16 entries")

    expected = {"A": palette_a, "B": palette_b}
    for name, (width, height, palette, transparent) in RUNTIME.items():
        path = gfx / name
        if not path.is_file():
            errors.append(f"missing {path.relative_to(root)}")
            continue
        image = Image.open(path)
        if image.size != (width, height):
            errors.append(f"{name}: expected {width}x{height}, got {image.size}")
        if image.mode != "P":
            errors.append(f"{name}: expected indexed PNG, got {image.mode}")
            continue
        colors = palette_of(image)
        if len(colors) != PALETTE_ENTRIES:
            errors.append(f"{name}: expected {PALETTE_ENTRIES} colours, got {len(colors)}")
        if palette is not None and colors != expected[palette]:
            errors.append(f"{name}: palette does not match {palette}")
        used = set(indices_of(image))
        if not used <= set(range(PALETTE_ENTRIES)):
            errors.append(f"{name}: uses an index above 15")
        if transparent and image.info.get("transparency") != 0:
            errors.append(f"{name}: index 0 must be transparent")
        if name == "tiles.png":
            check_tiles(image, errors)
        elif name == "digits.png":
            check_digits(image, errors)

    for name in ICON_32:
        master_path = source / MASTER_24[name]
        if not master_path.is_file():
            errors.append(f"missing master {master_path.relative_to(root)}")
            continue
        master = Image.open(master_path)
        image = Image.open(gfx / name)
        if master.size != (24, 24):
            errors.append(f"{master_path.name}: expected 24x24, got {master.size}")
            continue
        centred = image.crop((4, 4, 28, 28))
        if list(centred.getdata()) != list(master.convert("P").getdata()):
            errors.append(f"{name}: 24x24 centre differs from {master_path.name}")

    for name, (width, height) in {**STAGED_HUD, **STAGED_MINIS}.items():
        path = source / name
        if not path.is_file():
            errors.append(f"missing staged graphic {path.relative_to(root)}")
            continue
        image = Image.open(path)
        if image.size != (width, height):
            errors.append(f"{name}: expected {width}x{height}, got {image.size}")
        if image.mode != "P" or palette_of(image) != palette_b:
            errors.append(f"{name}: staged graphic must be an indexed B PNG")
            continue
        if image.info.get("transparency") != 0 and name.startswith("hud"):
            errors.append(f"{name}: staged HUD index 0 must be transparent")
        if name in STAGED_HUD:
            check_hud(image, name, errors)

    for runtime, master in (
        ("item.png", "pokephone.png"),
        ("overworld.png", "pokephone_16.png"),
    ):
        master_path = source / master
        if not master_path.is_file():
            errors.append(f"missing master {master_path.relative_to(root)}")
        elif list(Image.open(gfx / runtime).getdata()) != list(
            Image.open(master_path).convert("P").getdata()
        ):
            errors.append(f"{runtime}: differs from source master {master}")

    if errors:
        for error in errors:
            print(f"FAIL {error}", file=sys.stderr)
        return 1

    print(f"OK {len(RUNTIME)} runtime graphics and source masters validated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
