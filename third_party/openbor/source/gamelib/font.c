/*
 * OpenBOR - http://www.LavaLit.com
 * -----------------------------------------------------------------------
 * Licensed under the BSD license, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2011 OpenBOR Team
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "types.h"
#include "screen.h"
#include "loadimg.h"
#include "bitmap.h"
#include "sprite.h"
#include "spriteq.h"

#define		MAX_FONTS		8
#define		FONT_LAYER		0x0FFFFFFF


typedef struct {
	s_sprite *token[256];
	int token_width[256];
	int font_loaded;
} s_font;

s_font fonts[MAX_FONTS];

int font_heights[MAX_FONTS];
int font_monowidths[MAX_FONTS];

#ifdef GNW /* GNW */
#include "gnw_image.h"
/* a font from the flash image: one block of 256 headers, the glyphs' pixels
   in flash */
static s_sprite *font_block[MAX_FONTS];
#endif

void font_unload(int which) {
	int i;

	which %= MAX_FONTS;

#ifdef GNW /* GNW */
	if(font_block[which]) {
		free(font_block[which]);
		font_block[which] = NULL;
		for(i = 0; i < 256; i++)
			fonts[which].token[i] = NULL;
	}
#endif
	for(i = 0; i < 256; i++) {
		if(fonts[which].token[i] != NULL)
			free(fonts[which].token[i]);
		fonts[which].token[i] = NULL;
	}
	fonts[which].font_loaded = 0;
}

#ifdef GNW /* GNW */
/* The glyphs openbor_mkimage cut from the font sheet as font_load does,
   named "<file>#<n>": the clip in clipl/clipt, the cell size in
   clipr/clipb. 0: the font is not (all) there. */
static int font_load_image(int which, const char *filename, int monospace) {
	const gnw_image_entry *e[256];
	const uint8_t *base = gnw_image_base();
	char name[192];
	s_sprite *hd;
	int i, tw, th;
	if(!base)
		return 0;
	for(i = 0; i < 256; i++) {
		snprintf(name, sizeof(name), "%s#%d", filename, i);
		if(!(e[i] = gnw_image_find(name)) || e[i]->pal_off)
			return 0;
	}
	if(!(hd = malloc(256 * sizeof(*hd))))
		return 0;
	font_block[which] = hd;
	tw = e[0]->clipr;
	th = e[0]->clipb;
	font_monowidths[which] = tw;
	font_heights[which] = th;
	for(i = 0; i < 256; i++) {
		hd[i].centerx = e[i]->width ? -e[i]->clipl : 0;
		hd[i].centery = e[i]->width ? -e[i]->clipt : 0;
		hd[i].width = e[i]->width;
		hd[i].height = e[i]->height;
		hd[i].pixelformat = e[i]->pixelformat;
		hd[i].mask = NULL;
		hd[i].palette = NULL;
		hd[i].data = (int *) (base + e[i]->blob_off);
		fonts[which].token[i] = &hd[i];
		fonts[which].token_width[i] = monospace ? tw : (hd[i].width + (tw / 10));
		if(fonts[which].token_width[i] <= 1)
			fonts[which].token_width[i] = tw / 3;
	}
	fonts[which].font_loaded = 1;
	return 1;
}
#endif



int font_load(int which, char *filename, char *packfile, int monospace) {
	int x, y;
	int index = 0;
	int size;
	int cx = 0, cy = 0;
	s_bitmap *bitmap = NULL;
	s_screen *screen = NULL;
	int rval = 0;
	int tw, th;

	which %= MAX_FONTS;

	font_unload(which);

#ifdef GNW /* GNW */
	if(pixelformat == PIXEL_8 && font_load_image(which, filename, monospace))
		return 1;
#endif

	if(!loadscreen(filename, packfile, NULL, pixelformat, &screen))
		goto err;
	font_monowidths[which] = tw = screen->width / 16;
	font_heights[which] = th = screen->height / 16;
	if(!(bitmap = allocbitmap(tw, th, pixelformat)))
		goto err;

	if(bitmap->palette && screen->palette)
		memcpy(bitmap->palette, screen->palette, PAL_BYTES);

	// grab tokens
	for(y = 0; y < 16; y++) {
		for(x = 0; x < 16; x++) {
			getbitmap(x * tw, y * th, tw, th, bitmap, screen);
			clipbitmap(bitmap, &cx, NULL, &cy, NULL);
			if(index > 0)
				bitmap->palette = NULL;
			size = fakey_encodesprite(bitmap);
			fonts[which].token[index] = (s_sprite *) malloc(size);
			if(!fonts[which].token[index]) {
				font_unload(which);
				goto err;
			}
			GNW_BYTES(fonts[which].token[index], sizeof(s_sprite) / 4);	/* GNW */
			encodesprite(-cx, -cy, bitmap, fonts[which].token[index]);
			fonts[which].token_width[index] =
			    monospace ? tw : (fonts[which].token[index]->width + (tw / 10));
			if(fonts[which].token_width[index] <= 1)
				fonts[which].token_width[index] = tw / 3;
			if(index > 0) {
				fonts[which].token[index]->palette = fonts[which].token[0]->palette;
				fonts[which].token[index]->pixelformat = screen->pixelformat;
			}
			++index;
		}
	}

	rval = 1;
	fonts[which].font_loaded = 1;

	err:
	freebitmap(bitmap);
	freescreen(&screen);

	return rval;
}

static char b[1024];

int font_string_width(int which, char *format, ...) {
	int w = 0;
	char *buf = b;
	va_list arglist;

	which %= MAX_FONTS;

	if(!fonts[which].font_loaded || !format)
		return 0;

	va_start(arglist, format);
	vsprintf(buf, format, arglist);
	va_end(arglist);

	while(*buf) {
		w += fonts[which].token_width[((int) (*buf)) & 0xFF];
		buf++;
	}
	return w;
}

void font_printf(int x, int y, int which, int layeroffset, char *format, ...) {
	char *buf = b;
	va_list arglist;

	which %= MAX_FONTS;

	if(!fonts[which].font_loaded)
		return;

	va_start(arglist, format);
	vsprintf(buf, format, arglist);
	va_end(arglist);

	while(*buf) {
		spriteq_add_frame(x, y, FONT_LAYER + layeroffset, fonts[which].token[((int) (*buf)) & 0xFF], NULL, 0);
		x += fonts[which].token_width[((int) (*buf)) & 0xFF];
		buf++;
	}
}


// Print to a screen rather than queueing the sprites
void screen_printf(s_screen * screen, int x, int y, int which, char *format, ...) {
	char *buf = b;
	va_list arglist;
	int ox = x;

	which %= MAX_FONTS;

	if(!fonts[which].font_loaded)
		return;

	va_start(arglist, format);
	vsprintf(buf, format, arglist);
	va_end(arglist);

	while(*buf) {
		if(*buf >= 32) {
			switch (screen->pixelformat) {
				case PIXEL_8:
					putsprite_8(x, y, 0, fonts[which].token[((int) (*buf)) & 0xFF], screen, NULL,
						    NULL);
					break;
				case PIXEL_16:
					putsprite_x8p16(x, y, 0, fonts[which].token[((int) (*buf)) & 0xFF], screen,
							NULL, NULL);
					break;
				case PIXEL_32:
					putsprite_x8p32(x, y, 0, fonts[which].token[((int) (*buf)) & 0xFF], screen,
							NULL, NULL);
					break;
			}
			x += fonts[which].token_width[((int) (*buf)) & 0xFF];
		} else if(*buf == '\n') {
			x = ox;
			y += 10;
		}
		buf++;
	}
}
