/*
 * openbor_mkimage: encode a pack's sprites into a flash sprite image
 * (port/common/gnw_image.h) with the engine's own loadbitmap(),
 * clipbitmap() and encodesprite(), so the bytes are the ones loadsprite()
 * would have made on the console (the line table is int: 4 bytes on both).
 *
 * usage: openbor_mkimage <pack> <out.gnw> [-t] [-x prefix]...
 *   -x data/scenes/   leave out names starting with a prefix (repeatable)
 *
 * Only PIXEL_8 sprites (what an 8-bit mod loads); anything else is left to
 * the engine, which decodes into RAM when a name is not in the image.
 * Every file of the pack goes in the image's pack directory (-x included);
 * .wav and .txt files are also kept whole in the image: the engine plays
 * the sounds from there instead of loading them into RAM, and reads the
 * text (models, levels) from there instead of the SD card.
 *
 * Backgrounds are also kept as screens (gnw_image.h): the images directly
 * in data/bgs/ (title, select, hiscore...) and those a .txt names in a
 * background, loadingbg, bglayer or fglayer line (layers with transparency or alpha
 * are sprites: one named both ways is kept twice). The engine draws them from
 * the flash.
 * And each remap a .txt names, as its colour map (load_colourmap()).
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
#include "screen.h"
#include "data.h"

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

typedef struct {
	char *name;
	uint32_t order;         /* position in the pack: the first duplicate wins */
	int whole;              /* keep its bytes in the image */
	gnw_pack_entry e;
} dirent_t;

/* kept whole in the image: sounds (soundmix.c plays them from there) and
   text (packfile.c reads it from there: models and levels load without the
   SD card's seeks) */
static int keep_whole(const char *n) {
	size_t l = strlen(n);
	return l > 4 && (!strcasecmp(n + l - 4, ".wav") || !strcasecmp(n + l - 4, ".txt"));
}

static int cmp_dir(const void *a, const void *b) {
	const dirent_t *x = a, *y = b;
	int c;
	if(x->e.hash != y->e.hash)
		return x->e.hash < y->e.hash ? -1 : 1;
	if((c = strcmp(x->name, y->name)))
		return c;
	return x->order < y->order ? -1 : x->order > y->order;
}

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t) p[3] << 24; }

/* lower case, '/' */
static void norm(char *n) {
	for(; *n; n++)
		if(*n == '\\')
			*n = '/';
		else if(*n >= 'A' && *n <= 'Z')
			*n += 32;
}

#define MAX_REMAPS 512
#ifndef MAX_PAL_SIZE
#define MAX_PAL_SIZE 1024       /* openbor.h: a colour map is MAX_PAL_SIZE / 4 bytes */
#endif
static char *remaps[MAX_REMAPS];  /* "%image1|image2" */
static int nremaps;

#define MAX_SCREENS 512
static char *screens[MAX_SCREENS];
static int nscreens;

/* a background name as a level gives it: extension as openimage() tries */
static int find_ext(const char *name, char **lnames, int n, char full[160]) {
	static const char *ext[] = { ".gif", ".bmp", ".pcx", ".png" };
	char buf[160];
	const char *dot;
	int i, k;
	snprintf(buf, sizeof(buf) - 5, "%s", name);
	norm(buf);
	dot = strrchr(buf, '.');
	for(k = (dot && dot == buf + strlen(buf) - 4) ? -1 : 0; k < 4; k++) {
		snprintf(full, 160, "%s%s", buf, k < 0 ? "" : ext[k]);
		for(i = 0; i < n; i++)
			if(!strcmp(lnames[i], full))
				return 1;
	}
	return 0;
}

static void add_screen(const char *name, char **lnames, int n) {
	char full[160];
	int i;
	if(!find_ext(name, lnames, n, full))
		return;
	for(i = 0; i < nscreens; i++)
		if(!strcmp(screens[i], full))
			return;
	if(nscreens < MAX_SCREENS)
		screens[nscreens++] = strdup(full);
}

/* images also loaded as sprites (a level's panel and frontpanel, a
   character's frame): kept as a sprite even when they are a background too
   (Double Dragon 3 gives the same GIF to both, A Tale of Vengeance has a
   character that is the background) */
static char **panels;
static int npanels, panels_cap;

