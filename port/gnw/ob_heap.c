/* The core's heap on the console: TLSF (third_party/tlsf) over what is left
   of RAM_EMU after the core's code and BSS, with DTCM and part of the AHB
   heap added (gnw_main.c). Taken from the TIC-80 core.

   The SDK's malloc is the firmware's AHB newlib heap, ~56 KB, and the
   RAM_EMU bump pool (ram_malloc) has no free; the engine allocates and
   frees as it loads levels and models. TLSF: O(1) malloc and free.

   A request that does not fit returns NULL; the engine shuts down with
   "Out of memory" (gnw_main.c shows it). The names malloc/calloc/realloc/
   free defined here are renamed to core_* by the SDK's objcopy step like
   every call to them, so they meet; the Makefile sets
   GW_CORE_BRIDGE_DISABLE_SDK_MALLOC so the bridge defines neither. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define tlsf_assert(x) ((void)0)
#include "tlsf.c"

#include "ob_heap.h"

extern void wdog_refresh(void);

/* Two TLSF heaps. A block of BIG_MIN or more (the screens, a level, a blend
   table: 64-90 KB each) goes in the top BIG_POOL bytes of RAM_EMU, the rest
   below and in DTCM, AHB and ITCM; each spills into the other when full.
   In one heap the models' thousands of small blocks cut the free space into
   pieces, and a level asking for 88 KB found 120 KB free but no 88 KB in
   one place. */
#define BIG_MIN  (16 * 1024)
#define BIG_POOL (400 * 1024)
static tlsf_t heap, big;
static uintptr_t big_lo, big_hi, big2_lo, big2_hi;
static size_t heap_size, heap_used, heap_peak, heap_blocks;
#define MAX_REGIONS 6
static int nregions;
static pool_t pools[MAX_REGIONS];
/* for a probe: allocations refused, the size of the last one, and what the
   heap had free when it was refused -- in all, and in its largest block
   (a refusal with plenty free in all is fragmentation, not a full heap) */
volatile uint32_t ob_heap_fails, ob_heap_fail_size;
volatile uint32_t ob_heap_fail_free, ob_heap_fail_largest;
/* gnw_main.c: what the probe reads; kept live here, not once a frame, so a
   load that runs out before the first frame still shows its peak */
extern volatile uint32_t ob_heap_used, ob_heap_peak;

static void largest_free(void *ptr, size_t size, int used, void *user)
{
    (void)ptr;
    size_t *m = user;
    if (!used && size > *m) *m = size;
}

size_t ob_heap_largest_free(int k)
{
    size_t m = 0;
    if (k >= 0 && k < nregions) tlsf_walk_pool(pools[k], largest_free, &m);
    return m;
}

int ob_heap_regions(void) { return nregions; }

int gnw_room_for(size_t n)
{
    for (int k = 0; k < nregions; k++)
        if (ob_heap_largest_free(k) >= n) return 1;
    return 0;
}

static size_t pool_free(tlsf_t t)
{
    size_t m = 0;
    if (t) tlsf_walk_pool(tlsf_get_pool(t), largest_free, &m);
    return m;
}

#define refused(n) refused_by(n, (uint32_t)(uintptr_t)__builtin_return_address(0))
static void *refused_by(size_t n, uint32_t caller)
{
    ob_heap_fails++;
    ob_heap_fail_size = (uint32_t)n;
    size_t m = 0;
    for (int k = 0; k < nregions; k++) {
        size_t b = ob_heap_largest_free(k);
        if (b > m) m = b;
    }
    ob_heap_fail_largest = (uint32_t)m;
    ob_heap_fail_free = (uint32_t)(heap_size - heap_used);
    printf("openbor: out of memory: %u bytes asked by %08x, %u free, largest %u"
           " (small %u, big %u)\n", (unsigned)n, (unsigned)caller,
           (unsigned)(heap_size - heap_used), (unsigned)m,
           (unsigned)pool_free(heap), (unsigned)pool_free(big));
#ifdef OB_HEAP_SITES
    /* measuring build: stop here, so the probe reads the table as it was */
    for (;;) wdog_refresh();
#endif
    return NULL;
}

bool ob_heap_init(void *mem, size_t size)
{
    size_t low = size;
    if (size >= BIG_POOL + 128 * 1024) low = (size - BIG_POOL) & ~(size_t)7;
    heap = tlsf_create_with_pool(mem, low);
    heap_size = heap ? low : 0;
    heap_used = heap_peak = 0;
    nregions = heap ? 1 : 0;
    if (heap) pools[0] = tlsf_get_pool(heap);
    big = NULL;
    if (heap && low < size) {
        big = tlsf_create_with_pool((uint8_t *)mem + low, size - low);
        if (big) {
            big_lo = (uintptr_t)mem + low;
            big_hi = (uintptr_t)mem + size;
            pools[nregions++] = tlsf_get_pool(big);
            heap_size += size - low;
        }
    }
    return heap != NULL;
}

