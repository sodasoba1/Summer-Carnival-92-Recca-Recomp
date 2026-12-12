# ReccaNX validation status

This document separates implemented configuration from verified Switch hardware behaviour.

## ROM identity

Supported clean image:
- iNES image size: 262,160 bytes.
- Mapper: 4 (MMC3).
- PRG: 128 KB; CHR: 128 KB.
- Payload SHA-256 after the 16-byte iNES header: 86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA.

The ROM is not included. Use the same clean image for code generation and runtime.

## Implemented, not yet build-verified

- Switch-only CMake target using devkitPro's Switch toolchain.
- Separate native host build of NESRecomp.
- SDL2 Switch host source integration and static pkg-config dependency lookup.
- NRO/NACP packaging through devkitPro CMake helpers.
- SD-card ROM and settings paths.

A successful devkitA64 compile/link has not yet been recorded. Source-level configuration review is not equivalent to a successful cross-build.

## Required hardware validation

- [ ] Clean devkitA64 configure, compile, link, and NRO packaging.
- [ ] Homebrew Menu launch in handheld mode.
- [ ] Homebrew Menu launch while docked.
- [ ] Correct video output, scaling, and frame pacing.
- [ ] deko3d path: clean build with deko3d and uam, no fallback message.
- [ ] deko3d path: picture orientation, colours, letterboxing, filtering, vsync, dock/undock.
- [ ] deko3d path: `--uncapped` benchmark is faster than the SDL video build.
- [ ] Audio output, latency, and stability.
- [ ] Joy-Con handheld input.
- [ ] Detached Joy-Con and Pro Controller input.
- [ ] Save-game writes and persistence after relaunch.
- [ ] Settings writes and persistence.
- [ ] Suspend/resume.
- [ ] Clean exit to the Homebrew Menu.
- [ ] Extended gameplay soak test.

Do not mark any item passed until tested on actual Switch hardware.
