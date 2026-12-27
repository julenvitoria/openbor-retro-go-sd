/*
 * GNW_TIMING builds only (make EXTRA_DEFS=-DGNW_TIMING): CPU cycles spent
 * per kind of work, read by a probe (tools/bor_console.py --tiempos). Each
 * counter wraps every ~15 s at 280 MHz; the probe reads them every 0.25 s.
 *   0 memcpy from the QSPI flash      1 its bytes
 *   2 memcpy in RAM                   3 blit (screen through the palette)
 *   4 waiting for the LCD swap        5 putsprite_8
 *   6 putscreen                       7 video_copy_screen to the next one
 *   8 reading and seeking the pack on the card
 * and ob_hitch[], the frames of 60 ms or more,
 * and ob_ss_ms[], the last save [0] and load [1] of a state, in ms, and
 * ob_ss_dif[], that save read back and compared with the memory: the bytes
 * that differ [0], the first one's address [1] and the last one's [2].
 * ob_fl_test, set by the probe, times the flash cache: 1 MB of anything goes
 * into it under a key of its own, 16 KB at a time; ob_fl_us[] has each piece's
 * microseconds (the first of every 64 KB has that block's erase in it) and
 * ob_fl_ok how many of them read back right.
 * ob_sd_stdio, set by the probe, works the card as before sd_onecmd (1 KB per
 * command, a seek always drops the buffer): both timed in one session.
 */
#ifndef OB_TIMING_H
#define OB_TIMING_H
#include <stdint.h>
#ifdef GNW_TIMING
extern volatile uint32_t ob_cyc[16];
extern volatile uint32_t ob_in_blit;
#define OB_NOW() (*(volatile uint32_t *) 0xE0001004)
#define OB_T0() uint32_t ob_t0_ = OB_NOW()
#define OB_T1(i) (ob_cyc[i] += OB_NOW() - ob_t0_)
extern volatile uint32_t ob_sd_stdio, ob_ss_ms[2], ob_ss_dif[3], ob_ss_pic[4];
extern volatile uint32_t ob_fl_test, ob_fl_ok, ob_fl_at, ob_fl_us[64];
#define SD_AS_BEFORE ob_sd_stdio
#define OB_MS0() uint32_t ob_ms_ = HAL_GetTick()
#define OB_MS1(i) (ob_ss_ms[i] = HAL_GetTick() - ob_ms_)
#define SD_FREAD(p, n, f)  (ob_sd_stdio ? fread(p, 1, n, f) : sd_fread(p, n, f))
#define SD_FWRITE(p, n, f) (ob_sd_stdio ? fwrite(p, 1, n, f) : sd_fwrite(p, n, f))
#else
#define OB_T0() do { } while(0)
#define OB_T1(i) do { } while(0)
#define OB_MS0() do { } while(0)
#define OB_MS1(i) do { } while(0)
#define SD_AS_BEFORE 0
#define SD_FREAD(p, n, f)  sd_fread(p, n, f)
#define SD_FWRITE(p, n, f) sd_fwrite(p, n, f)
#endif
#endif
