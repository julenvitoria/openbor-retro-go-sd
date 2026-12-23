/* The game's colours for RETRO-GO's own screens (gnw_pairs.c). */
#ifndef GNW_PAIRS_H
#define GNW_PAIRS_H
#include <stdbool.h>
#include <stdint.h>

#define GNW_PHOTO_COLOURS 32            /* the palette kept with a save slot's picture */
#define GNW_MENU_PAIRS    122

typedef struct {
    uint32_t colour[1 + GNW_MENU_PAIRS];        /* 0xRRGGBB, 0 is black */
    union {
        struct { uint16_t count[256], dist[256]; } work;
        uint32_t palette[256];
    } u;
} gnw_pairs_t;

/* A frame of w x h (a row every `stride` bytes) with the palette clut
   (0xRRGGBB): the palette to give the LCD, and in map[] the number in it for
   each of the frame's colours.
   The picture kept with a save slot: colour[], 32 of them. */
void gnw_photo_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                       const uint8_t *pixels, int stride, int w, int h);
/* The game stopped behind RETRO-GO's menu: u.palette[], all 256. */
void gnw_menu_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                      const uint8_t *pixels, int stride, int w, int h);
/* The game going on with something of RETRO-GO's over it: u.palette[] too.
   For every frame; `fresh` if clut or p are not those of the frame before.
   False: the palette is still the same. */
bool gnw_over_palette(gnw_pairs_t *p, uint8_t map[256], const uint32_t clut[256],
                      const uint8_t *pixels, int stride, int w, int h, bool fresh);
#endif
