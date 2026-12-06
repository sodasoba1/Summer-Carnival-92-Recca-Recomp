# ReccaNX — Nintendo Switch build

This branch is a Switch-only homebrew project. It recompiles Summer Carnival '92: Recca (Japan), an NES title, using NESRecomp's cycle-based 6502 backend. It is not a Wii/PowerPC ReBirth port.

## Requirements

- devkitPro packages: devkitA64, libnx, switch-tools, switch-cmake, switch-pkg-config, and switch-sdl2.
- CMake 3.20+, Python 3.11+, Bash, and a native host C compiler.
- Your own legally obtained clean Japanese Recca ROM.

Install packages:

~~~sh
dkp-pacman -Sy --needed --noconfirm devkitA64 libnx switch-tools switch-cmake switch-pkg-config switch-sdl2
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

SDL2's Switch backend owns video, audio, joystick input, and applet event pumping. Do not add a second libnx HID initialisation or applet loop.

## Validation

The Switch build configuration is implemented, but a successful cross-build and on-device run have not yet been verified. See VALIDATION.md.
