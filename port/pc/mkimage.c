/*
 * openbor_mkimage: encode a pack's sprites into a flash sprite image
 * (port/common/gnw_image.h) with the engine's own loadbitmap(),
 * clipbitmap() and encodesprite(), so the bytes are the ones loadsprite()
 * would have made on the console (the line table is int: 4 bytes on both).
 *
 * usage: openbor_mkimage <pack> <out.gnw> [-x prefix]...
 *   -x data/scenes/   leave out names starting with a prefix (repeatable)
 *
 * Only PIXEL_8 sprites (what an 8-bit mod loads); anything else is left to
 * the engine, which decodes into RAM when a name is not in the image.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "gnwport.h"
#include "types.h"
#include "bitmap.h"
#include "loadimg.h"
#include "sprite.h"
#include "packfile.h"
#include "gnw_image.h"

typedef struct {
	char *name;
	uint32_t hash;
	gnw_image_entry e;
	uint8_t *blob;
	uint8_t *pal;
	uint32_t pal_size;
} item_t;

static int cmp_item(const void *a, const void *b) {
	const item_t *x = a, *y = b;
	if(x->hash != y->hash)
		return x->hash < y->hash ? -1 : 1;
	return strcmp(x->name, y->name);
}

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t) p[3] << 24; }

static int is_image(const char *n) {
	const char *d = strrchr(n, '.');
	return d && (!strcmp(d, ".gif") || !strcmp(d, ".pcx") || !strcmp(d, ".bmp") || !strcmp(d, ".png"));
}

int main(int argc, char **argv) {
	const char *excl[16];
	int nexcl = 0, i;
	FILE *f;
	uint8_t *pak;
	long paksize;
	uint32_t p;
	item_t *items = NULL;
	int nitems = 0, cap = 0;
	uint64_t blob_total = 0;

	if(argc < 3) {
		fprintf(stderr, "usage: %s <pack> <out.gnw> [-x prefix]...\n", argv[0]);
		return 1;
	}
	for(i = 3; i + 1 < argc; i += 2)
		if(!strcmp(argv[i], "-x") && nexcl < 16)
			excl[nexcl++] = argv[i + 1];

	f = fopen(argv[1], "rb");
	if(!f) {
		perror(argv[1]);
		return 1;
	}
	fseek(f, 0, SEEK_END);
	paksize = ftell(f);
	fseek(f, 0, SEEK_SET);
	pak = malloc(paksize);
	if(!pak || fread(pak, 1, paksize, f) != (size_t) paksize)
		return 1;
	fclose(f);
	if(memcmp(pak, "PACK", 4)) {
		fprintf(stderr, "not a PACK file\n");
		return 1;
	}

	snprintf(packfile, sizeof(packfile), "%s", argv[1]);
	packfile_mode(0);
	screenformat = PIXEL_8;
	pixelformat = PIXEL_8;

	for(p = rd32(pak + paksize - 4); p + 12 <= (uint32_t) paksize - 4;) {
		uint32_t len = rd32(pak + p);
		char name[96];
		s_bitmap *bmp;
		int l, r, t, b, k, skip = 0;
		unsigned size;
		s_sprite *spr;
		item_t *it;
		if(!len)
			break;
		snprintf(name, sizeof(name), "%s", (const char *) pak + p + 12);
		p += len;
		for(k = 0; name[k]; k++)
			if(name[k] == '\\')
				name[k] = '/';
			else if(name[k] >= 'A' && name[k] <= 'Z')
				name[k] += 32;
		if(!is_image(name))
			continue;
		for(k = 0; k < nexcl; k++)
			if(!strncmp(name, excl[k], strlen(excl[k])))
				skip = 1;
		if(skip)
			continue;
		bmp = loadbitmap(name, packfile, PIXEL_8);
		if(!bmp) {
			fprintf(stderr, "skip (cannot load): %s\n", name);
			continue;
		}
		clipbitmap(bmp, &l, &r, &t, &b);
		size = fakey_encodesprite(bmp);
		spr = calloc(1, size + 16);
		encodesprite(0, 0, bmp, spr);

		if(nitems == cap) {
			cap = cap ? cap * 2 : 256;
			items = realloc(items, cap * sizeof(*items));
		}
		it = &items[nitems++];
		memset(it, 0, sizeof(*it));
		it->name = strdup(name);
		it->hash = gnw_image_hash(name);
		it->e.hash = it->hash;
		it->e.clipl = l;
		it->e.clipr = r;
		it->e.clipt = t;
		it->e.clipb = b;
		it->e.width = spr->width;
		it->e.height = spr->height;
		it->e.pixelformat = PIXEL_8;
		if(spr->palette) {      /* PIXEL_8 bitmaps carry none; never seen */
			fprintf(stderr, "skip (has a palette): %s\n", name);
			free(it->name);
			nitems--;
			free(spr);
			freebitmap(bmp);
			continue;
		}
		if(spr->width && spr->height) {
			/* encodesprite returns (end of RLE - sprite) + ANYNUMBER when
			   there is no palette */
			it->e.blob_size = size - ANYNUMBER - sizeof(s_sprite);
			it->blob = malloc(it->e.blob_size);
			memcpy(it->blob, spr->data, it->e.blob_size);
		}
		blob_total += it->e.blob_size + it->pal_size;
		free(spr);
		freebitmap(bmp);
	}

	qsort(items, nitems, sizeof(*items), cmp_item);
	{
		gnw_image_header hd;
		uint32_t names_off = sizeof(hd) + nitems * sizeof(gnw_image_entry), off = names_off;
		uint8_t zero[4] = { 0 };
		for(i = 0; i < nitems; i++) {
			items[i].e.name_off = off;
			off += strlen(items[i].name) + 1;
		}
		for(i = 0; i < nitems; i++) {
			off = (off + 3) & ~3u;
			items[i].e.blob_off = off;
			off += items[i].e.blob_size;
			if(items[i].pal) {
				off = (off + 3) & ~3u;
				items[i].e.pal_off = off;
				off += items[i].pal_size;
			}
		}
		memset(&hd, 0, sizeof(hd));
		hd.magic = GNW_IMAGE_MAGIC;
		hd.version = GNW_IMAGE_VERSION;
		hd.count = nitems;
		hd.file_size = (off + 3) & ~3u;
		hd.pack_size = (uint32_t) paksize;
		f = fopen(argv[2], "wb");
		if(!f) {
			perror(argv[2]);
			return 1;
		}
		fwrite(&hd, sizeof(hd), 1, f);
		for(i = 0; i < nitems; i++)
			fwrite(&items[i].e, sizeof(gnw_image_entry), 1, f);
		for(i = 0; i < nitems; i++)
			fwrite(items[i].name, strlen(items[i].name) + 1, 1, f);
		for(i = 0; i < nitems; i++) {
			long pos = ftell(f);
			fwrite(zero, 1, (items[i].e.blob_off - pos), f);
			fwrite(items[i].blob, 1, items[i].e.blob_size, f);
			if(items[i].pal) {
				pos = ftell(f);
				fwrite(zero, 1, (items[i].e.pal_off - pos), f);
				fwrite(items[i].pal, 1, items[i].pal_size, f);
			}
		}
		fwrite(zero, 1, hd.file_size - ftell(f), f);
		fclose(f);
		printf("%d sprites, %llu bytes of sprite data, image %u bytes\n", nitems,
		       (unsigned long long) blob_total, hd.file_size);
	}
	return 0;
}
