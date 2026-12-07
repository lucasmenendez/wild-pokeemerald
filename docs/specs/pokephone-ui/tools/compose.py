"""Compose the PokePhone design previews at native 240x160."""

import os
import subprocess

from pix import (ROOT, Canvas, TileSheet, Font, load, text_width,
                 BG, SURFACE, HEADER, PRIMARY, SELECTED, DANGER, ACCENT,
                 SHADOW, BORDER, TEXT, MUTED, LIGHT, WHITE, DARK, HIGHLIGHT)

OUT = os.path.join(ROOT, "docs/specs/pokephone-ui")
PREVIEWS = os.path.join(OUT, "previews")

NORMAL = Font(os.path.join(ROOT, "graphics/fonts/latin_normal.png"),
              "gFontNormalLatinGlyphWidths")
SMALL = Font(os.path.join(ROOT, "graphics/fonts/latin_small.png"),
             "gFontSmallLatinGlyphWidths")
TILES = TileSheet(os.path.join(ROOT, "graphics/pokepicker/tiles.png"))

ICON_PICKER = load(os.path.join(OUT, "assets/icons/pokepicker.png"))
ICON_OPTIONS = load(os.path.join(OUT, "assets/icons/options@32.png"))
ICON_PILLS = load(os.path.join(OUT, "assets/icons/pokepills@32.png"))
A_BUTTON = load(os.path.join(ROOT, "graphics/ui_menu/a_button.png"))
B_BUTTON = load(os.path.join(ROOT, "graphics/ui_menu/b_button.png"))
HUD_EMPTY = load(os.path.join(OUT, "assets/hud/preview-on-empty.png"))
HUD_PICK = load(os.path.join(OUT, "assets/hud/preview-on-pick.png"))
FRAME = load(os.path.join(ROOT, "graphics/text_window/1.png"))
FRAME_BG = tuple(FRAME[2][0:3])

# Option Plus. Background is sOptionMenuBg_Pal (RGB(17, 18, 31)); text and
# topbar colours come from graphics/interface/option_menu_text_custom.gbapal.
OPT_BG = (0x11, 0x12, 0x1F, 255)
OPT_TOPBAR = (0x10, 0x73, 0xE6, 255)   # custom palette index 15
OPT_ORANGE = (0xFF, 0xB4, 0x52, 255)   # index 5
OPT_RED = (0xFF, 0x31, 0x18, 255)      # index 8
OPT_GRAY = (0x4A, 0x4A, 0x4A, 255)     # index 2
OPT_WHITE = (0xFF, 0xFF, 0xFF, 255)    # index 1
FRAME_DARK = (0x29, 0x31, 0x31, 255)
FRAME_MID = (0x4A, 0x4A, 0x6A, 255)
FRAME_LIGHT = (0xDE, 0xD5, 0xDE, 255)


def base_screen(title):
    c = Canvas(240, 160, BG)
    for ty in range(20):
        for tx in range(30):
            TILES.blit(c, 19, tx * 8, ty * 8)
    for ty in range(2):
        for tx in range(30):
            TILES.blit(c, 2, tx * 8, ty * 8)
    for tx in range(30):
        TILES.blit(c, 28, tx * 8, 16)
    for ty in range(2):
        for tx in range(30):
            TILES.blit(c, 2, tx * 8, 144 + ty * 8)
    NORMAL.draw(c, title, 8, 4, LIGHT)
    return c


def footer(c, left_label, right_label):
    c.blit(A_BUTTON[2], 8, 8, 8, 148)
    NORMAL.draw(c, left_label, 20, 144, LIGHT)
    b_right = 232 - text_width(NORMAL, right_label) - 12
    c.blit(B_BUTTON[2], 8, 8, b_right - 12, 148)
    NORMAL.draw(c, right_label, b_right, 144, LIGHT)


def app_row(c, y, icon, label, focused):
    fill = SELECTED if focused else SURFACE
    c.fill(8, y, 224, 40, fill)
    c.fill(8, y + 39, 224, 1, SHADOW)
    if focused:
        TILES.blit(c, 29, 10, y + 16)
    iw, ih, idata = icon
    c.blit(idata, iw, ih, 24, y + 4)
    NORMAL.draw(c, label, 64, y + 12, TEXT)