static void add_panel(const char *name) {
	char buf[160];
	int i;
	if(!strcasecmp(name, "none"))
		return;
	snprintf(buf, sizeof(buf), "%s", name);
	norm(buf);
	for(i = npanels - 1; i >= 0; i--)
		if(!strcmp(panels[i], buf))
			return;
	if(npanels == panels_cap)
		panels = realloc(panels, (panels_cap = panels_cap ? panels_cap * 2 : 512) * sizeof(*panels));
	panels[npanels++] = strdup(buf);
}

static int is_panel(const char *name) {
	int i;
	for(i = 0; i < npanels; i++)
		if(!strcmp(panels[i], name))
			return 1;
	return 0;
}

/* the background, loadingbg, bglayer and fglayer lines of a text file */
static void scan_text(const uint8_t *t, uint32_t size, char **lnames, int n) {
	uint32_t i = 0;
	while(i < size) {
		char line[512], *tok[16];
		int l = 0, nt = 0;
		char *q;
		while(i < size && t[i] != '\n') {
			if(l < (int) sizeof(line) - 1)
				line[l++] = t[i];
			i++;
		}
		i++;
		line[l] = 0;
		if((q = strchr(line, '#')))
			*q = 0;
		for(q = strtok(line, " \t\r"); q && nt < 16; q = strtok(NULL, " \t\r"))
			tok[nt++] = q;
		if(nt < 2)
			continue;
		if((!strcasecmp(tok[0], "bglayer") && ((nt > 10 && atoi(tok[10])) || (nt > 11 && atoi(tok[11]))))
		   || (!strcasecmp(tok[0], "fglayer") && ((nt > 11 && atoi(tok[11])) || (nt > 12 && atoi(tok[12]))))) {
			char full[160];		/* a sprite, though another line may want it whole (Hyper Duel) */
			if(find_ext(tok[1], lnames, n, full))
				add_panel(full);
			continue;
		}
		if(!strcasecmp(tok[0], "background") || !strcasecmp(tok[0], "loadingbg") || !strcasecmp(tok[0], "bglayer") || !strcasecmp(tok[0], "fglayer"))
			add_screen(tok[1], lnames, n);
		if(!strcasecmp(tok[0], "panel") || !strcasecmp(tok[0], "frontpanel")) {
			int k;
			for(k = 1; k < nt; k++)
				add_panel(tok[k]);
		}
		if(!strcasecmp(tok[0], "frame"))
			add_panel(tok[1]);
		if(!strcasecmp(tok[0], "remap") && nt >= 3 && nremaps < MAX_REMAPS) {
			char key[264];
			int k;
			snprintf(key, sizeof(key), "%%%s|%s", tok[1], tok[2]);
			norm(key);
			for(k = 0; k < nremaps && strcmp(remaps[k], key); k++) ;
			if(k == nremaps)
				remaps[nremaps++] = strdup(key);
		}
	}
}

/* -t: the blend tables of the levels' palettes, from data/levels.txt's
   blendfx or, without it, the alphas any text asks for; what is not found
   here the engine makes in RAM as always */
#define MAX_PALETTES 1024
static unsigned char palettes[MAX_PALETTES][768];
static int npalettes, tables_wanted, blend_used[MAX_BLENDINGS];
int load_palette(unsigned char *palette, char *filename);
int create_blending_tables(unsigned char *palette, unsigned char *tables[], int usemap[]);

static void add_palette(const unsigned char *p) {
	int i;
	for(i = 0; i < npalettes; i++)
		if(!memcmp(palettes[i], p, 768))
			return;
	if(npalettes < MAX_PALETTES)
		memcpy(palettes[npalettes++], p, 768);
}

/* a background's: the engine puts data/pal.act's first 128 colours over it
   (standard_palette()), and not over those of a level's "palette" lines */
static void add_background_palette(const unsigned char *p) {
	static unsigned char std[768];
	static int own = -1;
	unsigned char pal[768];
	if(own < 0)
		own = load_palette(std, "data/pal.act");
	memcpy(pal, p, 768);
	if(own)
		memcpy(pal, std, 384);
	add_palette(pal);
}

