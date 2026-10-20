# Validation notes

These are the checks performed while preparing this release. The goal is to be
explicit about what was exercised and what was not.

## ROM identity

The image used for the final build has:

```text
Size            262,160 bytes
Header          iNES 1.0
Mapper          4 (MMC3)
PRG             128 KB
CHR             128 KB
Full SHA-256    7AB515B9E258D33CBB411AD4997D1050B6996A8A13CA2E572B39BA6D27F91CFE
Payload SHA-256 86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA
```

The same payload with a NES 2.0 header has full-file SHA-256
`B4197F6D0BB517D5144BFE799E1C03C9FF07048B72884A4487821F1711A59D25`.
Both are the same clean game image; the launcher accepts either because it
verifies the payload after the 16-byte header.

## Build

- Clean configure and Release build using `build.ps1` with the Visual Studio
  x64 generator: **passed**.
- Headless build: **passed**.
- Windowed build: **passed**.
- Launcher build: **passed**.

## Native coverage

Coverage routes were run headless against the final build with the included
6,034-entry `cyc_seeds.txt`:

| Route | Result |
| --- | --- |
| `route_smoke.txt` | 100.0% native CPU coverage |
| `route_play.txt` | 100.0% native CPU coverage |
| `route_score.txt` | 100.0% native CPU coverage |
| `route_time.txt` | 100.0% native CPU coverage |
| `route_normal2.txt` | 100.0% native CPU coverage |

Each route reported two interpreted ROM addresses per run. Both are
instructions that cross the 4 KB bank-slot boundary at `$FFFF`; the cycle
backend handles them through the interpreter by design. No CPU RAM code was
observed on these routes.

A final smoke run after the header-variant rebuild reported:

```text
mode=native frames=3000 cycles=89339119 native_cycles=89338416 (100.0%)
interpreted: ROM 696 (0.0%)  RAM 0 (0.0%)
miss-log: 2 ROM addresses started an instruction on the interpreter this run
```

## Windowed checks

Observed in the windowed host:

- SDL2 window opens and renders at 3x scale.
- Title and attract sequence render.
- Menu navigation renders.
- Gameplay starts; the ship moves, fires, and scrolls through enemies.
- HUD and sprites render without obvious corruption.
- Launcher validates the ROM and launches the build.

## Audio

The APU/audio path is compiled into the windowed host and the in-game menu
exposes volume. The build environment did not have a loopback audio capture
device, so audio output was **not independently recorded or verified** here.
This is noted rather than claimed as a tested feature.

## Stability

Coverage routes exercised up to 20,000 frames across multiple modes and
routes. A multi-hour soak test was not run. If you encounter a crash, please
include the route, frame count, and the last lines of console output.

## Launcher

- ROM picker and validation: verified.
- Remembered ROM path: verified.
- Build progress and log display: implemented and exercised.
- Settings dialog: implemented.
- Play: launches `ReccaRecomp.exe` with the selected ROM and hides the
  built-in pre-boot UI so the user goes straight into the game.

The release does not include a prebuilt game executable. `ReccaRecomp.exe`
must be generated locally from your own ROM.
