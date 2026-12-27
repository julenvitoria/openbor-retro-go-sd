/*
 * Sprite image: a pack's sprites encoded on the PC (tools: openbor_mkimage)
 * and kept in flash on the console. loadsprite() takes a sprite's pixel data
 * from here instead of decoding the GIF into RAM; the sprite's header (which
 * the engine writes: centre, palette, mask) stays in RAM.
 *
 * It also holds the pack's directory, so openPackfile() finds a file with
 * one lookup instead of reading the pack's whole directory off the SD card
 * on every open.
 *
 * File layout, little-endian, all offsets from the start of the file:
 *   gnw_image_header
 *   gnw_image_entry[count], sorted by (hash, name)
 *   gnw_pack_entry[dir_count], sorted by (hash, name)
 *   names (see below), then blobs and whole files, each 4-byte aligned
 *   names (NUL-terminated; sprites as the engine asks for them: lower case,
 *   '/'; pack files as the pack spells them)
 *   a sprite's blob: line table + RLE (encodesprite's data[]), then the
 *   palette if the entry has one; a file kept whole (sounds): its bytes
 *
 * A background (what loadscreen() loads: a level's background and
 * bglayers, the menus' screens) is also there as a screen: an entry named
 * "=" + its name, whose blob is loadscreen()'s pixels (width x height,
 * width a multiple of 4) and whose pal_off is the image's palette (768
 * bytes). The engine draws it from the flash.
 *
 * A model's remap (two images, the second a recolour of the first) is
 * there as its colour map: an entry named "%" + image1 + "|" + image2 as
 * the model gives them, whose blob is load_colourmap()'s 256 bytes.
 *
 * With openbor_mkimage -t, the palettes of the levels also have their blend
 * tables there (create_blending_tables(): 64 KB each, in RAM otherwise): an
 * entry named "^" + two hashes of the palette + the number of the table.
 *
 * In pieces (version 5, made of one of version 4 by tools/pakchunks.py): the
 * same things, each whole in one piece of the file, and the pieces go to the
 * flash when something in them is needed, each where there is room. The first
 * has the header, this table, the entries, the pack's directory, the names
 * and a list of what each level and each playable character needs, so that it
 * is brought at once and not in the middle of the game. An offset is still
 * one of the file: gnw_image_at() says where its bytes are now.
 */
#ifndef GNW_IMAGE_H
#define GNW_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#define GNW_IMAGE_MAGIC   0x4E47424Fu /* "OBGN" */
#define GNW_IMAGE_VERSION 4     /* in one piece */
#define GNW_IMAGE_CUT     5     /* in pieces */

typedef struct {
	uint32_t magic;
	uint32_t version;
	uint32_t count;
	uint32_t file_size;
	uint32_t pack_size;     /* size of the .PAK it was made from (a check) */
	uint32_t dir_count;     /* pack directory: entries */
	uint32_t dir_off;       /* and where they start */
	uint32_t table_off;     /* version 5: the gnw_image_table */
} gnw_image_header;

typedef struct {
	uint32_t hash;          /* FNV-1a of the name */
	uint32_t name_off;
	uint32_t blob_off;      /* line table + RLE */
	uint32_t blob_size;     /* without the palette */
	uint32_t pal_off;       /* 0: none */
	int16_t clipl, clipr, clipt, clipb;
	uint16_t width, height;
	uint8_t pixelformat;
	uint8_t pad[3];
} gnw_image_entry;          /* 36 bytes */

typedef struct {
	uint32_t hash;          /* gnw_image_hash of the name */
	uint32_t name_off;
	uint32_t start;         /* where the file's bytes are in the pack */
	uint32_t size;
	uint32_t data_off;      /* its bytes in the image too; 0: only in the pack */
} gnw_pack_entry;           /* 20 bytes; the first of duplicate names only */

typedef struct {
	uint32_t off, size;     /* whole blocks of 64 KB */
	uint32_t sum;           /* CRC-32 of its bytes (of the first piece, those after the table) */
} gnw_image_piece;

