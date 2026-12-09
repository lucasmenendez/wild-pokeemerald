# PokePhone implementation captures

Captured from the unified-graphics build (`refactor/pokephone-graphics`).

- ROM: `dist/modern-emerald-wild-v0.0.1-17-g7b2ba0807.gba`
- SHA-256: `ca775d938e85a7cd49423134959aec4d00938639b4d6b55662e109b2ab982ca9`
- Emulator: mGBA 0.10.5 standalone (macOS)
- Scale: 1x native 240x160, 4x nearest 960x640
- Save: the existing test save was used; no `.sav` is committed.

| File | Content |
|---|---|
| `home.png` / `home@4x.png` | Home with the new kit, focus on PokePicker. Tile-aligned 40 px rows at y=24/64/104; shared B palette bank. |
| `home-options.png` / `home-options@4x.png` | Home scrolled to PokePills/Tutor/Options; new Options icon, A/B footer icons. |
| `options.png` | Native Option Plus in PokePhone mode (`HUD`, `PokePills`, `CANCEL`), unchanged except the Home icon. |
| `pokepicker.png` | PokePicker with the unified A tileset/palette. |
| `start-menu.png` | START menu with the `PokePhone` entry. |
| `start-hud-hidden.png` | START open: the HUD is hidden. |
| `field-hud.png` | Field with the 12 px HUD (B bar, phone, pill, counter 3). |
| `item-icon.png` / `@4x` | Key Items pocket with the new 24 × 24 PokePhone bag icon (B palette). |
| `preview-vs-ingame.png` | Historical v1 comparison (old icon art); kept as a dated reference. |

The design previews live in `docs/specs/pokephone-ui/previews/`.
