/* Optional heap profiler for the PC runner (make HEAPPROF=1): live bytes per
 * calling address, snapshot at the peak, printed by heapprof_report(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);

#define NSITES 4096
typedef struct { void *site; long live; } site_t;
static site_t sites[NSITES], peak_sites[NSITES];
static long live_total, peak_total;

#define MAGIC 0x48505246 /* blocks from libc internals (strdup...) lack it */
typedef struct { size_t size; int site; int magic; } hdr_t; /* 16 bytes */

static int site_index(void *site) {
	unsigned h = ((uintptr_t) site >> 2) % NSITES;
	while(sites[h].site && sites[h].site != site)
		h = (h + 1) % NSITES;
	sites[h].site = site;
	return h;
}

static void account(int s, long delta) {
	sites[s].live += delta;
	live_total += delta;
	if(live_total > peak_total) {
		peak_total = live_total;
		memcpy(peak_sites, sites, sizeof(sites));
	}
}

static void *track(hdr_t *h, size_t n, void *site) {
	if(!h)
		return NULL;
	h->size = n;
	h->magic = MAGIC;
	h->site = site_index(site);
	account(h->site, (long) n);
	return h + 1;
}

void *__wrap_malloc(size_t n) {
	return track(__real_malloc(n + sizeof(hdr_t)), n, __builtin_return_address(0));
}

void *__wrap_calloc(size_t a, size_t b) {
	hdr_t *h = __real_calloc(1, a * b + sizeof(hdr_t));
	return track(h, a * b, __builtin_return_address(0));
}

void __wrap_free(void *p) {
	hdr_t *h;
	if(!p)
		return;
	h = (hdr_t *) p - 1;
	if(h->magic != MAGIC) {
		__real_free(p);
		return;
	}
	h->magic = 0;
	account(h->site, -(long) h->size);
	__real_free(h);
}

void *__wrap_realloc(void *p, size_t n) {
	hdr_t *h;
	if(!p)
		return track(__real_malloc(n + sizeof(hdr_t)), n, __builtin_return_address(0));
	h = (hdr_t *) p - 1;
	if(h->magic != MAGIC)
		return __real_realloc(p, n);
	account(h->site, -(long) h->size);
	h = __real_realloc(h, n + sizeof(hdr_t));
	return track(h, n, __builtin_return_address(0));
}

static int cmp(const void *a, const void *b) {
	long x = ((const site_t *) a)->live, y = ((const site_t *) b)->live;
	return (y > x) - (y < x);
}

void heapprof_report(void) {
	int i;
	qsort(peak_sites, NSITES, sizeof(site_t), cmp);
	fprintf(stderr, "[heapprof] peak %ld bytes\n", peak_total);
	for(i = 0; i < 25 && peak_sites[i].live > 0; i++)
		fprintf(stderr, "[heapprof] %9ld %p\n", peak_sites[i].live, peak_sites[i].site);
}
