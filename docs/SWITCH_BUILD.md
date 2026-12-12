# ReccaNX — Nintendo Switch build

This branch is a Switch-only homebrew project. It recompiles Summer Carnival '92: Recca (Japan), an NES title, using NESRecomp's cycle-based 6502 backend. It is not a Wii/PowerPC ReBirth port.

## Requirements

- devkitPro packages: devkitA64, libnx, switch-tools, switch-cmake, switch-pkg-config, and switch-sdl2.
- Optional GPU presentation: deko3d and uam. Without them the build uses SDL video. See DEKO3D.md.
- CMake 3.20+, Python 3.11+, Bash, and a native host C compiler.
- Your own legally obtained clean Japanese Recca ROM.

Install packages:

~~~sh
dkp-pacman -Sy --needed --noconfirm devkitA64 libnx switch-tools switch-cmake switch-pkg-config switch-sdl2 deko3d uam
~~~

## Build

~~~sh
bash tools/build-switch.sh "/path/to/Summer Carnival '92 - Recca (Japan).nes"
~~~

The script builds NESRecomp natively on the development machine, then configures the game with devkitPro's Switch.cmake. Generated game code is compiled for Switch ARM64. The host build is isolated from devkitPro's AArch64 compiler and linker flags.

The SDL2 host is discovered with aarch64-none-elf-pkg-config and static SDL2 metadata, which supplies the Switch SDL2, Mesa/EGL, and libnx dependencies. NRO/NACP packaging uses devkitPro's CMake helpers.

Output: build-switch/recca.nro

## Install on SD

Create sdmc:/switch/ReccaNX/ and copy:
- build-switch/recca.nro as recca.nro.
- The same clean ROM used for compilation as recca.nes.

The app defaults to sdmc:/switch/ReccaNX/recca.nes and stores settings at sdmc:/switch/ReccaNX/config.ini. The devkitPro SDL2 package disables SDL filesystem support, so explicit SD-card paths are used.

SDL2's Switch backend owns audio and joystick input. With deko3d the game also owns the display: deko3d presents the picture, and the game calls `appletMainLoop()` itself because SDL's video driver is not running. Do not add a second libnx HID initialisation.

## Settings on the SD card

config.ini holds everything the player can change. Two `[Display]` keys concern
the picture of this build:

| Key | Default | Meaning |
|---|---|---|
| `ForceSdlVideo` | 0 | 1 shows the picture through SDL instead of deko3d, to fall back without a new build |
| `RemoveSpriteLimit` | 0 | 1 draws the sprites past the console's eight-per-line limit, which stops the flicker on busy screens |

Both are read at start. `RemoveSpriteLimit` only draws the dropped sprites into
the presented picture: sprite evaluation, the sprite-0 hit and the overflow flag
stay as the console behaves, so saves and the accuracy tests see the same
machine.

## Validation

The Switch build configuration is implemented, but a successful cross-build and on-device run have not yet been verified. See VALIDATION.md.
