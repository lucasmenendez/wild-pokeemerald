# Upstream

## Base

- Repository: `lucasmenendez/wild-pokeemerald` (fork)
- Upstream: `resetes12/pokeemerald` (`Modern Emerald`)
- Base branch: `main`
- Base commit: `cbeb4f254bd91cee85a1dbe0ff7dd004bc43d63e`
- Base commit date: 2026-12-02
- Base commit title: `Improved Rematch level caps`

## Toolchain

- Compiler: devkitARM release 62 / GCC 13.2.0
- Toolchain image: `devkitpro/devkitarm@sha256:3e5feba25d62be549866a72a8469c224c46e556a6ffec61d5d2952029d6060cb`
- Build base: `debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e`
- GBA GCC 16.1.0 is **not** compatible with this tree; use `Dockerfile.build`.
- Full modern build is reproducible in the pinned container.

## Local feature (PokePicker)

The product change is **PokePicker**, the UI for the existing `WildOverride`
wild-encounter subsystem. PokePicker is a presentation layer: it does not change
encounter rules, save data, species data or RNG.

New files:

- `include/pokepicker.h`
- `include/pokepicker_text.h`
- `src/pokepicker.c`
- `src/pokepicker_text.c`
- `graphics/pokepicker/tiles.png`
- `graphics/pokepicker/tiles.pal`
- `graphics/pokepicker/CREDITS.md`
- `scripts/build.sh`
- `scripts/validate-rom.py`
- `Dockerfile.build`
- `.dockerignore`
- `.github/workflows/build.yml`
- `.github/workflows/release.yml`

Modified integration points:

- `src/start_menu.c`: `PokePicker`/`PokePicker+` entry, callback, and the fade
  exclusion so PokePicker owns its transition.
- `src/menu.c`: START menu window widened from 7 to 11 tiles so
  `PokePicker+` is not truncated.
- `src/graphics.c`: `gPokePickerTiles` and `gPokePickerPal` definitions.
- `src/wild_encounter.c`: on top of the base integration, only the R26 hunk
  (forced shiny skips the Cute Charm gender branch); for the Cute Charm
  limitation see `docs/WILD_ENCOUNTERS.md`.
- `src/main_menu.c`: `WildOverride_Reset()` when returning to the main menu
  (base integration, unchanged in this branch).
- `src/new_game.c`: reset on a new game (base integration, unchanged in this
  branch).
- `.gitignore`: release artifacts and generated graphics (base integration).

Unchanged on purpose:

- `src/wild_override.c` and `include/wild_override.h`: the encounter core is
  frozen; PokePicker only calls its API.
- SaveBlocks and save format.
- Encounter tables and species data.
- Upstream Modern Emerald features.
- UI remains English; every visible string is centralized in
  `src/pokepicker_text.c` / `include/pokepicker_text.h` for a future Spanish
  localization.

## Build

`.dockerignore` excludes `.git`, so `git describe` is unavailable inside the
container. Pass the version explicitly for local builds:

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -e VERSION="$(git describe --tags --always --dirty)" \
  -v "$PWD:/workspace" wild-build:repo
```

Output:

```text
dist/modern-emerald-wild-<version>.gba
dist/modern-emerald-wild-<version>.gba.sha256
```

The script runs a clean build, `make tools`, `make modern`, validates the GBA
header and writes the checksum. When `VERSION` is unset, `scripts/build.sh`
falls back to `git describe --tags --always --dirty`, then to
`git rev-parse --short HEAD`, then to `unknown`.

## CI

- `.github/workflows/build.yml`: builds on pushes to `main`, `feat/wild-pin`
  and `feat/pokepicker-ui`, and on pull requests to `main`, with
  `contents: read`.
- `.github/workflows/release.yml`: release flow for `v*` tags.

## Git

- Stacked feature branch: `feat/pokepicker-ui`
- Base of the stack: `feat/wild-pin` (PR #1)
- Deliverable PR, owner approval required before opening:
  `feat/pokepicker-ui` → `feat/wild-pin` (never target `main`).

---

# PokePhone feature (feat/pokephone-ui)

The PokePhone branch is stacked on the PokePicker work. Its base is
`dcca5c1345c422ff45805e85b8a4d9542a161038`
(`Merge pull request #2 from lucasmenendez/feat/pokepicker-ui`), which contains
the PokePicker feature above plus the upstream `main` history.