static tlsf_t owner(void *p)
{
    return big && (((uintptr_t)p >= big_lo && (uintptr_t)p < big_hi) ||
                   ((uintptr_t)p >= big2_lo && (uintptr_t)p < big2_hi)) ? big : heap;
}

/* TLSF rounds a request up to its next size class, so it does not see that a
   free block of the request's own class is large enough: the 75 KB one screen
   left did not serve the next screen. Look there. */
static void *take_same_class(tlsf_t t, size_t n)
{
    control_t *c = tlsf_cast(control_t *, t);
    const size_t size = adjust_request_size(n, ALIGN_SIZE);
    int fl, sl;
    if (!size) return NULL;
    mapping_insert(size, &fl, &sl);
    if (fl >= FL_INDEX_COUNT) return NULL;
    for (block_header_t *b = c->blocks[fl][sl]; b != &c->block_null; b = b->next_free)
        if (block_size(b) >= size) {
            remove_free_block(c, b, fl, sl);
            return block_prepare_used(c, b, size);
        }
    return NULL;
}

/* the end of a free block, not its start: the small blocks that spill into
   the big ones' heap stay together, and leave its room in one piece */
static void *take_end(tlsf_t t, size_t n)
{
    control_t *c = tlsf_cast(control_t *, t);
    const size_t size = adjust_request_size(n, ALIGN_SIZE);
    block_header_t *b = block_locate_free(c, size);
    if (b && block_can_split(b, size) && block_size(b) - size >= sizeof(block_header_t))
        b = block_trim_free_leading(c, b, block_size(b) - size);
    return block_prepare_used(c, b, size);
}

/* a block of n bytes from the heap its size calls for, else the other */
static void *take(size_t n)
{
    void *p;
    if (big && n >= BIG_MIN) {
        if (!(p = take_same_class(big, n)) && !(p = tlsf_malloc(big, n)) && !(p = tlsf_malloc(heap, n)))
            p = take_same_class(heap, n);
        return p;
    }
    p = tlsf_malloc(heap, n);
    if (!p && big) p = take_end(big, n);
    if (!p) p = take_same_class(heap, n);
    if (!p && big) p = take_same_class(big, n);
    return p;
}

static void count(void *p, int sign)
{
    if (!p) return;
    size_t n = tlsf_block_size(p);
    if (sign > 0) {
        heap_used += n;
        heap_blocks++;
        if (heap_used > heap_peak) heap_peak = heap_used;
    } else {
        heap_used -= n;
        heap_blocks--;
    }
    ob_heap_used = (uint32_t)heap_used;
    ob_heap_peak = (uint32_t)heap_peak;
}

/* more memory for the big blocks (the LCD's bonus pool in LUT8 mode) */
bool ob_heap_add_big(void *mem, size_t size)
{
    if (!big || !mem || size < 4096 || nregions == MAX_REGIONS || big2_hi) return false;
    pool_t pl = tlsf_add_pool(big, mem, size);
    if (!pl) return false;
    pools[nregions++] = pl;
    big2_lo = (uintptr_t)mem;
    big2_hi = (uintptr_t)mem + size;
    heap_size += size;
    return true;
}

bool ob_heap_add(void *mem, size_t size)
{
    if (!heap || !mem || size < 4096 || nregions == MAX_REGIONS) return false;
    pool_t pl = tlsf_add_pool(heap, mem, size);
    if (!pl) return false;
    pools[nregions++] = pl;
    heap_size += size;
    return true;
}

/* what a block holds is kept in the block's own header (tlsf.c, GNW) */
void ob_heap_bytes(void *p, unsigned words)
{
#ifndef OB_HEAP_SITES                   /* there p is not the block's start */
    if (p && words <= 14) block_from_ptr(p)->size |= (size_t)(words + 1) << 28;
#else
    (void)p; (void)words;
#endif
}

struct walk { ob_heap_fn fn; void *user; };

static void walk_used(void *p, size_t n, int used, void *user)
{
    const struct walk *w = user;
    size_t mark = block_from_ptr(p)->size >> 28;
    if (mark && n > (mark - 1) * 4) n = (mark - 1) * 4;
    if (used && n) w->fn(p, n, w->user);
}

void ob_heap_walk(ob_heap_fn fn, void *user)
{
    struct walk w = { fn, user };
    for (int k = 0; k < nregions; k++) tlsf_walk_pool(pools[k], walk_used, &w);
}

