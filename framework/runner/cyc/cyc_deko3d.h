/*
 * cyc_deko3d.h — optional deko3d video path for the Switch build.
 *
 * The engine keeps drawing its picture on the CPU exactly as before. This
 * module shows that picture through deko3d instead of SDL: one texture upload
 * and one scaled, filtered quad on the GPU. SDL's Switch renderer is a
 * software renderer, so the old path spent CPU time blitting the picture up
 * to the screen size every frame; deko3d does that on the GPU (see
 * docs/DEKO3D.md).
 *
 * The module is only compiled when CMake finds deko3d and uam (the deko3d
 * shader compiler) and defines RECCA_DEKO3D. cyc_sdl.c then skips SDL video
 * and keeps SDL for input and audio. If cyc_deko3d_init() fails for any
 * reason, or the macro is not defined, the SDL video path runs as before.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Create the device, swapchain and picture texture. Returns non-zero when
 * deko3d now owns the display; 0 means the caller keeps the SDL path. */
int  cyc_deko3d_init(int picture_width, int picture_height);
void cyc_deko3d_shutdown(void);
int  cyc_deko3d_active(void);

/* The console's screen in pixels, 0 when inactive. */
void cyc_deko3d_screen_size(int *width, int *height);

/* Upload width*height ARGB8888 pixels and present them, letterboxed to keep
 * the picture's aspect. Safe to call every frame; a new picture size
 * re-creates the texture. */
void cyc_deko3d_present(const uint32_t *argb, int width, int height);

/* Nearest (0) or linear (1) sampling when the picture is scaled up. */
void cyc_deko3d_set_linear_filter(int linear);
/* Integer-only scaling when the picture fits; 0 scales fractionally. */
void cyc_deko3d_set_integer_scale(int integer);
/* Block on the display refresh (1) or present as fast as possible (0). */
void cyc_deko3d_set_vsync(int vsync);
int  cyc_deko3d_vsync(void);

#ifdef __cplusplus
}
#endif