| Item | Value |
|---|---|
| Repository | `resetes12/pokeemerald` (Pokémon Modern Emerald) |
| Branch base | `dcca5c1345c422ff45805e85b8a4d9542a161038` |
| Branch | `feat/pokephone-ui` (local; no commits, push or tags) |
| Game | Pokémon Modern Emerald 3.6.1 (`ME_SAVE_VERSION_3_6_1`, release 37) |
| Game code | `BPEE` |
| Toolchain | `devkitpro/devkitarm:20230928` (devkitARM r62 / GCC 13.2.0) |
| Build command | `docker run --rm -v "$PWD:/workspace" wild-build:r62` |

The PokePhone adds a device acquired in the player's room, a START entry, a
Home screen (`PokePicker`, `PokePills` and `Options`; Options always last), Option Plus in PokePhone
mode and a 240 × 8 HUD. The save format and the SaveBlock layout are unchanged;
the HUD setting lives in EWRAM.

## Final build (Task 9)

| Metric | Value |
|---|---|
| SHA-256 | `af46c6f2f8e447efa9d209c4eb04815e773236c239fe3ef4990aceaface0715e` |
| Size | 33,554,432 bytes |
| Header | `BPEE`, fixed byte `0x96`, checksum `0x72` |
| EWRAM | 261,204 B / 256 KiB (99.64 %) |
| IWRAM | 26,320 B / 32 KiB (80.32 %) |
| ROM usage | 23,221,964 B / 32 MiB (69.21 %) |

Delta against Task 8 `6b4503c1…` (IWRAM 26,352 B, ROM 23,222,020 B): **-32 B
IWRAM, -56 B ROM**. The tile-aligned Home removes the 64 B partial-tile buffer
and adds a 32 B selected-border tile. Against the Task 4 baseline `41f8bd23…`
(EWRAM 261,204 B, IWRAM 26,352 B, ROM 23,221,972 B): **+0 B EWRAM, -32 B
IWRAM, -8 B ROM**. Two clean Docker builds produced the same SHA-256 and
`scripts/validate-rom.py` accepts the ROM.

## PokePhone local deltas

