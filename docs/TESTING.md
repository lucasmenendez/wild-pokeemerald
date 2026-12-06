# Testing — PokePicker

## Environment

- Emulator for manual validation: mGBA 0.10.5 (standalone, macOS), owned by the
  repository owner. Owner validation of the PokePicker states is pending.
- Toolchain: devkitARM release 62 / GCC 13.2.0, pinned in `Dockerfile.build`
  (`devkitpro/devkitarm:20230928`).
- Branch under test: `feat/pokepicker-ui` at commit `784c136`.
- ROM built from that commit: SHA-256
  `c95fc56bfe988b1899f2c204c14947ea43775887ff6dd24b088795b1d3e41a7f`,
  33,554,432 bytes (32 MiB), game code `BPEE`, fixed header byte `0x96`,
  header checksum `0x72`.
- The save file is local and untracked (`pokeemerald_modern.sav`).

The PokePicker UI replaces the previous overlay. Results recorded for the older
selector do not apply to these states; they are kept below only as historical
base evidence.

## Status legend

- **PASS**: observed manually in mGBA on the build described above.
- **N/A**: not available in the test save or not applicable, with a reason.
- **NOT RUN**: not executed. No result is implied.

## PokePicker matrix (PP01–PP27)

Every row is **NOT RUN**. This matrix has not been executed on the
`feat/pokepicker-ui` build; see **Pending owner validation**.

| ID | Case | Status | Notes |
|---|---|---|---|
| PP01 | START menu, normal and debug, inactive/active | NOT RUN | Name, `PokePicker+` indicator and width |
| PP02 | Entry without a pick | NOT RUN | CONFIG defaults, no deactivate action |
| PP03 | Edit any field then B/START | NOT RUN | No override applied |
| PP04 | Level `NATURAL`→1→100→`NATURAL` (right) and back (left), held direction | NOT RUN | Circular both ways, no stop at 100 |
| PP05 | `ONCE`/`PERSISTENT`, `NATURAL`/`FORCED` | NOT RUN | Values and focus, core unchanged |
| PP06 | Species 001, 386 and long names | NOT RUN | Number, name, sprite, types, no overlap |
| PP07 | Up/down at first and last species | NOT RUN | One species per press, limits |
| PP08 | ←/→, L/R, wrap both ways, hold | NOT RUN | Six rows, range, scroll, wrap latch |
| PP09 | JUMP 001, 150, 386 | NOT RUN | Cursor positioned; A later chooses the draft |
| PP10 | JUMP extremes: 386+↑→001, 001+↓→386, 380+10→386 | NOT RUN | Always 001-386, no error message, name visible |
| PP11 | B from SPECIES/JUMP, START from both | NOT RUN | Cancel preserves previous selection; START exits |
| PP12 | First activation, B/START | NOT RUN | No activation, warning still pending |
| PP13 | First activation with A, later activations | NOT RUN | Real SUCCESS; warning once per session |
| PP14 | Validate/Activate failure | NOT RUN | Recoverable error, draft kept, no fake SUCCESS |
| PP15 | Reopen after activation | NOT RUN | Read-only ACTIVE with the exact config |
| PP16 | ACTIVE B/START | NOT RUN | Exit without deactivating |
| PP17 | Deactivate B/START | NOT RUN | Pick intact; no selector, B returns to ACTIVE |
| PP18 | Deactivate YES | NOT RUN | Clear once, CONFIG keeps the draft, no active pick |
| PP19 | ONCE consumed by battle | NOT RUN | START inactive, CONFIG on reopen, rejected encounter does not consume |
| PP20 | PERSISTENT across encounters | NOT RUN | ACTIVE until deactivate/reset |
| PP21 | Dual type, mono type, random types, Deoxys/forms | NOT RUN | Correct preview, no duplicate icon or invalid slot |
| PP22 | Open/close 100 times, fast navigation | NOT RUN | No leaked windows, sprites, tasks, tags, palettes or input lock |
| PP23 | Allocation/sprite/task/transition failure | NOT RUN | Recoverable exit, field and controls restored |
| PP24 | Follower, weather, music, map change | NOT RUN | No graphics corruption or transition side effects |
| PP25 | Load/reset/new game | NOT RUN | Original RAM semantics, no new persistence, save intact |
| PP26 | Fonts, palettes, VBlank, transitions | NOT RUN | No clipping, flicker or corrupt tiles; compact 176x72 modal; `PRESS ANY KEY` |
| PP27 | Existing Wxx regression matrix | NOT RUN | Re-run eligibility, Repel, randomizer, fishing, shiny, level, ONCE/PERSISTENT |

## Pending owner validation

No PokePicker row has been run on this build. Before merge the owner must run,
at minimum:

- **PP12–PP22** — activation and warning, failure path, ACTIVE, deactivation,
  ONCE/PERSISTENT consumption, previews and resource lifecycle.
- **PP26** — fonts, palettes, VBlank and transitions.
- **Wxx regressions** — Repel against the original level (W17/W34),
  randomizer precedence (W18/W31), fishing chains (W33/W36), eligibility for
  trainers/statics/Safari/outbreaks (W19/W20/W21/W24/W35), ONCE consumption
  (W04/W05/W19) and save integrity (W27/W40).