static void scan_blends(const char *name, const uint8_t *t, uint32_t size) {
	static int is_set;
	uint32_t i = 0;
	while(i < size) {
		char line[512], *tok[16], *q;
		int l = 0, nt = 0, n = 0, k;
		while(i < size && t[i] != '\n') {
			if(l < (int) sizeof(line) - 1)
				line[l++] = t[i];
			i++;
		}
		i++;
		line[l] = 0;
		if((q = strchr(line, '#')))
			*q = 0;
		for(q = strtok(line, " \t\r"); q && nt < 16; q = strtok(NULL, " \t\r"))
			tok[nt++] = q;
		if(nt < 2)
			continue;
		if(!strcmp(name, "data/levels.txt") && !strcasecmp(tok[0], "blendfx")) {
			is_set = 1;
			for(k = 0; k < MAX_BLENDINGS; k++)
				blend_used[k] = k + 1 < nt && atoi(tok[k + 1]);
		}
		if(!strcasecmp(tok[0], "palette") && strchr(tok[1], '.')) {
			unsigned char pal[768];
			if(load_palette(pal, tok[1]))
				add_palette(pal);
			for(k = 0; k < MAX_BLENDINGS && k + 2 < nt; k++)
				if(atoi(tok[k + 2]))
					blend_used[k] = 1;
		}
		if(!strcasecmp(tok[0], "alpha") || !strcasecmp(tok[0], "shadowalpha"))
			n = atoi(tok[1]);
		else if(!strcasecmp(tok[0], "bglayer") && nt > 11)
			n = atoi(tok[11]);
		else if(!strcasecmp(tok[0], "fglayer") && nt > 12)
			n = atoi(tok[12]);
		if(!is_set && n > 0 && n <= MAX_BLENDINGS)
			blend_used[n - 1] = 1;
	}
}

static int is_image(const char *n) {
	const char *d = strrchr(n, '.');
	return d && (!strcmp(d, ".gif") || !strcmp(d, ".pcx") || !strcmp(d, ".bmp") || !strcmp(d, ".png"));
}

/* every malloc of this tool comes cleared (linked with --wrap=malloc): a GIF cut
   short leaves its last pixels as they were, and the same pack must always give
   the same image */
void *__wrap_malloc(size_t n) {
	return calloc(1, n);
}

/* a part of the pack, to free(): it can be bigger than the memory at hand */
static FILE *packf;
static uint8_t *part(uint32_t start, uint32_t size) {
	uint8_t *p = malloc(size + 1);
	if(!p || fseek(packf, start, SEEK_SET) || fread(p, 1, size, packf) != size) {
		fprintf(stderr, "cannot read the pack\n");
		exit(1);
	}
	return p;
}

