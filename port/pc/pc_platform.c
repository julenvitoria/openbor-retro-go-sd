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
 *   (u d l r a b x y s=start e=select) held from that frame on; "-" = none.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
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
}
static const char *dump_dir = "frames"; /* relative to the working dir */

#define MAX_EVENTS 256
static struct { long frame; u32 keys; } events[MAX_EVENTS];
static int nevents = 0;
static u32 held_keys = 0;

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

static void apply_input(void) {
	int i;
	for(i = 0; i < nevents; i++)
		if(events[i].frame == frame_no)
			held_keys = events[i].keys;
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
	if(dump_every > 0 && frame_no % dump_every == 0)
		dump_ppm(src);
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

/* ---- control ------------------------------------------------------------- */

static const char *keynames[GNW_KEY_COUNT] = {
	"None", "Up", "Down", "Left", "Right", "A", "B", "X", "Y",
	"Start", "Select", "Game", "Time", "Shot"
};

void control_exit(void) { }
void control_init(int joy_enable) { (void) joy_enable; }
int control_usejoy(int enable) { (void) enable; return 0; }
int control_getjoyenabled(void) { return 0; }

void control_setkey(s_playercontrols *pcontrols, unsigned int flag, int key) {
	int k;
	if(!pcontrols)
		return;
	for(k = 0; k < 32; k++)
		if(flag & (1u << k))
			pcontrols->settings[k] = key;
}

int control_scankey(void) {
	int k;
	for(k = 1; k < GNW_KEY_COUNT; k++)
		if(held_keys & (1u << k))
			return k;
	return 0;
}

char *control_getkeyname(unsigned int keycode) {
	return (char *) (keycode < GNW_KEY_COUNT ? keynames[keycode] : "?");
}

void control_update(s_playercontrols **playercontrols, int numplayers) {
	int p, k;
	for(p = 0; p < numplayers; p++) {
		s_playercontrols *pc = playercontrols[p];
		u32 flags = 0;
		if(!pc)
			continue;
		if(p == 0)
			for(k = 0; k < 32; k++) {
				int key = pc->settings[k];
				if(key > 0 && key < GNW_KEY_COUNT && (held_keys & (1u << key)))
					flags |= 1u << k;
			}
		pc->newkeyflags = flags & ~pc->keyflags;
		pc->keyflags = flags;
	}
}

void control_rumble(int port, int msec) { (void) port; (void) msec; }
int keyboard_getlastkey(void) { return control_scankey(); }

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
			case 'x': k |= 1u << GNW_KEY_X; break;
			case 'y': k |= 1u << GNW_KEY_Y; break;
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

/* OPENBOR_IMAGE=<file.gnw>: the flash sprite image, mapped (not malloc'd,
   so the heap figures are what the console's would be) */
static void attach_image(void) {
	const char *path = getenv("OPENBOR_IMAGE");
	struct stat st;
	void *m;
	int fd;
	if(!path)
		return;
	fd = open(path, O_RDONLY);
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
