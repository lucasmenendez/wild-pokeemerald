# PokePicker — Wild Encounter Selector

## What it does

PokePicker is the player-facing UI for the `WildOverride` subsystem. It forces
the next eligible wild encounter to a chosen national dex species (001–386),
with:

- natural or custom level (1–100);
- `ONCE` or `PERSISTENT` mode;
- natural or forced shiny.

The pick lives in RAM only. It is never written to the save file and does not
change the save format.

## Opening

Open the START menu and choose `PokePicker`. The entry is available in the
normal menu and in the DEBUG menu, at the position the previous selector used.
It is not available in battle, during scripts or in incompatible areas.

When a pick is active, the START entry reads `PokePicker+`.

## States and controls

PokePicker is a dedicated 240×160 screen with native windows, fonts and
sprites. It opens directly in `ACTIVE` when a pick is already running, and in
`CONFIG` otherwise.

| State | When it is shown |
|---|---|
| `CONFIG` | No pick active: create a draft and activate it |
| `SPECIES` | National dex list opened from `CONFIG` |
| `JUMP` | Numeric jump opened from `SPECIES` |
| `ACTIVE` | A pick is running: read-only summary and deactivation |
| `WARNING` | First successful activation of the session |
| `CONFIRM_DEACTIVATE` | Destructive confirmation from `ACTIVE` |
| `SUCCESS` | Activation succeeded; also carries the `INVALID VALUE` error |

### CONFIG

| Field | Values |
|---|---|
| `SPECIES` | 001–386; no capture or unlock requirement |
| `LEVEL` | `NATURAL` or 1–100 |
| `MODE` | `ONCE` / `PERSISTENT` |
| `SHINY` | `NATURAL` / `FORCED` |
| `ACTIVATE PICK` | Validates the draft and starts the activation flow |

- `UP/DOWN`: move the focus through the five rows, circular.
- `LEFT/RIGHT`: change the focused value. Level is circular in both directions:
  right from `NATURAL` goes to 1 and wraps from 100 back to `NATURAL`; left from
  `NATURAL` goes to 100 and from 1 back to `NATURAL`. Mode and shiny alternate
  with discrete presses.
- `A` on `SPECIES` opens `SPECIES`; `A` on `ACTIVATE PICK` validates the draft.
- `B` or `START`: close PokePicker without applying the draft.

There is no clear row in `CONFIG`: deactivation is done from `ACTIVE`.
Everything edited here is a draft; only a successful activation changes the
running pick.

### SPECIES

- National order 001–386, six visible rows, with number, name, front preview
  and type labels.
- `UP/DOWN`: one species, with key repeat.
- `LEFT/RIGHT`: previous/next page of six, circular, with the baseline wrap
  latch (holding the direction does not loop rapidly at the wrap).
- `L/R`: page shortcuts, not advertised in the footer.
- `SELECT`: open `JUMP` with the focused number.
- `A`: confirm the species into the draft and return to `CONFIG`.
- `B`: return to `CONFIG` without changing the previous species.
- `START`: close PokePicker without activating.

### JUMP

- Three digits, always in `001`–`386`. `UP/DOWN` adjusts the whole value by the
  focused digit's place (×100, ×10, ×1); `LEFT/RIGHT` moves the digit cursor
  circularly. At `386` any up wraps to `001`, at `001` any down wraps to `386`,
  and an intermediate overshoot clamps to the boundary (e.g. `380` + 10 → `386`).
- The current species name updates immediately in the panel.
- `A` positions the list and returns to `SPECIES`; the species is not chosen
  until `A` is pressed again in `SPECIES`. There is no invalid number and no
  `INVALID NUMBER` message.
- `B` returns to `SPECIES` with the previous cursor; `START` closes.

### ACTIVE

- Shown only when `WildOverride_IsActive()` is true. It reads the real pick
  through `WildOverride_GetConfig()`; there are no arrows and no direct edit.
- The panel shows the species card, level, mode and shiny of the running pick.
- `A` opens `CONFIRM_DEACTIVATE`.
- `B` or `START`: return to the field without touching the pick.
- After a `ONCE` pick is consumed, the next opening shows `CONFIG` again.

### WARNING

- Shown the first time a pick is activated in the session. There is no title and
  no YES/NO selector: the body says the pick is not saved and `A` activates,
  `B` cancels.
- `A` confirms the activation; `B` returns to `CONFIG` without applying and
  leaves the warning pending; `START` closes.
- The warning is marked as shown only after `WildOverride_Activate()` returns
  `TRUE`. A failed activation keeps it pending.

### CONFIRM_DEACTIVATE

- The title `DEACTIVATE PICK?` and the body explain the destructive action.
  There is no YES/NO selector: `A` deactivates, `B` cancels.
- `A` copies the running config into the draft first, then calls
  `WildOverride_Clear()` exactly once and returns to `CONFIG` with those values
  preserved as the draft. The active pick is gone immediately.