The remaining rows (PP01–PP11, PP23–PP25, PP27) are also NOT RUN and must be
recorded with real results before the matrix is complete. No captures are
referenced here because none have been produced for this build.

## Build verification (executed)

Run in the pinned container from commit `784c136`:

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -e VERSION="$(git describe --tags --always --dirty)" \
  -v "$PWD:/workspace" wild-build:repo
python3 scripts/validate-rom.py dist/modern-emerald-wild-*.gba
```

Observed:

- `make tools` + `make modern` succeed with GCC 13.2.0;
- ROM SHA-256 `c95fc56bfe988b1899f2c204c14947ea43775887ff6dd24b088795b1d3e41a7f`;
- `Valid GBA header: 33554432 bytes, game code BPEE, header checksum 0x72`;
- `dist/` contains the `.gba` and `.sha256`.

This verifies the ROM structure only. It does not prove that any UI state boots
or behaves correctly.

## Historical base evidence (not PokePicker)

These results were recorded on the previous selector build
(sha256 `0ec27dbf22d8c59ef219d194fe35f0768ae41362bcf2db446ad4730457daf45e`),
before the PokePicker redesign. They are kept as history for the shared
`WildOverride` core. They are **not** results for the PokePicker states and must
be re-run as PP27; in particular the old clear row no longer exists in the UI.

| ID | Case | Status | Notes |
|---|---|---|---|
| W01 | Bulbasaur / first species | NOT RUN | Species list and selection worked; first species not recorded separately |
| W02 | Deoxys | NOT RUN | 386 was present in the selector and jump range |
| W03 | Undiscovered species | PASS | Any national species could be selected |
| W04 | Once | PASS | One modified encounter, then normal encounters |
| W05 | Persistent | PASS | Consecutive modified encounters |
| W06 | Clear (removed row) | PASS | Returned to normal encounters; UI path replaced by deactivate |
| W07 | Natural level | PASS | Original level range preserved |
| W08 | Level 1 | PASS | Custom level 1 |
| W09 | Level 100 | PASS | Custom level 100 |
| W10 | Forced shiny | PASS | Shiny Mew encountered; nature/gender edge cases not exhaustively checked |
| W11 | Cancel | PASS | Previous active pick preserved |
| W12 | Map change | PASS | Pick survived |
| W13 | Restart/load | PASS | Pick removed |
| W14 | Capture | NOT RUN | Not recorded |
| W15 | Flee | NOT RUN | Not recorded |
| W16 | Defeat | NOT RUN | Not recorded |
| W17 | Repel | PASS | Original level restriction, pick level applied |
| W18 | Randomizer | N/A | Randomizer not enabled in the test save |
| W19 | Trainer | PASS | No modification, pick preserved |
| W20 | Static legendary | N/A | Not available in the test save |
| W21 | Rejected encounter | NOT RUN | Not recorded |
| W22 | Invalid ID/egg/level 101 | NOT RUN | Validation code present; not exercised manually |
| W23 | All eligible terrains | NOT RUN | Grass and normal flows exercised |
| W24 | Safari/outbreak/roamer/scripts | N/A | Safari and outbreak not available |
| W25 | No pick regression | PASS | Normal encounters |
| W26 | Repeated navigation | PASS | List, page wrap and SELECT jump exercised |
| W27 | Save format | PASS | Save/load used; no format change |
| W28 | Valid tag on main | NOT RUN | CI workflow added, not run from a tag |
| W29 | Tag outside main | NOT RUN | CI workflow added |
| W30 | Failed build | NOT RUN | CI workflow added |
| W31 | Pick + randomizer | N/A | Randomizer not enabled |
| W32 | Forced shiny + Sweet Scent chain | NOT RUN | Not executed before delivery |
| W33 | Forced shiny + fishing chain | NOT RUN | Not executed before delivery |
| W34 | Repel + pick level 1 | PASS | Covered by W17 |
| W35 | Safari/Pyramid/Pike/outbreak | N/A | Not available |
| W36 | Fishing records final species | NOT RUN | Not recorded |
| W37 | START menu with all flags | PASS | Normal menu with nine entries exercised |
| W38 | Invalid numeric jump | NOT RUN | Code path present |
| W39 | Clear + cancel confirmation | NOT RUN | Clear confirmed; cancel path not recorded |
| W40 | Save/load with pick active | PASS | Pick removed after load/reset |
| W41 | Hard difficulty natural/custom | NOT RUN | Not exercised |
| W42 | Altering Cave | NOT RUN | Not exercised |
| W43 | DEBUG menu | NOT RUN | Entry wired; not exercised |
| W44 | EWRAM budget | PASS | 964 B free (target ≥512 B) |
| W45 | Reproducible build | PASS | Repeated builds during development produced stable hashes; final clean build via `scripts/build.sh` recorded in the PR |

## Manual notes

- No test on this branch required deleting or replacing the save file; PP25
  and W27/W40 remain unexecuted and must be checked by the owner.
- Not executed on this branch: every PokePicker state, the forced-shiny and
  chain cases, capture/flee/defeat, and the CI tag cases. These are gaps, not
  passes.
