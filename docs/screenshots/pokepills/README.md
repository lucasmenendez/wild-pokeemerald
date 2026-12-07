# PokePills implementation captures

- ROM: `dist/modern-emerald-wild-v0.0.1-1-gbedd480cb-dirty.gba`
- SHA-256: `2b673d7b785395fe0b221c138a03c57b5664b63212f2bd90a724abdac658e8b3`
- Emulator: mGBA 0.10.5 standalone (macOS)
- Scale: 1x native 240x160, 4x nearest 960x640
- Save: the existing root test save; no `.sav` is committed.

Home/prompt/options/field were captured from the final build with the current
Home order: PokePicker, PokePills, Options (Options always last). The
Options-OFF, HUD 0/dim, normal Option Plus and START-hidden captures come from
the earlier flow build `7b8ab7b8…`; the UI is the same, only the Home app order
changed. `home-prompt-confirm-design.png` is the updated design preview for the
confirmation prompt.

| File | Content |
|---|---|
| `home-3apps.png` / `@4x` | Home with PokePicker, PokePills and Options (last). |
| `home-focus-pokepills.png` / `@4x` | PokePills focused (second row). |
| `home-prompt-healthy.png` / `@4x` | In-Home prompt with a healthy party. |
| `home-prompt-confirm-design.png` | Updated design preview of the A/B confirmation. |
| `options-pokepills-on.png` / `@4x` | Option Plus in PokePhone mode, HUD and PokePills ON. |
| `options-pokepills-off.png` | PokePills OFF. |
| `field-hud.png` / `@4x` | Field HUD with the pill counter. |
| `field-hud-0.png` / `@4x` | HUD at 0 pills (dim pill). |
| `options-normal.png` | Normal Option Plus, 18 rows. |
| `field-start-hidden.png` | START open, HUD hidden. |

The design package previews live in `docs/specs/pokephone-ui/previews/`.
