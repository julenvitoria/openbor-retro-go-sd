/*
 * OpenBOR on the Game & Watch (Retro-Go SD external core): the firmware side
 * and the engine's platform layer (what sdl/ is on a PC).
 *
 * Memory, as the core is linked (openbor_core.ld):
 *   RAM_EMU  entry, the SDK bridge, this file, the flash loader, the hot
 *            drawing code, .data, .bss; then the engine's heap (ob_heap.c)
 *   ITCM     the sprite and screen blitters that run every frame
 *   flash    the rest of the engine's code and constants, from
 *            /cores/openbor.ro, cached in the QSPI flash and run in place
 *   heap     what RAM_EMU has left, with DTCM and part of AHB added
 *
 * The pack (.pak) stays on the SD card and is read with the firmware's FILE
 * (gnw_libc.c). Its sprites come from <pack>.gnw, made on the PC by
 * openbor_mkimage and cached in flash here: loadsprite() reads them in
 * place (port/common/gnw_image.h). One cut in pieces (tools/pakchunks.py)
 * is copied a piece at a time, when a level or a character needs it.
 *
 * The engine owns its main loop (openborMain): what a core does each frame
 * -- input, the firmware's menu, sound, the LCD -- happens in
 * video_copy_screen(), which the engine calls once a frame.
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <setjmp.h>

#include "common.h"
#include "gw_lcd.h"
#include "gw_audio.h"
#include "rom_manager.h"
#include "odroid_system.h"
#include "odroid_overlay.h"
#include "odroid_settings.h"
#include "odroid_sdcard.h"
#include "gw_malloc.h"
#include "gw_core_bridge.h"

#include "gnwport.h"
#include "video.h"
#include "vga.h"
#include "control.h"
#include "sblaster.h"
#include "timer.h"
#include "types.h"
/* packfile.h pulls <dirent.h>, whose DIR clashes with FatFs's */
void packfile_mode(int mode);
#include "soundmix.h"
#include "gnw_image.h"
#include "gnw_control.h"
#include "gnw_pairs.h"
#include "ob_heap.h"
#include "sd_onecmd.h"
#include "ob_timing.h"
#include "gnw_flash_ro.h"

#define APP_ID          1           /* APPID_CORE */
#define SAMPLE_RATE     44100
#define FRAME_SAMPLES   (SAMPLE_RATE / 60)
#define LCD_W           GW_LCD_WIDTH
#define LCD_H           GW_LCD_HEIGHT

/* What the heap leaves the firmware (TIC-80's figures, measured there):
   1 KB of RAM_EMU; 12 KB of AHB for the flash cache's table (4 KB), the
   save slots' list and the files it opens (a FILE and its 1 KB buffer). */
#define RAM_RESERVE     (1 * 1024)
#define AHB_LEAVE       (12 * 1024)
#define DTCM_HEAP_MAX   (128 * 1024)
#define AHB_HEAP_MAX    (96 * 1024)
/* Where the AHB pool and the core's stack start, the same in every launch.
   The firmware's own heap ends a little higher or lower, and app_main gets a
   deeper or shallower stack, depending on how the game was opened (seen on
   the console: 0x3000C4C8..0x3000CDD0, 0x2001FB98 and 0x2001F920); a save
   state only fits the layout it was made in. */
#define AHB_HEAP_LO     0x3000F000u
#define AHB_HEAP_HI     0x3001AF00u
#define STACK_TOP       0x2001F200u
#define STACK_BOTTOM    0x2001A020u     /* the firmware's _stack_bottom */
#define STACK_PAINT     0x5AFE57ACu

extern uint32_t __CORE_BSS_END__;

/* Read by a probe: how far start-up got, frames, heap */
enum { ST_ENTRY = 1, ST_HEAP, ST_IMAGE, ST_CODE, ST_ENGINE, ST_RUNNING };
volatile uint32_t ob_stage, ob_frames;
volatile uint32_t ob_heap_size, ob_heap_used, ob_heap_peak;
volatile uint32_t ob_image_size, ob_ro_size;
volatile uint32_t ob_snd_under;

char packfile[128] = { "bor.pak" };
char savesDir[128] = { "/data/openbor" };
char logsDir[128] = { "/data/openbor" };
char screenShotsDir[128] = { "/data/openbor" };

int opengl = 0;
char *GfxBlitterNames[2] = { "None", NULL };     /* only read by the options menu */

static void fail(const char *what, const char *detail);

/* ------------------------------------------------------------------- input */

/* The firmware's names are not the console's: its START and SELECT are the
   GAME and TIME buttons, its X and Y the Zelda console's START and SELECT.
   PAUSE/SET stays the firmware's menu. What each button does: gnw_control.c. */
static uint32_t read_keys(const odroid_gamepad_state_t *joy)
{
    static const uint8_t from[][2] = {
        { ODROID_INPUT_UP, GNW_KEY_UP }, { ODROID_INPUT_DOWN, GNW_KEY_DOWN },
        { ODROID_INPUT_LEFT, GNW_KEY_LEFT }, { ODROID_INPUT_RIGHT, GNW_KEY_RIGHT },
        { ODROID_INPUT_A, GNW_KEY_A }, { ODROID_INPUT_B, GNW_KEY_B },
        { ODROID_INPUT_START, GNW_KEY_GAME }, { ODROID_INPUT_SELECT, GNW_KEY_TIME },
        { ODROID_INPUT_X, GNW_KEY_START }, { ODROID_INPUT_Y, GNW_KEY_SELECT },
    };
    uint32_t k = 0;
    for (size_t i = 0; i < sizeof from / sizeof *from; i++)
        if (joy->values[from[i][0]]) k |= 1u << from[i][1];
    return k;
}

bool gnw_is_mario(void)
{
    const gw_firmware_abi_t *abi = gw_firmware_abi();
    return abi->get_ofw_is_mario && abi->get_ofw_is_mario();
}

/* ------------------------------------------------------------------- timer */

static unsigned lastinterval;
/* the engine's clock: the firmware's tick minus this, which a loaded save
   state sets so the game's time goes on from where it was saved */
static uint32_t ss_tick_off;

void borTimerInit(void) { lastinterval = timer_gettick(); }
void borTimerExit(void) { }
unsigned timer_gettick(void) { return HAL_GetTick() - ss_tick_off; }

/* sdl/timer.c's arithmetic, on the firmware's millisecond tick */
unsigned timer_getinterval(unsigned freq)
{
    unsigned tickspassed, ebx, blocksize, now = timer_gettick();
    ebx = now - lastinterval;
    blocksize = 1000 / freq;
    ebx += 1000 % freq;
    tickspassed = ebx / blocksize;
    ebx -= ebx % blocksize;
    lastinterval += ebx;
    if ((now & 63) == 0) wdog_refresh();     /* loops that poll the clock (fade_out) */
    return tickspassed;
}

/* ------------------------------------------------------ save states (decl) */

static jmp_buf ss_jb;                   /* the frame's context, set each frame */
static uint32_t ss_sp;                  /* its stack pointer */
static uint32_t ss_base;                /* app_main's: the core's stack is below */
static bool ss_ready, ss_in_menu, ss_boot_pending;
static int8_t ss_boot_slot;
static char ss_load_path[192];          /* a load the menu asked for, done after it */
static char ss_pic_path[192];           /* the picture of the slot it saved, for ss_picture() */
volatile uint32_t ob_ss_saves, ob_ss_loads, ob_ss_refused, ob_ss_errors;
/* a test probe's stand-in for the menu: 1 save, 2 load, in slot ob_ss_test_slot,
   through the firmware's own calls (its file names, its screenshot) */
volatile uint32_t ob_ss_test, ob_ss_test_slot;
static void ss_do_load(void);
static bool ss_save(const char *path);
static void ss_picture(void);
static void ss_pictures(void);
static bool ss_load(const char *path);
static void ss_add_region(void *p, size_t n);
extern char __CORE_DATA_START__[];
#ifdef GNW_TIMING
static void fl_time(uint32_t n);
#endif

/* ------------------------------------------------------------------- sound */

/* TIC-80's ring: the DMA plays it at 44.1 kHz mono; each frame the mixer is
   asked for what the DMA took since the last one, so the sound runs at its
   own pace whatever the game's frame rate (the music buffers keep ~11
   frames ahead, soundmix.c). */
#define RING 4096
static int16_t ring[RING];
static volatile uint16_t ring_head, ring_tail;
static bool snd_on;
static int16_t mixbuf_s16[2 * 1024];

static int ring_fill(void) { return (ring_head - ring_tail) & (RING - 1); }

