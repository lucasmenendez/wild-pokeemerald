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

## Local feature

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
