#include <string.h>
#include <ctype.h>
#include "gnw_image.h"

static const uint8_t *img;
static const gnw_image_entry *entries;
static uint32_t nentries;
static const gnw_pack_entry *dir;
static uint32_t ndir;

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

int gnw_image_attach(const uint8_t *image, uint32_t size) {
	const gnw_image_header *hd = (const gnw_image_header *) image;
	img = NULL;
	entries = NULL;
	nentries = 0;
	dir = NULL;
	ndir = 0;
	if(!image || size < sizeof(*hd) || hd->magic != GNW_IMAGE_MAGIC || hd->version != GNW_IMAGE_VERSION
	   || hd->file_size != size || sizeof(*hd) + hd->count * sizeof(gnw_image_entry) > size
	   || (hd->dir_off & 3) || hd->dir_off > size || hd->dir_count > (size - hd->dir_off) / sizeof(gnw_pack_entry))
		return 0;
	img = image;
	entries = (const gnw_image_entry *) (image + sizeof(*hd));
	nentries = hd->count;
	dir = (const gnw_pack_entry *) (image + hd->dir_off);
	ndir = hd->dir_count;
	return 1;
}

const uint8_t *gnw_image_base(void) { return img; }

uint32_t gnw_image_pack_size(void) {
	return img ? ((const gnw_image_header *) img)->pack_size : 0;
}

int gnw_image_pack_find(const char *name, uint32_t *start, uint32_t *size) {
	uint32_t h, lo = 0, hi;
	if(!img)
		return -1;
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
		if(!strcmp((const char *) img + dir[lo].name_off, name)) {
			*start = dir[lo].start;
			*size = dir[lo].size;
			return 1;
		}
	return 0;
}

static int name_eq(const char *a, const char *b) {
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
		if(name_eq((const char *) img + entries[lo].name_off, name))
			return &entries[lo];
	return NULL;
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