static void audio_restart(void)
{
    common_emu_state.frame_time_10us = (int16_t)(100000 / 60);
    audio_stop_playing();
    audio_clear_buffers();
    audio_start_playing((uint16_t)FRAME_SAMPLES);
    pcm_attach(ring, RING, &ring_head, &ring_tail);
    pcm_audio_enable(1);
}

static void audio_release(void)
{
    pcm_audio_enable(0);
    audio_stop_playing();
}

/* keep the ring two frames ahead of the DMA */
static void audio_fill_(void);
static void audio_fill(void)
{
    OB_T0();
    audio_fill_();
    OB_T1(9);
}
static void audio_fill_(void)
{
    static int vol, muted, k;
    if ((k++ & 3) == 0) {
        muted = common_emu_sound_loop_is_muted();
        vol = common_emu_sound_get_volume();
    }
    /* muted: played at volume 0, never with play = 0 (gmrunner's and
       TIC-80's lesson: the firmware then stops taking from the ring) */
    pcm_audio_set(muted ? 0 : vol, 1);
    if (!snd_on) return;
    int want = 2 * FRAME_SAMPLES - ring_fill();
    if (ring_fill() == 0 && ob_frames > 8) ob_snd_under++;
    while (want > 0) {
        int n = want > 1024 ? 1024 : want;
        update_sample((unsigned char *)mixbuf_s16, n * 4);   /* n stereo 16-bit frames */
        uint16_t h = ring_head;
        for (int i = 0; i < n; i++) {
            ring[h] = (int16_t)(((int)mixbuf_s16[2 * i] + mixbuf_s16[2 * i + 1]) >> 1);
            h = (uint16_t)((h + 1) & (RING - 1));
        }
        __asm__ volatile("" ::: "memory");
        ring_head = h;
        want -= n;
    }
}

/* for a loop that draws less than a picture a frame (fade_out) */
void gnw_sound_poll(void)
{
    if (ring_fill() < FRAME_SAMPLES) audio_fill();
}

int SB_playstart(int bits, int samplerate)
{
    /* the engine's default, 44.1 kHz 16-bit: what the ring plays */
    if (bits != 16 || samplerate != SAMPLE_RATE) return 0;
    snd_on = true;
    return 1;
}
void SB_playstop(void) { snd_on = false; }
void SB_setvolume(char dev, char volume) { (void)dev; (void)volume; }
void SB_updatevolume(int volume) { (void)volume; }

/* ------------------------------------------------------------------- video */

/* the LCD in RGB565, or in LUT8: one of the two all the time */
static union {
    struct {
        uint16_t lut[256];              /* the palette in the LCD's colours */
        uint16_t row[LCD_W];            /* a row on its way to the LCD */
    } rgb;
    gnw_pairs_t pairs;                  /* work: RETRO-GO's menu, a slot's picture */
} work;
static s_screen *last_screen;

/* LUT8: the LCD scans the 8-bit screen out through its own palette (the
   firmware's lcd_set_clut), so a frame is a plain copy, and the 150 KB of
   the LCD pool the two RGB565 buffers used to need is heap. The palette is
   sent when it changes, at the next frame. */
static bool lut8;
static uint8_t *lut8_bonus;
static size_t lut8_bonus_n;
static uint32_t clut[256];
static bool clut_dirty;

/* While RETRO-GO draws over the game the frame goes in other colours
   (gnw_pairs.c): the number in the palette, then, of each of the game's. */
static enum { NOTHING, OVER, MENU, BAR } on_top;        /* OVER: the volume bar, the FPS... and the game goes on; BAR: a copy's */
static uint8_t top_map[256];

static void video_mode_setup(void)
{
    /* Until the game sets its palette the screen is the firmware's ("Caching
       game file"). Its own colours it brings along, but not those of the
       battery's inside (its COLOR_GREEN and COLOR_RED, and the pure ones of
       older firmwares): with none like them here they came out as the
       theme's nearest, the outline's. */
    static const uint32_t start[16] = { 0, 0x00FA00, 0xDE2800, 0x00FF00, 0xFF0000, 0xFFA500 };
    const gw_firmware_abi_t *abi = gw_firmware_abi();
    if (!abi->lcd_setup_framebuffers || !abi->lcd_get_bonus_pool || !abi->lcd_set_clut) return;
    lcd_setup_framebuffers(LCD_MODE_LUT8);
    lcd_set_clut(start, 16);
    lcd_get_bonus_pool(&lut8_bonus, &lut8_bonus_n);
    lut8 = true;
}

void vga_setpalette(unsigned char *palette)
{
    if (lut8) {
        for (int i = 0; i < 256; i++) {
            uint32_t c = ((uint32_t)palette[3 * i] << 16) | ((uint32_t)palette[3 * i + 1] << 8) | palette[3 * i + 2];
            if (clut[i] != c) { clut[i] = c; clut_dirty = true; }
        }
        return;
    }
    for (int i = 0; i < 256; i++) {
        unsigned r = palette[3 * i], g = palette[3 * i + 1], b = palette[3 * i + 2];
        work.rgb.lut[i] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
}
void vga_set_color_correction(int gm, int br) { (void)gm; (void)br; }
void vga_vwait(void) { }

int video_set_mode(s_videomodes videomodes)
{
    return videomodes.hRes <= LCD_W && videomodes.vRes <= LCD_H && videomodes.pixel == 1;
}

static void wait_swap(void)
{
    OB_T0();
    uint32_t t0 = HAL_GetTick();
    while (lcd_is_swap_pending()) {
        wdog_refresh();
        if (HAL_GetTick() - t0 >= 100) break;
        cpumon_sleep();
    }
    OB_T1(4);
}

static void blit_map(const s_screen *src, uint8_t *fb, const uint8_t *map, int w, int h)
{
    for (int y = 0; y < h; y++, fb += LCD_W) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->width;
        for (int x = 0; x < w; x++) fb[x] = map[s[x]];
    }
}

/* the 8-bit screen through the palette, a row at a time (the LCD's buffers
   are uncached: each pixel written once, from a row converted in RAM) */
static void blit(const s_screen *src, void *fbv)
{
    uint16_t *fb = fbv;
    OB_T0();
#ifdef GNW_TIMING
    ob_in_blit = 1;
#endif
    int w = src->width < LCD_W ? src->width : LCD_W;
    int h = src->height < LCD_H ? src->height : LCD_H;
    int x0 = (LCD_W - w) / 2, y0 = (LCD_H - h) / 2;
    if (lut8) {
        uint8_t *fb8 = fbv;
        if (on_top)
            blit_map(src, fb8 + y0 * LCD_W + x0, top_map, w, h);
        else if (w == LCD_W && src->width == LCD_W)
            memcpy(fb8 + y0 * LCD_W, src->data, (size_t)w * h);
        else
            for (int y = 0; y < h; y++)
                memcpy(fb8 + (y0 + y) * LCD_W + x0, (const uint8_t *)src->data + y * src->width, w);
        h = 0;
    }
    for (int y = 0; y < h; y++) {
        const uint8_t *s = (const uint8_t *)src->data + y * src->width;
        for (int x = 0; x < w; x++) work.rgb.row[x] = work.rgb.lut[s[x]];
        memcpy(fb + (y0 + y) * LCD_W + x0, work.rgb.row, w * 2);
    }
#ifdef GNW_TIMING
    ob_in_blit = 0;
#endif
    OB_T1(3);
}

/* the palette for the frame about to be drawn, at the next swap (none may be
   pending: the frame on the screen would get it) */
static void put_palette(const s_screen *src, int top)
{
    if (!lut8) return;
    bool fresh = top != (int)on_top || clut_dirty;
    int w = src->width < LCD_W ? src->width : LCD_W;
    int h = src->height < LCD_H ? src->height : LCD_H;
    on_top = top;
    clut_dirty = false;
    if (top == OVER)
        fresh = gnw_over_palette(&work.pairs, top_map, clut, (const uint8_t *)src->data, src->width, w, h, fresh);
    else if (top == MENU && fresh)
        gnw_menu_palette(&work.pairs, top_map, clut, (const uint8_t *)src->data, src->width, w, h);
    if (!fresh) return;
    if (!top) memcpy(work.pairs.u.palette, clut, sizeof clut);  /* what is on the screen, whatever the game sets next */
    lcd_set_clut(work.pairs.u.palette, 256);
}

/* Over the game running the firmware may also show the FPS, if asked to, and
   that the battery is low, and it does not say so: seen by what it leaves in
   the frame, at the top left and in the middle. */
