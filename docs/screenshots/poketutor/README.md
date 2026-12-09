# PokeTutor implementation captures

- ROM: `dist/modern-emerald-wild-v0.0.1-10-g3c1cefd54-dirty.gba`
- SHA-256: `0ab22f36d4442a6d4ec0ae331e85a4ad2c7d334e292b9a4b01c1407a2b680ae6`
- Emulator: mGBA 0.10.5 standalone (macOS)
- Scale: 1x native 240x160, 4x nearest 960x640
- Save: disposable copy of the existing root test save (`a1fbd4ad…`); no `.sav` is committed. The replacement, party-count and empty-state captures used disposable copies, so the root save was never modified.
- Toolchain: `devkitpro/devkitarm:20230928` (r62 / GCC 13.2.0) through `Dockerfile.build`.

The Home order is `PokePicker → PokePills → Tutor → Options`; Options is always the
last app. Three rows are visible and the fourth is reached by scrolling. The team
uses native 32×32 icons; the sheet has PokePicker-style framed panels, the
Pokémon name/level in the header, a 32×32 preview (50% affine), six 16 px rows,
native 32×16 type tags, an alphabetical full learnset, `×` for HM moves without
possession and a green check for known moves. There is no `MOVES`/`CURRENT`
label and no bottom status bar; long move names are ellipsized with the native
`…` glyph on one row. The scrollbar sits on the right panel border with a single
thumb.

| File | Content |
|---|---|
| `home-4apps.png` / `@4x` | Home with `Tutor` focused (second row; Options below). |
| `home-4apps-scroll.png` / `@4x` | Home scrolled to `PokePills`, `Tutor`, `Options`; Options is last. |
| `options.png` / `@4x` | Real Option Plus in PokePhone mode (`HUD`, `PokePills`, `CANCEL`). |
| `team.png` / `@4x` | Team screen, compact 2×3 cards, 32×32 icons. |
| `team-second-mon.png` / `@4x` | Team cursor on the second Pokémon. |
| `team-zero.png` / `@4x` | Empty visible party: `No Pokémon available` + B BACK. |
| `team-one.png` / `@4x` | One visible party member (compact grid). |
| `team-six-fainted.png` / `@4x` | Six party slots with one fainted; five cards shown compacted. |
| `team-six-navigation.png` / `@4x` | Grid-aware navigation on the 6-slot layout. |
| `team-six-sheet.png` / `@4x` | Sheet opened from the 6-slot layout. |
| `sheet.png` / `@4x` | Sheet: framed columns, header name/level, preview/types, current moves and the alphabetical list with type tags and HM ×. |
| `sheet-second-mon.png` / `@4x` | Sheet for the second Pokémon. |
| `sheet-cursor.png` / `@4x` | List cursor moved; the full-row green fill includes the arrow column. |
| `sheet-scrolled.png` / `@4x` | `R` page, long names ellipsized (`Double Te…`, `Double-E…`) and known-move check (Ember). |
| `hm-locked.png` / `@4x` | Cut (HM) without the HM item; A does nothing. |
| `replace-prompt.png` / `@4x` | Native replacement Yes/No after a full moveset. |
| `learned.png` / `@4x` | Learned modal after the native summary screen. |
| `sheet-after-learn.png` / `@4x` | Sheet refreshed; the learned move is known; cursor/scroll preserved. |
| `field.png` / `@4x` | Return to the field after the Tutor scene. |

The design references are in `docs/specs/pokephone-ui/` and the Docmost `Tutor`
page. The uploaded icon pack in Docmost (`pokephone-tutor-transparent`) is the source
for the final 32×32 Home icon; the committed `graphics/pokephone/tutor.png` is
the exact `tutor-32x32.png` export (its 4bpp/gbapal output matches the supplied
files byte for byte).
