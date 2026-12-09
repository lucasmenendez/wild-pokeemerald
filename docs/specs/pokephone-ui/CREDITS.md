> **Historical design package (v1).** The runtime assets moved to
> `graphics/pokephone/` in revision 5; see `graphics/pokephone/README.md` and
> `CREDITS.md`. References below describe the original design package.

# PokePhone design package — credits and asset reuse

This package is **design documentation**. It does not ship compiled assets and
does not modify the game source. Every preview is composed from project-owned
art; no external pack or generated image was imported.

## Reused repository assets

| Asset | Origin | Use in this package |
|---|---|---|
| `graphics/pokepicker/tiles.png` + `tiles.pal` | Original UI tileset for this fork; see `graphics/pokepicker/CREDITS.md` | Home background, header, rows, cursor |
| `graphics/ui_menu/a_button.png`, `b_button.png` | Project UI assets | Footer hints |
| `graphics/fonts/latin_normal.png`, `latin_small.png`, `charmap.txt`, widths in `src/fonts.c` | Project fonts and metrics | Preview text only; the ROM uses the engine renderer |
| `graphics/interface/option_menu_text_custom.gbapal` | Option Plus text/topbar palette | Options labels, values, description and blue topbar |
| `graphics/text_window/<frame>.png` | Player window frame loaded by Option Plus | Options topbar, panel and description frame |
| `src/options_plus_menu.c` | Option Plus layout, colours and save flow | Options Option Plus coordinates and behaviour |
| `graphics/battle_interface/ball_caught_indicator.png` | Project battle UI asset | Pick indicator in the HUD |

## Project design assets used from Docmost

| Asset | Origin | Notes |
|---|---|---|
| `assets/icons/pokepicker.png`, `pokepicker.pal` | PokePicker `sprite.zip`, PokePicker page | 32 × 32 app icon from the PokePicker stack |
| `assets/icons/pokepicker-preview.png` | PokePicker `sprite.zip` | 320 × 320 preview; reference only |
| `assets/hud/bar-*.png`, `ball-transparent.png`, `digits-transparent.png`, `numbers.png`, `README.md` | `PokePhone-HUD-left.zip`, HUD page | 240 × 8 HUD widgets; project art, used as reference and preview strips |
| `pill-assets.zip` (mockups) | Owner attachment on the PokePills page | Reference for the green/white pill language; **not** shipped directly |
| `assets/reference/start-menu.png`, `pick-evidence.png`, `pick-success.png` | PokePicker page captures | Emulator captures used as field/battle context |

These files are project material. Do not redistribute them outside the project
without checking the repository's asset policy.

## Provided by the project owner

| Asset | Origin | Use |
|---|---|---|
| `assets/icons/options@32.png` + `options.pal` | `~/Downloads/options-icon/options.png` + `options.pal` | Options app icon; **not regenerated** by the tools |
| Native Option panel reference | Image supplied in the design conversation | Reference only; the package now follows the real Option Plus (`#11121F`, custom palette) |

## New assets

| Asset | Author | Specification |
|---|---|---|
| `assets/icons/phone@8.png` | This design package | Original 8 × 8 phone glyph for the HUD |
| `assets/icons/pokephone-item.png` | This design package | 24 × 24 bag icon; 3× nearest scale of `phone@8` |
| `assets/icons/pokephone-overworld.png` / `@2x` | This design package | 16 × 16 / 32 × 32 overworld sprite; 2× / 4× nearest scale of `phone@8` |
| `assets/icons/pokephone-sprites.pal` | Copy of `graphics/pokepicker/tiles.pal` | 16-colour palette; same indices as the sprites |
| `assets/hud/hud-tiles.png` | This design package | 4 × 8 × 8 tiles: light bar, bar with border, phone, ball |
| `assets/hud/hud.pal` | Copy of `graphics/pokepicker/tiles.pal` | 16-colour UI palette |
| `assets/hud/pill.png`, `pill-dim.png` | This design package | Clean 8 × 8 PokePills pill, normal and dim |
| `assets/hud/digits.png` | This design package | 32 × 8 sheet with 0–3 glyphs (5 × 7 font) |
| `assets/hud/pill.pal` | This design package | 16-colour OBJ palette for pill and digits |
| `assets/icons/pokepills@32.png` + `pokepills.pal` | This design package | 32 × 32 PokePills Home icon (frame + capsule) on the PokePills palette |
| `assets/hud/preview-*.png` | This design package | 240 × 8 preview strips |
| `previews/*.png` | This design package | 240 × 160 previews, 4× copies and HUD strip |
| `diagrams/*.svg` | This design package | Editable layout, Options, journey, state and asset maps |

The phone glyph, its item/overworld scales and the HUD tiles are original
compositions built from the existing palette. The Options icon is provided; the
Options screen reuses the real Option Plus background, custom palette, player
frame and fonts.

## Font note

The previews rasterise glyphs from the project's `latin_normal.png` and
`latin_small.png` sheets with the widths declared in `src/fonts.c`. No font
binary is extracted or redistributed; the game keeps using `FONT_NORMAL` and
`FONT_SMALL` (Option Plus).

## Tooling

`tools/assets.py`, `tools/pills.py`, `tools/compose.py` and `tools/diagrams.py` generate the
package with Python 3 and ImageMagick only. They are reproducible design tools,
not part of the game build. `assets.py` leaves the provided Options icon intact.
`pills.py` rebuilds the PokePills sprites/palette and the Home icon, and copies
them to `graphics/pokephone/`.

## Emulator test evidence (Task 8)

The manual P01–P22 suite was run on **mGBA 0.10.5** (macOS, standalone) with the
final ROM `6b4503c1f69d260de99682f6578486538aff17db823ca17deb047c2d50674c59`.
Screenshots were taken with macOS `screencapture` at the native 240 × 160
resolution and a nearest-neighbour 4× copy (960 × 640). Input was driven by a
temporary external Swift/CGEvent harness in `/tmp`; it was never added to the
repository. The in-game DEBUG menu (SELECT + START in Options) was used as a
navigation/testing tool to warp, give items and start battles; it is not part of
the shipped feature. No editor or external art was used.

The screenshots in `.delivery/pokephone-ui/task-8-evidence/` are project
evidence, not distributable assets. The emulator, macOS screen capture and the
temporary harness are credited here only for reproducibility.