static bool drawn_over(const s_screen *src, const uint8_t *fb)
{
    static const struct { uint8_t x, y; } where[] = { { 4, 3 }, { 4, 5 }, { 4, 7 }, { 144, 120 } };
    if (!lut8 || src->width != LCD_W || src->height != LCD_H) return false;
    for (size_t i = 0; i < sizeof where / sizeof *where; i++) {
        int at = where[i].y * LCD_W + where[i].x;
        const uint8_t *s = (const uint8_t *)src->data + at;
        for (int x = 0; x < 32; x++)
            if (fb[at + x] != (on_top ? top_map[s[x]] : s[x])) return true;
    }
    return false;
}

/* the game behind the firmware's menu */
static void repaint(void)
{
    if (!last_screen) return;
    wait_swap();
    put_palette(last_screen, MENU);
    blit(last_screen, lcd_get_active_buffer());
}

/* The picture that goes with a save slot, in the few colours its file has
   room for. The firmware takes them from the palette set here; the right one
   is back with the next frame, before any swap. */
static void *photo(const uint32_t pal[256])
{
    const s_screen *src = last_screen;
    if (!lut8 || !src) {
        repaint();
        return lcd_get_active_buffer();
    }
    int w = src->width < LCD_W ? src->width : LCD_W;
    int h = src->height < LCD_H ? src->height : LCD_H;
    wait_swap();
    uint8_t *fb = lcd_get_active_buffer();
    wdog_refresh();
    gnw_photo_palette(&work.pairs, top_map, pal, (const uint8_t *)src->data, src->width, w, h);
    memset(fb, 0, LCD_W * LCD_H);
    blit_map(src, fb + (LCD_H - h) / 2 * LCD_W + (LCD_W - w) / 2, top_map, w, h);
    lcd_set_clut(work.pairs.colour, GNW_PHOTO_COLOURS);
    clut_dirty = true;
    wdog_refresh();
    return fb;
}

static void *gnw_screenshot(void) { return photo(clut); }

/* The last frame behind a copy's bar, in as few colours: the bar, unlike
   RETRO-GO's menu, does not put its own in the palette, and has them only
   next to a small one. With the colours the frame was drawn with, that the
   game may have changed already for the next screen's. */
static __attribute__((noinline)) void behind_bar(void)
{
    uint32_t was[256];
    if (!last_screen || on_top == BAR) return;
    for (int i = 0; i < 256; i++)
        was[i] = on_top == MENU ? clut[i] : work.pairs.u.palette[on_top ? top_map[i] : i];
    photo(was);
    on_top = BAR;
}

#ifdef GNW_TIMING
volatile uint32_t ob_late[13];
volatile uint32_t ob_hitch[1 + 64];      /* how many frames of 60 ms or more; and the last 64: its number << 16 | its ms */
#endif
int video_copy_screen(s_screen *src)
{
#ifdef GNW_TIMING
    static uint32_t last;
    uint32_t now = OB_NOW();
    if(last) {
        uint32_t d = now - last;
        ob_cyc[7] += d;
        if (d > 7000000) ob_cyc[10]++;          /* > 25 ms: missed one LCD frame */
        if (d > 11200000) ob_cyc[11]++;         /* > 40 ms: missed two */
        if (d > ob_cyc[12]) ob_cyc[12] = d;     /* the longest (the tool resets it) */
    }
    last = now;
    /* the same on the millisecond tick: the cycle counter stops while the
       core sleeps for the LCD, the tick does not (and neither runs while
       the probe holds the core, so these leave its halts out) */
    {
        uint32_t ms = HAL_GetTick(), dm = ms - ob_cyc[13];
        /* what a late frame spent: each counter's step since the last
           frame, summed over the late ones (the tool compares them with
           the average frame) */
        static uint32_t prev[10], prevt;
        extern u32 borTime;
        if (ob_cyc[13]) {
            if (dm >= 25) ob_cyc[14]++;
            if (dm >= 42) ob_cyc[15]++;
            if (dm >= 60) ob_hitch[1 + (ob_hitch[0]++ & 63)] = ob_frames << 16 | (dm > 0xFFFF ? 0xFFFF : dm);
            uint32_t dt = borTime - prevt;
            if (dt > 100) dt = 0;               /* borTime restarted */
            if (dm >= 25) {
                for (int i = 0; i < 10; i++) ob_late[i] += ob_cyc[i] - prev[i];
                ob_late[11] += dt;
            }
            ob_late[12] += dt;
        }
        for (int i = 0; i < 10; i++) prev[i] = ob_cyc[i];
        prevt = borTime;
        ob_cyc[13] = ms;
    }
#endif
    odroid_gamepad_state_t joy;
    wdog_refresh();
    last_screen = src;
    common_emu_frame_loop();
    ss_ready = true;
    if (ss_boot_pending) {      /* "Resume game" from the launcher: at the first frame */
        ss_boot_pending = false;
        odroid_system_emu_load_state(ss_boot_slot);
        if (ss_load_path[0]) ss_do_load();
    }
    odroid_input_read_gamepad(&joy);
    odroid_dialog_choice_t options[] = { ODROID_DIALOG_CHOICE_LAST };
    /* A save state is this frame's stack from here up, the core's RAM and
       this context: a load comes back here, past the menu that asked. */
    if (setjmp(ss_jb) == 0) {
        __asm volatile ("mov %0, sp" : "=r" (ss_sp));
        ss_in_menu = true;
        common_emu_input_loop(&joy, options, &repaint);
#ifdef GNW_TIMING
        if (ob_fl_test) {
            fl_time(ob_fl_test);
            ob_fl_test = 0;
        }
#endif
        if (ob_ss_test) {
            uint32_t t = ob_ss_test;
            ob_ss_test = 0;
            /* the slot's file as the firmware names it (strdup'd by the firmware: left, a test only) */
            char *path = gw_firmware_abi()->odroid_system_get_path
                ? gw_firmware_abi()->odroid_system_get_path(ODROID_PATH_SAVE_STATE + (int)ob_ss_test_slot, ACTIVE_FILE->path) : NULL;
            if (path && t == 1) ss_save(path);
            else if (path && t == 2) ss_load(path);
            else if (t == 3) {      /* as a launch from the launcher's slot list: the next frame, through the firmware */
                ss_boot_slot = (int8_t)ob_ss_test_slot;
                ss_boot_pending = true;
            }
        }
        ss_in_menu = false;
        ss_picture();
        if (ss_load_path[0]) ss_do_load();
    } else {
        __asm__ volatile("cpsie i" ::: "memory");
        ss_in_menu = false;
        ob_ss_loads++;
        memset(&joy, 0, sizeof joy);
        src = last_screen;
    }
    gnw_buttons(read_keys(&joy));
    wait_swap();
    static uint8_t over;                /* frames it is still taken to be drawing (the battery's blinks) */
    if (over) over--;
    put_palette(src, over || common_emu_state.overlay != INGAME_OVERLAY_NONE ? OVER : NOTHING);
    uint8_t *fb = lcd_get_active_buffer();
    blit(src, fb);
    common_ingame_overlay();
    if (over < 128 && drawn_over(src, fb)) over = 255;
    lcd_swap();
    audio_fill();
    ob_frames++;
    if ((ob_frames & 63) == 0) {
        size_t s, u, p;
        ob_heap_stats(&s, &u, &p);
        ob_heap_used = (uint32_t)u;
        ob_heap_peak = (uint32_t)p;
    }
    return 1;
}

void video_clearscreen(void) { lcd_clear_buffers(); }
void video_fullscreen_flip(void) { }
void video_stretch(int enable) { (void)enable; }

/* ---------------------------------------------------------------- the rest */

void savepng(const char *filename, s_screen *screen, u8 *pal)
{
    (void)filename; (void)screen; (void)pal;
}

void borExit(int reset)
{
    (void)reset;
    audio_release();
    odroid_system_switch_app(0);
    for (;;) wdog_refresh();
}

static void core_shutdown(void) { }
static void sleep_wake(void)
{
    odroid_audio_init(SAMPLE_RATE);
    audio_restart();
}

static void fail(const char *what, const char *detail)
{
    printf("openbor: %s %s\n", what, detail ? detail : "");
    /* the error screen in the firmware's usual mode (the heap is not used
       again: the bonus pool may go) */
    if (lut8) { lcd_setup_framebuffers(LCD_MODE_RGB565); lut8 = false; }
    gw_firmware_abi()->draw_error_screen("OpenBOR", what, detail ? detail : "");
    lcd_swap();
    for (;;) {
        wdog_refresh();
        odroid_gamepad_state_t joy;
        odroid_input_read_gamepad(&joy);
        if (joy.values[ODROID_INPUT_B] || joy.values[ODROID_INPUT_POWER])
            odroid_system_switch_app(0);
        HAL_Delay(20);
    }
}

