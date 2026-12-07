"""Tiny pixel canvas + ImageMagick raw I/O for the PokePhone design package.

No third-party Python dependencies: PNG decode/encode is delegated to the
`magick` binary via raw RGBA streams.
"""

import os
import re
import subprocess

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../../.."))

# PokePicker UI palette (graphics/pokepicker/tiles.pal)
BG = (0xD9, 0xE8, 0xD9, 255)
SURFACE = (0xF8, 0xF6, 0xDF, 255)
HEADER = (0x18, 0x3F, 0x3B, 255)
PRIMARY = (0x31, 0x75, 0x5B, 255)
SELECTED = (0xA8, 0xD1, 0xAD, 255)
DANGER = (0xB7, 0x4E, 0x52, 255)
ACCENT = (0x77, 0xB3, 0x9B, 255)
SHADOW = (0xB9, 0xC9, 0xB5, 255)
BORDER = (0x41, 0x67, 0x5A, 255)
TEXT = (0x23, 0x3B, 0x38, 255)
MUTED = (0x52, 0x71, 0x65, 255)
LIGHT = (0xF3, 0xF8, 0xE9, 255)
WHITE = (0xFF, 0xFF, 0xFF, 255)
DARK = (0x10, 0x2B, 0x28, 255)
HIGHLIGHT = (0xC9, 0xE3, 0xCC, 255)


def _run(args, data=None):
    return subprocess.run(args, input=data, capture_output=True, check=True).stdout


def image_size(path):
    out = _run(["magick", "identify", "-format", "%w %h", path]).decode()
    w, h = out.split()
    return int(w), int(h)


def load(path):
    w, h = image_size(path)
    raw = _run(["magick", path, "-depth", "8", "rgba:-"])
    return w, h, bytearray(raw)


def save(path, w, h, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    raw = bytes(data)
    _run(["magick", "-size", f"{w}x{h}", "-depth", "8", "rgba:-", path], raw)


class Canvas:
    def __init__(self, w, h, fill=BG):
        self.w, self.h = w, h
        self.data = bytearray(fill * (w * h))

    def px(self, x, y, color):
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 4
            self.data[i:i + 4] = bytes(color)

    def fill(self, x, y, w, h, color):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.px(xx, yy, color)

    def blit(self, src, sw, sh, dx, dy):
        for y in range(sh):
            ty = dy + y
            if not (0 <= ty < self.h):
                continue
            for x in range(sw):
                tx = dx + x
                if not (0 <= tx < self.w):
                    continue
                si = (y * sw + x) * 4
                sa = src[si + 3]
                if sa == 0:
                    continue
                di = (ty * self.w + tx) * 4
                if sa == 255:
                    self.data[di:di + 4] = src[si:si + 4]
                else:
                    a = sa / 255.0
                    for k in range(3):
                        self.data[di + k] = round(src[si + k] * a + self.data[di + k] * (1 - a))
                    self.data[di + 3] = max(self.data[di + 3], sa)

    def darken(self, x, y, w, h, amount=0.25):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if 0 <= xx < self.w and 0 <= yy < self.h:
                    i = (yy * self.w + xx) * 4
                    for k in range(3):
                        self.data[i + k] = round(self.data[i + k] * (1 - amount))

    def save(self, path):
        save(path, self.w, self.h, self.data)


class TileSheet:
    def __init__(self, path):
        self.w, self.h, self.data = load(path)

    def blit(self, canvas, tile, x, y):
        col, row = tile % 16, tile // 16
        sx, sy = col * 8, row * 8
        for yy in range(8):
            for xx in range(8):
                si = ((sy + yy) * self.w + (sx + xx)) * 4
                canvas.px(x + xx, y + yy, tuple(self.data[si:si + 4]))


class Font:
    def __init__(self, png, widths_name):
        self.w, self.h, self.data = load(png)
        self.widths = parse_widths(os.path.join(ROOT, "src/fonts.c"), widths_name)
        self.charmap = parse_charmap(os.path.join(ROOT, "charmap.txt"))

    def draw(self, canvas, text, x, y, color):
        for ch in text:
            idx = self.charmap.get(ch, 0)
            col, row = idx % 16, idx // 16
            sx, sy = col * 16, row * 16
            for yy in range(16):
                for xx in range(16):
                    si = ((sy + yy) * self.w + (sx + xx)) * 4
                    r, g, b = self.data[si], self.data[si + 1], self.data[si + 2]
                    if (r, g, b) == (144, 200, 255):
                        continue
                    if (r, g, b) == (56, 56, 56):
                        canvas.px(x + xx, y + yy, color)
            advance = self.widths[idx] if idx < len(self.widths) else 6
            x += advance
        return x


def parse_charmap(path):
    table = {}
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            m = re.match(r"^'(.)'\s*=\s*([0-9A-Fa-f]{2})\s*$", line)
            if m:
                table[m.group(1)] = int(m.group(2), 16)
    return table


def parse_widths(path, name):
    text = open(path, encoding="utf-8").read()
    m = re.search(name + r"\[\]\s*=\s*\{(.*?)\};", text, re.S)
    if not m:
        raise RuntimeError(f"width table {name} not found")
    return [int(n) for n in re.findall(r"\d+", m.group(1))]


def text_width(font, text):
    total = 0
    for ch in text:
        idx = font.charmap.get(ch, 0)
        total += font.widths[idx] if idx < len(font.widths) else 6
    return total
