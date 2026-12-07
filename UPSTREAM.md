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
Home screen (`PokePicker` and `Options`), Option Plus in PokePhone mode and a
240 × 8 HUD. The save format and the SaveBlock layout are unchanged; the HUD
setting lives in EWRAM.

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
| Home / Options | `src/pokephone.c`, `include/pokephone.h`, `src/pokephone_options.c`, `src/pokephone_text.c`, `include/pokephone_text.h`, `src/start_menu.c`, `src/options_plus_menu.c`, `src/option_menu.c`, `src/pokepicker.c`, `include/pokepicker.h`, `graphics/pokephone/*` | `CB2_OpenPokePhone`, `Task_PokePhone`, Home with PokePicker/Options rows, Option Plus in PokePhone mode (`HUD` + `CANCEL`, `savedCallback = CB2_OpenPokePhone`), PokePicker return target (B root → Home, SUCCESS → field). Task 8 resets BG0/BG1 X/Y scroll when Home opens so the header and app labels are not offset by the START menu. Task 9 makes Home strictly tile-aligned: 40 px rows at y=24/64/104, 4 fill tiles + 1 border tile per row, selected-border tile composed from the tileset; no partial tiles. |
| Build / docs | `scripts/build.sh`, `scripts/validate-rom.py`, `Dockerfile.build`, `docs/specs/pokephone-ui/*`, `UPSTREAM.md`, `README.md` | Reproducible Docker build, ROM validation, design package and feature documentation. The ZIP is documentation and is not committed. |

## Upstream compatibility notes

- No SaveBlock layout, save version or item pocket count changes.
- Existing saves load; the PokePhone item and flag occupy previously free slots.
- `src/tx_rac_menu.c` is untouched; the normal Option Plus still shows its 18 rows.
- Local changes are confined to the feature files, the two bedroom maps, the
  shared pickup script, the item tables, the START menu, PokePicker return
  handling and the HUD hooks in `overworld.c` / `battle_main.c`.
