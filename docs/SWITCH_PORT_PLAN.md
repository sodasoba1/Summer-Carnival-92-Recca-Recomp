# Nintendo Switch port — working plan

## Repository boundary

- Work only on switch-port in sodasoba1/Summer-Carnival-92-Recca-Recomp.
- Keep main unchanged.
- The three ReBirth repositories are read-only references: gradius-rebirth-recomp, contra-rebirth-recomp-switch, and castlevania-rebirth-recomp-switch. Never modify them.

## Architecture

This is a native NES recompilation using NESRecomp's cycle-accurate 6502 backend. It is not a Wii/PowerPC recompilation. The game target is generated from the user's clean Recca NES ROM by tools/cyc/prepare_project.py, then compiled with the C runtime in framework/runner/cyc.

The Switch port adapts the build and host layers while preserving the NES machine/runtime. It does not transplant ReBirth PowerPC guest memory, GX, IOS/WAD loading, or Wii-specific HLE.

## Switch toolchain

- CMake toolchain: $DEVKITPRO/cmake/Switch.cmake.
- Compiler/runtime: devkitA64 and libnx.
- SDL2: devkitPro switch-sdl2 via aarch64-none-elf-pkg-config and static pkg-config metadata.
- Packaging: devkitPro nx_generate_nacp() and nx_create_nro().
- Install path: sdmc:/switch/ReccaNX/.

## Build constraint

Cross-compiling cannot run the NESRecomp host compiler. The build script first builds framework/recompiler natively, then configures the Switch build with NESRECOMP_HOST_COMPILER and the user's own Recca ROM. Code generation runs during CMake configure.

Do not commit or distribute a ROM, generated ROM-derived translation unit, or ROM-derived executable. Preserve the NESRecomp PolyForm Noncommercial license and all third-party notices.

## Switch-only scope

No Windows build target, launcher, PowerShell build/release scripts, Windows CI workflow, desktop recomp-ui, or bundled desktop SDL2 binaries. Keep the shared NES machine/runtime sources required by the Switch build.

## Definition of done

1. Switch-only build configuration with no desktop fallback.
2. Repeatable native host compiler + user-ROM generation flow.
3. Successful devkitA64 compile/link into a valid NRO.
4. Correct SD-card ROM/settings/save handling, controller input, audio, video, and clean applet lifecycle.
5. Build and runtime smoke-tested on actual Switch hardware; report untested features explicitly.

## Current status

Implemented:
- Switch-only top-level CMake target and NRO/NACP packaging.
- Native host compiler separated from devkitA64 cross-build.
- SDL2 Switch host source integration and static pkg-config dependencies.
- Optional deko3d presentation: the GPU scales and presents the picture on a swapchain quad, SDL keeps input and audio. Falls back to SDL video when deko3d or uam is missing (docs/DEKO3D.md).
- ROM default at sdmc:/switch/ReccaNX/recca.nes.
- Settings path at sdmc:/switch/ReccaNX/config.ini.
- Controller and applet lifecycle delegated to SDL2's Switch backend.
- Windows launcher/build/release paths and desktop UI removed.

Not verified:
- Full devkitA64 compile/link and NRO packaging.
- Renderer, audio, controller mapping, save writes, suspend/resume, and clean exit on Switch hardware.
- The deko3d video path (written without a Switch): shader compile, picture orientation and colours, scaling, dock/undock, and its gain over SDL video.

## devkitPro notes

The Switch SDL2 build explicitly adds cyc_sdl.c, cyc_input.c, cyc_settings.c, and cyc_tcp.c. It discovers static SDL2 with pkg_check_modules(... STATIC sdl2), so transitive link metadata is included.

The devkitPro SDL2 backend owns Joy-Con/Pro Controller HID setup and calls appletMainLoop() during event pumping. Avoid a second libnx pad initialisation or applet loop. devkitPro SDL2 disables SDL filesystem support; use explicit sdmc:/switch/ReccaNX/ paths.
