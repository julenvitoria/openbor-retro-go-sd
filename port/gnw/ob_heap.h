#pragma once
#include <stdbool.h>
#include <stddef.h>

/* The core's heap (ob_heap.c): size bytes at mem, given once at start */
bool ob_heap_init(void *mem, size_t size);
/* more memory for it (DTCM, AHB): false if refused */
bool ob_heap_add(void *mem, size_t size);
bool ob_heap_add_big(void *mem, size_t size);
/* malloc for what can do without it: NULL is not counted as a failure */
void *ob_heap_try(size_t n);
/* the pool's size, the bytes in blocks now and at most so far (TLSF block
   sizes, so a little over what was asked) */
void ob_heap_stats(size_t *size, size_t *used, size_t *peak);
/* the largest free block of region k (0: the first, given to ob_heap_init),
   walking its blocks: for a refusal, or a probe, not for every call */
size_t ob_heap_largest_free(int k);
int ob_heap_regions(void);
/* the bytes the heap can still give, less a margin: Lua's collector starts
   its next cycle early enough to stay inside (LUA_GC_ROOM) */
ptrdiff_t ob_heap_room(void);
/* The block at p holds bytes only -- pixels, colours, samples -- after its
   first `words` words (at most 14), for ob_heap_walk. To be said of a block
   just allocated; forgotten when it is freed or resized. Not saying it of
   one is harmless, saying it of one with pointers further in is not. */
void ob_heap_bytes(void *p, unsigned words);
/* every block in use, without the bytes marked so */
typedef void (*ob_heap_fn)(void *p, size_t n, void *user);
void ob_heap_walk(ob_heap_fn fn, void *user);
