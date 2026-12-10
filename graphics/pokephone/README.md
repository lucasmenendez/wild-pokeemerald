# PokePhone graphics — runtime asset contract

Unified PokePhone UI/icon/item/pickup kit. Every runtime PNG is indexed, 16
colours, index 0 transparent, and matches one of two palettes:

- **A — `interface.pal`**: PokePhone UI background/tiles.
- **B — `icons.pal`**: Home icons, HUD, item icon and overworld pickup.

## Runtime assets (compiled)

| File | Size | Palette | Consumer |
|---|---|---|---|
| `tiles.png` | 128×128 | A | `gPokePhoneUiTiles` — Home BG0 + row BG, Picker, Tutor |
| `interface.pal` | 16 entries | A | `gPokePhoneUiPal` (BG banks 0/1) |
| `icons.pal` | 16 entries | B | `gPokePhoneIconPal` (Home OBJ bank 13), item palette, pickup palette |
| `options.png` | 32×32 (24×24 art, 4 px pad) | B | Home Options icon tiles |
| `pokepicker.png` | 32×32 (24×24 art, 4 px pad) | B | Home PokePicker icon tiles |
| `pokepills.png` | 32×32 (24×24 art, 4 px pad) | B | Home PokePills icon tiles |
| `tutor.png` | 32×32 (24×24 art, 4 px pad) | B | Home Tutor icon tiles |
| `item.png` | 24×24 | B | Bag item icon (`gItemIcon_PokePhone`) |
| `overworld.png` | 16×16 | B | Overworld pickup (`gObjectEventPic_PokePhone`) |

The four Home icons share the single OBJ palette bank loaded from
`icons.gbapal`; no per-icon palette is loaded.

## HUD runtime

`hud.png` (32×16) and `hud-end.png` (16×16) draw the 12 px bar; `phone.png`,
`ball.png`, `pill.png` and `pill-dim.png` are the 8×8 minis. All of them use
palette B and the single `POKEPHONE_HUD_PALETTE_TAG`. `digits.png` keeps its
32×8 layout re-indexed to B.

## `source/` (not compiled)

- `source/ase/` — Aseprite masters for the tileset, icons, item, pickup,
  HUD bar/end and HUD minis.
- `source/palettes/` — palette A/B masters (`.gpl` and `.pal`).
- `source/png/` — exported masters: the 24×24 icon masters, `pokephone.png`
  (item), `pokephone_16.png` (pickup) and the HUD bar/end/mini masters.

`source/png/hud.png`, `hud-end.png`, `pokephone_8.png`, `pokepicker_8.png`,
`pokepills_8.png` and `pokepills_disabled_8.png` are the HUD masters; the
runtime copies live next to this file.

`scripts/validate-pokephone-assets.py` checks the sizes, palettes, centring and
the HUD contract. See `CREDITS.md` for provenance and the tile map.
