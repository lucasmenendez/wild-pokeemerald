# Testing — Wild PIN

## Environment

- Emulator: mGBA 0.10.5 (standalone, macOS)
- ROM built with `wild-build:repro` (devkitARM r62 / GCC 13.2.0)
- Current ROM SHA-256: `0ec27dbf22d8c59ef219d194fe35f0768ae41362bcf2db446ad4730457daf45e`
- Save file is local and untracked (`pokeemerald_modern.sav`).

## Status legend

- **PASS**: verified manually in mGBA during development.
- **N/A**: not available in the test save; not a failure.
- **NOT RUN**: not executed before delivery.

## Manual smoke results

| ID | Case | Status | Notes |
|---|---|---|---|
| W01 | Bulbasaur / first species | NOT RUN | Species list opens and selection works; first species not recorded separately |
| W02 | Deoxys | NOT RUN | 386 is present in the selector and jump range |
| W03 | Undiscovered species | PASS | Any national species can be selected |
| W04 | Once | PASS | One modified encounter, then normal encounters |
| W05 | Persistent | PASS | Consecutive modified encounters |
| W06 | Clear | PASS | Returns to normal encounters |
| W07 | Natural level | PASS | Original level range preserved |
| W08 | Level 1 | PASS | Custom level 1 |
| W09 | Level 100 | PASS | Custom level 100 |
| W10 | Forced shiny | PASS | Shiny Mew encountered; nature/gender edge cases not exhaustively checked |
| W11 | Cancel | PASS | Previous active PIN preserved |
| W12 | Map change | PASS | PIN survives |
| W13 | Restart/load | PASS | PIN removed |
| W14 | Capture | NOT RUN | Not recorded |
| W15 | Flee | NOT RUN | Not recorded |
| W16 | Defeat | NOT RUN | Not recorded |
| W17 | Repel | PASS | Original level restriction, PIN level applied |
| W18 | Randomizer | N/A | Randomizer not enabled in the test save |
| W19 | Trainer | PASS | No modification, PIN preserved |
| W20 | Static legendary | N/A | Not available in the test save |
| W21 | Rejected encounter | NOT RUN | Not recorded |
| W22 | Invalid ID/egg/level 101 | NOT RUN | Validation code present; not exercised manually |
| W23 | All eligible terrains | NOT RUN | Grass and normal flows exercised |
| W24 | Safari/outbreak/roamer/scripts | N/A | Safari and outbreak not available |
| W25 | No PIN regression | PASS | Normal encounters |
| W26 | Repeated navigation | PASS | List, page wrap and SELECT jump exercised |
| W27 | Save format | PASS | Save/load used; no format change |
| W28 | Valid tag on main | NOT RUN | CI workflow added, not run from a tag |
| W29 | Tag outside main | NOT RUN | CI workflow added |
| W30 | Failed build | NOT RUN | CI workflow added |
| W31 | PIN + randomizer | N/A | Randomizer not enabled |
| W32 | Forced shiny + Sweet Scent chain | NOT RUN | Not executed before delivery |
| W33 | Forced shiny + fishing chain | NOT RUN | Not executed before delivery |
| W34 | Repel + PIN level 1 | PASS | Covered by W17 |
| W35 | Safari/Pyramid/Pike/outbreak | N/A | Not available |
| W36 | Fishing records final species | NOT RUN | Not recorded |
| W37 | START menu with all flags | PASS | Normal menu with nine entries exercised |
| W38 | Invalid numeric jump | NOT RUN | Code path present |
| W39 | Clear + cancel confirmation | NOT RUN | Clear confirmed; cancel path not recorded |
| W40 | Save/load with PIN active | PASS | PIN removed after load/reset |
| W41 | Hard difficulty natural/custom | NOT RUN | Not exercised |
| W42 | Altering Cave | NOT RUN | Not exercised |
| W43 | DEBUG menu | NOT RUN | Entry wired; not exercised |
| W44 | EWRAM budget | PASS | 964 B free (target ≥512 B) |
| W45 | Reproducible build | PASS | Repeated builds during development produced stable hashes; final clean build via `scripts/build.sh` recorded in the PR |

## Build checks

```bash
docker build -f Dockerfile.build -t wild-build:repo .
docker run --rm -v "$PWD:/workspace" wild-build:repo
python3 scripts/validate-rom.py dist/modern-emerald-wild-*.gba
```

Expected:

- `make tools` + `make modern` succeed;
- ROM is 32 MiB with game code `BPEE`;
- header checksum is valid;
- `dist/` contains the `.gba` and `.sha256`.

## Manual test notes

The save was preserved during development. No test required deleting or
replacing the save file.

Not executed before delivery: shiny chain cases W32/W33, capture/flee/defeat
W14–W16, and the CI tag cases W28–W30. These are documented as gaps, not
passes.