int main(int argc, char **argv) {
	const char *excl[64];
	int nexcl = 0, i;
	FILE *f;
	uint8_t *pak;
	long paksize;
	uint32_t tsize;
	uint32_t p;
	item_t *items = NULL;
	int nitems = 0, cap = 0;
	uint64_t blob_total = 0;
	dirent_t *dirs = NULL;
	int ndirs = 0, dcap = 0;
	uint64_t whole_total = 0;
	int nfonts = 0, nscreens_done = 0, nremaps_done = 0, ntables = 0;

	if(argc < 3) {
		fprintf(stderr, "usage: %s <pack> <out.gnw> [-t] [-x prefix]...\n", argv[0]);
		return 1;
	}
	for(i = 3; i < argc; i++)
		if(!strcmp(argv[i], "-t"))
			tables_wanted = 1;
		else if(!strcmp(argv[i], "-x") && i + 1 < argc) {
			if(nexcl == (int) (sizeof(excl) / sizeof(excl[0]))) {
				fprintf(stderr, "too many -x\n");
				return 1;
			}
			excl[nexcl++] = argv[++i];
		}

	packf = fopen(argv[1], "rb");
	if(!packf) {
		perror(argv[1]);
		return 1;
	}
	fseek(packf, 0, SEEK_END);
	paksize = ftell(packf);
	if(paksize < 12 || memcmp(part(0, 4), "PACK", 4)) {
		fprintf(stderr, "not a PACK file\n");
		return 1;
	}

	snprintf(packfile, sizeof(packfile), "%s", argv[1]);
	packfile_mode(0);
	screenformat = PIXEL_8;
	pixelformat = PIXEL_8;

	p = rd32(part(paksize - 4, 4));
	if(p > (uint32_t) paksize - 4) {
		fprintf(stderr, "damaged pack\n");
		return 1;
	}
	tsize = (uint32_t) paksize - 4 - p;
	pak = part(p, tsize);           /* its table of names */
	for(p = 0; p + 12 <= tsize;) {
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
		if(ndirs == dcap) {
			dcap = dcap ? dcap * 2 : 512;
			dirs = realloc(dirs, dcap * sizeof(*dirs));
		}
		dirs[ndirs].name = strdup(name);
		dirs[ndirs].order = ndirs;
		dirs[ndirs].e.hash = gnw_image_hash(name);
		dirs[ndirs].e.start = rd32(pak + p + 4);
		dirs[ndirs].e.size = rd32(pak + p + 8);
		dirs[ndirs].e.data_off = 0;
		dirs[ndirs].whole = keep_whole(name);
		ndirs++;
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

	/* fonts: the glyphs font_load() cuts from each sheet, cut and encoded
	   as it does, named "<sheet>#<n>"; the clip in clipl/clipt, the cell
	   size in clipr/clipb (font.c: font_load_image) */
	for(i = 0; i < font_init_itemcount; i++) {
		const char *fp = font_init[i].path;
		s_screen *screen = NULL;
		s_bitmap *bitmap;
		int tw, th, x, y, idx = 0, k, skip = 0;
		for(k = 0; k < nexcl; k++)
			if(!strncmp(fp, excl[k], strlen(excl[k])))
				skip = 1;
		if(skip || testpackfile((char *) fp, packfile) < 0 || !loadscreen((char *) fp, packfile, NULL, PIXEL_8, &screen))
			continue;
		tw = screen->width / 16;
		th = screen->height / 16;
		bitmap = allocbitmap(tw, th, PIXEL_8);
		for(y = 0; y < 16; y++)
			for(x = 0; x < 16; x++) {
				char gname[160];
				int cx = 0, cy = 0;
				unsigned size;
				s_sprite *spr;
				item_t *it;
				getbitmap(x * tw, y * th, tw, th, bitmap, screen);
				clipbitmap(bitmap, &cx, NULL, &cy, NULL);
				size = fakey_encodesprite(bitmap);
				spr = calloc(1, size + 16);
				encodesprite(-cx, -cy, bitmap, spr);
				if(nitems == cap) {
					cap = cap ? cap * 2 : 256;
					items = realloc(items, cap * sizeof(*items));
				}
				it = &items[nitems++];
				memset(it, 0, sizeof(*it));
				snprintf(gname, sizeof(gname), "%s#%d", fp, idx++);
				it->name = strdup(gname);
				it->hash = gnw_image_hash(gname);
				it->e.hash = it->hash;
				it->e.clipl = cx;
				it->e.clipt = cy;
				it->e.clipr = tw;
				it->e.clipb = th;
				it->e.width = spr->width;
				it->e.height = spr->height;
				it->e.pixelformat = PIXEL_8;
				if(spr->width && spr->height) {
					it->e.blob_size = size - ANYNUMBER - sizeof(s_sprite);
					it->blob = malloc(it->e.blob_size);
					memcpy(it->blob, spr->data, it->e.blob_size);
				}
				blob_total += it->e.blob_size;
				free(spr);
			}
		freebitmap(bitmap);
		freescreen(&screen);
		nfonts++;
	}

	/* backgrounds, as screens */
	{
		char **lnames = malloc(ndirs * sizeof(char *));
		uint64_t screen_total = 0;
		for(i = 0; i < ndirs; i++) {
			lnames[i] = strdup(dirs[i].name);
			norm(lnames[i]);
		}
		for(i = 0; i < ndirs; i++) {
			const char *n = lnames[i];
			size_t l = strlen(n);
			if(!strncmp(n, "data/bgs/", 9) && !strchr(n + 9, '/') && is_image(n))
				add_screen(n, lnames, ndirs);
			if(l > 4 && !strcmp(n + l - 4, ".txt"))
			{
				uint8_t *text = part(dirs[i].e.start, dirs[i].e.size);
				scan_text(text, dirs[i].e.size, lnames, ndirs);
				free(text);
			}
		}
		for(i = 0; i < nscreens; i++) {
			s_screen *scr = NULL;
			unsigned char palbuf[768];
			char gname[170];
			item_t *it;
			int k, skip = 0;
			for(k = 0; k < nexcl; k++)
				if(!strncmp(screens[i], excl[k], strlen(excl[k])))
					skip = 1;
			if(skip)
				continue;
			memset(palbuf, 0, sizeof(palbuf));
			if(!loadscreen(screens[i], packfile, palbuf, PIXEL_8, &scr)) {
				fprintf(stderr, "skip (cannot load as a screen): %s\n", screens[i]);
				continue;
			}
			if(nitems == cap) {
				cap = cap ? cap * 2 : 256;
				items = realloc(items, cap * sizeof(*items));
			}
			it = &items[nitems++];
			memset(it, 0, sizeof(*it));
			snprintf(gname, sizeof(gname), "=%s", screens[i]);
			it->name = strdup(gname);
			it->hash = gnw_image_hash(gname);
			it->e.hash = it->hash;
			it->e.width = scr->width;
			it->e.height = scr->height;
			it->e.pixelformat = PIXEL_8;
			it->e.blob_size = (uint32_t) scr->width * scr->height;
			it->blob = malloc(it->e.blob_size);
			memcpy(it->blob, scr->data, it->e.blob_size);
			it->pal = malloc(768);
			memcpy(it->pal, palbuf, 768);
			it->pal_size = 768;
			add_background_palette(palbuf);
			screen_total += it->e.blob_size + 768;
			freescreen(&scr);
			nscreens_done++;
		}
		for(i = 0; tables_wanted && i < 2 * ndirs; i++) {	/* levels.txt first */
			int d = i % ndirs, first = !strcmp(lnames[d], "data/levels.txt");
			size_t l = strlen(lnames[d]);
			if(first == (i < ndirs) && l > 4 && !strcmp(lnames[d] + l - 4, ".txt"))
			{
				uint8_t *text = part(dirs[d].e.start, dirs[d].e.size);
				scan_blends(lnames[d], text, dirs[d].e.size);
				free(text);
			}
		}
		for(i = 0; i < ndirs; i++)
			free(lnames[i]);
		free(lnames);
		blob_total += screen_total;
	}

	/* blend tables */
	blend_used[BLEND_MULTIPLY] = 1;	/* the shadows, always */
	for(i = 0; tables_wanted && i < npalettes; i++) {
		unsigned char *tables[MAX_BLENDINGS] = { NULL };
		int j;
		if(!create_blending_tables(palettes[i], tables, blend_used))
			return 1;
		for(j = 0; j < MAX_BLENDINGS; j++) {
			char gname[24];
			item_t *it;
			if(!tables[j])
				continue;
			if(nitems == cap) {
				cap = cap ? cap * 2 : 256;
				items = realloc(items, cap * sizeof(*items));
			}
			it = &items[nitems++];
			memset(it, 0, sizeof(*it));
			gnw_image_table_name(gname, palettes[i], j);
			it->name = strdup(gname);
			it->hash = gnw_image_hash(gname);
			it->e.hash = it->hash;
			it->e.blob_size = 256 * 256;
			it->blob = tables[j];
			blob_total += it->e.blob_size;
			ntables++;
		}
	}

	/* remaps: load_colourmap()'s map, made as it makes it */
	for(i = 0; i < nremaps; i++) {
		char a[264], *b = strchr(remaps[i], '|');
		s_bitmap *b1, *b2;
		item_t *it;
		int x, y;
		if(!b)
			continue;
		snprintf(a, sizeof(a), "%.*s", (int) (b - remaps[i] - 1), remaps[i] + 1);
		b1 = loadbitmap(a, packfile, PIXEL_8);
		b2 = b1 ? loadbitmap(b + 1, packfile, PIXEL_8) : NULL;
		if(!b1 || !b2) {
			fprintf(stderr, "skip (remap images): %s\n", remaps[i]);
			if(b1)
				freebitmap(b1);
			continue;
		}
		if(nitems == cap) {
			cap = cap ? cap * 2 : 256;
			items = realloc(items, cap * sizeof(*items));
		}
		it = &items[nitems++];
		memset(it, 0, sizeof(*it));
		it->name = strdup(remaps[i]);
		it->hash = gnw_image_hash(remaps[i]);
		it->e.hash = it->hash;
		it->e.blob_size = MAX_PAL_SIZE / 4;
		it->blob = malloc(it->e.blob_size);
		for(x = 0; x < MAX_PAL_SIZE / 4; x++)
			it->blob[x] = x;
		for(y = 0; y < b1->height && y < b2->height; y++)
			for(x = 0; x < b1->width && x < b2->width; x++)
				it->blob[(unsigned) b1->data[y * b1->width + x]] = b2->data[y * b2->width + x];
		blob_total += it->e.blob_size;
		freebitmap(b1);
		freebitmap(b2);
		nremaps_done++;
	}

	{                       /* a background kept as a screen is drawn as one:
				   its sprite would only take room */
		int n = 0, k;
		for(i = 0; i < nitems; i++) {
			int dup = 0;
			if(items[i].name[0] != '=' && !is_panel(items[i].name))
				for(k = 0; k < nitems && !dup; k++)
					dup = items[k].name[0] == '=' && !strcmp(items[k].name + 1, items[i].name);
			if(dup) {
				blob_total -= items[i].e.blob_size + items[i].pal_size;
				free(items[i].name);
				free(items[i].blob);
				continue;
			}
			items[n++] = items[i];
		}
		nitems = n;
	}

	qsort(items, nitems, sizeof(*items), cmp_item);
	qsort(dirs, ndirs, sizeof(*dirs), cmp_dir);
	{                       /* drop later duplicates */
		int n = 0;
		for(i = 0; i < ndirs; i++)
			if(!n || strcmp(dirs[n - 1].name, dirs[i].name))
				dirs[n++] = dirs[i];
		ndirs = n;
	}
	{
		gnw_image_header hd;
		uint32_t dir_off = sizeof(hd) + nitems * sizeof(gnw_image_entry);
		uint32_t names_off = dir_off + ndirs * sizeof(gnw_pack_entry), off = names_off;
		uint8_t zero[4] = { 0 };
		for(i = 0; i < nitems; i++) {
			items[i].e.name_off = off;
			off += strlen(items[i].name) + 1;
		}
		for(i = 0; i < ndirs; i++) {
			dirs[i].e.name_off = off;
			off += strlen(dirs[i].name) + 1;
		}
		for(i = 0; i < ndirs; i++)
			if(dirs[i].whole) {
				off = (off + 3) & ~3u;
				dirs[i].e.data_off = off;
				off += dirs[i].e.size;
				whole_total += dirs[i].e.size;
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
		hd.dir_count = ndirs;
		hd.dir_off = dir_off;
		f = fopen(argv[2], "wb");
		if(!f) {
			perror(argv[2]);
			return 1;
		}
		fwrite(&hd, sizeof(hd), 1, f);
		for(i = 0; i < nitems; i++)
			fwrite(&items[i].e, sizeof(gnw_image_entry), 1, f);
		for(i = 0; i < ndirs; i++)
			fwrite(&dirs[i].e, sizeof(gnw_pack_entry), 1, f);
		for(i = 0; i < nitems; i++)
			fwrite(items[i].name, strlen(items[i].name) + 1, 1, f);
		for(i = 0; i < ndirs; i++)
			fwrite(dirs[i].name, strlen(dirs[i].name) + 1, 1, f);
		for(i = 0; i < ndirs; i++)
			if(dirs[i].whole) {
				long pos = ftell(f);
				fwrite(zero, 1, (dirs[i].e.data_off - pos), f);
				uint8_t *whole = part(dirs[i].e.start, dirs[i].e.size);
				fwrite(whole, 1, dirs[i].e.size, f);
				free(whole);
			}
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
		if(ntables)
			printf("%d blend tables; ", ntables);
		printf("%d backgrounds; %d remaps; ", nscreens_done, nremaps_done);
		printf("%d fonts; %d sprites, %llu bytes of sprite data, %d pack files (%llu bytes kept whole), image %u bytes\n",
		       nfonts, nitems, (unsigned long long) blob_total, ndirs, (unsigned long long) whole_total, hd.file_size);
	}
	return 0;
}