/* openbor.c's borShutdown with an error: show it, wait for B */
void gnw_shutdown_error(const char *caller, const char *msg)
{
    char line[48];
    size_t n = 0;
    while (msg[n] && msg[n] != '\n' && msg[n] != '\r' && n < sizeof line - 1) n++;
    memcpy(line, msg, n);
    line[n] = 0;
    printf("openbor: shutdown from %s: %s\n", caller, msg);
    fail(line, caller);
}

#ifdef GNW_TIMING
/* what the firmware's own heap is left with, painted: what it never used of
   it since is still so (its address, its size) */
volatile uint32_t ob_ahb[2];
#endif

static void *heap_block(void *p, size_t n, size_t cap, size_t *out)
{
    *out = 0;
    if (!p) return NULL;
    uintptr_t a = ((uintptr_t)p + 7) & ~(uintptr_t)7, e = ((uintptr_t)p + n) & ~(uintptr_t)7;
    if (e <= a) return NULL;
    *out = e - a < cap ? e - a : cap;
    return (void *)a;
}

static void heap_setup(void)
{
    ram_start = (uint32_t)&__CORE_BSS_END__;
    size_t avail = ram_get_free_size();
    size_t heap_n = avail > RAM_RESERVE ? avail - RAM_RESERVE : 0;
    void *heap_mem = heap_n ? heap_block(ram_malloc(heap_n), heap_n, SIZE_MAX, &heap_n) : NULL;
    if (!heap_mem || !ob_heap_init(heap_mem, heap_n)) fail("no memory for the heap", NULL);
    ss_add_region(__CORE_DATA_START__, (size_t)((char *)&__CORE_BSS_END__ - __CORE_DATA_START__));
    ss_add_region(heap_mem, heap_n);
    size_t lcd_n = 0;
    if (lut8_bonus && lut8_bonus_n > 16 * 1024) {
        void *p = heap_block(lut8_bonus, lut8_bonus_n, SIZE_MAX, &lcd_n);
        if (!ob_heap_add_big(p, lcd_n)) lcd_n = 0;
        else ss_add_region(p, lcd_n);
    }
    size_t dn = dtc_get_free_size(), an = ahb_get_free_size(), dtc_n = 0, ahb_n = 0;
    if (dn > 16 * 1024) {
        dtc_n = dn - 2 * 1024;
        void *p = heap_block(dtc_malloc(dtc_n), dtc_n, DTCM_HEAP_MAX, &dtc_n);
        if (!ob_heap_add(p, dtc_n)) dtc_n = 0;
        else ss_add_region(p, dtc_n);
    }
    if (an > AHB_LEAVE + 16 * 1024) {
        ahb_n = an - AHB_LEAVE;
        void *p = heap_block(ahb_malloc(ahb_n), ahb_n, AHB_HEAP_MAX, &ahb_n);
        uintptr_t lo = (uintptr_t)p, hi = lo + ahb_n;
        if (p && lo <= AHB_HEAP_LO && hi >= AHB_HEAP_HI) {
            p = (void *)AHB_HEAP_LO;
            ahb_n = AHB_HEAP_HI - AHB_HEAP_LO;
        } else printf("openbor: AHB pool at %08x+%u: states will not fit other launches\n", (unsigned)lo, (unsigned)ahb_n);
        if (!ob_heap_add(p, ahb_n)) ahb_n = 0;
        else ss_add_region(p, ahb_n);
    }
    /* itc_malloc says no with 0xffffffff, not NULL */
    size_t in = itc_get_free_size(), itc_n = 0;
    if (in > 4096 + 256) {
        itc_n = in - 256;
        void *p = itc_malloc(itc_n);
        if (p == (void *)0xffffffff) p = NULL;
        p = heap_block(p, itc_n, SIZE_MAX, &itc_n);
        if (!ob_heap_add(p, itc_n)) itc_n = 0;
        else ss_add_region(p, itc_n);
    }
#ifdef GNW_TIMING
    for (uint32_t n = AHB_LEAVE; n >= 1024 && !ob_ahb[1]; n -= 256) {
        uint32_t *p = gw_firmware_abi()->malloc(n);
        if (!p) continue;
        for (uint32_t i = 0; i < n / 4; i++) p[i] = STACK_PAINT;
        ob_ahb[0] = (uint32_t)(uintptr_t)p;
        ob_ahb[1] = n;
        gw_firmware_abi()->free(p);
    }
#endif
    ob_heap_size = (uint32_t)(heap_n + dtc_n + ahb_n + itc_n + lcd_n);
    printf("openbor: heap %u KB + DTCM %u KB (of %u free) + AHB %u KB (of %u free) + ITCM %u B + LCD %u KB\n",
           (unsigned)(heap_n >> 10), (unsigned)(dtc_n >> 10), (unsigned)(dn >> 10), (unsigned)(ahb_n >> 10),
           (unsigned)(an >> 10), (unsigned)itc_n, (unsigned)(lcd_n >> 10));
}

/* A file just copied to the flash can be read as what was there before. Seen
   on the console, 2026-12-24: Mortal Kombat Unlimited read with the header of
   the game that was there, and right once the caches were emptied; Night
   Slashers X refused, with a right copy in the flash, and taken at the next
   start. What leaves the old line in the cache is not known. So the caches are
   emptied after every file the firmware hands out. */
#define CPU_REG(a) (*(volatile uint32_t *)(a))
static void forget_caches(void)
{
    /* The Cortex-M7's own registers (ST's PM0253, cache maintenance): CSSELR
       chooses the L1 data cache, CCSIDR says its shape, DCCISW writes back and
       drops the line of a set and a way, ICIALLU drops all the code cache. */
    uint32_t shape, set_shift, way_shift, last_set, last_way, set, way;

    CPU_REG(0xE000ED84) = 0;
    __asm__ volatile("dsb" ::: "memory");
    shape = CPU_REG(0xE000ED80);
    set_shift = (shape & 7) + 4;                    /* bytes of a line, as a power of two */
    last_way = shape >> 3 & 0x3ff;                  /* 3: four ways */
    last_set = shape >> 13 & 0x7fff;
    way_shift = (uint32_t)__builtin_clz(last_way);  /* the way goes in the top bits */
    for (way = 0; way <= last_way; way++)
        for (set = 0; set <= last_set; set++)
            CPU_REG(0xE000EF74) = way << way_shift | set << set_shift;
    __asm__ volatile("dsb" ::: "memory");
    CPU_REG(0xE000EF50) = 0;
    __asm__ volatile("dsb\n\tisb" ::: "memory");
}

/* for a probe: the looks the image's header took to be one (1, at once; 2,
   once the caches were emptied; more, the flash was not ready), and what was
   there at the first */
volatile uint32_t ob_image_looks, ob_image_first[4];

/* ------------------------------------------------------ the image's pieces

   Each is kept in the firmware's flash cache by itself, under a name made of
   the image's id and the piece's number, so what was copied once is there the
   next time, and what the cache overwrites is copied again alone. Its bytes
   are always checked before they are used: a wrong copy cannot be taken out
   of the cache, so the next one goes under another name. */

/* gw_flash_alloc.c, in no SDK header; its flash_stream_t is nine words, the
   second one the address it writes to */
const uint8_t *lookup_data_in_flash(const char *key, uint32_t *size_out);
bool store_data_begin(void *st, const char *key, uint32_t total_size);
bool store_data_append(void *st, const uint8_t *buf, uint32_t len);
const uint8_t *store_data_finish(void *st);
void store_data_abort(void *st);
unsigned int crc32_le(unsigned int crc, const unsigned char *buf, unsigned int len);
void odroid_overlay_draw_progress_bar(const char *header, uint8_t progress);
const char *gnw_text_copying(void);     /* gnw_text.c */

#define PIECE_NAMES 8
#define PIECE_TRIES 3
#define FLASH_BLOCK 0x10000u            /* erased at once; smaller parts take almost twice as long */
static char image_path[160];
/* for a probe: pieces copied, their KB, the ms it took; found there, and the
   ms looking; looks that read them wrong; no room for one; the number of the
   last one copied and where it is; the bar, 100 when nothing is copied */
enum { PC_COPIED, PC_KB, PC_MS, PC_FOUND, PC_FIND_MS, PC_WRONG, PC_NO_ROOM, PC_LAST, PC_AT, PC_BAR, PC_N };
volatile uint32_t ob_pc[PC_N];

