/* Watchdog gap meter for the PC runner (make -f port/pc/Makefile WDOGMETER=1).
 *
 * On the console, the firmware's WWDG1 resets the core after about 240 ms
 * without wdog_refresh(). The core refreshes it on each frame, in the heap,
 * in flash reads and in the blend tables. This build refreshes in the same
 * places. It records the longest stretches of CPU time with no refresh, each
 * with the backtrace where it ended. The PC is many times faster than the
 * console, so read the result as a ranking: the top gaps are the places the
 * console can overrun. */
#define _GNU_SOURCE
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);

#define TOP 12
#define DEPTH 10
typedef struct { double ms; long frame; int n; void *bt[DEPTH]; } gap_t;
static gap_t top[TOP];
static double last;
extern long wdogmeter_frame;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int busy;

void wdog_refresh(void)
{
    if (busy) return;            /* backtrace() may allocate the first time */
    busy = 1;
    double t = now_ms(), g = t - last;
    last = t;
    if (g <= top[TOP - 1].ms) { busy = 0; return; }
    void *bt[DEPTH];
    int n = backtrace(bt, DEPTH);
    /* one entry per call site: keep the longest */
    int i;
    for (i = 0; i < TOP; i++)
        if (top[i].n == n && top[i].ms > 0 && top[i].bt[1] == bt[1] && top[i].bt[2] == bt[2]) break;
    if (i < TOP) {
        if (g <= top[i].ms) { last = now_ms(); busy = 0; return; }
        memmove(&top[i], &top[i + 1], (TOP - 1 - i) * sizeof(gap_t));
        memset(&top[TOP - 1], 0, sizeof(gap_t));
    }
    for (i = TOP - 1; i > 0 && top[i - 1].ms < g; i--) top[i] = top[i - 1];
    top[i].ms = g; top[i].frame = wdogmeter_frame; top[i].n = n;
    memcpy(top[i].bt, bt, sizeof(bt));
    last = now_ms();     /* the backtrace's own time is not the engine's */
    busy = 0;
}

void wdogmeter_report(void)
{
    fprintf(stderr, "[wdog] longest stretches without a refresh (PC CPU time):\n");
    for (int i = 0; i < TOP && top[i].ms > 0; i++) {
        fprintf(stderr, "[wdog] %8.2f ms at frame %ld:", top[i].ms, top[i].frame);
        for (int k = 1; k < top[i].n; k++) fprintf(stderr, " %p", top[i].bt[k]);
        fprintf(stderr, "\n");
    }
}

void *__wrap_malloc(size_t n) { wdog_refresh(); return __real_malloc(n); }
void *__wrap_calloc(size_t a, size_t b) { wdog_refresh(); return __real_calloc(a, b); }
void *__wrap_realloc(void *p, size_t n) { wdog_refresh(); return __real_realloc(p, n); }
