# WIP NOT RUNNING FAST ENOUGH

# ReccaNX — Summer Carnival '92: Recca for Nintendo Switch

A Nintendo Switch homebrew port of the cycle-based NES recompilation of Summer Carnival '92: Recca (Japan, Naxat Soft, 1992), built with NESRecomp.

This branch is Switch-only. It contains no Windows launcher, desktop build target, desktop UI, or bundled desktop SDL2 binaries.

The game ROM is not included. Supply your own legally obtained clean Japanese NES ROM. The ROM is used locally for code generation and is required on the Switch SD card at runtime.

## Requirements

- devkitPro with devkitA64, libnx, switch-tools, switch-cmake, switch-pkg-config, and switch-sdl2.
- Optional: devkitPro's deko3d and uam for GPU presentation (the default video path; see docs/DEKO3D.md).
- CMake 3.20+, Python 3.11+, Bash, and a native host C compiler.
- Your own clean Summer Carnival '92: Recca (Japan) NES ROM.

Install dependencies in the devkitPro environment:

~~~sh
dkp-pacman -Sy --needed --noconfirm devkitA64 libnx switch-tools switch-cmake switch-pkg-config switch-sdl2 deko3d uam
~~~

Build:

~~~sh
bash tools/build-switch.sh "/path/to/Summer Carnival '92 - Recca (Japan).nes"
~~~

The script builds the NESRecomp generator natively on the development machine, then uses devkitPro's official Switch toolchain to compile the generated game for AArch64. SDL2's static pkg-config metadata supplies its Switch audio, input, and libnx dependencies.

Video goes through deko3d by default: the GPU scales and presents the picture, and SDL keeps audio and controllers. Without deko3d or uam the build falls back to SDL video and still runs. See docs/DEKO3D.md.

Output: build-switch/recca.nro

## Install

Create sdmc:/switch/ReccaNX/ on the SD card. Copy the NRO as recca.nro and place the exact same clean ROM used for compilation beside it as recca.nes.

The app defaults to sdmc:/switch/ReccaNX/recca.nes and stores settings at sdmc:/switch/ReccaNX/config.ini.

## Controls

The SDL2 Switch joystick backend handles Joy-Con and Pro Controller input. The game uses the NES pad mapping: D-pad/left stick to move, A/B to fire, Plus for Start, and Minus for Select. Exact mapping and docked/handheld behaviour still require hardware validation.

## Project layout

- CMakeLists.txt — Switch-only NRO build.
- tools/build-switch.sh — native compiler plus devkitA64 build.
- framework/runner/cyc/cyc_deko3d.c — GPU presentation (deko3d swapchain and scaled quad).
- framework/recompiler/ — native NESRecomp code generator.
- framework/runner/cyc/ — cycle-accurate NES machine and SDL2 host.
- game.toml and cyc_seeds.txt — game metadata and coverage seeds.
- tests/ — input routes for runtime testing.
- docs/ — Switch build and validation notes.
- licenses/ and THIRD_PARTY_NOTICES.md — third-party licensing.

## Status

The Switch build path is implemented, but a successful devkitA64 compile/link and on-device run have not yet been demonstrated. Renderer, audio, controller mapping, save persistence, suspend/resume, and clean exit must be tested on hardware before the port is considered complete.

The deko3d video path is new and has not been built for AArch64 or run on a console. Check docs/DEKO3D.md for what to verify, and measure it with the `--uncapped` benchmark line before and after.

## Licensing

NESRecomp is distributed under the PolyForm Noncommercial License 1.0.0. This project therefore remains noncommercial unless separately licensed. See THIRD_PARTY_NOTICES.md and licenses/.

Summer Carnival '92 and RECCA are trademarks of their respective owners. This project is not affiliated with or endorsed by Naxat Soft or the rightsholders.
