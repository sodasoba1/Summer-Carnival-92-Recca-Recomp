/*
 * cyc_sprites.c - the sprites the console's eight-per-line limit drops
 * (cyc_sprites.h).
 *
 * For each visible line the PPU drew at most eight sprites: the ones it found
 * first in OAM. Everything further down OAM that is in range was loaded into
 * no output unit and never drawn, so a busy screen flickers. This pass finds
 * those lines and draws the dropped sprites where the eight did not put a
 * pixel: behind the eight (they are later in OAM order, and earlier slots win
 * the pixel), and in front of the background unless the dropped sprite's own
 * background-priority bit says behind.
 *
 * The machine is not touched. Sprite evaluation, secondary OAM, the sprite-0
 * hit and the overflow flag are exactly as the console behaves, so save
 * states, hashes and the accuracy tests see the same machine.
 */
#include "cyc_sprites.h"

#include "cyc_render.h"
#include "hw_internal.h"

#include <string.h>

#define W 256
#define H 240

static bool     s_on;
static uint32_t s_buf[W * H];      /* the picture with the dropped sprites */

void cyc_sprites_set_remove_limit(bool on) { s_on = on; }
bool cyc_sprites_remove_limit(void) { return s_on; }

typedef struct {
    int     x;          /* OAM X: its first of eight columns */
    uint8_t attr;       /* palette, flips, background priority */
    uint8_t lo, hi;     /* the pattern row this line shows */
} Sprite;

/* The sprites in range of visible line y, in OAM order (the order the
 * console's own priority uses). At most 64. */
static int line_sprites(int y, Sprite out[64])
{
    if (!(cyc_render_line_mask(y) & 0x10)) return 0;   /* sprites hidden here */
    const uint8_t *oam = cyc_render_oam();
    bool tall = cyc_render_line_sprite16(y);
    int rows = tall ? 16 : 8;
    uint16_t table = cyc_render_line_sprite_table(y);
    int n = 0;
    for (unsigned slot = 0; slot < 64; ++slot) {
        const uint8_t *o = &oam[slot * 4];
        if (o[0] >= 0xEF) continue;                    /* Y off the screen */
        int row = y - (o[0] + 1);
        if (row < 0 || row >= rows) continue;
        /* 8x16: tile bit 0 picks the table, rows 8-15 are the next tile. */
        uint16_t pattern = tall
            ? (uint16_t)(((o[1] & 1) ? 0x1000 : 0) + (o[1] & 0xFE) * 16 + (row >= 8 ? 16 : 0))
            : (uint16_t)(table + o[1] * 16);
        Sprite *s = &out[n++];
        s->x = o[3];
        s->attr = (uint8_t)o[2];
        s->lo = cyc_render_chr((uint16_t)(pattern + (row & 7)));
        s->hi = cyc_render_chr((uint16_t)(pattern + (row & 7) + 8));
    }
    return n;
}

/* Column c (0-7) of the sprite's eight: one of the four colours, 0 for none. */
static int sprite_pixel(const Sprite *s, int c)
{
    int bit = (s->attr & 0x40) ? c : 7 - c;            /* horizontal flip */
    return ((s->lo >> bit) & 1) | (((s->hi >> bit) & 1) << 1);
}

/* Its colour as the PPU would show it here: the line's greyscale and emphasis. */
static uint32_t sprite_color(const Sprite *s, int v, uint8_t mask)
{
    unsigned entry = 16 + (s->attr & 3) * 4 + (unsigned)v;
    unsigned colour = cyc_render_palette((int)entry);
    if (mask & 0x01) colour &= 0x30;
    return hw_palette_argb[colour | (unsigned)(mask >> 5) << 6];
}

/* One crowded line: mark what the console's own eight show, then draw the
 * dropped ones, last in OAM order first so an earlier slot can cover them. */
static void draw_line(uint32_t *dst, int y, const Sprite *list, int n)
{
    uint8_t mask = cyc_render_line_mask(y);
    bool hide_left = (mask & 0x04) == 0;               /* sprites in the left 8 columns */
    const uint8_t *bg = hw_frame_bg + (size_t)y * W;
    bool taken[W];
    memset(taken, 0, sizeof(taken));

    for (int i = 0; i < 8; ++i) {
        const Sprite *s = &list[i];
        for (int c = 0; c < 8; ++c) {
            int px = s->x + c;
            if (px < 0 || px >= W || (hide_left && px < 8) || !sprite_pixel(s, c)) continue;
            taken[px] = true;
        }
    }
    uint32_t *row = dst + (size_t)y * W;
    for (int i = n - 1; i >= 8; --i) {
        const Sprite *s = &list[i];
        for (int c = 0; c < 8; ++c) {
            int px = s->x + c;
            if (px < 0 || px >= W || (hide_left && px < 8) || taken[px]) continue;
            int v = sprite_pixel(s, c);
            if (!v || ((s->attr & 0x20) && bg[px])) continue;
            row[px] = sprite_color(s, v, mask);
            taken[px] = true;
        }
    }
}

const uint32_t *cyc_sprites_overlay(const uint32_t *native)
{
    if (!s_on || !native) return native;

    /* Which lines hold more sprites in range than the console draws. Most
     * lines hold none, and most frames have no line over the limit at all. */
    uint8_t count[H];
    memset(count, 0, sizeof(count));
    const uint8_t *oam = cyc_render_oam();
    for (unsigned slot = 0; slot < 64; ++slot) {
        const uint8_t *o = &oam[slot * 4];
        if (o[0] >= 0xEF) continue;
        int first = o[0] + 1;
        for (int y = first; y < first + 16 && y < H; ++y) {
            if (!(cyc_render_line_mask(y) & 0x10)) continue;        /* sprites hidden */
            if (y - first >= 8 && !cyc_render_line_sprite16(y)) continue;
            if (count[y] < 255) count[y]++;
        }
    }
    bool any = false;
    for (int y = 0; y < H && !any; ++y) any = count[y] > 8;
    if (!any) return native;

    memcpy(s_buf, native, sizeof(s_buf));
    for (int y = 0; y < H; ++y) {
        if (count[y] <= 8) continue;
        Sprite list[64];
        int n = line_sprites(y, list);
        if (n > 8) draw_line(s_buf, y, list, n);
    }
    return s_buf;
}
