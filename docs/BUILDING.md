# Building Recca for Windows

## Prerequisites

| Tool | Version | Notes |
| --- | --- | --- |
| Windows | 10/11 x64 | x64 build only |
| CMake | 3.20+ | `cmake.exe` must be on `PATH`, or install under Program Files |
| Python | 3.11+ | Required by the cycle host's configure-time bridge |
| Visual Studio | 2022 or 2026 | **Desktop development with C++**, Windows SDK, x64 tools |

A Ninja generator also works if it is installed and CMake can find a C11
compiler. The bundled script auto-detects Visual Studio first.

## One-command build

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 `
  -Rom "C:\path\to\Summer Carnival '92 - Recca (Japan).nes"
```

Output:

```text
build-window\Release\ReccaRecomp.exe
build-window\Release\SDL2.dll
```

The build directory is disposable. It contains the generated translation unit,
object files, and the ROM-specific executable; none of that is part of the
source release.

### Useful options

```powershell
# Clean rebuild
.\build.ps1 -Rom "C:\roms\recca.nes" -BuildDir build-window -Clean

# Headless coverage host
.\build.ps1 -Rom "C:\roms\recca.nes" -BuildDir build-headless -Headless

# Pick a generator explicitly
.\build.ps1 -Rom "C:\roms\recca.nes" -Generator "Visual Studio 17 2022"
```

## Manual CMake build

```powershell
cmake -S . -B build-window -G "Visual Studio 17 2022" -A x64 `
  -DNESRECOMP_ROM="C:\path\to\recca.nes" -DNESRECOMP_HEADLESS=OFF
cmake --build build-window --config Release --parallel
```

Replace the generator with the one installed on your machine. The first
configure builds the small `NESRecomp` host compiler into `build-window\nesrecomp-host`,
then generates `build-window\cycle-ReccaRecomp\<key>\generated\game_cyc*.c`.

## Coverage workflow

The seed file is part of the project and contains address metadata only:

```text
cyc_seeds.txt
```

Run a route with a miss log:

```powershell
.\build-headless\Release\ReccaRecomp.exe "C:\path\to\recca.nes" `
  --frames 12000 --input .\tests\route_play.txt --miss-log .\test-runs\miss.txt
```

A miss log lists instruction starts that the interpreter had to execute. Add
them to `cyc_seeds.txt`, reconfigure, rebuild, and repeat until the remaining
entries are only the expected bank-crossing addresses.

The included routes are:

| Route | Purpose |
| --- | --- |
| `tests/route_smoke.txt` | Boot/title/menu smoke path |
| `tests/route_play.txt` | Long normal-play route |
| `tests/route_score.txt` | Score Attack selection and play |
| `tests/route_time.txt` | Time Attack selection and play |
| `tests/route_normal2.txt` | Alternate Normal route |
| `tests/route_menu.txt` | Menu navigation |
| `tests/route_restart.txt` | Death/restart path |

## ROM compatibility

The clean dump used for this project has:

```text
PRG             128 KB
CHR             128 KB
Mapper          4 (MMC3)
Image size      262,160 bytes (16-byte header + payload)
Payload SHA-256 86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA
```

The launcher hashes the payload after the 16-byte header, so clean iNES 1.0 and
NES 2.0 headers are both accepted. A build is bound to the exact file passed to
CMake; use the same file for building and playing. Do not use patched,
translated, or trainer-inserted images.

## Troubleshooting

### `CMake was not found`

Install CMake and enable **Add CMake to the system PATH**, then open a new
terminal. The script also checks the default Program Files locations.

### `Could NOT find Python3 (missing: Python3_EXECUTABLE)`

Install Python 3.11+ for all users and ensure `python --version` works in a new
terminal. The cycle bridge requires `tomllib`, added in Python 3.11.

### Visual Studio generator not found

Install the **Desktop development with C++** workload. If you use Build Tools,
include the Windows SDK and x64 C++ tools. Alternatively install Ninja and pass
`-Generator Ninja`.

### The build takes a long time on the first run

This is expected: the first configure compiles the host recompiler and emits a
large generated C translation unit. Later builds reuse the generated sources
unless the ROM, seeds, or configuration change.

### `cannot load ... (invalid or unsupported cartridge)`

The executable was built for a different ROM file (even a different header).
Rebuild with the ROM you intend to play, or run the launcher's
**Build / Prepare Game** again after selecting that file.

### Antivirus or SmartScreen warning

The release is an unsigned local build. SmartScreen may warn about an
unsigned executable. Review the source and build it yourself if preferred.

## Clean-room packaging

`tools/package-release.ps1` stages this project into
`dist/Recca-Windows-ROM-Free/`, copies only source and documentation, verifies
that no ROM or generated game source is present, and creates
`dist/Recca-Windows-ROM-Free.zip`.
