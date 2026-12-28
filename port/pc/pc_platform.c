/*
 * Headless PC platform layer for the OpenBOR Game & Watch port.
 *
 * Replaces the engine's sdl/ directory with no SDL at all: a virtual clock
 * (deterministic, frame-stepped), scripted input, no sound output and
 * frame dumps to PPM. The same entry points are what the console build
 * provides on top of the Retro-Go SDK.
 *
 * Usage: openbor_pc <pak-or-dir> [frames] [dump-every] [input-script]
 *   input script: lines "<frame> <keys>" where keys is a list of letters
 *   (u d l r a b g=GAME t=TIME s=START e=SELECT) held from that frame on; "-" = none.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include "gnwport.h"
#include "video.h"
#include "vga.h"
#include "control.h"
#include "sblaster.h"
#include "timer.h"
#include "types.h"
#include "packfile.h"
#include "soundmix.h"
#include "gnw_image.h"
#include "gnw_control.h"
#include "gnw_pairs.h"

char packfile[128] = { "bor.pak" };
char savesDir[128] = { "Saves" };
char logsDir[128] = { "Logs" };
char screenShotsDir[128] = { "ScreenShots" };

int opengl = 0;
char *GfxBlitterNames[64] = { "None", NULL }; /* only read by the menu */

/* ---- run configuration ------------------------------------------------ */

static long frames_max = 600;
static long dump_every = 0;
static long frame_no = 0;
static size_t heap_peak = 0;
static long heap_peak_frame = 0;

static void heap_sample(void) {
#ifdef __GLIBC__
	struct mallinfo2 mi = mallinfo2();
	if(mi.uordblks > heap_peak) {
		heap_peak = mi.uordblks;
		heap_peak_frame = frame_no;
	}
#endif
}

#ifdef HEAPPROF
void heapprof_report(void);
#endif

static void sound_close(void);
static void sound_frame(void);

static struct { long frames, palettes, pixels; int worst; } over;	/* check_over() */

static void report(const char *why) {
#ifdef WDOG_METER
	{ void wdogmeter_report(void); wdogmeter_report(); }
#endif
	sound_close();
	heap_sample();
#ifdef HEAPPROF
	heapprof_report();
#endif
	printf("[pc] %s after %ld frames; heap peak %zu bytes at frame %ld\n", why, frame_no,
	       heap_peak, heap_peak_frame);
	if(over.frames)
		printf("[pc] under RETRO-GO's bar: %ld frames, %ld palettes, %ld pixels not exact, by %d at most\n",
		       over.frames, over.palettes, over.pixels, over.worst);
}
static const char *dump_dir = "frames"; /* relative to the working dir */

#define MAX_EVENTS 256
static struct { long frame; u32 keys; } events[MAX_EVENTS];
static int nevents = 0;

/* ---- timer: virtual, advanced by one 60 Hz frame per flip ---------------
 * Some engine loops (fade_out) poll the clock without flipping; a real
 * clock would still move, so every poll after the first one since the last
 * flip advances it by 1 ms. Deterministic, and it cannot deadlock. */

static unsigned virtual_ms = 0;
static unsigned polls_since_flip = 0;
static unsigned lastinterval = 0;

static unsigned virtual_now(void) {
	if(polls_since_flip++)
		virtual_ms++;
	return virtual_ms;
}

void borTimerInit(void) { virtual_ms = 0; lastinterval = 0; }
void borTimerExit(void) { }

unsigned timer_gettick(void) { return virtual_now(); }

/* Same arithmetic as sdl/timer.c, on the virtual clock (GETTIME_FREQ ms). */
unsigned timer_getinterval(unsigned freq) {
	unsigned tickspassed, ebx, blocksize, now;
	now = virtual_now();
	ebx = now - lastinterval;
	blocksize = 1000 / freq;
	ebx += 1000 % freq;
	tickspassed = ebx / blocksize;
	ebx -= ebx % blocksize;
	lastinterval += ebx;
#ifdef WDOG_METER
	{ void wdog_refresh(void); wdog_refresh(); }
#endif
	return tickspassed;
}

/* ---- video -------------------------------------------------------------- */

static s_videomodes cur_mode;
static u8 cur_palette[256 * 3];

int video_set_mode(s_videomodes videomodes) {
	cur_mode = videomodes;
	printf("[pc] video mode %dx%d pixel=%d\n", videomodes.hRes, videomodes.vRes,
	       videomodes.pixel);
	return 1;
}

