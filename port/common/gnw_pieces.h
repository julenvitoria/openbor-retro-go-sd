/* Between gnw_image.c (the lookup) and gnw_pieces.c (an image in pieces) */
#ifndef GNW_PIECES_H
#define GNW_PIECES_H

#include "gnw_image.h"

int gnw_image_index(const uint8_t *image, uint32_t have);
int gnw_image_same(const char *a, const char *b);       /* two names, whatever their case and slashes */
const uint8_t *gnw_pieces_find(uint32_t off);
int gnw_pieces_have(const void *p);

#endif
