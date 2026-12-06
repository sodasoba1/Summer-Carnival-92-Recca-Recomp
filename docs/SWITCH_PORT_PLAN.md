# Nintendo Switch port — working plan

## Repository boundary

- Work on the `switch-port` branch of this repository.
- Keep `main` unchanged.
- The following repositories are read-only references. Do not create branches, commits, tags, releases, workflow runs, or file changes in them:
  - `sodasoba1/gradius-rebirth-recomp`
  - `sodasoba1/contra-rebirth-recomp-switch`
  - `sodasoba1/castlevania-rebirth-recomp-switch`

## Source architecture (verified)

This project is a native NES recompilation using NESRecomp's cycle-accurate 6502 backend. It is not a Wii/PowerPC recompilation. The game target is generated from a user-supplied, legally obtained Recca NES ROM by `tools/cyc/prepare_project.py`, then compiled with the C runtime in `framework/runner/cyc`.

The existing window/audio host is `framework/runner/cyc/cyc_sdl.c`. It uses SDL2 video, an SDL streaming texture/renderer, SDL audio, and SDL GameController input. The Switch port should preserve this NES machine/runtime and adapt the host/build layer; it must not transplant the Wii PowerPC guest-memory or GX runtime.

## Switch reference findings

The three read-only ReBirth projects establish a working devkitPro/devkitA64 + libnx NRO packaging pattern:
- CMake toolchain: `$DEVKITPRO/cmake/Switch.cmake`
- Switch SDL2 portlib, Mesa/EGL where needed, libnx
- `nacptool` + `elf2nro` for NRO/NACP output
- GitHub Actions container: `devkitpro/devkita64:latest`
- SD-card layout under `switch/<title-folder>/`

The ReBirth OpenGL/GX renderer, PowerPC memory mapping, IOS/WAD loader, and Wii-specific HLE are not applicable to this NES runtime.

## Build constraint

Cross-compiling cannot run the NESRecomp host compiler. Build the host `NESRecomp` executable natively first, then configure the Switch build with `NESRECOMP_HOST_COMPILER` pointing to that executable and `NESRECOMP_ROM` pointing to the user's own Recca ROM. Code generation runs during CMake configure. Do not put a ROM, generated ROM-derived game translation unit, or ROM-derived executable in this repository or CI artifacts.

The upstream project documents NESRecomp under PolyForm Noncommercial 1.0.0; the Switch port must preserve that noncommercial restriction and all third-party notices.

## Definition of done

1. Switch-specific CMake path that leaves the existing Windows build intact.
2. Host compiler + user-ROM generation flow documented and repeatable.
3. SDL2/libnx Switch host builds into a valid `.nro`.
4. Correct SD-card packaging, controller input, audio, video, saves/settings, and clean exit.
5. Build and runtime smoke-tested on actual Switch hardware; report any untested features explicitly.

No ReBirth reference repository may be modified at any stage.

## Current implementation snapshot

Implemented on `switch-port`:
- Switch-specific NRO/NACP packaging in the top-level CMake project.
- Cross-build handoff to a separately built native `NESRecomp` host compiler.
- Switch SDL2 portlib include/link setup in the cycle host CMake.
- Runtime ROM default at `recca.nes` beside the NRO, with explicit argv paths taking precedence.
- Switch settings path beside the NRO.
- Direct libnx Npad input mapped into the existing SDL controller input model.
- Switch applet lifecycle polling.
- Local build script and ROM-free installation/build documentation.

Not yet verified:
- A full devkitA64 compile/link, because this session has no user-supplied Recca ROM for the mandatory configure-time code generation.
- Runtime SDL2 renderer/audio, save writes, controller mapping and clean exit on actual Switch hardware.
- Final NRO packaging/install test.

The current changes are isolated to this repository's `switch-port` branch. The three ReBirth reference repositories remain read-only.
