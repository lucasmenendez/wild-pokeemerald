<!-- FOR AI AGENTS — Human readability is a side effect, not a goal -->
<!-- Last verified: 2026-12-05 against HEAD cbeb4f254bd91cee85a1dbe0ff7dd004bc43d63e -->
<!-- Plan source (local, untracked): .plans/initial/modern-emerald-wild-plan/PLAN.md -->

# AGENTS.md

Personal fork of **Pokémon Modern Emerald** (upstream: `resetes12/pokeemerald`, a `pret/pokeemerald` decomp). The only product feature to add is a **Wild Encounter Selector / "Wild PIN"**: pick any national dex species 001–386 with level, mode and shiny settings, and it replaces the next eligible wild encounter.

If the task is not about this feature, do not change gameplay, UI, save format, species data or upstream code.

## Repository state (verified 2026-12-05)

- Current branch: `feat/wild-pin` at `cbeb4f254bd91cee85a1dbe0ff7dd004bc43d63e`, based on `main`. Do not rename or push branches without explicit instruction.
- Remote `origin`: `https://github.com/lucasmenendez/wild-pokeemerald.git`; `upstream` points to `resetes12/pokeemerald`.
- The feature is **not implemented**. There are no `wild_override*` files, no `scripts/`, no `UPSTREAM.md`, and `docs/` only contains `legacy_WSL1_INSTALL.md`.
- `Dockerfile.build` exists and was verified with a clean build. `pokeemerald_modern.gba` at the repo root is the baseline build (git-ignored).
- `.github/workflows/build.yml` is still the upstream workflow (builds on the `followers` branch with agbcc). The plan replaces it with modern-toolchain build/release workflows.
- Local `dkp-pacman` installed devkitARM **GCC 16.1.0**, which is too new: `make modern` fails on `-Wincompatible-pointer-types`. Use the pinned Docker image (`devkitpro/devkitarm:20230928` = r62/GCC 13.2.0) for builds.
- mGBA 0.10.5 is installed and can run the ROM for manual tests.
- Plan documents and sketches live in `.plans/` (excluded via `.git/info/exclude`). Never commit `.plans/`.

## Commands

> The build is `modern` only. The old agbcc target is unsupported by this fork (README: "The old compiler will never work").

| Task | Command | Notes |
|---|---|---|
| Build ROM | `make tools && make modern` | Output: `pokeemerald_modern.gba`. On a clean checkout, tools must be built first. |
| Docker build | `docker run --rm -v "$PWD:/workspace" wild-build:repro` | Uses pinned r62/GCC 13.2.0; this is the verified build path. |
| Rebuild clean | `make clean && make tools && make modern` | `make clean` also cleans host tools. |
| Build host tools only | `make tools` | `gbagfx`, `preproc`, `scaninc`, etc. |
| ROM header check | `python3 scripts/validate-rom.py <rom>` | Script is planned; **does not exist yet**. |
| Planned clean build | `scripts/build.sh` | Planned; must produce `dist/modern-emerald-wild-<version>.gba` + `.sha256`. |
| Show symbols | `make syms` | Produces `.sym` for an existing modern build. |

- Use `JOBS`/`-j`; on macOS `nproc` is unavailable, use `sysctl -n hw.ncpu`.
- `make compare` compares against the vanilla ROM and is **not** the verification path for this fork.
- Set up devkitARM per `INSTALL.md` (macOS: `dkp-pacman -S gba-dev devkitarm-rules`, then export `DEVKITPRO`/`DEVKITARM`).

## Where the feature touches the engine

| Area | File | Facts |
|---|---|---|
| Wild encounter pipeline | `src/wild_encounter.c` | `CreateWildMon` (~L452), `TryGenerateWildMon` (~L503), `GenerateFishingWildMon` (~L539), `SetUpMassOutbreakEncounter` (~L548), map/water/rock/Sweet Scent paths (~L696–842), Feebas (~L925). Search symbols; line numbers drift. |
| Randomizer (upstream Modern feature) | `src/wild_encounter.c` ~L459, `src/tx_randomizer_and_challenges.c` | `CreateWildMon` already replaces `species` via `GetSpeciesRandomSeeded` when `gSaveBlock1Ptr->tx_Random_WildPokemon` is set. The Wild PIN must win over the randomizer. |
| START menu | `src/start_menu.c` | `MENU_ACTION_*` enum (~L54), `sStartMenuItems[]` (~L188), `StartMenu_*` callbacks. A `MENU_ACTION_DEBUG` entry already exists. |
| Main menu / load | `src/main_menu.c` | `CB2_InitMainMenu` (~L783): reset point for PIN state. |
| New game | `src/overworld.c` | `NewGameInitData()` call (~L1804): reset point. |
| Species data | `include/pokemon.h`, `src/pokemon.c`, `include/data.h` | `gSpeciesInfo[]`, `gSpeciesNames[]`, `NationalPokedexNumToSpecies()`, `SpeciesToNationalPokedexNum()`. Internal `SPECIES_*` IDs do **not** equal national dex numbers. |
| Debug battle menu | `src/debug.c` | Debug-only shortcuts; do not build the feature on debug code or ship debug paths. |

