# PokePhone design review

**Status:** ready for design review.
**Scope:** visual and player-facing design only. No source changes, no build, no commits.

## Checklist

### Composition

- [x] Home 240 × 160, 8 px grid, header 24, footer 16.
- [x] Home margin x = 8; useful width 224; rows 40 px (tile-aligned); icon 32 × 32.
- [x] Options uses the real Option Plus layout, not the phone grid.
- [x] START menu keeps its native position; the HUD is hidden instead of layered over it.

### Home

- [x] Vertical list with 32 × 32 app icons.
- [x] Focus by fill + cursor.
- [x] PokePicker, PokePills and Options; second row PokePills, third (last) Options.
- [x] Provided Options icon in place; PokePills icon 32 × 32 from the pill palette.
- [x] A on PokePills opens a prompt in the Home message window; B closes the prompt, not the phone.

### Options

- [x] Option Plus: `#11121F` background, blue topbar, white panel and description.
- [x] `option_menu_text_custom.gbapal`, `FONT_NORMAL`/`FONT_SMALL`, orange labels, red/grey values.
- [x] Main filtered to `HUD` + `PokePills` + `CANCEL`; description follows the focus.
- [x] No preview, no phone footer.
- [x] `HUD` row with `ON`/`OFF`; active value red.
- [x] `PokePills` row between `HUD` and `CANCEL`; ON/OFF toggle only, active value red.
- [x] `PokePills` ON/OFF toggled by A/LEFT/RIGHT; no use and no confirmation in Options.
- [x] `PokePills` use lives in the Home app: OFF/healthy/0 messages and the A/B confirm reuse the centralized strings.
- [x] `CANCEL` row; B also returns to Home.
- [x] Immediate apply; no confirmation.
- [x] No `CHECK` tile; the native value is the indicator.
- [x] HUD destroyed before opening; `savedCallback = CB2_OpenPokePhone`.

### HUD

- [x] 240 × 8 bar; phone always; ball with pick; PokePills pill + number (3→0).
- [x] Pill normal 1–3, dim at 0; digit frames 0–3 in the PokePills palette.
- [x] 12 OAM, 38-tile budget (34 allocated), two tagged OBJ palettes.
- [x] Counter visible only with the HUD and PokePills ON; updates on use/reset.
- [x] Visible in field without menus and in battle.
- [x] Hidden with START, PC, bag, party, summary, PokePhone and PokePicker.
- [x] Default ON; EWRAM; no save change.
- [x] START-open preview (`06`) proves the hidden rule.

### Assets

- [x] Options icon provided by the project; not regenerated.
- [x] Option Plus palette, player frame and fonts documented.
- [x] PokePicker 32 × 32 icon and palette preserved.
- [x] New pieces: phone glyph, HUD tiles, PokePills pill/digits/palette and item/overworld sprites; documented.
- [x] Item/overworld sprites derived from `phone@8`, no external art.
- [x] PokePills rebuilt from the owner's mockup pack as clean 8×8/32×8 indexed sprites and a 16-colour palette.
- [x] PokePills Home icon (32 × 32) generated from the same palette by `tools/pills.py`.
- [x] Reference captures credited.

### Previews and diagrams

- [x] Home focus PokePicker / Options; third PokePills row and icon.
- [x] Options ON / OFF with the PokePills toggle row.
- [x] PokePills prompt in the Home message window.
- [x] HUD in battle; START open with HUD hidden.
- [x] HUD strip anatomy with pill + number.
- [x] Layout, Options-native, journey, states and asset map diagrams.

### Pending

- [ ] Owner sign-off on the light HUD bar (vs. the dark header variant).
- [ ] Owner sign-off on the copy deck.
- [ ] Owner sign-off on the Option Plus integration (dark background, blue topbar, HUD + CANCEL).

## Sign-off

| Item | Reviewer | Date | Result |
|---|---|---|---|
| Visual system |  |  |  |
| Player flow |  |  |  |
| Assets |  |  |  |
| Ready for implementation |  |  |  |
