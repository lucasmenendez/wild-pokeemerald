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

The only product change is the Wild Encounter Selector (`WILD PIN`).

New files:

- `include/wild_override.h`
- `src/wild_override.c`
- `include/wild_override_menu.h`
- `src/wild_override_menu.c`
- `include/wild_override_text.h`
- `src/wild_override_text.c`
- `scripts/build.sh`
- `scripts/validate-rom.py`
- `Dockerfile.build`
- `.dockerignore`
- `.github/workflows/build.yml`
- `.github/workflows/release.yml`

Modified integration points:

- `src/wild_encounter.c`: resolution after the randomizer, eligibility gating, `ONCE` consumption, fishing species.
- `src/start_menu.c`: `WILD PIN` entry and callback.
- `src/main_menu.c`: state reset at the main menu.
- `src/new_game.c`: state reset on a new game.
- `.gitignore`: local index and release artifacts.

Not changed:

- SaveBlocks and save format.
- Encounter tables and species data.
- Upstream Modern Emerald features.
- UI remains English; strings are centralized for a future Spanish localization.

## Build

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -v "$PWD:/workspace" wild-build:repo
```

Output:

```text
dist/modern-emerald-wild-<version>.gba
dist/modern-emerald-wild-<version>.gba.sha256
```

The script runs a clean build, `make tools`, `make modern`, validates the GBA header and writes the checksum.

## Git

- Feature branch: `feat/wild-pin`
- PR title: `feat(wild-pin): add wild encounter selector`