def home(focus=0, name="01-home.png"):
    c = base_screen("PokePhone")
    app_row(c, 24, ICON_PICKER, "PokePicker", focus == 0)
    app_row(c, 64, ICON_PILLS, "PokePills", focus == 1)
    app_row(c, 104, ICON_OPTIONS, "Options", focus == 2)
    footer(c, "OPEN", "CLOSE")
    c.save(os.path.join(PREVIEWS, name))


def home_prompt(name="08-home-pokepills-prompt.png"):
    # PokePills focused (second row); the confirmation asks in the phone's own
    # message window (the footer band), so the Home stays open underneath.
    c = base_screen("PokePhone")
    app_row(c, 24, ICON_PICKER, "PokePicker", False)
    app_row(c, 64, ICON_PILLS, "PokePills", True)
    app_row(c, 104, ICON_OPTIONS, "Options", False)
    label = "Use a PokePill?"
    x = (240 - text_width(NORMAL, label)) // 2
    NORMAL.draw(c, label, x, 146, LIGHT)
    c.blit(A_BUTTON[2], 8, 8, x + text_width(NORMAL, label) + 6, 148)
    NORMAL.draw(c, "YES", x + text_width(NORMAL, label) + 18, 144, LIGHT)
    b_x = x + text_width(NORMAL, label) + 50
    c.blit(B_BUTTON[2], 8, 8, b_x - 8, 148)
    NORMAL.draw(c, "NO", b_x + 4, 144, LIGHT)
    c.save(os.path.join(PREVIEWS, name))


def frame_tile(c, tx, ty, x, y):
    for yy in range(8):
        for xx in range(8):
            si = ((ty * 8 + yy) * FRAME[0] + (tx * 8 + xx)) * 4
            px = tuple(FRAME[2][si:si + 4])
            if px[0:3] == FRAME_BG[0:3]:
                continue
            c.px(x + xx, y + yy, px)


def window(c, x, y, w, h):
    # Interior first (the centre tile is the window fill), then the border.
    for yy in range(0, h, 8):
        for xx in range(0, w, 8):
            frame_tile(c, 1, 1, x + xx, y + yy)
    for xx in range(8, w - 8, 8):
        frame_tile(c, 1, 0, x + xx, y)
        frame_tile(c, 1, 2, x + xx, y + h - 8)
    for yy in range(8, h - 8, 8):
        frame_tile(c, 0, 1, x, y + yy)
        frame_tile(c, 2, 1, x + w - 8, y + yy)
    frame_tile(c, 0, 0, x, y)
    frame_tile(c, 2, 0, x + w - 8, y)
    frame_tile(c, 0, 2, x, y + h - 8)
    frame_tile(c, 2, 2, x + w - 8, y + h - 8)


def option_topbar(c):
    # sOptionMenuWinTemplates[WIN_TOPBAR] is 240x16 and filled with palette
    # colour 15 (blue). The player's window frame is drawn around it.
    c.fill(0, 0, 240, 16, OPT_TOPBAR)
    c.fill(8, 0, 224, 2, FRAME_DARK)
    c.fill(8, 14, 224, 1, FRAME_MID)
    c.fill(8, 15, 224, 1, FRAME_LIGHT)
    c.fill(8, 0, 1, 16, FRAME_DARK)
    c.fill(231, 0, 1, 16, FRAME_DARK)
    label = "PokePhone Options"
    x = (240 - text_width(SMALL, label)) // 2
    SMALL.draw(c, label, x, 0, OPT_WHITE)


