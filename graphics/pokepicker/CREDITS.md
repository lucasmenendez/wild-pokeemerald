# PokePicker graphics credits

All art in this directory is original composition made for this fork. No
external material, downloaded asset, or RGB screenshot of a mockup was used.

## Files

| File | Origin |
|---|---|
| `tiles.png` | Original, drawn in-repo from the design tokens in `docs/specs/pokepicker-ui-design.md` §3.1 (blob `9bfb57a1eb6a91d4660cc60cd9a9e39c9985b4c1`) |
| `tiles.pal` | Original JASC-PAL with the same 16 colours as `tiles.png` |

The sheet is an indexed PNG (8-bit palette, 16 entries, no anti-aliasing),
128x128 px: a 16x16 grid of 8x8 4bpp tiles. Tile number = `row * 16 + column`.
Colours are stored as the spec RGB888 tokens; `gbagfx` quantises each channel
to 5 bits (`value / 8`) when producing `tiles.gbapal`, and the result is loaded
in BG palette bank 0.

Palette indices (index 0 is also the background colour):

| # | RGB888 | Token | # | RGB888 | Token |
|---|---|---|---|---|---|
| 0 | `#D9E8D9` | background | 8 | `#41675A` | border |
| 1 | `#F8F6DF` | surface | 9 | `#233B38` | text |
| 2 | `#183F3B` | header/footer | 10 | `#527165` | muted |
| 3 | `#31755B` | primary | 11 | `#F3F8E9` | light |
| 4 | `#A8D1AD` | selected | 12 | `#82363B` | danger border |
| 5 | `#B74E52` | danger | 13 | `#FFFFFF` | white |
| 6 | `#77B39B` | accent | 14 | `#102B28` | dark |
| 7 | `#B9C9B5` | shadow | 15 | `#C9E3CC` | highlight |

## Tile mapping

`PokePickerTile` in `include/pokepicker.h` is the code-side contract.

| ID | Tile | Notes |
|---:|---|---|
| 0 | background solid | |
| 1 | surface solid | |
| 2 | header/footer solid | |
| 3 | primary solid | |
| 4 | selected solid | |
| 5 | danger solid | |
| 6 | accent solid | |
| 7 | shadow solid | |
| 8 | border top | surface + 1 px border on the top row |
| 9 | border bottom | surface + 1 px border on the bottom row |
| 10 | border left | surface + 1 px border on the left column |
| 11 | border right | surface + 1 px border on the right column |
| 12 | corner top-left | 1 px cut at the outer corner |
| 13 | corner top-right | 1 px cut at the outer corner |
| 14 | corner bottom-left | 1 px cut at the outer corner |
| 15 | corner bottom-right | 1 px cut at the outer corner |
| 16 | cursor triangle | right-facing, primary on background |
| 17 | scrollbar track | shadow fill + border on both sides |
| 18 | scrollbar thumb | primary pill + border |
| 19 | background grid | background + 1 px shadow line on right/bottom |
| 20 | primary button left | dark border, highlight row |
| 21 | primary button middle | |
| 22 | primary button right | |
| 23 | danger button left | danger border, white highlight row |
| 24 | danger button middle | |
| 25 | danger button right | |
| 26 | check/status mark | primary check on surface |
| 27 | warning/status mark | danger triangle + text-dark exclamation on surface |
| 28 | header + accent line | header with a 1 px accent bottom row |
| 29 | cursor on selected | right-facing dark triangle on selected fill |
| 30 | scrollbar bottom cap | track shadow fill + bottom border, rounded outer corner |
| 31 | scrollbar top cap | track shadow fill + top border, rounded outer corner |
| 32-255 | blank | index 0, unused |

Tilemaps are drawn in code with `FillBgTilemapBufferRect` in
`src/pokepicker.c`; no `.bin` tilemap is committed.

## Reused project assets

The footer button icons are **not** new art. They are reused from the
project's existing UI assets and blitted into the text window (palette 15,
pixel index 0 transparent), the same way `src/ui_stat_editor.c` uses them:

| Icon | Source | Size |
|---|---|---|
| A button | `graphics/ui_menu/a_button.png` | 8×8 |
| B button | `graphics/ui_menu/b_button.png` | 8×8 |
| SELECT button | `graphics/summary_screen/select_button.png` | 24×16 |
| D-pad | `graphics/ui_menu/dpad_button.png` | 24×8 |

## Asset reuse policy

Prefer an existing project sprite or UI icon over drawing a new one whenever
one exists: buttons, cursors, frames, status icons, type icons, arrows and
window furniture. This applies to the whole game UI, not only PokePicker.
Document every reused path here and keep the original credits intact.