### Species range gotcha

This fork's dex is expanded (`NUM_SPECIES == SPECIES_EGG == 462`, `NATIONAL_DEX_COUNT == NATIONAL_DEX_MOLTRES_GALAR`), not vanilla 386. The selector must expose **national dex 001–386 only**:

- iterate national numbers 1..386 and map with `NationalPokedexNumToSpecies()`;
- skip `0`/invalid mappings, eggs, gaps and special form IDs;
- permit every one of the 386 even if unseen/uncaught;
- never assume `species == nationalDexNumber`.

## Target modules and API (from the plan)

```text
include/wild_override.h        # types + public API, no UI dependencies
src/wild_override.c            # state, validation, resolution, consumption, reset
src/wild_override_menu.c       # configuration screen (START menu)
src/wild_override_species.c    # species list, preview sprite, numeric jump
src/wild_encounter.c           # integration only
src/start_menu.c               # integration only
scripts/build.sh               # planned
scripts/validate-rom.py        # planned
Dockerfile.build               # planned
.github/workflows/build.yml    # replace upstream workflow
.github/workflows/release.yml  # planned
docs/WILD_ENCOUNTERS.md        # planned
docs/TESTING.md                # planned
UPSTREAM.md                    # planned: source SHA, version, compiler, local changes
```

API contract:

```c
enum WildOverrideMode { WILD_OVERRIDE_ONCE, WILD_OVERRIDE_PERSISTENT };
enum WildOverrideShiny { WILD_OVERRIDE_SHINY_NATURAL, WILD_OVERRIDE_SHINY_FORCED };
#define WILD_OVERRIDE_NATURAL_LEVEL 0

struct WildOverrideConfig { u16 species; u8 level; u8 mode; u8 shiny; };
struct WildOverrideState  { struct WildOverrideConfig config; bool8 active; };
static EWRAM_DATA struct WildOverrideState sWildOverride = {0};

bool8 WildOverride_IsActive(void);
bool8 WildOverride_Validate(const struct WildOverrideConfig *config);
bool8 WildOverride_Activate(const struct WildOverrideConfig *config);
void  WildOverride_Clear(void);
void  WildOverride_GetConfig(struct WildOverrideConfig *config);
void  WildOverride_OnEncounterStarted(void);
void  WildOverride_Reset(void);

struct WildEncounterParams { u16 species; u8 level; bool8 forceShiny; bool8 overridden; };
bool8 WildOverride_Resolve(u16 originalSpecies, u8 originalLevel,
                           bool8 eligible, struct WildEncounterParams *result);
```

`WildOverride_Resolve` must not consume the PIN and must not consume RNG. It must fill `result` even with no override (pass-through).

## Behaviour rules

### State

- Keep active state separate from the UI draft. Cancel (B) leaves the previous active PIN untouched.
- Store state in EWRAM only. **Never modify SaveBlock layout/format.**
- Reset at boot, new game and loading from the main menu. Keep the PIN across map changes and non-eligible battles.
- Emulator save states may legitimately preserve RAM; that is acceptable.
- `CONFIGURING` is UI state and never disables the active PIN.
- `Once` is consumed only when the modified battle actually starts (not when a mon is provisionally created). Rejected encounters do not consume it. `Persistent` stays active. Fleeing or defeating the mon still consumes `Once`.
- Clear deletes the PIN immediately; returning to the game does not restore it.

### Encounter eligibility

| Encounter | Apply PIN |
|---|---|
| Grass, cave, surf | Yes |
| Normal fishing, Rock Smash, Sweet Scent | Yes |
| Roamers, static legendaries, mass outbreaks | No |
| Trainers, scripts, gifts, eggs | No |
| Safari, Battle Frontier | No |

- Apply only inside the eligible paths, never indiscriminately in `CreateWildMon`.
- Preserve the original encounter probability and restrictions.
- Repel and encounter-level restrictions are evaluated against the **original** level, before overriding.
- Resolve species/level after restrictions. The PIN beats the randomizer.
- For natural level, keep the original rolled level. Custom level overrides it.
- Without an active PIN, preserve the original path exactly: no extra RNG calls, no altered behaviour.
- Ability, IVs, nature, gender and personality logic must use the **final** species where relevant.
- Fishing chains and Sweet Scent must count the effective species.
- If doubles are supported upstream: modify exactly one eligible opponent per battle, leave the other unchanged.

