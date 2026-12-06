# Summer Carnival '92: RECCA — native Windows x64 recompilation

A source release of a native Windows x64 recompilation of **Summer Carnival '92: RECCA**
(Summer Carnival '92 烈火, Naxat Soft, 1992), built with the
[NESRecomp](https://github.com/mstan/NESRecomp) cycle backend.

> **This package does not contain the game ROM.**
> You must supply your own legally obtained copy of the Japanese NES release.
> No ROM data, CHR data, or ROM-derived generated source is included in this
> repository or in the release archive.

## Highlights

- **Native x64 code generation** using NESRecomp's cycle-based backend.
- **High native coverage** — 100.0% of executed CPU instructions on the tested
  routes run as recompiled code; only two addresses per route fall back to the
  interpreter because they cross a 4 KB bank slot at `$FFFF`.
- **Windowed SDL2 host** with the recomp-ui launcher/menu, window scaling,
  fullscreen, fast-forward, screenshots, and controller support.
- **Native Win32 launcher** with ROM validation, build progress, settings, and
  a remembered ROM path.
- **No runtime emulator dependency** and no prebuilt ROM-specific executable in
  the release archive.

## What is in the archive

| Path | Contents |
| --- | --- |
| `ReccaLauncher.exe` | Prebuilt native Win32 launcher (no .NET required). |
| `RELEASE_NOTES.md` | Release summary, validation status, and known limitations. |
| `build.ps1` | Command-line configure/build script. |
| `CMakeLists.txt`, `game.toml` | Cycle-backend project definition. |
| `cyc_seeds.txt` | Coverage seed list used by the recompiler. Contains no ROM bytes. |
| `launcher/` | Launcher source, resources, and icon. |
| `framework/` | NESRecomp engine and host sources (licensed separately). |
| `recomp-ui/` | recomp-ui launcher/menu sources and assets (MIT). |
| `tests/` | Input routes used for coverage and smoke testing. |
| `docs/` | Build and validation notes. |
| `licenses/` | Third-party license texts. |
| `SHA256SUMS.txt` | SHA-256 checksum of every file in the archive. |

The archive deliberately excludes:

- the Recca ROM;
- generated `game_cyc*.c` files;
- `ReccaRecomp.exe` and other ROM-derived binaries;
- local build directories, logs, screenshots, and `launcher.ini`.

## Requirements

- Windows 10 or Windows 11, x64.
- [CMake](https://cmake.org/download/) 3.20 or newer on `PATH`.
- Python 3.11 or newer on `PATH` (the build uses `tomllib`).
- Visual Studio 2022 or 2026 with the **Desktop development with C++**
  workload, including the Windows SDK and x64 tools.
  The build script also accepts another CMake generator with a C11 compiler.
- A legally obtained **Summer Carnival '92: Recca (Japan)** NES ROM.

The first build compiles the small NESRecomp host recompiler, generates the
game translation unit, and then compiles the game. Expect several minutes on a
typical desktop.

## Quick start (launcher)

1. Extract the archive to a writable folder. Do not run it from inside the ZIP.
2. Run `ReccaLauncher.exe`.
3. Click **Select ROM** and choose your Recca ROM.
4. Confirm that the ROM status turns green and shows **Verified**.
5. Click **Build / Prepare Game**. The first build takes several minutes.
6. When the status shows **Ready to play**, click **Play Game**.

The launcher remembers the ROM path in `launcher.ini` beside the executable.
If that folder is read-only, settings are stored in `%APPDATA%\ReccaRecomp`.

## Command-line build

From the extracted folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 `
  -Rom "C:\path\to\Summer Carnival '92 - Recca (Japan).nes"
```

The windowed build is written to:

```text
build-window\Release\ReccaRecomp.exe
build-window\Release\SDL2.dll
```

Run it with the ROM path:

```powershell
.\build-window\Release\ReccaRecomp.exe "C:\path\to\Summer Carnival '92 - Recca (Japan).nes"
```

For a headless coverage run:

```powershell
.\build-headless\Release\ReccaRecomp.exe "C:\path\to\recca.nes" `
  --frames 3000 --input .\tests\route_smoke.txt
```

See [`docs/BUILDING.md`](docs/BUILDING.md) for generator options, clean
builds, troubleshooting, and the coverage workflow. See
[`RELEASE_NOTES.md`](RELEASE_NOTES.md) for the release summary.

## ROM compatibility

The launcher accepts a clean Recca dump with these properties:

| Property | Value |
| --- | --- |
| Board | MMC3 (mapper 4) |
| PRG | 128 KB |
| CHR | 128 KB |
| Image size | 262,160 bytes with a 16-byte iNES header |
| Payload SHA-256 | `86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA` |
| Common full-file SHA-256 | `B4197F6D0BB517D5144BFE799E1C03C9FF07048B72884A4487821F1711A59D25` |

The launcher verifies the payload after the 16-byte header. This accepts clean
iNES 1.0 and NES 2.0 header variants of the same dump while still rejecting
patched, translated, or unrelated images. The generated executable is bound to
the exact file selected for the build, so build and play with the same file.

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Move | Arrow keys | D-pad / left stick |
| A button | `Z` | A / bottom face |
| B button | `X` | B / left face |
| Start | `Enter` | Start |
| Select | `\` | Back / Select |
| Menu | `Escape` | Right shoulder |
| Fullscreen | `F11` | — |
| Fast-forward (hold) | `Tab` | Right trigger |
| Screenshot | `F12` | — |

The in-game menu exposes video scale, fullscreen mode, audio volume, and input
bindings. A connected controller can be assigned to player 1.

## Validation status

The following was exercised in the build environment:

- Clean configure and Release build from a fresh directory.
- Windowed launch, title screen, menus, gameplay, player movement, firing,
  enemies, HUD, and scrolling.
- Headless coverage routes: 100.0% native CPU coverage with the included seed
  list; only the documented bank-crossing addresses use the interpreter.
- ROM validation accepts the clean payload and rejects a mismatched image.

Not independently verified in this build environment:

- Captured audio output (the SDL2/APU path is built, but the test machine had no
  loopback capture device).
- Multi-hour soak testing beyond the recorded routes.
- Every regional or header variant of the dump.

See [`docs/VALIDATION.md`](docs/VALIDATION.md) for the exact commands and
results.

## Project layout

```text
ReccaNESRecomp/
├─ CMakeLists.txt          cycle-backend project
├─ build.ps1               configure + build helper
├─ game.toml               game name and output prefix
├─ cyc_seeds.txt           6,034 coverage seeds
├─ ReccaLauncher.exe       prebuilt launcher (release only)
├─ launcher/               native Win32 launcher source
├─ framework/              NESRecomp engine and cycle host
├─ recomp-ui/              launcher/menu UI used by the windowed host
├─ tests/                  input routes for coverage and smoke runs
├─ docs/                   build and validation notes
└─ licenses/               third-party license texts
```

## Nintendo Switch port

The isolated `switch-port` branch contains the experimental ReccaNX homebrew target. See [docs/SWITCH_BUILD.md](docs/SWITCH_BUILD.md) for the devkitPro build and SD-card setup. The Switch build requires your own matching ROM at build time and at runtime; no ROM or generated ROM-derived source is distributed.

## Legal and licensing

RECCA and Summer Carnival '92 are trademarks of their respective owners. This
project is not affiliated with or endorsed by Naxat Soft or the original
rightsholders. You must supply your own ROM; the project does not distribute
one.

- Original project code (launcher, build scripts, documentation) is released
  under the MIT License; see [`LICENSE`](LICENSE).
- NESRecomp is licensed under the **PolyForm Noncommercial License 1.0.0**.
  This release is therefore noncommercial.
- recomp-ui is MIT licensed. SDL2, Dear ImGui, emu2413, TriCNES, and stb are
  covered by their respective licenses.

See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) and the `licenses/`
directory for the full texts.

## Credits

- **mstan** and the NESRecomp contributors for the recompiler, cycle host, and
  recomp-ui.
- The SDL2, Dear ImGui, emu2413, TriCNES, and stb authors.
- The NES reverse-engineering and recompilation community.
