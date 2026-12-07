# PokePhone — design package

Design package for the PokePhone, its **Options** app (Option Plus) and the 8 px **HUD**.
The folder is documentation; the design ZIP is not committed and is attached from the DESIGN page.

- **Spec:** [POKEPHONE_UI.md](POKEPHONE_UI.md)
- **Review:** [REVIEW.md](REVIEW.md)
- **Assets and credits:** [CREDITS.md](CREDITS.md)

## What is inside

```text
docs/specs/pokephone-ui/
├── POKEPHONE_UI.md
├── README.md
├── REVIEW.md
├── CREDITS.md
├── assets/
│   ├── icons/        options@32.png (provided) · phone@8.png · pokephone-item.png · pokephone-overworld.png + @2x · pokepicker.png + palettes
│   ├── hud/          hud-tiles.png · hud.pal · preview-*.png · ball/pills reference
│   └── reference/    project emulator captures used as HUD context
├── previews/         240 × 160 screens, @4x copies, HUD strip and overview
├── diagrams/         layout-grid, options-native, flow-user-journey, flow-ui-states, assets-map
└── tools/            reproducible Python + ImageMagick generators
```

## Screens

| Home · PokePicker | Home · Options | Options ON |
|---|---|---|
| ![Home](previews/01-home.png) | ![Home Options](previews/02-home-focus-options.png) | ![Options ON](previews/03-options-on.png) |

| Options OFF | HUD · battle | START open · HUD hidden |
|---|---|---|
| ![Options OFF](previews/04-options-off.png) | ![HUD battle](previews/05-hud-battle-pick.png) | ![START hidden](previews/06-field-start-hidden.png) |

HUD anatomy (4×): `previews/07-hud-strip@4x.png`.
Contact sheet: `previews/overview.png`.

![Overview](previews/overview.png)

## Decisions

- Full-screen phone; **list of apps**, not a grid; 3 visible rows of 40 px at y = 24/64/104 (tile-aligned).
- Apps v1: `PokePicker` and `Options`; PokePills reserved as the third row.
- **Options is the real Option Plus** in PokePhone mode: `#11121F` background, blue topbar, white panel and description, `option_menu_text_custom.gbapal`, `FONT_NORMAL`/`FONT_SMALL`; Main filtered to `HUD` + `CANCEL`. No preview, no phone footer. The HUD is destroyed before opening; B/`CANCEL` return to Home through `savedCallback = CB2_OpenPokePhone`.
- **HUD hidden with menus**: visible in the field without menus and in battle; hidden while START, PC, bag, party, summary, PokePhone or PokePicker are open.
- HUD: 240 × 8, phone always, ball with an active pick; default ON, EWRAM.
- No `+` suffix in START; the HUD ball is the pick indicator when the HUD is visible.
- PokePicker keeps its UI: B at the root returns to Home; SUCCESS returns to the field.
- The Options app icon is provided (`assets/icons/options@32.png`); the phone glyph and HUD tiles are new.
- The PokePhone bag icon (24 × 24) and overworld sprites (16 × 16 / 32 × 32) are nearest-scaled from `phone@8`; no external art.

## Regenerate

```bash
cd docs/specs/pokephone-ui
python3 tools/assets.py
python3 tools/compose.py
python3 tools/diagrams.py
```

Requires Python 3 and ImageMagick (`magick`). No Python packages.
`tools/assets.py` does not touch the provided Options icon; it also writes the
item/overworld sprites from the existing phone glyph. The field/battle
previews use the project captures in `assets/reference/`.

## Scope

Visual and player-facing design only. Implementation, ROM builds, branches and
commits are out of scope until the package is approved.
