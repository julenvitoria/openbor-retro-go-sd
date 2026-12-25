/*
 * An image in pieces (gnw_image.h): which of them are there, and bringing the
 * others when they are needed.
 *
 * The console's flash cache (gnw_main.c) never writes over what it has given
 * out until the console starts again, so a piece stays where it is put and
 * the engine can keep pointers into it, as with a whole image. What it cannot
 * take (no room is left) is as if the image did not have it: the engine reads
 * it from the pack, into RAM.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "types.h"
#include "gnw_pieces.h"

const gnw_image_table *gnw_pieces;
const uint8_t **gnw_pieces_at;
uint32_t gnw_pieces_level[GNW_PIECE_WORDS];

#define REFUSED ((const uint8_t *) 1)   /* there was no room for it */
#define THERE(k) ((uintptr_t) gnw_pieces_at[k] > 1)

/* done: bytes copied just before, for one bar over both */
static int bring(const uint32_t bits[GNW_PIECE_WORDS], uint32_t done) {
	const gnw_image_piece *p = gnw_pieces->piece;
	uint32_t k, total = done;
	int all = 1;
	for(k = 0; k < gnw_pieces->count; k++)
		if((bits[k / 32] >> k % 32 & 1) && !gnw_pieces_at[k] && !(gnw_pieces_at[k] = gnw_piece_find(k, &p[k], gnw_pieces->id)))
			total += p[k].size;
	for(k = 0; k < gnw_pieces->count; k++) {
		if(!(bits[k / 32] >> k % 32 & 1) || THERE(k))
			continue;
		if(!gnw_pieces_at[k]) {
			gnw_pieces_at[k] = gnw_piece_copy(k, &p[k], gnw_pieces->id, done, total);
			done += p[k].size;
		}
		if(!THERE(k)) {
			gnw_pieces_at[k] = REFUSED;
			all = 0;
		}
	}
	return all;
}

int gnw_pieces_bring(const uint32_t bits[GNW_PIECE_WORDS]) {
	return bring(bits, 0);
}

static uint32_t image_id(const uint8_t *image) {
	const gnw_image_header *hd = (const gnw_image_header *) image;
	const gnw_image_table *t = (const gnw_image_table *) (image + hd->table_off);
	static const uint32_t zero;
	uint32_t c = gnw_crc32(0, image, sizeof(*hd));
	c = gnw_crc32(c, (const uint8_t *) &t->count, 4);
	c = gnw_crc32(c, (const uint8_t *) &zero, 4);
	return gnw_crc32(c, (const uint8_t *) &t->entries_off, t->entries_off - hd->table_off - 8);
}

int gnw_image_open(const uint8_t head[GNW_IMAGE_HEAD]) {
	const gnw_image_header *hd = (const gnw_image_header *) head;
	const gnw_image_table *t = (const gnw_image_table *) (head + sizeof(*hd));
	const gnw_image_piece *first = t->piece;
	const gnw_image_need *need;
	const uint8_t *at;
	uint32_t copied = 0;
	gnw_pieces = NULL;
	if(hd->magic != GNW_IMAGE_MAGIC || hd->version != GNW_IMAGE_CUT || hd->table_off != sizeof(*hd)
	   || !t->count || t->count > GNW_PIECE_WORDS * 32 || first->off || first->size > hd->file_size
	   || t->entries_off != GNW_IMAGE_HEAD + (t->count - 1) * sizeof(*first) || t->entries_off > first->size
	   || !t->need_count || (t->need_off & 3) || t->need_off > first->size || t->need_count > (first->size - t->need_off) / sizeof(*need))
		return 0;
	if(!(at = gnw_piece_find(0, first, t->id))) {
		at = gnw_piece_copy(0, first, t->id, 0, t->start_size);
		copied = first->size;
	}
	if(!at || memcmp(at, head, GNW_IMAGE_HEAD) || image_id(at) != t->id || !gnw_image_index(at, first->size)
	   || !(gnw_pieces_at = calloc(t->count, sizeof(*gnw_pieces_at))))
		return 0;
	GNW_BYTES(gnw_pieces_at, 0);    /* a save state that is loaded has its own way with these (gnw_main.c) */
	gnw_pieces_at[0] = at;
	gnw_pieces = (const gnw_image_table *) (at + hd->table_off);
	need = (const gnw_image_need *) (at + gnw_pieces->need_off);
	return bring(need->bits, copied);
}

const uint8_t *gnw_pieces_find(uint32_t off) {
	const gnw_image_piece *p = gnw_pieces->piece;
	uint32_t lo = 0, hi = gnw_pieces->count;
	while(hi - lo > 1) {            /* the last that does not start after it */
		uint32_t mid = (lo + hi) / 2;
		if(p[mid].off <= off)
			lo = mid;
		else
			hi = mid;
	}
	if(!THERE(lo)) {
		uint32_t bits[GNW_PIECE_WORDS] = { 0 };
		bits[lo / 32] = 1u << lo % 32;
		if(gnw_pieces_at[lo] == REFUSED || !bring(bits, 0))
			return NULL;
	}
	return gnw_pieces_at[lo] + (off - p[lo].off);
}

int gnw_pieces_have(const void *p) {
	uint32_t k;
	for(k = 0; k < gnw_pieces->count; k++)
		if(THERE(k) && (uintptr_t) p - (uintptr_t) gnw_pieces_at[k] < gnw_pieces->piece[k].size)
			return 1;
	return 0;
}

void gnw_image_want(const char *name) {
	const uint8_t *img = gnw_image_base();
	const gnw_image_need *need;
	uint32_t i;
	if(!gnw_pieces)
		return;
	need = (const gnw_image_need *) (img + gnw_pieces->need_off);
	if(name[0] != '@')
		memset(gnw_pieces_level, 0, sizeof(gnw_pieces_level));
	for(i = 1; i < gnw_pieces->need_count; i++)
		if(gnw_image_same((const char *) img + need[i].name_off, name)) {
			if(name[0] != '@')
				memcpy(gnw_pieces_level, need[i].bits, sizeof(gnw_pieces_level));
			bring(need[i].bits, 0);
			return;
		}
}
