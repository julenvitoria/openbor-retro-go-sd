/*
 * RETRO-GO darkens what is behind its menus to 60 %. In the LCD's 256-colour
 * mode it can only do that with colours the palette has: a palette of 32 it
 * completes by itself with their darker twins, one of 256 has no room for
 * them. So for its screens the frame is drawn again in fewer colours chosen
 * for it, each of them good for two: itself and its twin.
 */
#include <string.h>
#include "gnw_pairs.h"

#define TWIN 128                        /* in map[], while working: colour k, or k + TWIN */

static uint32_t dark(uint32_t c)        /* the firmware's sum (gw_lcd.c) */
{
    return (c >> 16 & 255) * 60 / 100 << 16 | (c >> 8 & 255) * 60 / 100 << 8 | (c & 255) * 60 / 100;
}

static unsigned far(uint32_t a, uint32_t b)     /* in 16 bits */
{
    int dr = (int)(a >> 16 & 255) - (int)(b >> 16 & 255);
    int dg = (int)(a >> 8 & 255) - (int)(b >> 8 & 255);
    int db = (int)(a & 255) - (int)(b & 255);
    return (unsigned)(3 * dr * dr + 6 * dg * dg + 2 * db * db) >> 4;
}

/* each of the game's colours goes to colour k, or to its twin, if none before was nearer */
static void offer(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256], int k)
{
    uint32_t c = p->colour[k], t = dark(c);
    uint16_t *dist = p->u.work.dist;
    for (int i = 0; i < 256; i++) {
        unsigned d = far(clut[i], c);
        if (!k || d < dist[i]) { dist[i] = (uint16_t)d; map[i] = (uint8_t)k; }
        if (!k) continue;
        d = far(clut[i], t);
        if (d < dist[i]) { dist[i] = (uint16_t)d; map[i] = (uint8_t)(k + TWIN); }
    }
}

/* n colours besides black; fewer if the frame has no more. How many. */
static int pairs(gnw_pairs_t *p, int n, int turns, uint8_t map[256], const uint32_t clut[256],
                 const uint8_t *pixels, int stride, int w, int h)
{
    uint16_t *count = p->u.work.count, *dist = p->u.work.dist;
    int have = 0;
    memset(p, 0, sizeof *p);
    for (int y = 0; y < h; y += 2)              /* every other row: a count fits in 16 bits */
        for (int x = 0; x < w; x++) count[pixels[y * stride + x]]++;

    /* each time the colour the frame misses most */
    offer(p, map, clut, 0);
    while (have < n) {
        uint32_t most = 0;
        int which = 0;
        for (int i = 0; i < 256; i++) {
            uint32_t f = (uint32_t)count[i] * dist[i];
            if (f > most) { most = f; which = i; }
        }
        if (!most) return have;                 /* it has them all */
        p->colour[++have] = clut[which] & 0xFFFFFF;
        offer(p, map, clut, have);
    }
    /* there are more: each to the middle of those drawn with it or its twin */
    while (turns--) {
        for (int k = 1; k <= n; k++) {
            uint32_t sum[3] = { 0 }, all = 0, c = 0;
            for (int i = 0; i < 256; i++) {
                if ((map[i] & (TWIN - 1)) != k || !count[i]) continue;
                uint32_t s = map[i] & TWIN ? 60 : 100, f = s * count[i];
                for (int j = 0; j < 3; j++) sum[j] += f * (clut[i] >> (16 - 8 * j) & 255);
                all += s * f;
            }
            if (!all) continue;
            for (int j = 0; j < 3; j++) {
                float v = (float)sum[j] * 100.0f / (float)all + 0.5f;
                c = c << 8 | (v > 255.0f ? 255u : (uint32_t)v);
            }
            p->colour[k] = c;
        }
        for (int k = 0; k <= n; k++) offer(p, map, clut, k);
    }
    return n;
}