typedef struct {
	uint32_t count;
	uint32_t id;            /* CRC-32 of the header and this table, with this at 0 */
	uint32_t entries_off;   /* the gnw_image_entry list, where this table ends */
	uint32_t need_count, need_off;  /* gnw_image_need: the first one is what it needs to start */
	uint32_t start_size;    /* bytes of the pieces it needs to start */
	uint32_t reserved[2];
	gnw_image_piece piece[];
} gnw_image_table;

#define GNW_PIECE_WORDS 8       /* 256 pieces at most */
typedef struct {
	uint32_t name_off;      /* a level's file, or "@" and a character */
	uint32_t bits[GNW_PIECE_WORDS];
} gnw_image_need;

uint32_t gnw_image_hash(const char *name);
/* Point the lookup at a loaded image (NULL: none), all of it there. Returns
   0 if invalid. */
int gnw_image_attach(const uint8_t *image, uint32_t size);
/* An image in pieces, from the first bytes of its file: brings what it needs
   to start. 0: it is not one, or it could not. */
#define GNW_IMAGE_HEAD (sizeof(gnw_image_header) + sizeof(gnw_image_table) + sizeof(gnw_image_piece))
int gnw_image_open(const uint8_t head[GNW_IMAGE_HEAD]);
/* The bytes at an offset of the file (of an entry: blob_off, pal_off). In
   pieces, theirs is brought if it is not there; NULL: it cannot be. */
const uint8_t *gnw_image_at(uint32_t off);
/* In pieces: bring what a level (its file) or a character ("@", its name)
   needs that is not there yet. Nothing if the image does not list it. */
void gnw_image_want(const char *name);
const gnw_image_entry *gnw_image_find(const char *name);
/* The lookup loadbitmap() would do: extension resolved as openimage(). */
const gnw_image_entry *gnw_image_find_image(const char *name);
/* A background kept as a screen ("=" + name), extension resolved the same way. */
const gnw_image_entry *gnw_image_find_screen(const char *name);
const uint8_t *gnw_image_base(void);
/* The pack's directory, compared as openPackfile() does (strcmp on the
   sanitized name). 1: found; 0: not in the pack; -1: no image attached. */
int gnw_image_pack_find(const char *name, uint32_t *start, uint32_t *size);
uint32_t gnw_image_pack_size(void);
/* A pack file kept whole in the image (sounds), by its sanitized name, or
   NULL. And whether a pointer is into the image (not to be freed). */
const uint8_t *gnw_image_pack_data(const char *name, uint32_t *size);
int gnw_image_contains(const void *p);
/* The blend table n of a palette (768 bytes), or NULL; and its entry's name. */
const uint8_t *gnw_image_find_table(const uint8_t *pal, int n);
void gnw_image_table_name(char name[24], const uint8_t *pal, int n);

/* ---- the pieces, for a save state: where each one is (NULL: not brought),
   what the level being played needs, and bringing some of them */
extern const gnw_image_table *gnw_pieces;       /* NULL: the image is whole */
extern const uint8_t **gnw_pieces_at;
extern uint32_t gnw_pieces_level[GNW_PIECE_WORDS];
int gnw_pieces_bring(const uint32_t bits[GNW_PIECE_WORDS]);

/* ---- what the platform does for them: say where the flash has a piece, its
   bytes checked (NULL: it does not); and copy it there from the file (NULL:
   there is no room), with done and total for a progress bar */
const uint8_t *gnw_piece_find(unsigned k, const gnw_image_piece *p, uint32_t id);
const uint8_t *gnw_piece_copy(unsigned k, const gnw_image_piece *p, uint32_t id, uint32_t done, uint32_t total);
uint32_t gnw_crc32(uint32_t crc, const uint8_t *p, uint32_t n);

/* ---- and of its memory: could it give n bytes in one block now? */
int gnw_room_for(size_t n);
/* and in all, in blocks of any size? */
size_t gnw_room(void);

#endif