/* what the firmware must have for it (sylverb's, since the arcade cores) */
static bool pieces_supported(void)
{
    const gw_firmware_abi_t *abi = gw_firmware_abi();
    return abi->size >= offsetof(gw_firmware_abi_t, odroid_overlay_draw_progress_bar) + sizeof(void *)
        && abi->lookup_data_in_flash && abi->store_data_begin && abi->store_data_append
        && abi->store_data_finish && abi->store_data_abort && abi->crc32_le && abi->odroid_overlay_draw_progress_bar;
}

uint32_t gnw_crc32(uint32_t crc, const uint8_t *p, uint32_t n)
{
    while (n) {
        uint32_t k = n < FLASH_BLOCK ? n : FLASH_BLOCK;
        wdog_refresh();
        crc = crc32_le(crc, p, k);
        p += k;
        n -= k;
    }
    return crc;
}

static const char *piece_name(char name[40], uint32_t id, unsigned k, int n)
{
    snprintf(name, 40, "openbor/%08lx/%u/%d", (unsigned long)id, k, n);
    return name;
}

static bool piece_good(const uint8_t *at, const gnw_image_piece *p, unsigned k)
{
    for (int look = 0; ; look++) {
        /* the first one's sum leaves out the table, where it is written */
        uint32_t from = k ? 0 : ((const gnw_image_table *)(at + sizeof(gnw_image_header)))->entries_off;
        if (from < p->size && gnw_crc32(0, at + from, p->size - from) == p->sum) return true;
        ob_pc[PC_WRONG]++;
        if (look == 5) return false;
        if (look) HAL_Delay(20);
        forget_caches();
    }
}

const uint8_t *gnw_piece_find(unsigned k, const gnw_image_piece *p, uint32_t id)
{
    uint32_t t0 = HAL_GetTick();
    const uint8_t *at = NULL;
    for (int n = 0; n < PIECE_NAMES; n++) {
        char name[40];
        uint32_t size = 0;
        if (!(at = lookup_data_in_flash(piece_name(name, id, k, n), &size))) break;
        if (size == p->size && piece_good(at, p, k)) break;
        at = NULL;
    }
    if (at) ob_pc[PC_FOUND]++;
    t0 = HAL_GetTick() - t0;
    ob_pc[PC_FIND_MS] += t0;
    ss_tick_off += t0;                  /* the game's clock stood still */
    return at;
}

/* over the game's last frame; not for every bit copied, it takes some ms */
static void piece_bar(uint32_t done, uint32_t total)
{
    static uint32_t last;
    if (done && done < total && HAL_GetTick() - last < 200) return;
    last = HAL_GetTick();
    uint32_t now = ob_pc[PC_BAR] = (done >> 10) * 100 / (total >> 10);
    behind_bar();
    lcd_sleep_while_swap_pending();
    odroid_overlay_draw_progress_bar(gnw_text_copying(), (uint8_t)now);
    lcd_sync();
    lcd_swap();
}

/* false: there is no room for it */
static bool piece_begin(uint32_t *st, const char *name, uint32_t size)
{
    if (!store_data_begin(st, name, size)) return false;
    uint32_t in = st[1] % FLASH_BLOCK;
    if (!in || st[1] - 0x90000000u >= 0x10000000u) return true;
    /* another core's file ended inside a block: what is left of it, passed over */
    if (store_data_begin(st, name, FLASH_BLOCK - in)) store_data_abort(st);
    return store_data_begin(st, name, size);
}

const uint8_t *gnw_piece_copy(unsigned k, const gnw_image_piece *p, uint32_t id, uint32_t done, uint32_t total)
{
    static uint32_t st[16];
    const uint8_t *at = NULL;
    uint32_t t0 = HAL_GetTick(), step = 16384;
    uint8_t *own = ob_heap_try(step), *buf = own;
    if (!own) {
        buf = (uint8_t *)mixbuf_s16;    /* nothing is mixed meanwhile */
        step = sizeof mixbuf_s16;
    }
    for (int n = 0, tries = 0; !at; ) {
        char name[40];
        uint32_t size, i = 0;
        while (n < PIECE_NAMES && lookup_data_in_flash(piece_name(name, id, k, n), &size)) n++;    /* wrong copies */
        if (n == PIECE_NAMES || ++tries > PIECE_TRIES) fail("the game cannot be copied", image_path);
        FILE *f = fopen(image_path, "rb");
        if (!f || fseek(f, (long)p->off, SEEK_SET)) fail("cannot be read", image_path);
        if (!piece_begin(st, name, p->size)) {
            fclose(f);
            ob_pc[PC_NO_ROOM]++;
            break;
        }
        for (; i < p->size; i += step) {
            uint32_t want = p->size - i < step ? p->size - i : step;
            piece_bar(done + i, total);
            wdog_refresh();
            if (SD_FREAD(buf, want, f) != want || !store_data_append(st, buf, want)) break;
        }
        fclose(f);
        if (i < p->size) store_data_abort(st);
        else at = store_data_finish(st);
        forget_caches();
        if (at && !piece_good(at, p, k)) at = NULL;
    }
    free(own);
    piece_bar(done + p->size, total);
    if (at) {
        ob_pc[PC_COPIED]++;
        ob_pc[PC_KB] += p->size >> 10;
        ob_pc[PC_LAST] = k;
        ob_pc[PC_AT] = (uint32_t)(uintptr_t)at;
    }
    t0 = HAL_GetTick() - t0;
    ob_pc[PC_MS] += t0;
    ss_tick_off += t0;
    return at;
}

static void load_cold(void)
{
    if (ob_ro_size) return;
    if (!ob_load_flash_cold()) fail("missing", OB_FLASH_RO_PATH);
    forget_caches();
    ob_ro_size = ob_flash_ro_size();
}

/* <pack>.gnw next to the pack: the sprites, encoded on the PC */
static void load_image(const char *pak)
{
    char *path = image_path;
    const char *dot = strrchr(pak, '.');
    size_t n = dot ? (size_t)(dot - pak) : strlen(pak);
    if (n > sizeof(image_path) - 5) return;
    memcpy(path, pak, n);
    memcpy(path + n, ".gnw", 5);
    FILE *f = fopen(path, "rb");
    if (!f) {
        printf("openbor: no sprite image %s: sprites decoded into RAM\n", path);
        return;
    }
    uint32_t head[GNW_IMAGE_HEAD / 4];
    const gnw_image_header *hd = (const gnw_image_header *)head;
    bool cut = fread(head, 1, sizeof head, f) == sizeof head && hd->version == GNW_IMAGE_CUT;
    fclose(f);
    uint32_t size = 0;
    if (cut && pieces_supported()) {
        load_cold();                    /* gnw_pieces.c is there */
        if (!gnw_image_open((const uint8_t *)head)) fail("bad sprite image", path);
        size = hd->file_size;
        goto of_this_pack;
    }
    const uint8_t *img = odroid_overlay_cache_file_in_flash(path, &size, false);
    for (int i = 0; img && i < 4; i++) ob_image_first[i] = ((const uint32_t *)img)[i];
    for (ob_image_looks = 1; !img || !gnw_image_attach(img, size); ob_image_looks++) {
        if (!img || ob_image_looks > 6) fail("bad sprite image", path);
        if (ob_image_looks > 1) HAL_Delay(20);
        forget_caches();
    }
    forget_caches();
    if (ob_image_looks > 1)
        printf("openbor: the image's header took %lu looks, at first %08lx %08lx %08lx %08lx\n", (unsigned long)ob_image_looks,
               (unsigned long)ob_image_first[0], (unsigned long)ob_image_first[1], (unsigned long)ob_image_first[2], (unsigned long)ob_image_first[3]);
    /* its pack directory holds offsets into one pack: refuse another */
of_this_pack:
    f = fopen(pak, "rb");
    long pak_size = -1;
    if (f && fseek(f, 0, SEEK_END) == 0) pak_size = ftell(f);
    if (f) fclose(f);
    if (pak_size != (long)gnw_image_pack_size()) fail("sprite image made from another pack", path);
    ob_image_size = size;
}

