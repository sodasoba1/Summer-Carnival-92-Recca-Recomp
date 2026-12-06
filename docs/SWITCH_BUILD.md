# ReccaNX — Nintendo Switch build

This branch adds a native Switch homebrew target for the existing cycle-based NES recompilation. It does not emulate a Wii game and does not use the PowerPC runtime from the ReBirth projects.

## Requirements

- Nintendo Switch running homebrew.
- devkitPro packages: `devkitA64`, `libnx`, `switch-tools`, `switch-cmake`,
  `switch-pkg-config`, and `switch-sdl2`. The SDL2 package pulls in its Mesa/libnx
  runtime dependencies.
- CMake 3.20+, Python 3.11+, a native C compiler, and the devkitPro Switch toolchain.
- Your own legally obtained, clean Japanese Summer Carnival '92: Recca NES ROM.

The project uses NESRecomp under the PolyForm Noncommercial License 1.0.0. This port remains noncommercial. No ROM, generated ROM-derived C translation unit, or ROM-derived executable is distributed.

## Build

Run inside a devkitPro devkita64 environment (or a Linux environment with the same packages installed):

```sh
dkp-pacman -Sy --needed --noconfirm devkitA64 libnx switch-tools switch-cmake switch-pkg-config switch-sdl2
bash tools/build-switch.sh "/path/to/Summer Carnival '92 - Recca (Japan).nes"
```

The script first builds the small NESRecomp code generator with an explicitly selected native host compiler. It strips devkitPro's exported AArch64 `CFLAGS`, `CPPFLAGS`, `LDFLAGS`, and `LIBS` from that host build so the generator is not accidentally cross-compiled. It then configures the Switch build with devkitPro's official `Switch.cmake` toolchain and the host executable. Code generation runs during CMake configuration; the translated game and cycle runtime are compiled for the Switch ARM64 target.

The Switch SDL2 host is discovered through `aarch64-none-elf-pkg-config` and its static `sdl2` metadata. This is important because devkitPro's SDL2 port is static and its pkg-config metadata supplies its EGL/Mesa/libnx dependencies. The build uses the official `nx_generate_nacp()` and `nx_create_nro()` CMake helpers rather than calling `nacptool` and `elf2nro` manually.

Output:

```
build-switch/recca.nro
```

The ROM is used to generate the native code and is also required at runtime for cartridge data and identity checks. Keep the same clean ROM used for the build.

## Install on SD

Create `sdmc:/switch/ReccaNX/` and copy:

- `build-switch/recca.nro` as `recca.nro`
- Your own matching ROM as `recca.nes`

The app defaults to `sdmc:/switch/ReccaNX/recca.nes`. An explicit ROM argument, when provided by a launcher, takes priority. Settings are stored at `sdmc:/switch/ReccaNX/config.ini`; cartridge saves use the existing runtime save convention. The Switch SDL2 port is built with SDL filesystem support disabled, so the port uses explicit SD-card paths rather than `SDL_GetBasePath()`.

Start ReccaNX from the Homebrew Menu. The Switch SDL2 backend handles video, audio, Joy-Con/Pro Controller joystick input, and applet lifecycle events. The host uses SDL's native Switch joystick backend; it does not initialize a second libnx HID controller instance. The first implementation deliberately omits the desktop recomp-ui launcher.

## Build/validation status

This is a development port. The CMake/NRO path, SDL2 source integration, pkg-config dependency resolution, official devkitPro packaging helpers, and SD-card paths are implemented. A successful devkitA64 compile/link and on-device run have not yet been verified. Hardware testing must still confirm the SDL2 renderer, controller mapping, audio callback, save writes, suspend/resume and clean exit.

## Why there is no ROM-free GitHub Actions build

The existing project generates its game translation unit from the user's ROM during configure. Generated ROM-derived source is intentionally not committed, and CI must not be supplied with or publish a ROM. Build locally with your own ROM using the script above. A CI workflow can be added later only if the code-generation and licensing constraints can be respected without distributing ROM-derived material.