def native_options(on=True, pills_on=True, focus=1, desc=None, name="03-options-on.png"):
    c = Canvas(240, 160, OPT_BG)
    option_topbar(c)
    window(c, 8, 24, 224, 88)     # options panel, interior 16..224 / 32..104
    window(c, 8, 112, 224, 48)    # description, interior 16..224 / 120..152

    # Focused row: the hardware window (WIN0) darkens BG0 over the row.
    c.darken(16, 32 + focus * 16, 208, 16, 0.16)

    NORMAL.draw(c, "HUD", 24, 33, OPT_ORANGE)
    on_color, off_color = (OPT_RED, OPT_GRAY) if on else (OPT_GRAY, OPT_RED)
    NORMAL.draw(c, "ON", 120, 32, on_color)
    NORMAL.draw(c, "OFF", 214 - text_width(NORMAL, "OFF"), 32, off_color)

    NORMAL.draw(c, "PokePills", 24, 49, OPT_ORANGE)
    pills_on_color, pills_off_color = (OPT_RED, OPT_GRAY) if pills_on else (OPT_GRAY, OPT_RED)
    NORMAL.draw(c, "ON", 120, 48, pills_on_color)
    NORMAL.draw(c, "OFF", 214 - text_width(NORMAL, "OFF"), 48, pills_off_color)

    NORMAL.draw(c, "CANCEL", 24, 65, OPT_ORANGE)

    if desc is None:
        if focus == 0:
            desc = "Show the PokePhone HUD." if on else "Hide the PokePhone HUD."
        else:
            desc = ("ON shows the HUD counter and enables\nthe Home app. OFF hides both." if pills_on
                    else "OFF hides the HUD and disables it.\nTurn it on to use the Home app.")
    for i, line in enumerate(desc.split("\n")):
        NORMAL.draw(c, line, 24, 121 + i * 16, OPT_GRAY)
    c.save(os.path.join(PREVIEWS, name))


def context(name, base, hud):
    bw, bh, bdata = load(os.path.join(OUT, "assets/reference", base))
    c = Canvas(240, 160)
    for y in range(160):
        sy = min(bh - 1, round(y * bh / 160))
        for x in range(240):
            sx = min(bw - 1, round(x * bw / 240))
            si = (sy * bw + sx) * 4
            c.px(x, y, tuple(bdata[si:si + 4]))
    if hud is not None:
        hw, hh, hdata = hud
        c.blit(hdata, hw, hh, 0, 0)
    c.save(os.path.join(PREVIEWS, name))


def overview():
    prev = ["01-home.png", "02-home-focus-options.png", "03-options-on.png",
            "04-options-off.png", "05-hud-battle-pick.png", "06-field-start-hidden.png"]
    subprocess.run([
        "magick", "montage", *[os.path.join(PREVIEWS, f) for f in prev],
        "-tile", "2x3", "-geometry", "480x320+8+8", "-filter", "point",
        "-background", "#11121F", os.path.join(PREVIEWS, "overview.png"),
    ], check=True)
    for f in prev + ["08-home-pokepills-prompt.png"]:
        subprocess.run([
            "magick", os.path.join(PREVIEWS, f), "-scale", "400%",
            os.path.join(PREVIEWS, f[:-4] + "@4x.png"),
        ], check=True)


if __name__ == "__main__":
    for stale in ("05-hud-field.png", "05-hud-field@4x.png",
                  "07-hud-off-field.png", "07-hud-off-field@4x.png",
                  "08-hud-field-pick.png", "08-hud-field-pick@4x.png",
                  "06-hud-battle-pick.png", "06-hud-battle-pick@4x.png",
                  "08-options-pills-confirm.png", "08-options-pills-confirm@4x.png"):
        p = os.path.join(PREVIEWS, stale)
        if os.path.exists(p):
            os.remove(p)

    home(0, "01-home.png")
    home(2, "02-home-focus-options.png")
    home_prompt("08-home-pokepills-prompt.png")
    native_options(True, True, 1, None, "03-options-on.png")
    native_options(False, False, 1, None, "04-options-off.png")
    context("05-hud-battle-pick.png", "pick-evidence.png", HUD_PICK)
    context("06-field-start-hidden.png", "start-menu.png", None)

    # HUD anatomy strip: 1x and 4x nearest.
    hw, hh, hdata = HUD_PICK
    c = Canvas(hw, hh, (0, 0, 0, 0))
    c.blit(hdata, hw, hh, 0, 0)
    c.save(os.path.join(PREVIEWS, "07-hud-strip.png"))
    subprocess.run([
        "magick", os.path.join(PREVIEWS, "07-hud-strip.png"),
        "-scale", "400%", os.path.join(PREVIEWS, "07-hud-strip@4x.png"),
    ], check=True)

    overview()
    print("previews written")
