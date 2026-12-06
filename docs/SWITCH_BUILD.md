# ReccaNX — Nintendo Switch build

This branch adds a native Switch homebrew target for the existing cycle-based NES recompilation. It does not emulate a Wii game and does not use the PowerPC runtime from the ReBirth projects.

## Requirements

- Nintendo Switch running homebrew.
- devkitPro with devkitA64, libnx, and the Switch SDL2/Mesa portlibs:
  `switch-sdl2`, `switch-mesa`, and `switch-libdrm_nouveau`.
- CMake 3.20+, Python 3.11+, a native C compiler, and the devkitPro Switch toolchain.
- Your own legally obtained, clean Japanese Summer Carnival '92: Recca NES ROM.

The project uses NESRecomp under the PolyForm Noncommercial License 1.0.0. This port remains noncommercial. No ROM, generated ROM-derived C translation unit, or ROM-derived executable is distributed.

## Build

Run inside a devkitPro devkita64 environment (or a Linux environment with the same packages installed):

```sh
dkp-pacman -Sy --needed --noconfirm switch-sdl2 switch-mesa switch-libdrm_nouveau
bash tools/build-switch.sh "/path/to/Summer Carnival '92 - Recca (Japan).nes"
```

The script first builds the small NESRecomp code generator with the native host compiler. It then configures the Switch cross-build with that host executable and the ROM path. Code generation runs during the CMake configure step; the translated game code is compiled for the Switch ARM64 target.

Output:

```
build-switch/recca.nro
```

The ROM is used to generate the native code and is also required at runtime for cartridge data and identity checks. Keep the same clean ROM used for the build.

## Install on SD

Create `sdmc:/switch/ReccaNX/` and copy:

- `build-switch/recca.nro` as `recca.nro`
- Your own matching ROM as `recca.nes`

The app defaults to the ROM beside the NRO. An explicit ROM argument, when provided by the homebrew launcher, takes priority. Settings are stored beside the NRO in `config.ini`; cartridge saves use the existing runtime save convention.

Start ReccaNX from the Homebrew Menu. The Switch SDL2 host handles the display, audio and SDL GameController input. The first implementation deliberately omits the desktop recomp-ui launcher.

## Build/validation status

This is a development port. The CMake/NRO path and SD-card ROM convention are implemented, but a successful devkitA64 build and on-device run have not yet been verified. The runtime is still the original SDL2 cycle host; compatibility of the Switch SDL2 renderer, controller mapping, audio callback, filesystem paths and exit behaviour must be confirmed on hardware before calling the port complete.

## Why there is no ROM-free GitHub Actions build

The existing project generates its game translation unit from the user's ROM during configure. Generated ROM-derived source is intentionally not committed, and CI must not be supplied with or publish a ROM. Build locally with your own ROM using the script above. A CI workflow can be added later only if the code-generation and licensing constraints can be respected without distributing ROM-derived material.
