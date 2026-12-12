/*
 * cyc_sprites.h - the sprites the console's eight-per-line limit drops
 * (config.ini [Display] RemoveSpriteLimit, off by default).
 *
 * The console draws at most eight sprites on a scanline. Every sprite further
 * down OAM that is also in range is never drawn, which is why a busy NES
 * screen flickers: the game has to alternate them from frame to frame. With
 * this option on, the dropped sprites are drawn into the presented picture.
 *
 * It is a drawing pass over the finished frame, not a change to the machine.
 * Sprite evaluation, secondary OAM, the sprite-0 hit and the overflow flag stay
 * exactly as the console behaves, so save states, hashes and the accuracy
 * tests keep seeing the same machine, and switching the option on and off
 * never changes what the game does.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void cyc_sprites_set_remove_limit(bool on);
bool cyc_sprites_remove_limit(void);

/* `native` is the machine's 256x240 ARGB picture (cyc_frame_argb()). Returns
 * `native` itself when the option is off or no line drops a sprite, else an
 * internal copy with the dropped sprites drawn. */
const uint32_t *cyc_sprites_overlay(const uint32_t *native);

#ifdef __cplusplus
}
#endif
