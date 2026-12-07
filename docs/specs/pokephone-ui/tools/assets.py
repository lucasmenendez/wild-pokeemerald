"""Generate the PokePhone design assets from the repository UI system."""

import os
import shutil
import struct
import subprocess
import zlib

from pix import (ROOT, Canvas, load, save, BG, SURFACE, HEADER, PRIMARY,
                 SELECTED, DANGER, ACCENT, SHADOW, BORDER, TEXT, MUTED,
                 LIGHT, WHITE, DARK, HIGHLIGHT)

OUT = os.path.join(ROOT, "docs/specs/pokephone-ui")


def phone_icon():
    c = Canvas(8, 8, (0, 0, 0, 0))
    # Handset silhouette: 5 px body, antenna, screen and call button.
    c.fill(2, 0, 1, 1, DARK)
    c.fill(2, 1, 5, 7, DARK)
    c.fill(3, 2, 3, 5, SURFACE)
    c.fill(3, 3, 3, 2, ACCENT)
    c.fill(3, 5, 3, 1, DANGER)
    c.px(3, 2, HIGHLIGHT)
    path = os.path.join(OUT, "assets/icons/phone@8.png")
    c.save(path)
    subprocess.run(["magick", path, "-colors", "16", "PNG8:" + path], check=True)


def read_jasc(path):
    lines = [line.strip() for line in open(path) if line.strip()]
    count = int(lines[2])
    return [tuple(int(v) for v in line.split()) for line in lines[3:3 + count]]


def write_indexed_png(path, width, height, indices, palette):
    """Write a 4bpp indexed PNG (colour type 3) with index 0 transparent."""
    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload
                + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", width, height, 4, 3, 0, 0, 0)
    plte = b"".join(bytes(rgb) for rgb in palette)
    trns = bytes([0] + [255] * (len(palette) - 1))

    rows = bytearray()
    for y in range(height):
        rows.append(0)  # filter type
        for x in range(0, width, 2):
            hi = indices[y * width + x]
            lo = indices[y * width + x + 1] if x + 1 < width else 0
            rows.append((hi << 4) | lo)

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", ihdr)
           + chunk(b"PLTE", plte)
           + chunk(b"tRNS", trns)
           + chunk(b"IDAT", zlib.compress(bytes(rows), 9))
           + chunk(b"IEND", b""))
    with open(path, "wb") as fh:
        fh.write(png)


def nearest_upscale(src, sw, sh, factor):
    out = []
    for y in range(sh * factor):
        sy = y // factor
        for x in range(sw * factor):
            sx = x // factor
            si = (sy * sw + sx) * 4
            out.append(tuple(src[si:si + 4]))
    return out


def sprite_from_phone(src, sw, sh, factor, palette):
    """Upscale the existing phone glyph on the PokePicker palette."""
    index_of = {rgb: i for i, rgb in enumerate(palette)}
    pixels = nearest_upscale(src, sw, sh, factor)
    indices = []
    for r, g, b, a in pixels:
        if a == 0:
            indices.append(0)
            continue
        idx = index_of.get((r, g, b))
        if idx is None:
            raise SystemExit("phone colour not in tiles.pal: %r" % ((r, g, b),))
        indices.append(idx)
    return indices


def pokephone_sprites():
    pal_path = os.path.join(ROOT, "graphics/pokepicker/tiles.pal")
    palette = read_jasc(pal_path)
    sw, sh, src = load(os.path.join(OUT, "assets/icons/phone@8.png"))

    shutil.copyfile(pal_path, os.path.join(OUT, "assets/icons/pokephone-sprites.pal"))

    sprites = [
        ("pokephone-item.png", 3),          # bag icon 24 x 24
        ("pokephone-overworld.png", 2),     # overworld 16 x 16
        ("pokephone-overworld@2x.png", 4),  # 32 x 32 preview
    ]
    for name, factor in sprites:
        indices = sprite_from_phone(src, sw, sh, factor, palette)
        path = os.path.join(OUT, "assets/icons", name)
        write_indexed_png(path, sw * factor, sh * factor, indices, palette)


def hud_assets():
    ball_w, ball_h, ball = load(os.path.join(OUT, "assets/hud/ball-transparent.png"))
    phone_w, phone_h, phone = load(os.path.join(OUT, "assets/icons/phone@8.png"))
    pill_w, pill_h, pill = load(os.path.join(OUT, "assets/hud/pill.png"))
    dig_w, dig_h, digits = load(os.path.join(OUT, "assets/hud/digits.png"))

    def digit_frame(count):
        frame = bytearray(8 * 8 * 4)
        for y in range(8):
            for x in range(8):
                si = (y * dig_w + count * 8 + x) * 4
                di = (y * 8 + x) * 4
                frame[di:di + 4] = digits[si:si + 4]
        return frame

    # 4-tile sheet: bar, bar with bottom border, phone, ball.
    sheet = Canvas(32, 8, (0, 0, 0, 0))
    sheet.fill(0, 0, 8, 8, SURFACE)
    sheet.fill(8, 0, 8, 8, SURFACE)
    sheet.fill(8, 7, 8, 1, SHADOW)
    sheet.blit(phone, 8, 8, 16, 0)
    sheet.blit(ball, 8, 8, 24, 0)
    path = os.path.join(OUT, "assets/hud/hud-tiles.png")
    sheet.save(path)
    subprocess.run(["magick", path, "-colors", "16", "PNG8:" + path], check=True)
    shutil.copyfile(os.path.join(ROOT, "graphics/pokepicker/tiles.pal"),
                    os.path.join(OUT, "assets/hud/hud.pal"))

    def strip(name, pick):
        c = Canvas(240, 8, SURFACE)
        c.fill(0, 7, 240, 1, SHADOW)
        c.blit(phone, 8, 8, 2, 0)
        if pick:
            c.blit(ball, 8, 8, 14, 0)
        c.blit(pill, pill_w, pill_h, 26, 0)
        c.blit(digit_frame(3), 8, 8, 34, 0)
        c.save(os.path.join(OUT, "assets/hud", name))

    strip("preview-on-empty.png", False)
    strip("preview-on-pick.png", True)
    # OFF is an empty framed strip: the screen draws the frame and the note.
    Canvas(240, 8, (0, 0, 0, 0)).save(os.path.join(OUT, "assets/hud/preview-off.png"))


if __name__ == "__main__":
    phone_icon()
    pokephone_sprites()
    hud_assets()
    print("assets written")
