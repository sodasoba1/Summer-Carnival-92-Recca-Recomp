# ReccaNX development notes

This branch is exclusively for Nintendo Switch homebrew. The Windows launcher, Windows build scripts, desktop recomp-ui, Windows CI workflow, and bundled desktop SDL2 binaries have been removed.

Implemented:
- Native host build of the NESRecomp code generator.
- devkitPro/devkitA64 cross-build configuration.
- SDL2 Switch host integration for audio and controller input.
- deko3d video path: the GPU scales, filters and presents the picture on a swapchain quad instead of SDL's software renderer (see docs/DEKO3D.md). Builds without deko3d or uam fall back to SDL video.
- config.ini `[Display] ForceSdlVideo`: present through SDL even in a deko3d build, so the player can fall back from the SD card without a new build.
- config.ini `[Display] RemoveSpriteLimit`: draw the sprites past the console's eight-per-line limit (no more flicker on busy screens). It is a drawing pass over the presented picture; the machine, its hashes and its saves are unchanged.
- NRO/NACP packaging through devkitPro CMake helpers.
- ROM and settings paths under sdmc:/switch/ReccaNX/.

A successful devkitA64 compile/link and on-device run have not yet been verified. See docs/VALIDATION.md for outstanding checks.

The ROM and generated ROM-derived sources/binaries are not included. NESRecomp is licensed under PolyForm Noncommercial 1.0.0; this project remains noncommercial.
