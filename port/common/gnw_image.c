#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include "gnw_image.h"
#include "gnw_pieces.h"

static const uint8_t *img;
static const gnw_image_entry *entries;
static uint32_t nentries;
static const gnw_pack_entry *dir;
static uint32_t ndir;
static uint32_t img_size;

uint32_t gnw_image_hash(const char *name) {
	uint32_t h = 2166136261u;
	for(; *name; name++) {
		unsigned char c = (unsigned char) *name;
		if(c == '\\')
			c = '/';
		h = (h ^ (uint32_t) tolower(c)) * 16777619u;
	}
	return h;
}

/* image: all of the file, or its first piece (have bytes) */
int gnw_image_index(const uint8_t *image, uint32_t have) {
	const gnw_image_header *hd = (const gnw_image_header *) image;
	uint32_t at = sizeof(*hd);
	img = NULL;
	entries = NULL;
	nentries = 0;
	dir = NULL;
	ndir = 0;
	if(!image || have < sizeof(*hd) || hd->magic != GNW_IMAGE_MAGIC || hd->file_size < have)
		return 0;
	if(hd->version == GNW_IMAGE_CUT) {
		if((hd->table_off & 3) || hd->table_off > have - sizeof(gnw_image_table))
			return 0;
		at = ((const gnw_image_table *) (image + hd->table_off))->entries_off;
	} else if(hd->version != GNW_IMAGE_VERSION)
		return 0;
	if((at & 3) || at > have || hd->count > (have - at) / sizeof(gnw_image_entry)
	   || (hd->dir_off & 3) || hd->dir_off > have || hd->dir_count > (have - hd->dir_off) / sizeof(gnw_pack_entry))
		return 0;
	img = image;
	entries = (const gnw_image_entry *) (image + at);
	nentries = hd->count;
	dir = (const gnw_pack_entry *) (image + hd->dir_off);
	ndir = hd->dir_count;
	img_size = have;
	return 1;
}

int gnw_image_attach(const uint8_t *image, uint32_t size) {
	gnw_pieces = NULL;
	if(gnw_image_index(image, size) && ((const gnw_image_header *) image)->file_size == size)
		return 1;
	img = NULL;
	return 0;
}

const uint8_t *gnw_image_at(uint32_t off) {
	return gnw_pieces ? gnw_pieces_find(off) : img ? img + off : NULL;
}

const uint8_t *gnw_image_base(void) { return img; }

uint32_t gnw_image_pack_size(void) {
	return img ? ((const gnw_image_header *) img)->pack_size : 0;
}

static const gnw_pack_entry *pack_entry(const char *name) {
	uint32_t h, lo = 0, hi;
	h = gnw_image_hash(name);
	hi = ndir;
	while(lo < hi) {        /* first entry with hash >= h */
		uint32_t mid = (lo + hi) / 2;
		if(dir[mid].hash < h)
			lo = mid + 1;
		else
			hi = mid;
	}
	for(; lo < ndir && dir[lo].hash == h; lo++)
		if(!strcmp((const char *) img + dir[lo].name_off, name))
			return &dir[lo];
	return NULL;
}

const uint8_t *gnw_image_pack_data(const char *name, uint32_t *size) {
	const gnw_pack_entry *e;
	if(!img || !(e = pack_entry(name)) || !e->data_off)
		return NULL;
	*size = e->size;
	return gnw_image_at(e->data_off);
}

int gnw_image_contains(const void *p) {
	return gnw_pieces ? gnw_pieces_have(p) : img && (const uint8_t *) p >= img && (const uint8_t *) p < img + img_size;
}

int gnw_image_pack_find(const char *name, uint32_t *start, uint32_t *size) {
	const gnw_pack_entry *e;
	if(!img)
		return -1;
	if(!(e = pack_entry(name)))
		return 0;
	*start = e->start;
	*size = e->size;
	return 1;
}


int gnw_image_same(const char *a, const char *b) {
	for(; *a && *b; a++, b++) {
		unsigned char x = (unsigned char) *a, y = (unsigned char) *b;
		if(x == '\\') x = '/';
		if(y == '\\') y = '/';
		if(tolower(x) != tolower(y))
			return 0;
	}
	return *a == *b;
}

const gnw_image_entry *gnw_image_find(const char *name) {
	uint32_t h, lo = 0, hi;
	if(!img)
		return NULL;
	h = gnw_image_hash(name);
	hi = nentries;
	while(lo < hi) {        /* first entry with hash >= h */
		uint32_t mid = (lo + hi) / 2;
		if(entries[mid].hash < h)
			lo = mid + 1;
		else
			hi = mid;
	}
	for(; lo < nentries && entries[lo].hash == h; lo++)
		if(gnw_image_same((const char *) img + entries[lo].name_off, name))
			return &entries[lo];
	return NULL;
}

void gnw_image_table_name(char name[24], const uint8_t *pal, int n) {
	uint32_t a = 2166136261u, b = 5381;
	int i;
	for(i = 0; i < 768; i++) {
		a = (a ^ pal[i]) * 16777619u;
		b = b * 33 + pal[i];
	}
	snprintf(name, 24, "^%08lx%08lx%d", (unsigned long) a, (unsigned long) b, n);
}

const uint8_t *gnw_image_find_table(const uint8_t *pal, int n) {
	const gnw_image_entry *e;
	char name[24];
	if(!img)
		return NULL;
	gnw_image_table_name(name, pal, n);
	e = gnw_image_find(name);
	return e && e->blob_size == 65536 ? gnw_image_at(e->blob_off) : NULL;
}

/* As loadimg.c's openimage(): a name with a 3-letter extension is taken as
   it is, one without gets .gif, .bmp, .pcx, .png tried in that order. */
const gnw_image_entry *gnw_image_find_image(const char *name) {
	static const char *ext[] = { "gif", "bmp", "pcx", "png" };   /* loadimg.c's enum order */
	char buf[132];
	size_t l = strlen(name);
	const char *dot = strrchr(name, '.');
	unsigned i;
	if(dot && (size_t) (dot - name) == l - 4)
		return gnw_image_find(name);
	if(l + 5 > sizeof(buf))
		return NULL;
	memcpy(buf, name, l);
	buf[l] = '.';
	for(i = 0; i < 4; i++) {
		const gnw_image_entry *e;
		memcpy(buf + l + 1, ext[i], 4);
		if((e = gnw_image_find(buf)))
			return e;
	}
	return NULL;
}

const gnw_image_entry *gnw_image_find_screen(const char *name) {
	char buf[132];
	size_t l = strlen(name);
	if(!img || l + 2 > sizeof(buf))
		return NULL;
	buf[0] = '=';
	memcpy(buf + 1, name, l + 1);
	return gnw_image_find_image(buf);
}
