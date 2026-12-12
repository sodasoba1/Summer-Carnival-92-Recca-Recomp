# deko3d video on the Switch

ReccaNX can show its picture through deko3d instead of SDL. This page says what
moves to the GPU, how to build it, and what is still unverified.

## What moves to the GPU

The engine draws each frame on the CPU into an ARGB8888 buffer: 256x240 pixels,
or wider with widescreen margins. That part does not change. What changes is
how those pixels reach the screen.

- Before: `SDL_UpdateTexture` copied the buffer into a texture, and
  `SDL_RenderCopy` scaled it to the window. SDL's Switch renderer is a software
  renderer, so the CPU did the whole-screen scale (1280x720 or 1920x1080) every
  frame, plus the copies around it.
- Now: the picture is copied into a pitch-linear deko3d texture, and one quad is
  drawn on the GPU, scaled, filtered and letterboxed. The console's swapchain
  presents it with vsync. The CPU writes one buffer and no more.

Rendering the NES tiles and sprites on the GPU is a much larger change and is
not part of this. The emulated console behaves exactly as before.

## Build

Packages (both are in devkitPro's `switch-dev` group):

~~~sh
dkp-pacman -S --needed deko3d uam
~~~

`deko3d` supplies the library and headers, `uam` compiles the two shaders.

~~~sh
bash tools/build-switch.sh "/path/to/Recca.nes"
~~~

CMake option: `RECCA_DEKO3D` (default `ON`). Turn it off to force the SDL path:

~~~sh
cmake -S . -B build-switch -DRECCA_DEKO3D=OFF ...
~~~

If `libdeko3d.a`, `deko3d.h` or `uam` is missing, configure prints

~~~
ReccaRecomp: deko3d video unavailable (dkp-pacman -S deko3d uam); using SDL video
~~~

and the build continues with SDL video. A missing package cannot break the
build.

## Fall back to SDL video without a new build

`config.ini` on the SD card (`sdmc:/switch/ReccaNX/config.ini`) has a switch for
this:

~~~ini
[Display]
ForceSdlVideo = 1
~~~

Start the game again and it presents through SDL, even though the build has
deko3d in it. Set it back to `0` for the GPU path. The game logs which path it
took:

~~~
video: SDL path forced by config.ini (ForceSdlVideo = 1)
video: deko3d did not start; keeping SDL video
deko3d: 256x240 picture on a 1280x720 handheld screen
~~~

The settings file is rewritten when the game exits, so both keys appear in it
after the first run. A build without deko3d ignores `ForceSdlVideo`; it always
uses SDL video.

## Files

- `framework/runner/cyc/cyc_deko3d.c` — device, swapchain, picture texture,
  quad, present.
- `framework/runner/cyc/cyc_deko3d.h` — the small interface `cyc_sdl.c` calls.
- `framework/runner/cyc/deko3d/picture_vsh.glsl`,
  `framework/runner/cyc/deko3d/picture_fsh.glsl` — the quad shaders.
- `framework/tools/cyc/dksh_to_header.py` — turns the compiled `.dksh` modules into a C
  header, so no romfs is needed.
- `framework/runner/cyc/cyc_sdl.c` — starts deko3d before SDL, and keeps SDL
  for input and audio only.

## How it behaves

- On start, the game logs one line to stderr:
  `deko3d: 256x240 picture on a 1280x720 handheld screen`.
- Handheld uses a 1280x720 window, docked uses 1920x1080. The game follows a
  dock/undock about once a second.
- `linear_filter`, `integer_scale` and `vsync` in `config.ini` keep their
  meaning. Fast-forward and `--uncapped` present without vsync.
- Headless runs (`--hidden`) and builds with the SDL-drawn runtime menu
  (`CYC_WITH_RECOMP_UI`) keep the SDL video path.
- A failed start returns to SDL video before any window is created.

## Measure it

Run the same ROM twice, once for each presenter, and compare the benchmark line
that `--uncapped` prints:

~~~sh
# deko3d (default build)
recca.nro --uncapped --exit-after 600
# SDL video
# rebuild with -DRECCA_DEKO3D=OFF and run the same command
~~~

The line `window benchmark: ... fps=...` reports frames per second with pacing
off. A higher number means the CPU has more time left for the emulated console.

## Not verified

This code was written without a devkitPro toolchain and without a Switch, so it
has **not** been compiled for AArch64 or run on hardware. Check these on a real
console before you depend on it:

- [ ] devkitA64 configure, compile and link with deko3d enabled.
- [ ] `uam` compiles both shaders.
- [ ] Picture appears, right way up, correct colours.
- [ ] Scaling and letterboxing look right at 16:15, 16:9 and 32:9 widths.
- [ ] Nearest and linear filtering.
- [ ] Vsync and fast-forward.
- [ ] Dock and undock.
- [ ] Audio and controller input still work (SDL owns both).
- [ ] `ForceSdlVideo = 1` in config.ini really presents through SDL.
- [ ] Clean exit to the Homebrew Menu.
- [ ] Benchmark comparison, SDL video against deko3d.