/* ------------------------------------------------------------ save states

   Retro-Go owns the menu, the slots and the file names, and calls ss_save()
   and ss_load() with a path. A state is the core's own RAM as it is:

     .data + .bss        the engine's globals, the heap's books
     the heap's regions  main RAM, the LCD pool, DTCM, AHB, ITCM
     the stack           from video_copy_screen's frame up to app_main

   plus the context setjmp took in video_copy_screen just before the menu.
   A load puts it all back and longjmps there, so the game goes on from the
   frame it was saved in, whatever the menu was called from (the menu's own
   frames are never in a state: POWER's save would otherwise switch the
   console off again when that state is loaded).

   THE SAME BUILD, THE SAME LAYOUT, THE SAME GAME, OR NOTHING: pointers in
   the image are absolute. The header carries the build stamp, the region
   table, the stack's top and the game (its pack's size, its image's size
   and checksum); a load that does not match is refused before a byte is
   written. The sprite image and openbor.ro live in the flash cache, which
   may have put them elsewhere since: the header says where they were (of an
   image in pieces, the state's own table) and a load moves every word that
   pointed into them. The pieces the state points into, or its level needs,
   are brought before anything is written. Files are opened again
   by name, the clock goes on from the saved time, and the sound starts
   afresh. */

extern char __CORE_DATA_START__[];
#define SS_MAGIC     "OBORSS01"
#define SS_VERSION   3u
#define SS_SECTOR    4096u     /* what each part of a state is filled up to: see ss_xfer() */
#define SS_MAXREG    8u
#define SS_STACK_MAX (48u * 1024u)

typedef struct { uint32_t addr, len; } ss_reg_t;
typedef struct {
    char     magic[8];
    uint32_t version, hdr_bytes;
    char     build[32];
    uint32_t nreg;
    ss_reg_t reg[SS_MAXREG];
    uint32_t img_base, img_size, img_crc, pak_size;
    uint32_t ro_base, ro_size;
    uint32_t base, sp, n, tick;
    uint32_t pieces[GNW_PIECE_WORDS];   /* the image's that the state needs */
} ss_hdr_t;

static const char ss_build[32] = __DATE__ " " __TIME__;
static ss_reg_t ss_reg[SS_MAXREG];
static uint32_t ss_nreg;

static void ss_add_region(void *p, size_t n)
{
    if (p && n && ss_nreg < SS_MAXREG)
        ss_reg[ss_nreg++] = (ss_reg_t){ (uint32_t)(uintptr_t)p, (uint32_t)n };
}

bool ob_fds_save_ready(void);
void ob_fds_live(void *live[16]);
bool ob_fds_reopen(void *live[16]);
extern volatile uint32_t ob_ro_flash;

static uint32_t ss_img_crc(void)
{
    if (gnw_pieces) return gnw_pieces->id;
    const uint8_t *p = gnw_image_base();
    uint32_t n = ob_image_size < 4096 ? ob_image_size : 4096, c = 0xFFFFFFFFu;
    if (!p) return 0;
    for (uint32_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & -(c & 1u));
    }
    return ~c;
}

static void ss_header(ss_hdr_t *h)
{
    memset(h, 0, sizeof *h);
    memcpy(h->magic, SS_MAGIC, 8);
    h->version = SS_VERSION;
    h->hdr_bytes = sizeof *h;
    memcpy(h->build, ss_build, sizeof h->build);
    h->nreg = ss_nreg;
    memcpy(h->reg, ss_reg, sizeof h->reg);
    h->img_base = (uint32_t)(uintptr_t)gnw_image_base();
    h->img_size = ob_image_size;
    h->img_crc = ss_img_crc();
    h->pak_size = (uint32_t)gnw_image_pack_size();
    h->ro_base = ob_ro_flash;
    h->ro_size = ob_flash_ro_size();
    h->base = ss_base;
}

/* One part of a state (the header, a region, the stack), in 8 KB pieces with
   the watchdog fed between them. In the file a part takes whole blocks of
   4 KB, its end filled up with zeros. That gains little by itself: 1 MB went
   from 2.4 to 2.2 s on the console. The card is not what holds it: the same
   file written by a test program, 4 KB at a time too, takes 0.6 s. Why a save
   takes three times that is not known yet. */
static bool ss_xfer(FILE *f, void *p, uint32_t n, int wr)
{
    static const uint8_t zero[64];
    uint8_t *b = p;
    uint32_t pad = -n & (SS_SECTOR - 1);
    while (n) {
        uint32_t k = n < 8192u ? n : 8192u;
        wdog_refresh();
        if ((wr ? SD_FWRITE(b, k, f) : SD_FREAD(b, k, f)) != k) return false;
        b += k;
        n -= k;
    }
    if (!wr) return !pad || fseek(f, (long)pad, SEEK_CUR) == 0;
    while (pad) {
        uint32_t k = pad < sizeof zero ? pad : sizeof zero;
        if (fwrite(zero, 1, k, f) != k) return false;
        pad -= k;
    }
    return true;
}

#ifdef GNW_TIMING
/* the flash cache timed (ob_timing.h): the core's code, over and over */
static void fl_time(uint32_t n)
{
    extern char __RAM_EMU_START__[];
    static uint32_t st[16];
    const uint8_t *from = (const uint8_t *)__RAM_EMU_START__, *p;
    char key[32];
    snprintf(key, sizeof key, "openbor-time-%lu", (unsigned long)n);
    ob_fl_ok = 0;
    ob_fl_at = 0;
    if (!store_data_begin(st, key, 64u * 16384u)) return;
    for (int i = 0; i < 64; i++) {
        uint32_t t = OB_NOW();
        bool ok = store_data_append(st, from, 16384);
        ob_fl_us[i] = (OB_NOW() - t) / 280u;
        if (!ok) { store_data_abort(st); return; }
    }
    p = store_data_finish(st);
    forget_caches();
    for (int i = 0; p && i < 64; i++) ob_fl_ok += !memcmp(p + i * 16384, from, 16384);
    ob_fl_at = (uint32_t)(uintptr_t)p;
}

/* the state just saved, read back through stdio and compared with the memory:
   only what changed since it was written may differ (counters, the sound) */
static void ss_verify(const char *path, const ss_hdr_t *h)
{
    static uint8_t got[SS_SECTOR];
    uint32_t dif = 0, first = 0, last = 0;
    FILE *f = fopen(path, "rb");
    if (!f || fread(got, 1, SS_SECTOR, f) != SS_SECTOR || memcmp(got, h, sizeof *h)) dif = 0x1000000;
    for (uint32_t i = 0; f && i <= h->nreg; i++) {
        const uint8_t *p = (const uint8_t *)(uintptr_t)(i < h->nreg ? h->reg[i].addr : h->sp);
        for (uint32_t n = i < h->nreg ? h->reg[i].len : h->n; n; ) {
            uint32_t k = n < SS_SECTOR ? n : SS_SECTOR;
            wdog_refresh();
            if (fread(got, 1, SS_SECTOR, f) != SS_SECTOR) { dif |= 0x2000000; break; }
            for (uint32_t j = 0; j < k; j++)
                if (got[j] != p[j] && (uint32_t)(p + j - got) >= SS_SECTOR) {
                    if (!dif++) first = (uint32_t)(uintptr_t)(p + j);
                    last = (uint32_t)(uintptr_t)(p + j);
                }
            p += k;
            n -= k;
        }
    }
    if (f && fread(got, 1, 1, f)) dif |= 0x4000000;     /* something after the end */
    if (f) fclose(f);
    ob_ss_dif[0] = dif; ob_ss_dif[1] = first; ob_ss_dif[2] = last;
}
#endif

/* the engine's Movie Mode keeps its own FILE * open, which another boot
   could not use: no state while a movie is recorded or played */
extern FILE *moviefile;                 /* movie.c */

/* Words that point into the sprite image or openbor.ro: said which of their
   pieces, for a save; or, in a load, moved to where those are now. All in ONE
   pass: the new place of one may lie over the old place of another, and a
   word already moved must not be moved again.

   Four bytes of a colour table may look like such a word, and moving it
   leaves wrong dots on the screen. So the heap is walked block by block,
   without what was marked as bytes when it was allocated (GNW_BYTES in the
   engine), and the palettes that sit among pointers are left alone. */
int gnw_palettes(unsigned char *at[], unsigned size[]);     /* openbor.c */

#define SS_PLACES (GNW_PIECE_WORDS * 32 + 1)
typedef struct {
    unsigned n;                         /* the image, or its pieces, and the last one openbor.ro */
    uint32_t was[SS_PLACES], now[SS_PLACES], size[SS_PLACES];
    uint32_t *seen;                     /* a bit for each one pointed into: nothing is moved */
    int npal;
    unsigned char *pal[4];
    unsigned pal_n[4];
} ss_move_t;