- `B` returns to `ACTIVE` without mutating the pick; `START` closes without
  deactivating. `B` can never confirm the destructive action.

### SUCCESS and errors

- A successful `WildOverride_Activate()` shows `PICK ACTIVATED!`. Any button
  (`PRESS ANY KEY` in the footer) returns to the field; `ACTIVE` is not opened
  automatically.
- A failed validation or activation shows `INVALID VALUE`, plays `SE_FAILURE`,
  keeps the draft and returns to `CONFIG` on any button. It never shows
  `SUCCESS`.
- Both dialogs are compact 176x72 panels; the parent panel text is cleared and
  the page background shows around the modal.

## Draft versus active state

- Every edit in `CONFIG`/`SPECIES`/`JUMP` changes only the draft.
- `ACTIVE` is read-only and reflects the engine config, not the draft.
- Closing with `B` or `START` leaves any previously active pick untouched.
- Deactivation snapshots the running config into the draft before clearing it,
  so the values can be reactivated with one `A`.
- The pick lives in EWRAM; it is never part of a SaveBlock.

## Encounter eligibility

| Encounter | Picker applies |
|---|---|
| Grass, cave, surf | Yes |
| Normal fishing, Rock Smash, Sweet Scent | Yes |
| Roamers, static legendaries, mass outbreaks | No |
| Trainers, scripts, gifts, eggs | No |
| Safari, Battle Frontier | No |

- The randomizer runs first; PokePicker resolves afterwards, so the pick wins.
- Repel and encounter-level restrictions are evaluated against the original
  encounter level, before the pick.
- `NATURAL` keeps the original rolled level, including Hard difficulty scaling.
- A custom level replaces the rolled level exactly.
- `ONCE` is consumed only when the modified battle actually starts, not when
  the Pokémon is created. Fleeing or defeating the Pokémon still consumes it.
- Rejected or ineligible encounters do not consume the pick.
- `PERSISTENT` stays active across encounters until it is deactivated or reset.
- Fishing and Sweet Scent chains record the final effective species.

## Shiny

- `NATURAL` keeps the existing shiny probability and modifiers untouched.
- `FORCED` sets `FLAG_FORCE_SHINY` around Pokémon creation and restores the
  previous flag state, reusing the engine personality logic. It does not change
  the trainer ID, does not re-roll a PID afterwards and introduces no
  unbounded generation loop.
- **R26 limitation:** forced shiny skips the Cute Charm gender branch in
  `CreateWildMon()`. The forced personality re-roll preserves only the nature,
  so the gender stays the naturally rolled one and Cute Charm's gender
  guarantee is not applied to forced-shiny encounters. This is the only
  encounter-core change in the PokePicker delivery.
- Sweet Scent/fishing chains keep counting but do not reroll an already shiny
  Pokémon.

## Reset

The pick is cleared:

- when returning to the main menu;
- on a new game;
- on loading a save from the main menu.

It survives map changes and non-eligible battles. Emulator save states may
preserve RAM; that is expected and not a save-format change.

## Assets

Original UI art lives under `graphics/pokephone/`:

| File | Purpose |
|---|---|
| `tiles.png` | 128×128 indexed PNG, 16×16 grid of 8×8 4bpp tiles |
| `interface.pal` | Palette A, JASC-PAL with the 16 UI colours |
| `CREDITS.md` | Provenance, palette table and tile mapping |

`tiles.4bpp`, `interface.gbapal` and `tiles.4bpp.lz` are generated by the
build and are git-ignored. The code-side tile contract is
`enum PokePhoneUiTile` in `include/pokephone_ui.h`; the BG tilemaps are drawn
in code, so no `.bin` map is committed.

Shared resources are reused, not duplicated: Pokémon front sprites through the
engine (`graphics/pokemon/`), type labels from `graphics/types/` through
`gMoveTypes_Gfx`/`gMoveTypes_Pal`, and the A/B/SELECT/D-pad icons from
`graphics/ui_menu/` and `graphics/summary_screen/` as documented in
`graphics/pokephone/CREDITS.md`. PokePicker uses its own BG palette bank and
reserves OBJ banks 0 (Pokémon) and 10/11/12 (types), saving and restoring them
on entry and exit.

## Strings

Every visible string is centralized in `src/pokepicker_text.c` /
`include/pokepicker_text.h`. The UI is English for now; a future Spanish
translation only needs to replace that table. No display literal is inlined in
the menu logic, and the internal `WildOverride` subsystem keeps its own name.

## Build

See `UPSTREAM.md`. `.dockerignore` excludes `.git`, so pass the version
explicitly when using the local container:

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -e VERSION="$(git describe --tags --always --dirty)" \
  -v "$PWD:/workspace" wild-build:repo
```

`scripts/build.sh` falls back to `git rev-parse --short HEAD` and then to
`unknown` when `git describe` is unavailable.
