# Building ReccaNX

This branch builds only for Nintendo Switch using devkitPro.

## Requirements

- devkitPro packages: devkitA64, libnx, switch-tools, switch-cmake, switch-pkg-config, and switch-sdl2.
- CMake 3.20+ and Python 3.11+.
- Bash and a native host C compiler (cc, gcc, or clang).
- A legally obtained clean Japanese Summer Carnival '92: Recca NES ROM.

Install packages:

~~~sh
dkp-pacman -Sy --needed --noconfirm devkitA64 libnx switch-tools switch-cmake switch-pkg-config switch-sdl2
~~~

## Build

Run from the repository root in the devkitPro environment:

~~~sh
bash tools/build-switch.sh "/path/to/Summer Carnival '92 - Recca (Japan).nes"
~~~

The script builds the NESRecomp generator natively, isolates that build from devkitPro's AArch64 CFLAGS/CPPFLAGS/LDFLAGS/LIBS, configures the game with $DEVKITPRO/cmake/Switch.cmake, generates the translated C source, compiles the runtime for Switch, and packages build-switch/recca.nro.

The SDL2 host uses aarch64-none-elf-pkg-config and static sdl2 metadata to resolve Switch SDL2 and its Mesa/EGL/libnx link dependencies.

## Install

Copy build-switch/recca.nro and the same clean ROM used during compilation to sdmc:/switch/ReccaNX/, naming them recca.nro and recca.nes. Settings are stored at sdmc:/switch/ReccaNX/config.ini.

## Coverage inputs

cyc_seeds.txt contains CPU instruction-address metadata, not ROM data. The tests/ directory contains input routes for runtime testing. There is no Windows executable or desktop test host in this branch.

## Troubleshooting

- Switch.cmake missing: check DEVKITPRO and install switch-cmake.
- SDL2 headers missing: install switch-sdl2.
- aarch64-none-elf-pkg-config missing: install switch-pkg-config.
- Python3 missing: install Python 3.11+ and ensure it is on PATH.
- Host compiler built for AArch64: use a native cc/gcc/clang for HOST_CC, never aarch64-none-elf-gcc.
- Code generation fails: verify that the supplied ROM is the clean Japanese Recca image, not a patched or translated image.