### Shiny

- `Natural`: leave existing shiny probability and modifiers untouched.
- `Forced`: reuse engine personality/shiny helpers relative to the player's OT. Preserve nature/gender/ability/form constraints where applicable. Do not change the trainer ID and do not re-roll a PID afterwards.
- Avoid unbounded generation loops; account for Synchronize and Cute Charm interactions; verify capture and persistence.

## UI

- UI in English for now. **Centralize every new visible string** in one text table/header so a future Spanish translation can replace it without touching logic. Do not claim BPES (Spanish ROM) save compatibility.
- Native 240×160. Reuse engine windows, frames, fonts, tasks, palettes, callbacks, scrolling lists and sprites. Do not build a custom renderer.
- **Tile-aligned grid (mandatory).** Every BG band, window template, tilemap coordinate, row height and row origin must be a multiple of 8 px. Do not introduce half-tile or partial-tile layout (no 36 px rows, no 4 px offsets). Center OAM sprites and text inside an 8 px-aligned band when needed, but the band itself must be tile-aligned. If a design uses non-aligned values, revise the design instead of adding partial tiles.
- **PokePhone Home order.** `Options` is always the last app in the PokePhone Home; insert new apps before it, no matter how many apps exist.
- START menu: add `WILD PIN`. It is unavailable in battle, during scripts, or in incompatible areas. Closing it restores overworld control. If the menu is full, paginate or use a submenu.
- Config screen fields: `Species` 001–386 (no unlock requirements), `Level` Natural or 1–100, `Mode` Once/Persistent, `Shiny` Natural/Forced, `Activate PIN`, `Clear PIN`.
- Open with the active config, or defaults (natural level, Once, natural shiny). Show active state unambiguously.
- Species list: national order, six visible rows, front preview sprite, number and types. Load only the visible sprite; free the previous one on change; restore callbacks on exit.
- Check OAM, VRAM, palette and heap limits. Handle allocation failure without locking the game.
- Numeric jump: 001–386, digit-by-digit editing, validate range and show the name. A positions the list; B cancels.

| Button | Action |
|---|---|
| D-pad up/down | Navigate |
| Left/right | Change value |
| L/R | Previous/next page |
| SELECT | Numeric jump |
| A | Confirm |
| B | Back without confirming |
| START | Open the normal menu while exploring |

## Build, CI and release

- Build with `make tools` + `make modern`; pin the toolchain image (no `latest`). Verified toolchain: `devkitpro/devkitarm:20230928` (r62/GCC 13.2.0) and `debian:bookworm-slim` in `Dockerfile.build`. Record versions in `UPSTREAM.md`.
- `scripts/build.sh` must run a clean build, assert the ROM exists, run `scripts/validate-rom.py`, and emit `sha256`.
- `scripts/validate-rom.py` checks size, game code `BPEE`, fixed header byte `0x96` and header checksum. Validate structure; it does not prove the ROM boots.
- Verify reproducibility with two clean builds and compare hashes; eliminate path/date metadata differences.
- CI: build on push/PR to `main` with `contents: read`; release only on `v*` tags, and only if the tagged commit is an ancestor of `main`. Use SemVer `vX.Y.Z` with optional suffix. Check tag format.
- Release must contain the `.gba` and `.sha256`. Publish nothing if build or validation fails. Do not silently overwrite an existing published release; decide explicitly how to complete missing assets on retry.
- Keep the build job read-only and separate publication (write) if practical.
- Protect `main` and tags; enable Actions on the fork. Pin action SHAs and image digests before enabling.
- The full ROM contains copyrighted material: do not distribute it outside the release flow without checking rights. A BPS alternative is acceptable only if the user changes the requirement; the current requirement is GBA + SHA-256.

## Testing

Run the plan's cases W01–W30 (see `.plans/initial/modern-emerald-wild-plan/PLAN.md` §8). Highest-risk cases:

- W04/W05: Once vs Persistent consumption.
- W06/W11/W12/W13: Clear, cancel, map change, reset on load.
- W07–W09: natural / level 1 / level 100.
- W10: forced shiny validity and persistence.
- W17/W18: repel uses original level; PIN beats randomizer.
- W19–W21/W24: trainers, static legendaries, rejected encounters, Safari/outbreaks/roamers untouched.
- W25: no PIN means no regression and no extra RNG calls.
- W26: repeated list navigation without corruption or leaks.
- W27: save format unchanged.
- W28–W30: release only for valid tags on `main` and successful builds.