static void dump_ppm(s_screen *src) {
	char name[256];
	int x, y;
	FILE *f;
	mkdir(dump_dir, 0777);
	snprintf(name, sizeof(name), "%s/f%06ld.ppm", dump_dir, frame_no);
	f = fopen(name, "wb");
	if(!f)
		return;
	fprintf(f, "P6\n%d %d\n255\n", src->width, src->height);
	for(y = 0; y < src->height; y++) {
		for(x = 0; x < src->width; x++) {
			unsigned char rgb[3];
			if(src->pixelformat == PIXEL_8 || src->pixelformat == PIXEL_x8) {
				u8 i = ((u8 *) src->data)[y * src->width + x];
				rgb[0] = cur_palette[i * 3];
				rgb[1] = cur_palette[i * 3 + 1];
				rgb[2] = cur_palette[i * 3 + 2];
			} else if(src->pixelformat == PIXEL_16) {
				u16 p = ((u16 *) src->data)[y * src->width + x];
				rgb[0] = (p >> 11) << 3;
				rgb[1] = ((p >> 5) & 63) << 2;
				rgb[2] = (p & 31) << 3;
			} else {
				u32 p = ((u32 *) src->data)[y * src->width + x];
				rgb[0] = p;
				rgb[1] = p >> 8;
				rgb[2] = p >> 16;
			}
			fwrite(rgb, 1, 3, f);
		}
	}
	fclose(f);
}

/* OB_PHOTO=1: with each frame dumped, what the core gives RETRO-GO of it, all
   in 320x240 bytes: the picture a save slot keeps, as the firmware writes it
   (.raw: then 32 colours in RGB565); and after a palette of 256 RGB colours,
   the frame itself (.idx) and the one behind its menu (.pau). */
