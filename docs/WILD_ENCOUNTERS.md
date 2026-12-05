# Wild Encounter Selector (`WILD PIN`)

## What it does

`WILD PIN` lets the player force the next eligible wild encounter to a chosen
national dex species (001–386), with:

- natural or custom level (1–100);
- `ONCE` or `PERSISTENT` mode;
- natural or forced shiny.

The state lives in RAM only. It is never written to the save file.

## Opening

Open the START menu and choose `WILD PIN`. The entry is available in the normal
menu and in the DEBUG menu. It is not available in battle, during scripts or in
incompatible areas.

When a PIN is active, the START entry shows `WILD PIN+`.

## Configuration

| Field | Values |
|---|---|
| `SPECIES` | 001–386; no capture/unlock requirement |
| `LEVEL` | `NATURAL` or 1–100 |
| `MODE` | `ONCE` / `PERSISTENT` |
| `SHINY` | `NATURAL` / `FORCED` |
| `ACTIVATE PIN` | validates and applies the draft |
| `CLEAR PIN` | asks for confirmation and removes the PIN |

- `B` cancels unconfirmed changes.
- `ACTIVATE PIN` closes the overlay and returns to the world.
- The first activation of a session shows a warning that the PIN is not saved.

## Species selector

- National order 001–386, six visible rows.
- Front preview, national number, name and types.
- `UP/DOWN`: move by one.
- `LEFT/RIGHT`: previous/next page (six species), circular.
- `L/R`: previous/next page (alternative).
- `SELECT`: numeric jump (three digits).
- `A`: confirm species.
- `B`: return without changing.
- `START`: close the overlay.

The cursor movement and digits use key repeat while the direction is held.

## Encounter eligibility

| Encounter | PIN applies |
|---|---|
| Grass, cave, surf | Yes |
| Normal fishing, Rock Smash, Sweet Scent | Yes |
| Roamers, static legendaries, mass outbreaks | No |
| Trainers, scripts, gifts, eggs | No |
| Safari, Battle Frontier | No |

- The randomizer runs first; the PIN resolves afterwards, so the PIN wins.
- Repel is evaluated against the original encounter level, before the PIN.
- `NATURAL` keeps the original level, including Hard difficulty scaling.
- A custom level is applied exactly.
- `ONCE` is consumed only when a modified battle actually starts, not when the
  Pokémon is created. Fleeing or defeating the Pokémon consumes it.
- Rejected encounters do not consume the PIN.
- Fishing records the final species, including PIN/randomizer overrides.

## Shiny

- `NATURAL` keeps the existing shiny probability and modifiers.
- `FORCED` reuses `FLAG_FORCE_SHINY` around Pokémon creation and restores the
  previous flag state.
- Sweet Scent/fishing chains keep counting but do not reroll when the Pokémon is
  already shiny.

## Reset

The PIN is cleared:

- when returning to the main menu;
- on a new game;
- on loading a save from the main menu.

It survives map changes and non-eligible battles. Emulator save states may
preserve RAM; that is expected.

## Build

See `UPSTREAM.md`. The reproducible build is:

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -v "$PWD:/workspace" wild-build:repo
```

## Future localization

All new visible strings are centralized in `src/wild_override_text.c` /
`include/wild_override_text.h`. A future Spanish translation only needs to
replace that table; the UI logic does not contain visible literals.
