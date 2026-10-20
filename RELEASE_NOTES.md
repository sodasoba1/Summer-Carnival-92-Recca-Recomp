# Release notes — v1.0.0

**Release date:** 2026-10-19
**Package:** `Recca-Windows-ROM-Free.zip`
**Game:** Summer Carnival '92: RECCA (Japan), Naxat Soft, 1992

## What this is

A source release of a native Windows x64 recompilation built with NESRecomp's
cycle backend. It includes the engine sources, the cycle host, recomp-ui, the
native Win32 launcher, build scripts, coverage routes, and documentation.

**No ROM is included.** No generated `game_cyc*.c` translation unit and no
`ReccaRecomp.exe` are included. You must supply a legally obtained ROM and
build the game locally.

## Quick start

1. Extract the ZIP to a writable folder.
2. Run `ReccaLauncher.exe`.
3. Select a clean Recca (Japan) ROM.
4. Click **Build / Prepare Game**.
5. Click **Play Game** when the status is ready.

Command-line alternative:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 `
  -Rom "C:\path\to\Summer Carnival '92 - Recca (Japan).nes"
```

## Highlights

- Cycle-based native x64 recompilation; 100.0% native CPU coverage on the
  included routes, with only two bank-crossing addresses interpreted.
- SDL2 windowed host with 3x scale, fullscreen, fast-forward, screenshots,
  controller support, and the recomp-ui menu.
- Native Win32 launcher with payload SHA-256 validation, remembered ROM path,
  build progress/log, settings, and direct game launch.
- 6,034 coverage seeds included. Seeds contain addresses only, not ROM bytes.

## Validation summary

- Clean Release build from an extracted archive: performed.
- Title, menu, gameplay, movement, firing, sprites, HUD, and scrolling:
  observed in the windowed host.
- Headless coverage on five routes: 100.0% native CPU coverage.
- ROM validation accepts the clean payload and rejects a mismatched image.

Not independently verified: captured audio output, multi-hour soak testing,
and every header/regional variant. See `docs/VALIDATION.md`.

## Known limitations

- The first build compiles the host recompiler and generates a large C file;
  it can take several minutes.
- The launcher and game are unsigned; Windows SmartScreen may warn.
- Builds are tied to the exact ROM file selected at configure time. Rebuild if
  you switch to a different image, even one with only a different header.
- The release is noncommercial because NESRecomp is PolyForm Noncommercial.

## Licensing

Original project code: MIT. NESRecomp: PolyForm Noncommercial 1.0.0.
recomp-ui, Dear ImGui, emu2413, TriCNES: MIT. SDL2: zlib. See
`THIRD_PARTY_NOTICES.md` and `licenses/`.

RECCA and Summer Carnival '92 are trademarks of their respective owners. This
project is not affiliated with or endorsed by the rightsholders.
