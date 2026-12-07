"""Clean PokePills HUD sprites and palette.

The owner's attachment (`/tmp/pokepills-assets/pill-assets`) is a blurry design
mockup, not production art. This generator rebuilds crisp 8x8 indexed sprites
from the mockup's green/white/grey language, then copies them into
`graphics/pokephone/` for the GBA asset pipeline.

Outputs (docs package and graphics source):
  assets/hud/pill.png        graphics/pokephone/pill.png        8x8
  assets/hud/pill-dim.png    graphics/pokephone/pill-dim.png    8x8
  assets/hud/digits.png      graphics/pokephone/digits.png      32x8 (0-3)
  assets/hud/pill.pal        graphics/pokephone/pill.pal        16 JASC colours
  assets/icons/pokepills@32.png  graphics/pokephone/pokepills.png  32x32 Home icon
                                 graphics/pokephone/pokepills.pal  16 JASC colours
"""

import os
import shutil

from assets import write_indexed_png
from pix import ROOT

DOCS = os.path.join(ROOT, "docs/specs/pokephone-ui/assets/hud")
ICONS = os.path.join(ROOT, "docs/specs/pokephone-ui/assets/icons")
GFX = os.path.join(ROOT, "graphics/pokephone")

# 16 colours. 0 is transparent for OBJ tiles; 1 is white, 2 is the dark digit
# index (legible on the pale HUD bar), 3-6 are the pill greens, 7-10 the dim
# grey variant.
PALETTE = [
    (0, 0, 0),          # 0 transparent
    (248, 248, 248),    # 1 white
    (30, 58, 43),       # 2 dark green (digits)
    (186, 230, 167),    # 3 light green highlight
    (139, 202, 113),    # 4 pill green
    (68, 126, 57),      # 5 pill outline
    (46, 90, 43),       # 6 deep green shadow
    (164, 159, 188),    # 7 dim body
    (214, 215, 218),    # 8 dim highlight
    (58, 61, 66),       # 9 dim outline
    (248, 246, 223),    # 10 pale
    (110, 175, 89),     # 11 mid green
    (255, 255, 255),    # 12 white
    (0, 0, 0),          # 13 black
    (82, 113, 101),     # 14 muted
    (210, 194, 250),    # 15 mockup accent
]

PILL_NORMAL = [
    "..5555..",
    ".533334.",
    "53144445",
    "53144445",
    "53144445",
    "53144445",
    ".533334.",
    "..5555..",
]

PILL_DIM = [
    "..9999..",
    ".988889.",
    "98777789",
    "98777789",
    "98777789",
    "98777789",
    ".988889.",
    "..9999..",
]

# 5x7 glyphs (0-3), placed at x=1, y=1 inside the 8x8 digit frame.
DIGITS = [
    [
        "01110",
        "10001",
        "10011",
        "10101",
        "11001",
        "10001",
        "01110",
    ],
    [
        "00100",
        "01100",
        "00100",
        "00100",
        "00100",
        "00100",
        "01110",
    ],
    [
        "01110",
        "10001",
        "00001",
        "00010",
        "00100",
        "01000",
        "11111",
    ],
    [
        "11110",
        "00001",
        "00001",
        "01110",
        "00001",
        "00001",
        "11110",
    ],
]


def grid_indices(rows):
    out = []
    for row in rows:
        for ch in row:
            out.append(0 if ch == "." else int(ch))
    return out


def digit_grid(rows):
    out = []
    for y in range(8):
        for x in range(8):
            gx, gy = x - 1, y - 1
            if 0 <= gx < 5 and 0 <= gy < 7 and rows[gy][gx] != "0":
                out.append(2)
            else:
                out.append(0)
    return out


def jasc(path):
    lines = ["JASC-PAL", "0100", str(len(PALETTE))]
    lines += ["%d %d %d" % rgb for rgb in PALETTE]
    with open(path, "w", encoding="ascii", newline="\r\n") as fh:
        fh.write("\n".join(lines) + "\n")


def pill_icon_indices():
    """32x32 Home icon: rounded frame + horizontal capsule, pill.pal indices."""
    grid = [0] * (32 * 32)

    def put(x, y, v):
        if 0 <= x < 32 and 0 <= y < 32:
            grid[y * 32 + x] = v

    # Rounded frame matching the PokePicker/Options silhouette.
    for x in range(1, 31):
        put(x, 1, 13)
        put(x, 30, 13)
    for y in range(1, 31):
        put(1, y, 13)
        put(30, y, 13)
    for x in range(2, 30):
        put(x, 2, 6)
        put(x, 29, 6)
    for y in range(2, 30):
        put(2, y, 6)
        put(29, y, 6)
    for y in range(3, 29):
        for x in range(3, 29):
            put(x, y, 2)
    for y in range(3, 7):
        for x in range(3, 29):
            put(x, y, 6)
    for x, y in ((1, 1), (30, 1), (1, 30), (30, 30),
                 (0, 0), (31, 0), (0, 31), (31, 31)):
        put(x, y, 0)

    # Horizontal capsule (20x8) at x=6, y=12: white top, green bottom.
    left, top, width, height = 6, 12, 20, 8
    for oy in range(height):
        y = top + oy
        if oy in (0, height - 1):
            xmin, xmax = left + 2, left + width - 3
        elif oy in (1, height - 2):
            xmin, xmax = left + 1, left + width - 2
        else:
            xmin, xmax = left, left + width - 1
        for x in range(xmin, xmax + 1):
            if x in (xmin, xmax) or oy in (0, height - 1):
                put(x, y, 13)
            elif oy <= 3:
                put(x, y, 1 if oy <= 2 else 8)
            else:
                put(x, y, 4 if oy <= 6 else 5)

    for x, y, v in ((left + 3, top + 2, 12), (left + 4, top + 2, 12),
                    (left + 3, top + 3, 12), (left + 5, top + 2, 8),
                    (left + width - 4, top + 5, 3)):
        put(x, y, v)

    return grid


def emit():
    os.makedirs(DOCS, exist_ok=True)
    os.makedirs(ICONS, exist_ok=True)
    os.makedirs(GFX, exist_ok=True)

    assets = {
        "pill.png": (8, 8, grid_indices(PILL_NORMAL)),
        "pill-dim.png": (8, 8, grid_indices(PILL_DIM)),
    }

    digits = []
    glyphs = [digit_grid(glyph) for glyph in DIGITS]
    for y in range(8):
        for glyph in glyphs:
            digits += glyph[y * 8:(y + 1) * 8]
    assets["digits.png"] = (32, 8, digits)

    for name, (w, h, indices) in assets.items():
        docs_path = os.path.join(DOCS, name)
        write_indexed_png(docs_path, w, h, indices, PALETTE)
        shutil.copyfile(docs_path, os.path.join(GFX, name))

    docs_pal = os.path.join(DOCS, "pill.pal")
    jasc(docs_pal)
    shutil.copyfile(docs_pal, os.path.join(GFX, "pill.pal"))

    icon_docs = os.path.join(ICONS, "pokepills@32.png")
    write_indexed_png(icon_docs, 32, 32, pill_icon_indices(), PALETTE)
    shutil.copyfile(icon_docs, os.path.join(GFX, "pokepills.png"))
    icon_pal = os.path.join(ICONS, "pokepills.pal")
    jasc(icon_pal)
    shutil.copyfile(icon_pal, os.path.join(GFX, "pokepills.pal"))


if __name__ == "__main__":
    emit()
    print("PokePills assets written")