static unsigned ss_places(uint32_t at[SS_PLACES], uint32_t img, uint32_t ro)
{
    unsigned n = 0;
    at[n++] = img;                      /* the first piece, if it has them */
    for (; gnw_pieces && n < gnw_pieces->count; n++) at[n] = (uint32_t)(uintptr_t)gnw_pieces_at[n];
    at[n++] = ro;
    return n;
}

static void ss_pointers(void *p, size_t n, void *user)
{
    const ss_move_t *m = user;
    unsigned k = 0;                     /* the next one is mostly into the same piece */
    for (uint32_t *w = p, *end = w + n / 4; w < end; w++) {
        uint32_t v = *w;
        if (v - 0x90000000u >= 0x10000000u) continue;       /* not the flash */
        if (v - m->was[k] >= m->size[k]) {
            for (k = 0; k < m->n && v - m->was[k] >= m->size[k]; k++) ;
            if (k == m->n) { k = 0; continue; }
        }
        if (m->seen) { m->seen[k / 32] |= 1u << k % 32; continue; }
        int i = 0;
        while (i < m->npal && (uintptr_t)w - (uintptr_t)m->pal[i] >= m->pal_n[i]) i++;
        if (i == m->npal) *w = v - m->was[k] + m->now[k];
    }
}

/* the pieces a state made now needs: those it points into and its level's */
static __attribute__((noinline)) void ss_pieces(ss_hdr_t *h)
{
    uint32_t seen[GNW_PIECE_WORDS + 1] = { 0 };
    ss_move_t m = { .seen = seen };
    if (!gnw_pieces) return;
    m.n = ss_places(m.was, h->img_base, h->ro_base);
    for (unsigned k = 0; k < gnw_pieces->count; k++) {
        if (m.was[k] <= 1) continue;    /* not there */
        m.size[k] = gnw_pieces->piece[k].size;
        seen[k / 32] |= gnw_pieces_level[k / 32] & 1u << k % 32;
    }
    ss_pointers((void *)(uintptr_t)h->reg[0].addr, h->reg[0].len, &m);
    ob_heap_walk(ss_pointers, &m);
    ss_pointers((void *)(uintptr_t)h->sp, h->n, &m);
    memcpy(h->pieces, seen, sizeof h->pieces);
}

static bool ss_save(const char *path)
{
    if (!path || !ss_ready || !ss_in_menu || !ss_base || ss_sp >= ss_base
        || ss_base - ss_sp > SS_STACK_MAX || !ob_fds_save_ready() || moviefile) {
        ob_ss_refused++;
        return false;
    }
    ss_hdr_t h;
    ss_header(&h);
    h.sp = ss_sp;
    h.n = ss_base - ss_sp;
    h.tick = timer_gettick();
    ss_pieces(&h);
    OB_MS0();
    FILE *f = fopen(path, "wb");
    if (!f) { ob_ss_errors++; return false; }
    bool ok = ss_xfer(f, &h, sizeof h, 1);
    for (uint32_t i = 0; ok && i < h.nreg; i++)
        ok = ss_xfer(f, (void *)(uintptr_t)h.reg[i].addr, h.reg[i].len, 1);
    if (ok) ok = ss_xfer(f, (void *)(uintptr_t)h.sp, h.n, 1);
    if (fclose(f) != 0) ok = false;
    OB_MS1(0);
#ifdef GNW_TIMING
    if (ok) ss_verify(path, &h);
#endif
    if (ok) {
        ob_ss_saves++;
        size_t n = strlen(path);
        if (n > 4 && n < sizeof ss_pic_path) {
            memcpy(ss_pic_path, path, n - 4);
            strcpy(ss_pic_path + n - 4, ".raw");
        }
    } else {
        ob_ss_errors++;
        remove(path);       /* cut short (no room on the card): RETRO-GO's list would show it as saved */
    }
    return ok;
}

/* A slot's picture, made over in 16-bit colour. The firmware keeps the one of
   an 8-bit screen as 76800 numbers and 32 colours: the launcher's list shows
   that, but the one inside the game (an 8-bit screen itself) leaves it black,
   and shows a 16-bit one. The firmware writes the picture after ss_save()
   returns, so this is done once its menu has closed.
   In the mixer's buffer: between two calls to the mixer there is nothing in
   it, and it is never the game's memory. The other file and the rename are for
   a write that fails: the picture there was stays. */
static bool ss_picture_16(const char *path)
{
    enum { PIXELS = LCD_W * LCD_H, STEP = sizeof mixbuf_s16 / 2 };
    uint16_t colour[GNW_PHOTO_COLOURS], *to = (uint16_t *)mixbuf_s16;
    const uint8_t *from = (const uint8_t *)mixbuf_s16 + STEP;   /* so that what is read is written over only after */
    char tmp[sizeof ss_pic_path + 1];
    FILE *f = fopen(path, "rb"), *g = NULL;
    if (!f) return false;
    bool ok = fseek(f, 0, SEEK_END) == 0 && ftell(f) == PIXELS + (long)sizeof colour
        && fseek(f, PIXELS, SEEK_SET) == 0 && fread(colour, 1, sizeof colour, f) == sizeof colour
        && fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
        snprintf(tmp, sizeof tmp, "%s~", path);
        ok = (g = fopen(tmp, "wb")) != NULL;
    }
    for (uint32_t n, left = PIXELS; ok && left; left -= n) {
        n = left < STEP ? left : STEP;
        wdog_refresh();
        ok = SD_FREAD((void *)from, n, f) == n;
        for (uint32_t i = 0; ok && i < n; i++) to[i] = colour[from[i] % GNW_PHOTO_COLOURS];
        ok = ok && SD_FWRITE(to, 2 * n, g) == 2 * n;
    }
    fclose(f);
    if (!g) return false;
    if (fclose(g) != 0) ok = false;
    if (ok) ok = rg_storage_rename(tmp, path);
    if (!ok) remove(tmp);
    return ok;
}

#ifdef GNW_TIMING
/* a sum of all the memory the game has its things in */
static uint32_t ss_heap_sum(void)
{
    uint32_t c = 0;
    for (uint32_t i = 1; i < ss_nreg; i++) {
        const uint32_t *p = (const uint32_t *)(uintptr_t)ss_reg[i].addr;
        wdog_refresh();
        for (uint32_t n = ss_reg[i].len / 4; n; n--) c = ((c << 1) | (c >> 31)) ^ *p++;
    }
    return c;
}
#endif

/* the picture of the slot just saved; none for POWER's */
static void ss_picture(void)
{
    if (!ss_pic_path[0]) return;
#ifdef GNW_TIMING
    ob_ss_pic[0] = ss_heap_sum();
    uint32_t t = HAL_GetTick();
    ob_ss_pic[3] = ss_picture_16(ss_pic_path);
    ob_ss_pic[2] = HAL_GetTick() - t;
    ob_ss_pic[1] = ss_heap_sum();
#else
    ss_picture_16(ss_pic_path);
#endif
    ss_pic_path[0] = 0;
}

/* at the start, those that are still as the firmware left them: from "Save and
   quit", or from a version before this */
static void ss_pictures(void)
{
    for (int i = 0; lut8 && i < 4; i++) {
        char *path = gw_firmware_abi()->odroid_system_get_path
            ? gw_firmware_abi()->odroid_system_get_path(ODROID_PATH_SCREENSHOT + i, ACTIVE_FILE->path) : NULL;
        if (!path) return;
        if (strlen(path) < sizeof ss_pic_path) ss_picture_16(path);
        gw_firmware_abi()->free(path);
    }
}

/* not one byte less than it should have: a load that stops halfway takes the
   game with it. Leaves the file after the header. */
#define SS_TAKES(n) (((n) + SS_SECTOR - 1) & ~(SS_SECTOR - 1))
static bool ss_whole(FILE *f, const ss_hdr_t *h)
{
    uint32_t n = SS_TAKES(sizeof *h) + SS_TAKES(h->n);
    for (uint32_t i = 0; i < h->nreg; i++) n += SS_TAKES(h->reg[i].len);
    return fseek(f, 0, SEEK_END) == 0 && ftell(f) == (long)n
        && fseek(f, (long)SS_TAKES(sizeof *h), SEEK_SET) == 0;
}