| Area | Files | Summary |
|---|---|---|
| HUD | `src/pokephone_hud.c`, `include/pokephone_hud.h`, `include/constants/flags.h`, `src/overworld.c`, `src/battle_main.c`, `src/start_menu.c`, `graphics/pokephone/*`, `graphics_file_rules.mk`, `src/graphics.c` | 240 × 8 bar, 10 OAM (7 × 32×8 + 1 × 16×8 + 2 × 8×8), 32 4bpp tiles, tagged OBJ palette, visible only in the field with player control or during battle action selection; hidden in START, PC, bag, party, summary, battle bag, animations, evolutions and item use. HUD ON/OFF lives in EWRAM; `gPokePhoneOwned` is a save flag. |
| Item | `include/constants/items.h`, `src/data/items.h`, `src/data/item_icon_table.h`, `src/data/graphics/items.h`, `include/graphics.h`, `src/strings.c`, `include/strings.h`, `graphics/items/icons/pokephone.png`, `graphics/items/icon_palettes/pokephone.pal` | `ITEM_POKEPHONE` 398, `ITEMS_COUNT` 399; key item, 24 × 24 icon, not tossable, no field use. `BAG_KEYITEMS_COUNT` unchanged. |
| Object event | `include/constants/event_objects.h`, `src/data/object_events/*`, `src/event_object_movement.c`, `data/maps/LittlerootTown_BrendansHouse_2F/map.json`, `data/maps/LittlerootTown_MaysHouse_2F/map.json`, `data/scripts/pokephone_pickup.inc`, `data/event_scripts.s` | `OBJ_EVENT_GFX_POKEPHONE` 239, 16 × 16 overworld sprite, own palette tag; object in front of the GameCube in both rooms; shared give-item/set-flag/remove-object script with bag-full guard. |
| Flag | `include/constants/flags.h` | `FLAG_POKEPHONE_OWNED` `0x28B`; gates START entry, HUD ownership and object hiding. No new flag bytes. |
| Home / Options | `src/pokephone.c`, `include/pokephone.h`, `src/pokephone_options.c`, `src/pokephone_text.c`, `include/pokephone_text.h`, `src/start_menu.c`, `src/options_plus_menu.c`, `src/option_menu.c`, `src/pokepicker.c`, `include/pokepicker.h`, `graphics/pokephone/*` | `CB2_OpenPokePhone`, `Task_PokePhone`, Home with PokePicker/PokePills/Options rows (Options always last), Option Plus in PokePhone mode (`HUD` + `PokePills` toggle + `CANCEL`, `savedCallback = CB2_OpenPokePhone`), PokePicker return target (B root → Home, SUCCESS → field). Task 8 resets BG0/BG1 X/Y scroll when Home opens. Task 9 makes Home strictly tile-aligned: 40 px rows at y=24/64/104. The PokePills task fills the third row and adds its Home prompt. |
| Build / docs | `scripts/build.sh`, `scripts/validate-rom.py`, `Dockerfile.build`, `docs/specs/pokephone-ui/*`, `UPSTREAM.md`, `README.md` | Reproducible Docker build, ROM validation, design package and feature documentation. The ZIP is documentation and is not committed. |

## Upstream compatibility notes

- No SaveBlock layout, save version or item pocket count changes.
- Existing saves load; the PokePhone item and flag occupy previously free slots.
- `src/tx_rac_menu.c` is untouched; the normal Option Plus still shows its 18 rows.
- Local changes are confined to the feature files, the two bedroom maps, the
  shared pickup script, the item tables, the START menu, PokePicker return
  handling and the HUD hooks in `overworld.c` / `battle_main.c`.

---

# PokePills (stacked on PokePhone)