#ifdef OB_HEAP_SITES
/* Measuring build only (make EXTRA_DEFS=-DOB_HEAP_SITES): the live bytes per
   calling function, for the probe to dump (ob_heap_sites: return address,
   live bytes, block count, OB_HEAP_SITES_N rows). Every block carries 8 more
   bytes in front holding its row, so the totals run that much high. */
#define OB_HEAP_SITES_N 128
volatile uint32_t ob_heap_sites[OB_HEAP_SITES_N][3];
#define SITE_HDR 8

static void *site_take(void *p, size_t n, uint32_t lr)
{
    if (!p) return NULL;
    uint32_t k;
    for (k = 0; k < OB_HEAP_SITES_N - 1; k++)
        if (ob_heap_sites[k][0] == lr || ob_heap_sites[k][0] == 0) break;
    ob_heap_sites[k][0] = lr;            /* the last row takes the overflow */
    ob_heap_sites[k][1] += n;
    ob_heap_sites[k][2]++;
    ((uint32_t *)p)[0] = k;
    ((uint32_t *)p)[1] = (uint32_t)n;
    return (uint8_t *)p + SITE_HDR;
}

static void *site_base(void *p)
{
    uint32_t *h = (uint32_t *)((uint8_t *)p - SITE_HDR);
    ob_heap_sites[h[0]][1] -= h[1];
    ob_heap_sites[h[0]][2]--;
    return h;
}
#define LR() ((uint32_t)(uintptr_t)__builtin_return_address(0))
#else
#define SITE_HDR 0
#define site_take(p, n, lr) (p)
#define site_base(p) (p)
#define LR() 0
#endif

/* Loading a model or a level runs for seconds without a frame or a card
   read, and the firmware's WWDG1 resets the console after ~240 ms without a
   refresh. Every load allocates thousands of times: refresh here. The
   window is 127, so refreshing often does no harm. */

__attribute__((noinline)) void *malloc(size_t n)
{
    if (!heap) return NULL;
    wdog_refresh();
    void *p = take((n ? n : 1) + SITE_HDR);
    if (!p) return refused(n);
    count(p, 1);
    return site_take(p, n, LR());
}

/* as malloc, but there not being room is no failure */
void *ob_heap_try(size_t n)
{
    void *p = heap ? take(n + SITE_HDR) : NULL;
    count(p, 1);
    return site_take(p, n, LR());
}

void free(void *p)
{
    if (!p || !heap) return;
    p = site_base(p);
    count(p, -1);
    tlsf_free(owner(p), p);
}

/* tlsf_malloc, not malloc: GCC turns malloc + memset(0) into a call to
   calloc, which here is this function -- an endless tail call */
__attribute__((noinline)) void *calloc(size_t a, size_t b)
{
    if (!heap || (b && a > SIZE_MAX / b)) return NULL;
    wdog_refresh();
    size_t n = a * b;
    void *p = take((n ? n : 1) + SITE_HDR);
    if (!p) return refused(n);
    count(p, 1);
    p = site_take(p, n, LR());
    memset(p, 0, n);
    return p;
}

__attribute__((noinline)) void *realloc(void *p, size_t n)
{
    if (!heap) return NULL;
    wdog_refresh();
    if (!p) {
        void *q = take((n ? n : 1) + SITE_HDR);
        if (!q) return refused(n);
        count(q, 1);
        return site_take(q, n, LR());
    }
    if (!n) { free(p); return NULL; }
    p = site_base(p);
    size_t old = tlsf_block_size(p);
    void *q = tlsf_realloc(owner(p), p, n + SITE_HDR);
    if (!q && (q = take(n + SITE_HDR))) {    /* in the other heap */
        memcpy(q, p, old < n + SITE_HDR ? old : n + SITE_HDR);
        tlsf_free(owner(p), p);
    }
    if (!q) {                                /* the old block stays, as C says */
        (void)site_take(p, old - SITE_HDR, LR());
        return refused(n);
    }
    heap_used -= old;
    heap_blocks--;
    count(q, 1);
    return site_take(q, n, LR());
}

/* for Lua (third_party/lua/lgc.c, LUA_GC_ROOM): the bytes the heap can still
   give -- what is free, less TLSF's 4 bytes before every block (not in
   heap_used) and a sixteenth of the heap for what fragmentation makes
   unusable */
ptrdiff_t ob_heap_room(void)
{
    size_t taken = heap_used + 4 * heap_blocks + heap_size / 16;
    return taken < heap_size ? (ptrdiff_t)(heap_size - taken) : 0;
}

size_t gnw_room(void) { return (size_t)ob_heap_room(); }

void ob_heap_stats(size_t *size, size_t *used, size_t *peak)
{
    *size = heap_size;
    *used = heap_used;
    *peak = heap_peak;
}
