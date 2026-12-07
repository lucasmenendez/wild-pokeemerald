# PokePhone implementation captures

Captured from the final build for the PokePhone v1 branch.

- ROM: `dist/modern-emerald-wild-v0.0.1-dirty.gba`
- SHA-256: `af46c6f2f8e447efa9d209c4eb04815e773236c239fe3ef4990aceaface0715e`
- Emulator: mGBA 0.10.5 standalone (macOS)
- Scale: 1x native 240x160, 4x nearest 960x640
- Save: the existing test save was used; no `.sav` is committed.

| File | Content |
|---|---|
| `home.png` / `home@4x.png` | Home, focus on PokePicker. Tile-aligned 40 px rows at y=24/64/104. |
| `home-options.png` / `home-options@4x.png` | Home, focus on Options. |
| `options.png` | Option Plus in PokePhone mode (`HUD` + `CANCEL`, no preview). |
| `pokepicker.png` | PokePicker opened from Home. |
| `start-menu.png` | START menu with the `PokePhone` entry. |
| `start-hud-hidden.png` | START open: the HUD is hidden. |
| `field-hud.png` | Back in the field: the HUD is restored. |
| `preview-vs-ingame.png` | Design preview (left) and native in-game Home (right). |

The design previews live in `docs/specs/pokephone-ui/previews/`.