`feat/pokepills` is stacked on `feat/pokephone-ui` (PR #4). PokePills is both a
Home app and an Options toggle. The Home app is the second row (`PokePills`, new
32 × 32 icon); A opens a prompt in the phone's message window without closing
the Home. OFF/healthy/0 show a message and do not consume; damaged + pills ask
A/B, A heals the whole party's HP, PP and status with `HealPlayerParty()`,
consumes one and plays `MUS_HEAL`; B cancels. The Options `PokePills` row is a
pure ON/OFF toggle for the HUD counter and the use. There are 3 uses per route
and the counter refills when `gMapHeader.regionMapSectionId` changes. The HUD
shows a pill plus the remaining number (3→0) while the HUD is visible and
PokePills is ON.

## Final build (PokePills)

| Metric | Value |
|---|---|
| SHA-256 | `2b673d7b785395fe0b221c138a03c57b5664b63212f2bd90a724abdac658e8b3` |
| Size | 33,554,432 bytes |
| Header | `BPEE`, fixed byte `0x96`, checksum `0x72` |
| EWRAM | 261,216 B / 256 KiB (99.65 %) |
| IWRAM | 26,320 B / 32 KiB (80.32 %) |
| ROM usage | 23,224,872 B / 32 MiB (69.22 %) |

Delta against Task 9 (`af46c6f2…`): **+12 B EWRAM, +0 B IWRAM, +2,908 B ROM**.
Two clean Docker builds produced the same SHA-256 and `scripts/validate-rom.py`
accepts the ROM. Artifact:
`dist/modern-emerald-wild-v0.0.1-1-gbedd480cb-dirty.gba` + `.sha256`.

## PokePills local deltas

| Area | Files | Summary |
|---|---|---|
| State/logic | `include/pokepills.h`, `src/pokepills.c` | EWRAM `gPokePillsEnabled` (ON default), `gPokePillsRemaining` (3) and section key; init on new game/load; reset on `regionMapSectionId` change; `HealPlayerParty()` reuse; healthy/0 checks; `TryUse` refuses when OFF. No SaveBlock change. |
| Home app | `src/pokephone.c`, `include/pokephone.h`, `src/pokephone_text.c`, `include/pokephone_text.h`, `graphics/pokephone/pokepills.png`/`.pal`, `graphics_file_rules.mk`, `src/graphics.c` | Second Home row `PokePills` with a 32 × 32 icon (palette bank 15, banks 13/14 kept); Options is always the last app; A opens the message-window prompt; A/B captured before navigation; B closes the prompt without closing the phone. |
| Options | `src/options_plus_menu.c`, `src/pokephone_text.c`, `include/pokephone_text.h` | `PokePills` row between HUD and CANCEL is a pure ON/OFF toggle (A/LEFT/RIGHT); no use, no prompt, no description override; PokePhone 3 rows, normal Option Plus 18, `tx_rac_menu` untouched. |
| HUD | `src/pokephone_hud.c`, `include/pokephone_hud.h`, `graphics/pokephone/pill*.png`, `digits.png`, `pill.pal`, `graphics_file_rules.mk`, `src/graphics.c`, `include/graphics.h` | 12 OAM, 34 tiles allocated (38 design budget), pill + digit at x=26/34, tagged palettes 30008/30009, count 3→0, dim pill at 0; pill/digit visible only with HUD AND PokePills ON. |
| Route | `src/overworld.c` | `PokePills_Init()` on new game/load and `PokePills_OnMapSectionChanged()` in `LoadCurrentMapData`. |
| Docs | `docs/specs/pokephone-ui/*`, `docs/specs/pokephone-ui.zip` | Spec/previews/Options/HUD/PokePills docs (Home 3 apps + icon + prompt preview; Options toggle-only), ZIP `abd916d5…` (366.6 KB, 66 files). The Docmost DESIGN attachment remains the old file and is replaced by the owner. |

---

# PokeTutor (stacked on PokePills)

`feat/poketutor` is stacked on `feat/pokepills` @ `742b14755` (PR #5). Tutor is
the fourth Home app, before `Options` (Options remains last). Three rows are
visible and the fourth is reached by scrolling. The team is a compact 2 × 3 grid
of native 32 × 32 icons; empty slots, eggs and fainted Pokémon are hidden. The
sheet uses PokePicker-style framed panels: the Pokémon name/level sits in the
header, the left panel holds a 32 × 32 preview (species/OT/personality), the
types and the four current moves, and the right panel holds the full learnset in
alphabetical order: level-up at every level plus pre-evolutions, TM/HM, move
tutor and egg moves. There is no `MOVES`/`CURRENT` label and no bottom status
bar; known moves are disabled with a ✓, any HM move without the HM item with a
×, and long move names are ellipsized with the native `…` glyph on one row. The
scrollbar sits on the right
border with a single thumb. A teaches through the native primitives: an empty
slot learns immediately, a full moveset opens the native Yes/No and the native
replacement summary screen. The Tutor never consumes TMs or HMs, and forgetting
an HM is allowed. The sheet refreshes without losing the cursor or scroll. No
SaveBlock layout or save format change.

## Final build (PokeTutor)

| Metric | Value |
|---|---|
| SHA-256 | `0ab22f36d4442a6d4ec0ae331e85a4ad2c7d334e292b9a4b01c1407a2b680ae6` |
| Size | 33,554,432 bytes |
| Header | `BPEE`, fixed byte `0x96`, checksum `0x72` |
| EWRAM | 261,224 B / 256 KiB (99.65 %) |
| IWRAM | 26,352 B / 32 KiB (80.42 %) |
| ROM usage | 23,236,000 B / 32 MiB (69.25 %) |

Delta against PokePills (`2b673d7b…`): **+8 B EWRAM, +32 B IWRAM, +11,128 B
ROM**. Two clean Docker builds produced the same SHA-256 and
`scripts/validate-rom.py` accepts the ROM. Runtime captures were taken with the
same code under mGBA 0.10.5; see `docs/screenshots/poketutor/`. Artifact:
`dist/modern-emerald-wild-v0.0.1-10-g3c1cefd54-dirty.gba`.

## PokeTutor local deltas

| Area | Files | Summary |
|---|---|---|
| Engine export | `src/pokemon.c`, `include/pokemon.h` | `GetPreEvolution` is no longer static and is declared in `pokemon.h`; `GetLevelUpMovesBySpecies` already provides the full modern/randomizer-aware level-up table. |
| Home app | `src/pokephone.c`, `include/pokephone.h`, `src/pokephone_text.c`, `include/pokephone_text.h`, `graphics/pokephone/tutor.png`/`.pal`, `graphics_file_rules.mk`, `src/graphics.c`, `include/graphics.h` | Fourth app `Tutor` before Options; 4 apps, 3 visible rows, scroll; 32 × 32 icon in OBJ bank 12; snapshot/restore banks 12–15; launch/return through `CB2_OpenPokeTutor`. |
| Tutor scene | `src/poketutor.c`, `include/poketutor.h`, `src/poketutor_text.c`, `include/poketutor_text.h` | Team 2 × 3 compact cards (104 × 40) with hidden empty/egg/fainted, grid-aware navigation and unused card windows cleared; sheet with PokePicker-style framed panels, header name/level, 32 × 32 preview at 50 % affine, four current moves, six 16 px rows, native 32 × 16 type tags, ✓/×, full-row cursor fill, single-thumb full-height scrollbar, ellipsized long names, modal prompts; dedicated BG1 tilemap buffer, foreground hiding during screen swaps and scene palette snapshot/restore. |
| Data | `src/poketutor.c` | Full learnset union, dedup, alphabetical sort, 200-entry EWRAM buffer; `KNOWN`/`HM_LOCKED` states; HM gating for every source; `tx_Mode_Modern_Moves`/`tx_Random_Moves` respected through the engine helpers; egg moves through `GetEggMovesSpecies`; no event-move table. |
| Teach | `src/poketutor.c` | `GiveMoveToMon`, `RemoveMonPPBonus`/`SetMonMoveSlot`, `ShowSelectMovePokemonSummaryScreen`/`GetMoveSlotToReplace`; native Yes/No; no `RemoveBagItem`; friendship for TM/HM; refresh with preserved cursor/scroll. |
| Docs | `docs/specs/pokephone-ui/POKETUTOR_UI.md`, `docs/screenshots/poketutor/*`, `README.md`, `UPSTREAM.md` | Design/implementation spec, 1×/4× runtime captures with provenance, feature/controls docs and this build record. The Docmost `Tutor` page is the external design reference; the exact uploaded icon can replace the committed recreation without code changes. |

## Runtime verification

mGBA 0.10.5 standalone with a disposable copy of the root save (`a1fbd4ad…`):

- Home 4 apps, Tutor focus, scroll to Options (last), Options screen.
- Team 2 × 3 compact cards, 32 × 32 icons, second-mon selection.
- Sheet: framed panels, header name/level, 32 × 32 preview, types, four current
  moves, alphabetical list, 32 × 16 type tags, ✓/×, full-row cursor fill,
  full-height single-thumb scrollbar; list cursor and R page; long names
  ellipsized with `…` on one row.
- HM move without the item: A does not teach or open a prompt.
- Full moveset: native replacement prompt, cancel, native summary, replace,
  learned modal, refreshed sheet with the learned move marked known and the
  cursor/scroll preserved; return to Home and field.
- Not yet exercised: eggs, modern/original and randomizer modes, forms,
  save/load persistence, PP-Up byte checks and Steam Deck. 0/1/2/6 party, the
  empty state, one fainted hidden/compacted, replacement and transitions are
  covered.

---

# PokePhone graphics unification (stacked on PokeTutor)

`refactor/pokephone-graphics` is stacked on `feat/poketutor` @ `dd2f3847a`.
It replaces the v1 PokePhone art with the owner's unified kit
(`pokephone_assets.zip`, SHA-256 `f0659ef0…`) and centralizes the UI drawing.

| Item | Value |
|---|---|
| Branch | `refactor/pokephone-graphics` |
| Base | `feat/poketutor` @ `dd2f3847a` |
| Toolchain | `devkitpro/devkitarm:20230928` (r62 / GCC 13.2.0) |
| Build command | `docker run --rm -v "$PWD:/workspace" wild-build:repro` |

## Canonical assets

All PokePhone-exclusive runtime art now lives under `graphics/pokephone/`:

- `tiles.png` 128 × 128 (palette **A** `interface.pal`), one tileset for Home,
  PokePicker and Tutor; the 32-tile enum moved to `PokePhoneUiTile`
  (`include/pokephone_ui.h`) with identical values.
- `options.png`, `pokepicker.png`, `pokepills.png`, `tutor.png` 32 × 32
  (24 × 24 art centred, palette **B** `icons.pal`). Home loads B once in OBJ
  bank 13 instead of four per-icon palettes.
- `hud.png` 32 × 16 and `hud-end.png` 16 × 16: 240 × 12 HUD, bar top at 0,
  8 × 8 icons centred with 2 px padding; one B tag for bar, minis, pill and
  digits; `digits.png` re-indexed to B.
- `item.png` 24 × 24 (bag) and `overworld.png` 16 × 16 (pickup), palette B.
- `source/` keeps the Aseprite masters, A/B palette masters and exported PNGs;
  `README.md`/`CREDITS.md` document the contract and provenance.
- Removed: `graphics/pokepicker/tiles.png|pal`, the per-icon `.pal` files, and
  the old item/pickup PNG/palette paths.

## Shared UI code

`include/pokephone_ui.h` + `src/pokephone_ui.c` hold the small primitives used
by Home, PokePicker and Tutor: tile load, BG palette load, fill, chrome,
framed panel, text print, scrollbar (with a single-tile thumb option for Tutor)
and native A/B/SELECT/DPAD button blits. Screen state, windows, sprites,
transitions and the Tutor ellipsis/foreground-hiding behaviour stay in their
own modules. `src/pokephone_options.c` and `src/options_plus_menu.c` are
untouched; only the Options Home icon uses the new kit.

## Final build (PokePhone graphics)

| Metric | Value |
|---|---|
| SHA-256 | `37bcc785feb909bde827984a1ed694006a52f7218f3f62cdc9435db940cad9ff` |
| Size | 33,554,432 bytes |
| Header | `BPEE`, fixed byte `0x96`, checksum `0x72` |
| EWRAM | 261,224 B / 256 KiB (99.65 %) |
| IWRAM | 26,352 B / 32 KiB (80.42 %) |
| ROM usage | 23,234,580 B / 32 MiB (69.24 %) |

Delta against PokeTutor (`0ab22f36…`): **+0 B EWRAM, +0 B IWRAM, −1,420 B
ROM**. Delta against PokePills (`2b673d7b…`): **+8 B EWRAM, +32 B IWRAM,
+9,708 B ROM**. Two clean Docker builds produce the same SHA-256;
`scripts/validate-rom.py` accepts the ROM and
`scripts/validate-pokephone-assets.py` validates the 14 runtime graphics and
the source masters.