static void dump_retrogo(const s_screen *src) {
	static gnw_pairs_t pairs;
	uint32_t clut[256];
	uint8_t map[256], out[320 * 240], rgb[768];
	const char *ext[] = { "idx", "pau", "raw" };
	char name[256];
	int i, x, y, k, x0 = (320 - src->width) / 2, y0 = (240 - src->height) / 2;
	FILE *f;
	if(src->width > 320 || src->height > 240 || (src->pixelformat != PIXEL_8 && src->pixelformat != PIXEL_x8))
		return;
	for(i = 0; i < 256; i++) {
		clut[i] = (uint32_t) cur_palette[i * 3] << 16 | cur_palette[i * 3 + 1] << 8 | cur_palette[i * 3 + 2];
		map[i] = (uint8_t) i;
	}
	for(k = 0; k < 3; k++) {
		const uint32_t *pal = k ? pairs.u.palette : clut;
		if(k == 1)
			gnw_menu_palette(&pairs, map, clut, src->data, src->width, src->width, src->height);
		if(k == 2)
			gnw_photo_palette(&pairs, map, clut, src->data, src->width, src->width, src->height);
		memset(out, 0, sizeof out);
		for(y = 0; y < src->height; y++)
			for(x = 0; x < src->width; x++)
				out[(y0 + y) * 320 + x0 + x] = map[((u8 *) src->data)[y * src->width + x]];
		snprintf(name, sizeof(name), "%s/f%06ld.%s", dump_dir, frame_no, ext[k]);
		f = fopen(name, "wb");
		if(!f)
			return;
		for(i = 0; i < 256; i++)
			rgb[3 * i] = pal[i] >> 16, rgb[3 * i + 1] = pal[i] >> 8, rgb[3 * i + 2] = pal[i];
		if(k < 2)
			fwrite(rgb, 1, sizeof rgb, f);
		fwrite(out, 1, sizeof out, f);
		for(i = 0; k == 2 && i < GNW_PHOTO_COLOURS; i++) {
			uint32_t c = pairs.colour[i];
			uint16_t v = (uint16_t) ((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}
}

/* and with every frame, as if RETRO-GO's volume bar were always over it: how
   far what the LCD would show is from the game's colours */
static void check_over(const s_screen *src) {
	static gnw_pairs_t pairs;
	static uint32_t clut[256];
	static uint8_t map[256];
	uint32_t now[256];
	int i, j, bad = 0;
	if(src->pixelformat != PIXEL_8 && src->pixelformat != PIXEL_x8)
		return;
	for(i = 0; i < 256; i++)
		now[i] = (uint32_t) cur_palette[i * 3] << 16 | cur_palette[i * 3 + 1] << 8 | cur_palette[i * 3 + 2];
	i = !over.frames++ || memcmp(now, clut, sizeof now);
	memcpy(clut, now, sizeof clut);
	over.palettes += gnw_over_palette(&pairs, map, clut, src->data, src->width, src->width, src->height, i);
	for(i = 0; i < src->width * src->height; i++) {
		int c = ((u8 *) src->data)[i], m = map[c];
		if(m >= 64 && m < 73)
			over.worst = 999;	/* one of the firmware's */
		if(pairs.u.palette[m] == clut[c])
			continue;
		bad++;
		for(j = 0; j < 24; j += 8) {
			int d = abs((int) (pairs.u.palette[m] >> j & 255) - (int) (clut[c] >> j & 255));
			if(d > over.worst)
				over.worst = d;
		}
	}
	over.pixels += bad;
}

static void apply_input(void) {
	int i;
	for(i = 0; i < nevents; i++)
		if(events[i].frame == frame_no)
			gnw_buttons(events[i].keys);
}

#ifdef WDOG_METER
void wdog_refresh(void);
void wdogmeter_report(void);
long wdogmeter_frame;
#endif

int video_copy_screen(s_screen *src) {
	/* OB_CHEATS=1: endless lives and health, so a scripted run goes from
	   level to level (the engine's own cheats, set each frame) */
	{
		extern int livescheat, healthcheat;
		static int cheats = -1;
		if(cheats < 0)
			cheats = getenv("OB_CHEATS") != NULL;
		if(cheats)
			livescheat = healthcheat = 1;
	}
	/* OB_KILL=N: every N frames in a level, the enemies on screen die, so a
	   run walking right goes through every level whole (each spawn, each
	   model loaded and freed). OB_SKIP=N: every N frames, the level counts
	   as completed too (a quick pass through all the levels). */
	{
		extern int level_completed;
		extern void *level;
		extern void kill_all_enemies(void);
		static long kill = -1, skip, n;
		if(kill < 0) {
			kill = getenv("OB_KILL") ? atol(getenv("OB_KILL")) : 0;
			skip = getenv("OB_SKIP") ? atol(getenv("OB_SKIP")) : 0;
		}
		if(level) {
			++n;
			if(skip && n % skip == 0)
				level_completed = 1;
			if((kill && n % kill == 0) || (skip && n % skip == 0))
				kill_all_enemies();
		}
	}
#ifdef WDOG_METER
	wdogmeter_frame = frame_no;
	wdog_refresh();
#endif
	if(getenv("OB_PHOTO"))
		check_over(src);
	if(dump_every > 0 && frame_no % dump_every == 0) {
		dump_ppm(src);
		if(getenv("OB_PHOTO"))
			dump_retrogo(src);
	}
	frame_no++;
	/* one 60 Hz frame per flip: 16/17/17 ms */
	virtual_ms += (unsigned) (frame_no * 1000 / 60 - (frame_no - 1) * 1000 / 60);
	polls_since_flip = 0;
	sound_frame();
	apply_input();
	heap_sample();
	if(frame_no >= frames_max) {
		report("done");
		exit(0);
	}
	return 1;
}

void video_clearscreen(void) { }
void video_fullscreen_flip(void) { }
void video_stretch(int enable) { (void) enable; }

void vga_setpalette(unsigned char *palette) { memcpy(cur_palette, palette, sizeof(cur_palette)); }
void vga_set_color_correction(int gm, int br) { (void) gm; (void) br; }
void vga_vwait(void) { }

/* ---- sound: the mixer is pulled once per frame, as on the console ---------
 * Each flip mixes that frame's share of samples (rate / 60, carried exactly)
 * through update_sample(); OPENBOR_WAV=<file> writes them to a WAV so two
 * builds can be compared sample for sample. */

static int snd_bits, snd_rate, snd_on;
static FILE *wav;
static unsigned long wav_bytes;
#define SND_MAX_BYTES 4096 /* GNW_MIX_MAX_VALUES * 2; a frame at 44.1 kHz 16-bit stereo is 2940 */
static unsigned char snd_buf[SND_MAX_BYTES];

static void wav_header(void) {
	unsigned char h[44];
	unsigned ch = 2, rate = snd_rate, bits = snd_bits, align = ch * bits / 8;
	unsigned long riff = 36 + wav_bytes;
	memcpy(h, "RIFF", 4);
	h[4] = riff; h[5] = riff >> 8; h[6] = riff >> 16; h[7] = riff >> 24;
	memcpy(h + 8, "WAVEfmt ", 8);
	h[16] = 16; h[17] = h[18] = h[19] = 0;
	h[20] = 1; h[21] = 0; h[22] = ch; h[23] = 0;
	h[24] = rate; h[25] = rate >> 8; h[26] = rate >> 16; h[27] = rate >> 24;
	rate *= align;
	h[28] = rate; h[29] = rate >> 8; h[30] = rate >> 16; h[31] = rate >> 24;
	h[32] = align; h[33] = 0; h[34] = bits; h[35] = 0;
	memcpy(h + 36, "data", 4);
	h[40] = wav_bytes; h[41] = wav_bytes >> 8; h[42] = wav_bytes >> 16; h[43] = wav_bytes >> 24;
	fseek(wav, 0, SEEK_SET);
	fwrite(h, 1, 44, wav);
	fseek(wav, 0, SEEK_END);
}

static void sound_frame(void) {
	unsigned long a, b;
	int bytes;
	if(!snd_on)
		return;
	a = (unsigned long) (frame_no - 1) * snd_rate / 60;
	b = (unsigned long) frame_no * snd_rate / 60;
	bytes = (int) (b - a) * 2 * (snd_bits / 8);
	if(bytes > SND_MAX_BYTES)
		bytes = SND_MAX_BYTES;
	update_sample(snd_buf, bytes);
	if(wav) {
		fwrite(snd_buf, 1, bytes, wav);
		wav_bytes += bytes;
	}
}

static void sound_close(void) {
	if(wav) {
		wav_header();
		fclose(wav);
		wav = NULL;
	}
}

/* here the sound goes with the pictures */
void gnw_sound_poll(void) { }

int SB_playstart(int bits, int samplerate) {
	const char *path = getenv("OPENBOR_WAV");
	snd_bits = bits;
	snd_rate = samplerate;
	snd_on = 1;
	printf("[pc] sound %d Hz %d-bit stereo\n", samplerate, bits);
	if(path && !wav) {
		wav = fopen(path, "wb");
		if(wav)
			wav_header();
	}
	return 1;
}
void SB_playstop(void) { snd_on = 0; }
void SB_setvolume(char dev, char volume) { (void) dev; (void) volume; }
void SB_updatevolume(int volume) { (void) volume; }

/* ---- control: port/common/gnw_control.c; OB_MARIO=1 is the console without START and SELECT */

bool gnw_is_mario(void) { return getenv("OB_MARIO") != NULL; }

/* ---- misc ----------------------------------------------------------------- */

void savepng(const char *filename, s_screen *screen, u8 *pal) {
	(void) filename; (void) screen; (void) pal;
}

void borExit(int reset) {
	(void) reset;
	report("borExit");
	exit(0);
}

static u32 parse_keys(const char *s) {
	u32 k = 0;
	for(; *s; s++) {
		switch(*s) {
			case 'u': k |= 1u << GNW_KEY_UP; break;
			case 'd': k |= 1u << GNW_KEY_DOWN; break;
			case 'l': k |= 1u << GNW_KEY_LEFT; break;
			case 'r': k |= 1u << GNW_KEY_RIGHT; break;
			case 'a': k |= 1u << GNW_KEY_A; break;
			case 'b': k |= 1u << GNW_KEY_B; break;
			case 'g': k |= 1u << GNW_KEY_GAME; break;
			case 't': k |= 1u << GNW_KEY_TIME; break;
			case 's': k |= 1u << GNW_KEY_START; break;
			case 'e': k |= 1u << GNW_KEY_SELECT; break;
		}
	}
	return k;
}

static void load_script(const char *path) {
	char line[128], keys[64];
	long fr;
	FILE *f = fopen(path, "r");
	if(!f) {
		printf("[pc] no input script %s\n", path);
		return;
	}
	while(nevents < MAX_EVENTS && fgets(line, sizeof(line), f)) {
		if(sscanf(line, "%ld %63s", &fr, keys) == 2) {
			events[nevents].frame = fr;
			events[nevents].keys = parse_keys(keys);
			nevents++;
		}
	}
	fclose(f);
}

/* An image in pieces: each goes to a place of its own, with nothing readable
   on either side, so what reads a piece that is not there, or goes past the
   end of one, crashes here. OB_NO_ROOM=N: there is no room for the piece N. */
static int image_fd = -1;

uint32_t gnw_crc32(uint32_t crc, const uint8_t *p, uint32_t n) { return crc32(crc, p, n); }
int gnw_room_for(size_t n) { (void) n; return 1; }
size_t gnw_room(void) {	/* OB_ROOM=KB: as if only that were left */
	const char *kb = getenv("OB_ROOM");
	return kb ? (size_t) atol(kb) * 1024 : 1 << 30;
}

const uint8_t *gnw_piece_find(unsigned k, const gnw_image_piece *p, uint32_t id) {
	(void) k; (void) p; (void) id;
	return NULL;
}

const uint8_t *gnw_piece_copy(unsigned k, const gnw_image_piece *p, uint32_t id, uint32_t done, uint32_t total) {
	const size_t gap = 1 << 20;
	const char *no = getenv("OB_NO_ROOM");
	uint8_t *m;
	(void) id;
	printf("[pc] piece %u: %u KB, %u of %u, frame %ld\n", k, p->size >> 10, done >> 10, total >> 10, frame_no);
	if(no && atol(no) == (long) k)
		return NULL;
	m = mmap(NULL, p->size + 2 * gap, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if(m == MAP_FAILED || mprotect(m += gap, p->size, PROT_READ | PROT_WRITE) || pread(image_fd, m, p->size, p->off) != (ssize_t) p->size) {
		printf("[pc] piece %u cannot be read\n", k);
		exit(1);
	}
	{
		uint32_t from = k ? 0 : ((const gnw_image_table *) (m + sizeof(gnw_image_header)))->entries_off;
		if(gnw_crc32(0, m + from, p->size - from) != p->sum) {
			printf("[pc] piece %u is not what it should be\n", k);
			exit(1);
		}
	}
	mprotect(m, p->size, PROT_READ);
	return m;
}

/* OPENBOR_IMAGE=<file.gnw>: the flash sprite image, mapped (not malloc'd,
   so the heap figures are what the console's would be). OB_WHOLE=1: one in
   pieces is mapped whole too, as an old firmware would have it. */
static void attach_image(void) {
	const char *path = getenv("OPENBOR_IMAGE");
	uint8_t head[GNW_IMAGE_HEAD];
	struct stat st;
	void *m;
	int fd;
	if(!path)
		return;
	fd = open(path, O_RDONLY);
	if(fd >= 0 && !getenv("OB_WHOLE") && pread(fd, head, sizeof(head), 0) == (ssize_t) sizeof(head)
	   && ((const gnw_image_header *) head)->version == GNW_IMAGE_CUT) {
		image_fd = fd;
		if(!gnw_image_open(head)) {
			printf("[pc] %s is not a sprite image\n", path);
			exit(1);
		}
		printf("[pc] sprite image %s, %u pieces\n", path, gnw_pieces->count);
		return;
	}
	if(fd < 0 || fstat(fd, &st) || (m = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0)) == MAP_FAILED) {
		printf("[pc] cannot map %s\n", path);
		exit(1);
	}
	if(!gnw_image_attach(m, (uint32_t) st.st_size)) {
		printf("[pc] %s is not a sprite image\n", path);
		exit(1);
	}
	printf("[pc] sprite image %s, %ld bytes\n", path, (long) st.st_size);
}

#ifndef GNW_NO_MAIN
int main(int argc, char *argv[]) {
	char *ob_argv[1] = { "openbor" };
	if(argc < 2) {
		fprintf(stderr, "usage: %s <pak-or-dir> [frames] [dump-every] [input-script]\n", argv[0]);
		return 1;
	}
	snprintf(packfile, sizeof(packfile), "%s", argv[1]);
	if(argc > 2)
		frames_max = atol(argv[2]);
	if(argc > 3)
		dump_every = atol(argv[3]);
	if(argc > 4)
		load_script(argv[4]);
	mkdir(savesDir, 0777);
	mkdir(logsDir, 0777);
	packfile_mode(0);
	attach_image();
	openborMain(1, ob_argv);
	borExit(0);
	return 0;
}
#endif