/* The picture the firmware keeps with each save slot (.raw) and shows in its
   launcher's "Resume game": after the pixels go the palette's first 32
   colours, no more, and the launcher draws 0..31 with them, 32..63 with
   their twins and everything else in black. A frame of ours, of 256
   colours, came out as noise. */
void gnw_photo_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                       const uint8_t *pixels, int stride, int w, int h)
{
    pairs(p, GNW_PHOTO_COLOURS - 1, 8, map, clut, pixels, stride, w, h);
    for (int i = 0; i < 256; i++)
        if (map[i] & TWIN) map[i] = (uint8_t)(map[i] - TWIN + GNW_PHOTO_COLOURS);
}

/* While RETRO-GO has something on the screen it puts its own colours in the
   palette from 64 on (seven, or nine with the battery's green and red): what
   the game drew with those came out in RETRO-GO's -- the street of Teenage
   Mutant Ninja Turtles in orange. So nothing is drawn with them then, and
   the battery's are there in any case. */
#define FW_FIRST 64
#define FW_END   73
#define GREEN    0x00FA00
#define RED      0xDE2800

static int slot(int i)                  /* the palette's i-th place that is not the firmware's nor black's */
{
    return i < FW_FIRST - 1 ? 1 + i : FW_END + i - (FW_FIRST - 1);
}

/* the menu darkens the whole frame: in pairs */
void gnw_menu_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                      const uint8_t *pixels, int stride, int w, int h)
{
    int n = pairs(p, GNW_MENU_PAIRS, 3, map, clut, pixels, stride, w, h);
    memset(p->u.palette, 0, sizeof p->u.palette);
    for (int k = 1; k <= n; k++) {
        p->u.palette[slot(2 * k - 2)] = p->colour[k];
        p->u.palette[slot(2 * k - 1)] = dark(p->colour[k]);
    }
    p->u.palette[FW_END - 2] = GREEN;
    p->u.palette[FW_END - 1] = RED;
    p->u.palette[slot(2 * GNW_MENU_PAIRS)] = dark(GREEN);
    p->u.palette[slot(2 * GNW_MENU_PAIRS + 1)] = dark(RED);
    for (int i = 0; i < 256; i++) {
        int k = map[i] & (TWIN - 1);
        map[i] = (uint8_t)(k ? slot(2 * k - (map[i] & TWIN ? 1 : 2)) : 0);
    }
}

/* The volume bar, the FPS, the battery running out: there is no time to
   spend and next to nothing to darken. The colours in RETRO-GO's places go
   to places this frame does not use, and for want of them to the nearest
   colour; all the others stay. */
bool gnw_over_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                      const uint8_t *pixels, int stride, int w, int h, bool fresh)
{
    uint8_t used[256] = { 0 };
    uint32_t *palette = p->u.palette;
    for (int y = 0; y < h; y++, pixels += stride)
        for (int x = 0; x < w; x++) used[pixels[x]] = 1;
    if (!fresh) {                               /* still so, if no place taken has come into use */
        int i = FW_FIRST;
        while (i < FW_END && (palette[map[i]] == clut[map[i]] || !used[map[i]])) i++;
        if (i == FW_END) return false;
    }
    for (int i = 0; i < 256; i++) {
        map[i] = (uint8_t)i;
        palette[i] = clut[i];
    }
    int spare = 255;
    for (int turn = 1; turn >= 0; turn--)       /* first those the frame has */
        for (int i = FW_FIRST; i < FW_END; i++) {
            if (used[i] != turn) continue;
            while (spare && (used[spare] || (spare >= FW_FIRST && spare < FW_END))) spare--;
            if (spare) {
                map[i] = (uint8_t)spare;
                palette[spare--] = clut[i];
                continue;
            }
            unsigned best = ~0u;
            for (int k = 0; k < 256; k++) {
                unsigned d = far(clut[i], palette[k]);
                if (d < best && (k < FW_FIRST || k >= FW_END)) { best = d; map[i] = (uint8_t)k; }
            }
        }
    palette[FW_END - 2] = GREEN;
    palette[FW_END - 1] = RED;
    return true;
}
