/*
 * GNW_TIMING builds only (make EXTRA_DEFS=-DGNW_TIMING): CPU cycles spent
 * per kind of work, read by a probe (tools/bor_console.py --tiempos). Each
 * counter wraps every ~15 s at 280 MHz; the probe reads them every 0.25 s.
 *   0 memcpy from the QSPI flash      1 its bytes
 *   2 memcpy in RAM                   3 blit (screen through the palette)
 *   4 waiting for the LCD swap        5 putsprite_8
 *   6 putscreen                       7 video_copy_screen to the next one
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
#else
#define OB_T0() do { } while(0)
#define OB_T1(i) do { } while(0)
#endif
#endif