/* the header is ours and fits this boot, and the file is whole: nothing written yet */
static bool ss_check(FILE *f, ss_hdr_t *h)
{
    ss_hdr_t cur;
    ss_header(&cur);
    return ss_xfer(f, h, sizeof *h, 0)
        && !memcmp(h->magic, SS_MAGIC, 8) && h->version == SS_VERSION && h->hdr_bytes == sizeof *h
        && !memcmp(h->build, cur.build, sizeof cur.build)
        && h->nreg == cur.nreg && !memcmp(h->reg, cur.reg, sizeof cur.reg)
        && h->base == cur.base && h->img_size == cur.img_size && h->img_crc == cur.img_crc
        && h->pak_size == cur.pak_size && h->ro_size == cur.ro_size
        && h->n && h->n <= SS_STACK_MAX && (h->n & 3u) == 0 && h->sp + h->n == h->base
        && ss_whole(f, h);
}

/* The menu asked for a load: check the header now, do it once the menu has
   closed (ss_do_load, from video_copy_screen). */
static bool ss_load(const char *path)
{
    ss_hdr_t h;
    FILE *f = path && ss_ready ? fopen(path, "rb") : NULL;
    bool ok = f && ss_check(f, &h);
    if (f) fclose(f);
    if (!ok || strlen(path) >= sizeof ss_load_path) { ob_ss_refused++; return false; }
    strcpy(ss_load_path, path);
    return true;
}

/* copy the saved stack in and jump into the saved frame: registers only,
   interrupts off (an interrupt would push onto the stack being written) */
__attribute__((naked, noreturn)) static void ss_jump(void *dst, const void *src, uint32_t n, void *jb)
{
    __asm volatile (
        "cpsid i\n"
        "1: cbz r2, 2f\n"
        "ldr r12, [r1], #4\n"
        "str r12, [r0], #4\n"
        "subs r2, r2, #4\n"
        "b 1b\n"
        "2: mov r0, r3\n"
        "movs r1, #1\n"
        "b longjmp\n");
}

static void ss_do_load(void)
{
    char path[sizeof ss_load_path];
    strcpy(path, ss_load_path);
    ss_load_path[0] = 0;
    ss_hdr_t h;
    FILE *f = fopen(path, "rb");
    if (!f || !ss_check(f, &h) || (gnw_pieces && !gnw_pieces_bring(h.pieces))) {
        if (f) fclose(f);
        ob_ss_refused++;
        return;
    }
    uint8_t *tmp = lcd_get_inactive_buffer();
    /* this session's: kept across the load */
    void *live[16];
    ob_fds_live(live);
    ss_move_t m = { .n = 0 };
    m.n = ss_places(m.now, (uint32_t)(uintptr_t)gnw_image_base(), ob_ro_flash);
    const gnw_image_table *pieces = gnw_pieces;
    uint32_t c_pieces[sizeof ob_pc / sizeof *ob_pc];
    memcpy(c_pieces, (const void *)ob_pc, sizeof c_pieces);
    uint32_t c_saves = ob_ss_saves, c_loads = ob_ss_loads, c_ref = ob_ss_refused, c_err = ob_ss_errors;
    int keys[GNW_ACTIONS];              /* the buttons as they are set now, not when the slot was made */
    memcpy(keys, gnw_keys(), sizeof keys);
    struct _reent *reent = _impure_ptr; /* the firmware's own, wherever this firmware keeps it */
    audio_release();

    /* PAST THIS POINT A SHORT READ LEAVES A HALF-LOADED GAME. */
    bool ok = true;
    OB_MS0();
    for (uint32_t i = 0; ok && i < h.nreg; i++)
        ok = ss_xfer(f, (void *)(uintptr_t)h.reg[i].addr, h.reg[i].len, 0);
    if (ok) ok = ss_xfer(f, tmp, h.n, 0);
    fclose(f);
    if (!ok) fail("save state", "the card could not be read");
    OB_MS1(1);

    gnw_pieces = pieces;                /* the same table, where it is now */
    ss_places(m.was, h.img_base, h.ro_base);
    bool moved = false;
    for (unsigned k = 0; k < m.n; k++) {
        if (k == m.n - 1) m.size[k] = h.ro_size;
        else if (!pieces) m.size[k] = h.img_size;
        else if (h.pieces[k / 32] >> k % 32 & 1) m.size[k] = pieces->piece[k].size;
        if (m.size[k] && m.was[k] != m.now[k]) moved = true;
    }
    if (moved) {
        m.npal = gnw_palettes(m.pal, m.pal_n);
        ss_pointers((void *)(uintptr_t)h.reg[0].addr, h.reg[0].len, &m);    /* .data + .bss */
        ob_heap_walk(ss_pointers, &m);                                      /* all the other regions */
        ss_pointers(tmp, h.n, &m);                                          /* the stack */
    }
    gnw_pieces = pieces;
    for (unsigned k = 0; pieces && k < pieces->count; k++) gnw_pieces_at[k] = (const uint8_t *)(uintptr_t)m.now[k];
    memcpy((void *)ob_pc, c_pieces, sizeof c_pieces);
    _impure_ptr = reent;
    if (!ob_fds_reopen(live)) fail("save state", "a game file is missing");
    ss_tick_off = HAL_GetTick() - h.tick;
    ob_ss_saves = c_saves; ob_ss_loads = c_loads; ob_ss_refused = c_ref; ob_ss_errors = c_err;
    memcpy(gnw_keys(), keys, sizeof keys);
    apply_controls();
    ss_load_path[0] = 0;
    ss_boot_pending = false;
    clut_dirty = true;
    ring_head = ring_tail = 0;
    audio_restart();
    wdog_refresh();
    ss_jump((void *)(uintptr_t)h.sp, tmp, h.n, ss_jb);
}

static __attribute__((noreturn, noinline, used)) void core_run(uint32_t load, int32_t save_slot)
{
    __asm volatile ("mov %0, sp" : "=r" (ss_base));
    for (volatile uint32_t *p = (volatile uint32_t *)STACK_BOTTOM; (uint32_t)(uintptr_t)p < ss_base - 256; p++)
        *p = STACK_PAINT;       /* what is left of it at the end is what was never used */
    ss_boot_pending = load != 0;
    ss_boot_slot = save_slot;
    gw_core_bridge_init();
    ob_stage = ST_ENTRY;
#ifdef GNW_TIMING
    /* the cycle counter: trace on, DWT unlocked, CYCCNT on */
    *(volatile uint32_t *) 0xE000EDFC |= 1u << 24;
    *(volatile uint32_t *) 0xE0001FB0 = 0xC5ACCE55;
    *(volatile uint32_t *) 0xE0001000 |= 1u;
#endif

    common_emu_state.pause_after_frames = 0;
    odroid_system_init(APP_ID, SAMPLE_RATE);
    odroid_system_emu_init(&ss_load, &ss_save, &gnw_screenshot, &core_shutdown, &sleep_wake, NULL, NULL);
    video_mode_setup();
    lcd_clear_buffers();
    lcd_set_refresh_rate(60);   /* 60, not 60000: older firmware only knows 50/60/72/75 */

    heap_setup();
    ob_stage = ST_HEAP;

    /* The game's image before openbor.ro, so nothing here may be in the .ro.
       The firmware never writes over a file it has handed out this boot: with
       the .ro somewhere in the middle of the flash there was no room in one
       piece for a 57 MB image (the console has 61 MB free of its own games),
       and it was refused. The .ro is small and fits on either side. (With an
       image in pieces it is the other way round, and it does not matter.) */
    if (!ACTIVE_FILE || !ACTIVE_FILE->path[0]) fail("no game selected", NULL);
    snprintf(packfile, sizeof packfile, "%s", ACTIVE_FILE->path);
    load_image(packfile);
    ob_stage = ST_IMAGE;

    load_cold();
    ob_stage = ST_CODE;

    odroid_sdcard_mkdir("/data");
    odroid_sdcard_mkdir(savesDir);
    ss_pictures();
    audio_restart();
    packfile_mode(0);
    ob_stage = ST_ENGINE;
    {
        char *argv[1] = { "openbor" };
        openborMain(1, argv);
    }
    borExit(0);
    for (;;) wdog_refresh();
}

/* The core never returns to the firmware (it leaves through
   odroid_system_switch_app), so it can run on a stack that starts at the
   same address however deep the launcher called from. */
void app_main(uint8_t load, uint8_t start_paused, int8_t save_slot)
{
    (void)start_paused;
    uint32_t sp;
    __asm volatile ("mov %0, sp" : "=r" (sp));
    register uint32_t r0 __asm("r0") = load;
    register int32_t r1 __asm("r1") = save_slot;
    register uint32_t top __asm("r2") = sp > STACK_TOP ? STACK_TOP : sp & ~7u;
    __asm volatile ("mov sp, r2\n\tb core_run" : : "r" (r0), "r" (r1), "r" (top) : "memory");
    __builtin_unreachable();
}
