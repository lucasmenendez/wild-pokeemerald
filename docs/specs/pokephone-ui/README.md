# PokePhone — design package

Design package for the PokePhone, its **Options** app (Option Plus with HUD + PokePills) and the **12 px HUD** (unified A/B kit, revision 5).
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
│   ├── icons/        options@32.png (provided) · pokepills@32.png + pokepills.pal · phone@8.png · pokephone-item.png · pokephone-overworld.png + @2x · pokepicker.png + palettes
│   ├── hud/          hud-tiles.png · hud.pal · pill.png · pill-dim.png · digits.png · pill.pal · preview-*.png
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

PokePills confirmation (Home prompt): `previews/08-home-pokepills-prompt.png`.
HUD anatomy (4×): `previews/07-hud-strip@4x.png`.
Contact sheet: `previews/overview.png`.

![Overview](previews/overview.png)

## Decisions

- Full-screen phone; **list of apps**, not a grid; 3 visible rows of 40 px at y = 24/64/104 (tile-aligned).
- Apps v1: `PokePicker`, `PokePills` and `Options`; PokePills is the second row and `Options` is always the last (third) app.
- **Options is the real Option Plus** in PokePhone mode: `#11121F` background, blue topbar, white panel and description, `option_menu_text_custom.gbapal`, `FONT_NORMAL`/`FONT_SMALL`; Main filtered to `HUD` + `PokePills` + `CANCEL`. No preview, no phone footer. The HUD is destroyed before opening; B/`CANCEL` return to Home through `savedCallback = CB2_OpenPokePhone`.
- **PokePills**: app in Home with a 32 × 32 icon. ON by default; A opens a prompt in the phone's message window (Home stays open). OFF/healthy/0 show a message without consuming; damaged + pills ask A/B; A heals the party (HP/PP/status), consumes one of 3 per route and plays `MUS_HEAL`; B cancels. Uses `gMapHeader.regionMapSectionId` as the route; EWRAM only.
- **Options PokePills row is a pure ON/OFF toggle**: ON enables the HUD counter and the Home app use; OFF hides the counter and disables the use. No confirmation or use in Options.
- **HUD hidden with menus**: visible in the field without menus and in battle; hidden while START, PC, bag, party, summary, PokePhone or PokePicker are open.
- HUD: 240 × 12 (unified kit), phone always, ball with an active pick, one pill + number (3→0) while PokePills is ON; one B palette tag; default ON, EWRAM.
- No `+` suffix in START; the HUD ball is the pick indicator when the HUD is visible.
- PokePicker keeps its UI: B at the root returns to Home; SUCCESS returns to the field.
- The Options app icon is provided (`assets/icons/options@32.png`); the phone glyph and HUD tiles are new.
- PokePills sprites (`pill.png`, `pill-dim.png`, `digits.png`, `pill.pal`) and the Home icon (`pokepills.png` + `pokepills.pal`) are rebuilt cleanly from the owner's mockup pack and the same 16-colour palette; no external art.
- The PokePhone bag icon (24 × 24) and overworld sprites (16 × 16 / 32 × 32) are nearest-scaled from `phone@8`; no external art.

## Regenerate

```bash
cd docs/specs/pokephone-ui
python3 tools/pills.py
python3 tools/assets.py
python3 tools/compose.py
python3 tools/diagrams.py
```

Requires Python 3 and ImageMagick (`magick`). No Python packages.
`tools/assets.py` does not touch the provided Options icon; it also writes the
item/overworld sprites from the existing phone glyph. The field/battle
previews use the project captures in `assets/reference/` and are historical
design v1; current runtime captures are in `docs/screenshots/pokephone/`.

## Scope

Visual and player-facing design only. Implementation, ROM builds, branches and
commits are out of scope until the package is approved.