Manual/emulator matrix: mGBA standalone, mGBA on Steam Deck/EmuDeck, mGBA core in RetroArch. Android and real hardware are optional. Document emulator version and tested ROM. Do not promise compatibility with other emulators or vanilla Emerald saves.

Also test graphics edges: first/last species, long names, palettes, fast navigation, repeated screen transitions, battle cycles, resource exhaustion.

## Phases

1. Fork prep: pin SHA, record toolchain, build upstream, fix CI.
2. State/validation/resolution/reset + internal POC with a fixed species (no UI yet).
3. Integrate eligible call sites, Once consumption, randomizer and repel.
4. Config menu + START access.
5. Full species selector, preview sprite, numeric jump, graphics lifecycle.
6. Forced shiny + personality validation.
7. Regressions, memory, save/load, Steam Deck.
8. Docs, `v1.0.0` tag, verify release assets.

## Boundaries

### Always

- Keep changes minimal and isolated; reuse engine APIs.
- Preserve upstream behaviour when no PIN is active.
- Use the closest existing pattern in `src/`/`include/`; match the repo's C style (`u8`/`u16`/`u32`, `bool8`, `TRUE`/`FALSE`, `static`, section macros).
- Update `UPSTREAM.md` when pinning the base, toolchain or local deltas.
- Verify with `make modern` (or CI) and report actual output; never claim a build passed without evidence.
- Keep gameplay/UI text in English for now, centralized for the future Spanish translation.

### Ask first

- Renaming or switching branches, changing the default branch, adding remotes.
- Any commit, tag, push, PR, release or history rewrite.
- Changing encounter eligibility rules, the API contract or save-related code.
- Adding dependencies, changing CI/CD, or publishing a ROM.
- Repo-wide refactors or touching generated data (`src/data/wild_encounters.h`, graphics/audio generated at build time).

### Never

- Modify SaveBlock layout, save format or existing save data.
- Hardcode ROM offsets, table addresses or species/national-dex assumptions.
- Duplicate species data/tables already available via `gSpeciesInfo`/`gSpeciesNames`.
- Apply the PIN in `CreateWildMon` for every caller (trainers, gifts, eggs, statics, Frontier).
- Add new species, a minimap, HUD, external companion, save editor or translations other than the planned future Spanish localization.
- Break or remove upstream Modern Emerald features; keep merges from upstream viable.
- Commit `.plans/`, ROMs, builds, tools binaries or secrets.
- Approve or publish a release unasked.

## Definition of done

- [ ] Clean build succeeds from a pinned, documented environment.
- [ ] START menu reaches `WILD PIN`.
- [ ] All 386 species selectable from the start, with correct sprite/name/number/types.
- [ ] Natural/custom level and Once/Persistent work.
- [ ] Forced shiny works and persists correctly.
- [ ] Special encounters intact; randomizer compatible; PIN wins.
- [ ] Save format unchanged.
- [ ] mGBA and Steam Deck tests pass.
- [ ] Valid `v*` tags on `main` produce a release with `.gba` and `.sha256`.

## References

- Plan: `.plans/initial/modern-emerald-wild-plan/PLAN.md` (local, untracked)
- Upstream: <https://github.com/resetes12/pokeemerald>
- `INSTALL.md`, `Makefile`, `README.md`
- `src/wild_encounter.c`, `src/start_menu.c`, `src/main_menu.c`, `src/overworld.c`
- `src/tx_randomizer_and_challenges.c`
- `include/pokemon.h`, `include/constants/species.h`, `include/constants/pokedex.h`
- `pret/pokeemerald`, mGBA

<!-- REPOWISE_DISTILL:START — Do not edit below this line. Auto-generated by Repowise. -->
For any question about this codebase, call a Repowise tool first (get_answer for how/where/why questions, search_codebase for an identifier, get_context for callers or a file).

### Output Distillation

- Prefer `repowise distill <cmd>` for noisy commands: test runs, builds, `git status`/`log`/`diff`, searches, file listings. It runs the command unchanged (exit code preserved) and prints a compact, errors-first rendering; every error line survives.
- Output may contain a marker like `[repowise#a1b2c3d4e5f6: 230 lines omitted (~6.1k tokens); restore: repowise expand a1b2c3d4e5f6]`. The omitted content is fully preserved: run `repowise expand <ref>` to retrieve it, or `repowise expand <ref> -q <regex>` for just the matching lines.
- Never re-run a command to see omitted output; expand the marker instead.
- For structure-level questions about a large indexed file ("what's in here", "which function handles X"), `get_context(["path"], include=["skeleton"])` returns the file with bodies elided (every signature plus the bodies of the most central symbols) at a fraction of the cost of a full Read.
<!-- REPOWISE_DISTILL:END -->
