# PokePicker UI redesign: implementation plan

Spec: docs/specs/pokepicker-ui-design.md (approved; audit folded in commit `ec4c04af`)
Class: architectural
Audit: .delivery/pokepicker-ui/audit-spec.md · Ledger: .delivery/pokepicker-ui/progress.md
Repos and branches: /Users/k4/Workspace/others/wild-pokeemerald → `feat/pokepicker-ui`
  Base: `4a043c8ca4dcca694541c0562ed96dc3b78c9b04` (tip of `feat/wild-pin`, PR #1 open, CI-green)
  Current branch HEAD at plan time: `ec4c04af196de6918cc1899dafd981b17943b161` (spec commits only). Revalidate with `git rev-parse HEAD` at task 1 start.
Deliverable PR: new stacked PR `feat/pokepicker-ui` → `feat/wild-pin` (owner approval required before opening; do NOT target `main`).
Mockups: .plans/pokepicker-plan/mockups/01-config.png … 10-deactivate.png (verified present; untracked, never commit).

Baseline blob SHAs (from spec §1, revalidate with `git ls-tree 4a043c8c -- <path>` at task start — R7):

| File | Blob |
|---|---|
| src/wild_override_menu.c | af30d1ad094deb394e1c4fa224e64ea6f5d42cf1 |
| src/wild_override_text.c | 992c2279a3ebbadb7bb9990481dd9b8538a8a633 |
| include/wild_override.h | 0d06345fe8846a64de1d501957d19ef2729cd27b |
| src/start_menu.c | 370dfcec597f71f47e9521492eb6cd35b74d92da |
| src/graphics.c | c50a1deabb624e17d7a359b292b418c6c1ab0a62 |
| graphics_file_rules.mk | d3074d1e0d3e4b4fdf08eb53a8af1439d513a20f |
| src/pokemon_summary_screen.c | 902cbd3c86ff3282fba7c7cf287e1f2d688b4c25 |
| docs/WILD_ENCOUNTERS.md | 519c1eeed77529fa10e7cd0b69ec9fcc9ea778ce |
| docs/TESTING.md | 8e15172cb965a15d92ff2fb286c6effbc747d91e |
| UPSTREAM.md | 0980e0844e62ea923a42d439b19c40542d214548 |

Audit rulings assigned to tasks (from .delivery/pokepicker-ui/progress.md):
R1 → T6 · R2 → T2 · R3 → T2/T3 · R4 → T2 · R5 → T5 · R6 → T4/T6 · R7 → T1 · R8 → T2/T6 · R9 → T2 · R10 → T4/T5

## Global Constraints

- Commit convention: conventional commits `type(scope): lowercase summary`, no AI attribution, no `Co-Authored-By` trailers. Never push. Commit with explicit paths only (`git commit -m "..." -- <paths>`), never `git add -A`.
- Build (pinned toolchain, GCC 13.2.0 / devkitARM r62 — see UPSTREAM.md):
  `docker build -f Dockerfile.build -t wild-build:repo .`
  `docker run --rm -v "$PWD:/workspace" wild-build:repo`
  Output: `pokeemerald_modern.gba`. Never build with the host devkitARM (GCC 16.1.0 breaks the build).
- ROM validation after every build: `python3 scripts/validate-rom.py pokeemerald_modern.gba` → must pass (size, `BPEE`, 0x96, checksum).
- Symbol/size evidence: `make syms` then grep `pokeemerald_modern.sym` / `.map` for the new symbols.
- The `WildOverride` encounter core is frozen: `src/wild_override.c`, `src/wild_encounter.c`, `include/wild_override.h` (API + behavior) must have **zero functional diffs** in this branch. UI may call the API but may not change it. **Amendment R26:** the single approved exception is the `CreateWildMon` forced-shiny/Cute-Charm hunk in `src/wild_encounter.c`; the gate check is that this hunk is the only diff.
- No SaveBlock layout, save format, encounter tables, species data or RNG changes. UI code must not consume RNG.
- All new UI state lives in EWRAM (`EWRAM_DATA static`), allocated on open, freed on close, and open/close must be idempotent. No new persistence; no draft persistence across openings.
- English UI now. Every new visible string lives in `src/pokepicker_text.c` / `include/pokepicker_text.h` (`const u8 gText_PokePicker*[] = _("...")`). No inline literals in menu logic.
- Assets only from this repository (`graphics/pokemon/`, `graphics/types/`, engine primitives) plus original PokePicker composition under `graphics/pokepicker/`. No external downloads, no mockup RGB screenshots as assets.
- GBA canvas: 240×160 (30×20 tiles). BGR555 quantization for new palettes; never requantize shared type/mon resources.
- Never commit `.plans/`, ROMs, build outputs, tools binaries or secrets.
- Do not claim a test/build ran without pasting actual output into the task report.

## Review Focus

- `src/start_menu.c:669-676`: PokePicker callback MUST be in the `FadeScreen` exclusion list (R2). Two overlapping fades to black = flicker/corruption.
- `src/pokepicker.c` lifecycle symmetry: every alloc/window/sprite/task created in the init path has exactly one owner and is freed on exit and on alloc failure. Open/close ×10 must leave no leaked window IDs, sprite IDs, tasks, or EWRAM.
- Every `WildOverride_Activate()` call site checks the `bool8` return; FALSE → error path that preserves the draft (R6). Baseline bugs: `src/wild_override_menu.c:640` and `:938` discard it.
- `GetTypeBySpecies(species, 1)` for type1 and `(species, 2)` for type2 (R5). Baseline bug at `src/wild_override_menu.c:277-278` uses `(species, 0)`/`(species, 1)` — `(species, 0)` returns the **second** type.
- OBJ bank ownership: mon sprite bank 0, type icons banks 10/11/12 (R3, R9). Save/restore all used banks; banks 13-15 stay out (summary's).
- Draft/active separation: CONFIG/SPECIES edit the draft only; ACTIVE is read-only from `WildOverride_GetConfig()`; on deactivate the active config is copied into the draft **before** `WildOverride_Clear()`.
- Confirm `git diff 4a043c8c..HEAD -- src/wild_override.c src/wild_encounter.c include/wild_override.h` is empty at the gate.

## Task order and parallelism

| Task | Depends on | Files | May run in parallel with |
|---|---|---|---|
| 1 Baseline + rename | — | src/wild_override_{menu,text}.c, include/wild_override_{menu,text}.h, src/start_menu.c | none |
| 2 Dedicated-screen spike | 1 | src/pokepicker.c, src/start_menu.c | none (risk gate for 3-6) |
| 3 Original assets | 2 | graphics/pokepicker/*, graphics_file_rules.mk, src/graphics.c, src/pokepicker.c (INCBIN refs) | 4 only, with worktree isolation |
| 4 CONFIG | 2 (3 recommended) | src/pokepicker.c, src/pokepicker_text.c | 3 with worktree isolation |
| 5 SPECIES + JUMP | 4 | src/pokepicker.c, src/pokepicker_text.c | none |
| 6 ACTIVE + dialogs | 5 | src/pokepicker.c, src/pokepicker_text.c | none |
| 7 Regression + docs + PR | 6 | docs/*, UPSTREAM.md, (read-only checks of everything) | none |

## Tasks

### Task 1: Baseline, rename, call-site inventory

Model: fast · Repo: /Users/k4/Workspace/others/wild-pokeemerald · Branch: feat/pokepicker-ui
Goal: mechanical rename of the UI modules to the PokePicker brand with identical behavior; establishes the file names all later tasks work in.
Patch: not pre-generated; the implementer writes and commits the task changes.
Files: `git mv src/wild_override_menu.c src/pokepicker.c`; `git mv src/wild_override_text.c src/pokepicker_text.c`; `git mv include/wild_override_menu.h include/pokepicker.h`; `git mv include/wild_override_text.h include/pokepicker_text.h`; update `src/start_menu.c`, `src/pokepicker.c`, `src/pokepicker_text.c`.
Steps:
1. Inventory call sites first: `rg -n 'WildPin|WILD_PIN|WildOverride_ShowMenu|WildOverride_DestroyMenu|wild_override_(menu|text)'`. Record the list in the task report.
2. `git mv` the four files (keeps history). Update `#include "wild_override_menu.h"`/`"wild_override_text.h"` in `src/pokepicker.c`, `src/pokepicker_text.c`, `src/start_menu.c`.
3. Rename UI symbols only (core `WildOverride_*` in `include/wild_override.h` stays):
   - `WildOverride_ShowMenu` → `PokePicker_Show`, `WildOverride_DestroyMenu` → `PokePicker_Destroy` (in `include/pokepicker.h` + `src/pokepicker.c` + call site `src/start_menu.c:829`).
   - `Task_WildPinMenu` → `Task_PokePicker`; `struct WildPinMenu` → `PokePickerMenu`; `sWildPinMenu` → `sPokePickerMenu`; `sWildPinWarningShown` → `sPokePickerWarningShown`; `sWildPinWindowTemplate` → `sPokePickerWindowTemplate`.
   - `enum WildPinScreen` values `WILD_PIN_*` → `POKE_PICKER_*` exactly as the audit-corrected enum (R1): `POKE_PICKER_CONFIG, POKE_PICKER_SPECIES, POKE_PICKER_JUMP, POKE_PICKER_ACTIVE, POKE_PICKER_CONFIRM_DEACTIVATE, POKE_PICKER_WARNING, POKE_PICKER_MESSAGE`. Map old names: `WILD_PIN_CONFIRM_CLEAR`→`POKE_PICKER_CONFIRM_DEACTIVATE`, `WILD_PIN_CONFIRM_WARNING`→`POKE_PICKER_WARNING`. **Do not add `POKE_PICKER_CONFIRM_ACTIVATE`** (dead in baseline too). Behavior unchanged: still starts in CONFIG, still has 6 rows including CLEAR.
   - Row enum `WILD_PIN_ROW_*` → `POKE_PICKER_ROW_*` (keep 6 rows; Clear row removal is Task 6). Same for `WILD_PIN_ROW_Y`, `WILD_PIN_CONFIRM_*`, `WILD_PIN_MESSAGE_*`, `WILD_PIN_RETURN_*`, `WILD_PIN_PREVIEW_*` defines.
   - Rename the start-menu-internal `MENU_ACTION_WILD_PIN` → `MENU_ACTION_POKE_PICKER` in `src/start_menu.c` (enum, item table, `BuildNormalStartMenu`, `BuildDebugStartMenu` and the dynamic label check). This is not a core `WildOverride_*` API symbol; the freeze does not apply.
4. Text symbols `gText_WildPin*` → `gText_PokePicker*` in `src/pokepicker_text.c` / `include/pokepicker_text.h`; update visible strings (baseline at `src/wild_override_text.c:4-27`): `WILD PIN`→`PokePicker`, `WILD PIN+`→`PokePicker+`, `ACTIVATE PIN`→`ACTIVATE PICK`, `PIN ACTIVE`→`PICK ACTIVE`, `NO PIN`→`NO PICK`, title→`PokePicker`. Layout/text unchanged otherwise (`CLEAR PIN?` etc. stay until Task 6).
5. START menu label swap at `src/start_menu.c:503-504` uses the renamed `gText_MenuWildPinActive` → rename to `gText_MenuPokePickerActive`.
6. Build + validate. Measure START-menu label widths in mGBA (`FONT_NORMAL`, `AddStartMenuWindow`): "PokePicker" and "PokePicker+". If `PokePicker+` truncates, do not invent text — record the measurement and stop for a ruling (fallback: small graphic indicator per spec §3.2).

Run: `docker build -f Dockerfile.build -t wild-build:repo . && docker run --rm -v "$PWD:/workspace" wild-build:repo && python3 scripts/validate-rom.py pokeemerald_modern.gba`

Expected: clean build, validation passes, `rg` inventory shows zero remaining `WildPin|WILD_PIN|wild_override_(menu|text)` references.

Commit: `git commit -m "refactor(pokepicker): rename wild pin UI modules to pokepicker" -- src/pokepicker.c src/pokepicker_text.c include/pokepicker.h include/pokepicker_text.h src/start_menu.c`

Interfaces provided to later tasks: `src/pokepicker.c` (overlay, still), `include/pokepicker.h` with `PokePicker_Show`/`PokePicker_Destroy`, `gText_PokePicker*` table, `POKE_PICKER_*` enum.

Review focus / failure modes: accidental rename of core `WildOverride_*` symbols or of `include/wild_override.h` references; missed debug references (`rg` must be clean); behavior drift in step 3 (diff must be renames only); label truncation silently accepted.

### Task 2: Dedicated-screen spike (risk gate)

Model: strong · Repo: same · Depends on: Task 1. **No Task 3-6 graphics work before this passes.**
Goal: prove the native dedicated-screen lifecycle (240×160, BG/OBJ/palette ownership, clean return) before any real graphics. Implements rulings R2, R4, R8, R9 and the R3 loading path.
Patch: not pre-generated; the implementer writes and commits the task changes.
Files: `src/pokepicker.c` (lifecycle rewrite), `src/start_menu.c`, `include/pokepicker.h`.
Steps:
1. Rewrite `StartMenuWildPinCallback` → `StartMenuPokePickerCallback` following the native pattern of `StartMenuPokedexCallback` (`src/start_menu.c:691-705`): when `!gPaletteFade.active` → `PlayRainStoppingSoundEffect(); RemoveExtraStartMenuWindows(); CleanupOverworldWindowsAndTilemaps(); SetMainCallback2(CB2_OpenPokePicker); return TRUE;`. Delete the overlay path (`HideStartMenuWindow` + `LockPlayerFieldControls` + `FreezeObjectEvents` + `PokePicker_Show`) — do not mix overlay cleanup (`ClearStdWindowAndFrame`/`RemoveWindow`) with the dedicated screen (R4).
2. Add `StartMenuPokePickerCallback` to the `FadeScreen` exclusion list at `src/start_menu.c:669-673` (R2). Only PokePicker owns its fade.
3. Implement `void CB2_OpenPokePicker(void)` mirroring the real dedicated-screen lifecycle in `CB2_OpenPokedexPlusHGSS` (`src/pokedex_plus_hgss.c:2074-2129`), not the dead vanilla `CB2_OpenPokedex` path (`HGSS_DEX = TRUE` at `src/pokedex.c:1597`). Use a `gMain.state` state machine: `SetVBlankCallback(NULL)`; call a new file-local `static void ResetPokePickerVideoRegisters(u16 regBits)` in `src/pokepicker.c` that mirrors the body of `ResetOtherVideoRegisters` from `src/pokedex_plus_hgss.c:5185` (clear BG0–BG3 CNT/HOFS/VOFS, clear OBJ, reset WIN/BLD); do not call the pokedex `static` or edit pokedex files; `DmaFillLarge16(3,0,(u8*)VRAM,VRAM_SIZE,0x1000)`; `DmaClear32(3,OAM,OAM_SIZE)`; `DmaClear16(3,PLTT,PLTT_SIZE)`; then `ScanlineEffect_Stop(); ResetTasks(); ResetSpriteData(); ResetPaletteFade(); FreeAllSpritePalettes();` and set `gReservedSpritePaletteCount = 8;` so OBJ banks 0–7 stay reserved for the mon sprite/engine; then `ResetAllPicSprites();` alloc state + `CreateTask(Task_PokePicker, 0)`; then `EnableInterrupts(1); SetVBlankCallback(VBlankCB); SetMainCallback2(CB2_PokePicker);`. `static void CB2_PokePicker(void)` = `RunTasks(); AnimateSprites(); BuildOamBuffer(); UpdatePaletteFade();` (mirror the Pokedex screen's main callback in `src/pokedex_plus_hgss.c`).
4. Configure one dedicated tiled BG (blank color fill) covering 30×20 tiles; document charblock/screenblock/priority/palette assignments in a code comment. Load UI palette bank. Fade in: `BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK)`.
5. Validate the loaded-resource paths under the new lifecycle:
   - (a) Mon preview: use `CreateMonSpriteFromNationalDexNumber(natNum, x, y, 0)` for CONFIG, SPECIES and ACTIVE regardless of shiny mode. This shows the normal species sprite, matching the mockups and spec §3.8; no shiny preview is implemented. Free only with `FreeAndDestroyMonPicSprite(spriteId)`. Do not use the FORCED shiny preview path.
   - (b) Type icons: define a file-local `static const u8 sPokePickerTypeToOamPaletteNum[NUMBER_OF_MON_TYPES + CONTEST_CATEGORIES_COUNT]` table (duplicate the summary's pattern, `src/pokemon_summary_screen.c:1102-1128`; it is `static`, do not extract). Load tiles with a file-local `static const struct CompressedSpriteSheet sPokePickerTypeIconSheet = { .data = gMoveTypes_Gfx, .size = 2560, .tag = TAG_POKEPICKER_TYPE_ICONS };` and `LoadCompressedSpriteSheet(&sPokePickerTypeIconSheet)`. Load palettes with `LoadCompressedPalette(gMoveTypes_Pal, OBJ_PLTT_ID(10), 3 * PLTT_SIZE_4BPP);` so the three banks land at OBJ 10/11/12, not the summary's 13–15. Create type sprites with `CreateSprite` using a template whose `paletteTag` is `TAG_POKEPICKER_TYPE_ICONS`; set `sprite->oam.paletteNum = sPokePickerTypeToOamPaletteNum[typeId]`. Follow `src/pokemon_summary_screen.c:869,1086-1101,1724` as the pattern.
   - (c) Save/restore OBJ banks 0, 10, 11 and 12 around preview rebuilds (R9). After the full-reset lifecycle the field rebuilds its own palettes on return; verify empirically and record whether any snapshot remains necessary in a code comment.
6. Exit: on START/B → fade out (`BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK)`), when `!gPaletteFade.active` → `SetMainCallback2(CB2_ReturnToField)` (`src/overworld.c:1897`). Do **not** use `CB2_ReturnToFieldWithOpenMenu`: it reopens START, while PokePicker must close to the world like the current feature. Exit must be idempotent; alloc/creation failures exit cleanly to the field.
7. Modal decision (R8): dialog panels are opaque tiles; no hardware blending/dimming.

Risk gate criteria (report each with evidence): open/close ×10 in mGBA with no corruption, leak, or input lock; return restores map, position, follower, music, weather; no double fade on entry; ROM build green; `.map`/sym shows all new EWRAM symbols freed (inspect `pokeemerald_modern.sym`).

Commit: `git commit -m "feat(pokepicker): dedicated screen lifecycle spike" -- src/pokepicker.c src/start_menu.c include/pokepicker.h`

Interfaces provided: `CB2_OpenPokePicker`, `Task_PokePicker`, `PokePickerExitToField`, documented BG/OBJ/palette map — the skeleton Tasks 3-6 render into.

Review focus / failure modes: double fade (exclusion list missed); ununlocked/locked player controls on return; `ResetSpriteData` vs preview sprite tags; OBJ bank collisions with overworld return path; task priority conflicts; alloc failure leaving a half-open screen.

### Task 3: Original PokePicker assets

Model: standard · Depends on: Task 2 (parallel with Task 4 only via worktree isolation; merge 3 before 4).
Goal: compose the original tiles/palette/status/radar art under `graphics/pokepicker/`, wired into the build, with measured budget.
Patch: not pre-generated; the implementer writes and commits the task changes.
Files (new): `graphics/pokepicker/tiles.png`, `graphics/pokepicker/tiles.pal`, optional `radar.png`, `status_icons.png`, `CREDITS.md`; `graphics_file_rules.mk`; `src/graphics.c`; `include/pokepicker.h` (or a private gfx header).
Steps:
1. Compose indexed 8×8 tiles from the design tokens (spec §3.1, quantize RGB888 → BGR555): fills, frames, selection, cursor, buttons, scrollbar; ≤16 entries per bank incl. index 0. Target ≤128 unique tiles (≤4096 B uncompressed). The mockups are visual references, not assets — no RGB-screenshot tiles.
2. Conversion: generic rules already exist (`Makefile:271-275`: `%.4bpp: %.png`, `%.gbapal: %.png`, `%.lz: %` at line 276). Add explicit rules in `graphics_file_rules.mk` only where the generic ones don't suffice (precedent: type concatenation at `graphics_file_rules.mk:407-412`). Tilemaps: **no PNG→.bin rule exists** in this repo (HGSS `.bin` tilemaps are committed binaries, e.g. `graphics/pokedex/hgss/HGSS_tilemap_*.bin`, only LZ-compressed at build). Decide and record: (a) commit offline-generated `.bin` tilemaps, or (b) draw BG tilemaps in code (`FillBgTilemapBufferRect` family). Prefer (b) when windows cover the layout.
3. INCBIN the built resources into `src/graphics.c` or file-local `const u32 gPokePicker*[]` definitions (follow repo style, precedent `src/graphics.c:1123-1124`).
4. Load the mon preview and type icons through the Task 2 path; shared `graphics/types/` and `graphics/pokemon/` resources are reused, never duplicated.
5. Measure and report: ROM size delta, BG charblock/screenblock and palette-bank usage, OAM slots, EWRAM/IWRAM delta (`.map`, `pokeemerald_modern.sym`, mGBA memory viewer).
6. `graphics/pokepicker/CREDITS.md`: every file's internal origin (paths + blob SHAs from `git ls-tree`); state that no external material was added.

Run: full docker build + validate-rom (commands above).

Expected: build green with assets INCBIN'd; measurement table in task report; tileset within target.

Commit: `git commit -m "feat(pokepicker): original UI tileset and palette" -- graphics/pokepicker graphics_file_rules.mk src/graphics.c include/pokepicker.h`

Review focus / failure modes: palette bank collisions with type banks 10/11/12 and mon bank 0; committed PNG with >16 colors or non-indexed; duplicated shared assets; unused `.bin` bloat in ROM; missing CREDITS.md.

### Task 4: CONFIG screen

Model: strong · Depends on: Task 2 (Task 3 recommended; if run parallel, merge Task 3 first).
Goal: five-row CONFIG on the dedicated screen per spec §3.3, with the Activate flow validated (R6, R10).
Patch: not pre-generated; the implementer writes and commits the task changes.
Files: `src/pokepicker.c`, `src/pokepicker_text.c`, `include/pokepicker_text.h`.
Steps:
1. Layout per spec §3.3 region table (header 0,0 240×24; ficha 8,28 80×108; Species 96,28 136×24; Level/Mode/Shiny 96,56/72/88 136×14; Activate 96,108 136×28; footer 0,140 240×20). Header `PokePicker` + `NO PICK`; footer `A SELECT`, `< > CHANGE`, `B BACK`. Initial focus SPECIES; up/down cycles the five rows circularly.
2. Remove the Clear row from CONFIG (deactivate moves to ACTIVE in Task 6). `POKE_PICKER_ROW_COUNT` becomes 5; delete the CLEAR label and its handler (`WILD_PIN_ROW_CLEAR` branch at baseline `src/wild_override_menu.c:717-719`).
3. Selectors keep baseline semantics exactly: level right from NATURAL → 1, +1 to 100 stop; left from NATURAL → 100, −1 to 1, 1 → NATURAL; `JOY_REPEAT` kept; ONCE/PERSISTENT and NATURAL/FORCED toggle per press. A on a selector never confirms anything.
4. Species card renders the draft; card species/level/mode/shiny values come from the draft struct only. Preview updates via the Task 2 path; keep the sprite across level/mode/shiny focus changes (destroy+recreate only on species change).
5. Activate flow: on A on `POKE_PICKER_ROW_ACTIVATE`, run `WildOverride_Validate(&draft)`; on FALSE → `PlaySE(SE_FAILURE)` (R10) and show `INVALID VALUE` on the message screen keeping the draft (the existing message rendering may be reused here; Task 6 polishes it). On TRUE: call `WildOverride_Activate(&config)` and **check the return** (R6, first call site); FALSE → same error path; TRUE → message screen SUCCESS per Task 4's minimal version (final WARNING/SUCCESS polish is Task 6). Baseline default draft when no active pick: Bulbasaur, NATURAL, ONCE, NATURAL (precedent baseline `src/wild_override_menu.c:1071-1084`).
6. B/START close without applying.

Run: build + validate + mGBA checks PP02, PP03, PP04, PP05, PP14.

Expected: layout matches mockup 01/02 at 240×160; no mutation before activation; error path preserves draft.

Commit: `git commit -m "feat(pokepicker): config screen" -- src/pokepicker.c src/pokepicker_text.c include/pokepicker_text.h`

Interfaces provided: `DrawConfigScreen`/`HandleConfigInput`, draft struct, shared header/footer/card primitives reused by Tasks 5-6.

Review focus / failure modes: level semantics drift; focus cursor vs value confusion; Activate called before validation; draft mutated on cancel; text outside the centralized table.

### Task 5: SPECIES + JUMP

Model: standard · Depends on: Task 4.
Goal: national 001-386 selector with six visible rows, ficha, proportional scroll, circular paging with latch, preview, type labels, and numeric jump with inline error (R5, R10).
Patch: not pre-generated; the implementer writes and commits the task changes.
Files: `src/pokepicker.c`, `src/pokepicker_text.c`, `include/pokepicker_text.h`.
Steps:
1. Layout per spec §3.4: range header 8,28 128×12; list 8,42 128×94 (6 rows); scroll 139,44 3×90; ficha 152,28 80×108; footer. Keep `BuildSpeciesList`, `GetIndexFromSpecies`, `MoveSpeciesCursor`, `PageSpeciesList`, `GetVisibleSpeciesNatNum`, `GetNatNumFromIndex`, `pageWrapLatch` logic verbatim (baseline `src/wild_override_menu.c:756-806`); port coordinates only. Last window anchored to `maxScroll = max(0, total - 6)`; guard list ≤6 against divide-by-zero in the scroll thumb.
2. Fix type indices (R5): `GetTypeBySpecies(species, 1)` → type1, `GetTypeBySpecies(species, 2)` → type2 (replaces the baseline bug at old `src/wild_override_menu.c:277-278`). Hide the second label when equal or missing. Validate with Bulbasaur (Grass/Poison), a monotype (Pikachu: hide second), and `tx_Random_Type` active.
3. Preview updates on focused-species change only (not on row-focus-only changes); destroy previous sprite exactly once before create; sprite alloc failure → show name+types, keep navigation.
4. SELECT opens JUMP prefilled from the focused species' national number (per spec §3.5): panel 24,32 192×100; three 28×32 digit cells at x72/106/140; the `NATIONAL DEX: 001-386` line is removed (2026-12-06) and the content moves up 8 px; up/down adjust the whole value by the focused digit's place (×100/×10/×1), left/right cycle position 0-2 with repeat; name updates immediately; the value is always 001-386 (386 + up -> 001, 001 + down -> 386, an intermediate overshoot clamps to the boundary, e.g. 380 + 10 -> 386). No invalid state, no `INVALID NUMBER` message and no `SE_FAILURE` on confirm; `IsJumpNatNumValid` is removed. A positions the list using the baseline `ConfirmJump` semantics verbatim (`src/wild_override_menu.c:500-520`): `speciesRow = targetIndex % 6`; `speciesScroll = targetIndex - speciesRow`; clamp `speciesScroll` to `[0, max(0, speciesCount - 6)]`; if `speciesScroll + speciesRow > speciesCount - 1`, set `speciesRow = speciesCount - 1 - speciesScroll`. Do not center the target; preserve the modulo-row behavior. Then return to SPECIES; B restores prior cursor; A in JUMP never confirms the species or activates anything; START closes PokePicker.
5. A on SPECIES confirms draft species and returns to CONFIG; B returns without changing the previous species.

Run: build + validate + mGBA checks PP06-PP11, PP21.

Expected: 001 and 386 endpoints correct; wrap in both directions with hold-latch (no rapid loop); jump 001/150/386 positions the list; jump 000/387/999 shows inline error; cancel preserves prior selection.

Commit: `git commit -m "feat(pokepicker): species selector and numeric jump" -- src/pokepicker.c src/pokepicker_text.c include/pokepicker_text.h`

Interfaces provided: shared list/scroll/ficha primitives for ACTIVE (Task 6 reuses the card).

Review focus / failure modes: type index regression (swapped icons); latch broken on hold-wrap; preview leaks on fast navigation; scroll divide-by-zero; draft mutated by cursor movement.

### Task 6: ACTIVE, dialogs, SUCCESS/error

Model: standard · Depends on: Task 5. Implements R1, R6 (remaining site), R8 (final).
Goal: read-only ACTIVE state, deactivate confirmation, first-activation WARNING, checked Activate at every call site, opaque modals, SUCCESS/return.
Patch: not pre-generated; the implementer writes and commits the task changes.
Files: `src/pokepicker.c`, `src/pokepicker_text.c`, `include/pokepicker_text.h`.
Steps:
1. On open: `WildOverride_IsActive()` TRUE → ACTIVE (spec §3.8; mockups 08/09), FALSE → CONFIG. ACTIVE reads `WildOverride_GetConfig()` only — no draft display, no edit arrows. Header `NEXT ENCOUNTER` (ONCE) / `ELIGIBLE ENCOUNTERS` (PERSISTENT); status `WAITING FOR BATTLE` / `UNTIL DEACTIVATED`; single focus `DEACTIVATE PICK`; B/START return to the field without touching the pick.
2. A on `DEACTIVATE PICK` → `POKE_PICKER_CONFIRM_DEACTIVATE` dialog (spec §3.9, mockup 10): same component as WARNING; NO focused by default; YES copies the active config into `draft` **before** `WildOverride_Clear()`, calls Clear exactly once, and returns to CONFIG showing the draft; NO/B return to ACTIVE unmutated; START closes without deactivating. The red action is never triggered by B or by opening the dialog.
3. First activation (R1): after `WildOverride_Validate` TRUE and if `sPokePickerWarningShown == FALSE`, show `POKE_PICKER_WARNING` (spec §3.6, mockup 06): title `TEMPORARY PICK` is a separate string in the dialog header; body uses the baseline single-string-with-`\n` pattern: `_("PICK IS NOT SAVED.\nLOST ON LOAD OR RESET.\nACTIVATE ANYWAY?")`. YES left, NO right focused by default; NO/B → CONFIG without applying and warning still pending; YES → Activate. Keep `sPokePickerWarningShown` session scope (baseline `src/wild_override_menu.c:139`) unchanged; mark accepted only when activation succeeds.
4. **Every** `WildOverride_Activate()` call site checks the return (R6): FALSE → `POKE_PICKER_MESSAGE` with `INVALID VALUE`, draft preserved, no SUCCESS, no fake state; TRUE → SUCCESS message (`PICK ACTIVATED!`, name) with `messageReturn` = close. No dedicated SUCCESS enum state (R1).
5. Modals opaque (R8): no hardware blending; render dialog panel tiles over the parent content, restore parent region on dismiss.
6. Remove now-dead baseline paths: no CLEAR row, no `WILD_PIN_CONFIRM_CLEAR` remnant; `rg 'CONFIRM_CLEAR|WILD_PIN'` must be clean.

Run: build + validate + mGBA checks PP12-PP20.

Expected: entry state by IsActive; deactivate copies to draft then clears; warning once per session, only marked on success; failed Activate never shows SUCCESS.

Commit: `git commit -m "feat(pokepicker): active state and dialogs" -- src/pokepicker.c src/pokepicker_text.c include/pokepicker_text.h`

Review focus / failure modes: Clear called twice or draft snapshot after Clear; WARNING marked accepted on NO/failure; SUCCESS on failed activation; ACTIVE showing draft instead of real config; modal leaving parent region unrestored.

#### Amendments 2026-12-06 (post-review, owner approved fixes + Task 6)

R20-R25 apply. Implement on the accepted 8 px grid and reuse the CONFIG window set and BG0 layout; no new windows for ACTIVE.

- Entry: `WildOverride_IsActive()` TRUE -> `POKE_PICKER_ACTIVE`, else CONFIG. ACTIVE is read-only: no arrows, no draft edits, single focus on the deactivate button. B/START exit to the field.
- ACTIVE reuses `PokePicker_DrawLayoutConfig` regions and the CONFIG windows. Card (tiles 1,4,10,13): preview at 48/72, number at the top, name at y=104, exactly like CONFIG. Right panel interior (tiles 13..27, rows 5..15):
  - y5-6: `NEXT ENCOUNTER` (ONCE) / `ELIGIBLE ENCOUNTERS` (PERSISTENT), FONT_NARROW, centered.
  - y7-8, y9-10, y11-12: LEVEL / MODE / SHINY, label x=16 and value right-aligned at x=128 (same geometry as CONFIG rows).
  - y13-15: `DEACTIVATE PICK` button with danger tiles, light text, cursor tile when focused (it is the only focus). No status line (removed 2026-12-06: it overlapped the button).
- Dialog component: `sPokePickerMessageWindow` and its BG0 panel use tilemap (4,6) 22x9 (x32 y48, 176x72) so WARNING, SUCCESS and CONFIRM_DEACTIVATE share one compact opaque modal. BG2 baseBlock stays 0 (198 tiles, charblock 1 has 512) and the BG0 panel draw becomes `PokePicker_DrawPanel(4, 6, 22, 9)`. The parent panel area is filled with `POKE_PICKER_TILE_GRID` (1,4,28,13) before the panel so the modal does not float over empty frames. Window-local text: title at y8 (CONFIRM_DEACTIVATE and SUCCESS only), WARNING body y20/36, DEACTIVATE body y28/44, SUCCESS name y36. No YES/NO selector: A confirms, B cancels, START exits; the footer shows `A CONFIRM` / `B CANCEL`. The modal hides every preview OBJ (Pokémon sprite and both type badges).
- WARNING: after `WildOverride_Validate` TRUE and `sPokePickerWarningShown == FALSE`, show WARNING over CONFIG with `gText_PokePickerWarning` (no title, body `PICK IS NOT SAVED.\nLOST ON LOAD OR RESET.`). B returns to CONFIG with the warning still pending; A calls Activate; mark shown only on success. `sPokePickerWarningShown` is a file-scope EWRAM static with session scope (never reset on open/close).
- CONFIRM_DEACTIVATE: A copies the active config into `draft` first, calls `WildOverride_Clear()` exactly once, then returns to CONFIG showing the draft. B returns to ACTIVE unmutated. START exits without deactivating.
- SUCCESS: only after a successful Activate; `PICK ACTIVATED!` + name; any button (`PRESS ANY KEY`) exits to the field; do not auto-open ACTIVE.
- Every `WildOverride_Activate()` call site checks the bool8 return (R6): FALSE -> MESSAGE with `INVALID VALUE`, draft preserved, no SUCCESS.
- R20: every non-MESSAGE draw path calls `HideBg(POKE_PICKER_MESSAGE_BG)`.
- R21: check `PokePicker_ApplyScreenWindows` on every transition; FALSE -> `PlaySE(SE_FAILURE)`, stay on the current screen and redraw.
- R22: fix the header and ficha tile-count comments. R23: center a single type badge at the preview x.
- R24: keep `messageText`/`POKE_PICKER_MESSAGE_CONFIG`; delete only strings still unused after this task.
- `rg 'CONFIRM_CLEAR|WILD_PIN'` must be clean.
- Owner must re-validate the WARNING/SUCCESS/DEACTIVATE visuals and the ACTIVE screen in mGBA; the dialog is the compact 176x72 version and `PRESS ANY KEY` closes the message.


### Task 7: Regression, captures, docs, stacked PR

Model: standard · Depends on: Task 6.
Goal: full verification, real evidence, documentation, and the stacked PR (owner OK before push/PR).
Patch: not pre-generated; docs-only task.
Files: `docs/WILD_ENCOUNTERS.md`, `docs/TESTING.md`, `UPSTREAM.md`, `docs/plans/` (this plan, if rulings changed), `graphics/pokepicker/CREDITS.md` (final check).
Steps:
1. Full clean build: `docker build -f Dockerfile.build -t wild-build:repo . && docker run --rm -v "$PWD:/workspace" wild-build:repo && python3 scripts/validate-rom.py pokeemerald_modern.gba`. Paste output.
2. Frozen-core check: `git diff 4a043c8c..HEAD -- src/wild_override.c src/wild_encounter.c include/wild_override.h` must be empty. Paste output.
3. Owner runs the manual matrix in mGBA 0.10.5: PP01-PP27 per spec §7 (report N/A/NOT RUN explicitly) plus the applicable Wxx regression cases from `docs/TESTING.md` (repel-vs-original-level, randomizer, fishing chains, eligibility, ONCE consumption, save integrity). Owner provides **real captures of the ten reference screens** (mockups 01-10) at 240×160 → store under `.delivery/pokepicker-ui/captures/` (untracked); reference them by filename + SHA-256 in `docs/TESTING.md`.
4. Update docs: `WILD_ENCOUNTERS.md` (PokePicker naming, states, controls, `graphics/pokepicker/` assets), `TESTING.md` (PP matrix results + capture refs), `UPSTREAM.md` (local deltas: pokepicker.* modules, graphics, workflows untouched), credits.
5. CI: verify the branch pipeline passes after the controller-approved push.
6. PR: stacked `feat/pokepicker-ui` → `feat/wild-pin`, title `feat(pokepicker): redesign wild pin UI as PokePicker`. **Owner OK required before opening** (see Merge and release).

Commit: `git commit -m "docs(pokepicker): document PokePicker UI and test results" -- docs/TESTING.md docs/WILD_ENCOUNTERS.md UPSTREAM.md`

Review focus / failure modes: claiming results not run (compare capture SHAs and matrix cells against actual output); committing captures or ROMs to git; doc drift vs implemented controls; PR targeting `main`.

## Conflict table

| Shared surface | Tasks | Resolution |
|---|---|---|
| `src/pokepicker.c` | 1,2,4,5,6 | Strictly sequential; each patch applies on the previous commit. No parallel dispatch without worktree isolation. |
| `src/start_menu.c` | 1 (rename), 2 (callback + exclusion list) | Sequential; untouched after Task 2. |
| `src/pokepicker_text.c` / `include/pokepicker_text.h` | 1,4,5,6 | Sequential string additions; owner of the table is the task in progress. |
| `graphics_file_rules.mk`, `src/graphics.c`, `graphics/pokepicker/` | 3 only | No conflict; if Task 3 runs parallel to 4, isolate in a worktree and merge 3 → 4 in order. |
| `include/wild_override.h`, `src/wild_override.c`, `src/wild_encounter.c` | none | Frozen; verified empty diff at Task 7. |
| `docs/*`, `UPSTREAM.md` | 7 only | Single writer. |
| `.delivery/pokepicker-ui/patches/task-N.patch` | each own | Exported per task; no overlap. |

## Not in scope

- Any change to `WildOverride_*` API/behavior, encounter rules/tables, `src/wild_encounter.c`, species data, RNG, fishing chains, Repel logic.
- SaveBlock layout, save format, save data, or draft persistence across openings.
- Shiny preview variant (FORCED shows the normal sprite); Spanish translation (strings centralized only); other emulators than mGBA.
- External asset packs or downloaded graphics; new species, filters, alphabetical search, battle animations, auto-capture.
- START-menu general redesign, minimap/HUD, debug-system features, release pipeline/tag changes, BPES save compatibility.

## Merge and release

1. Full suites (controller runs, not claimed): clean docker build + `python3 scripts/validate-rom.py pokeemerald_modern.gba` → pass; PP matrix results recorded in `docs/TESTING.md` with capture SHAs; frozen-core diff empty.
2. Gate audit of the whole branch diff (`4a043c8c..feat/pokepicker-ui`) before merge; fixes re-reviewed.
3. Merge order: PR `feat/pokepicker-ui` → `feat/wild-pin` (stacked; never to `main` in this work). Merge only after gate audit + owner OK.
4. **Owner OK required before, individually:** pushing the branch; opening the PR; merging the PR; any tag/release (none planned in this redesign; releases follow the existing `v*` flow only with separate approval).
5. Post-merge: confirm PR #1's branch still builds with the merged UI; CI green on `feat/wild-pin`.
