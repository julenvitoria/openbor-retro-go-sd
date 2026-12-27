/*
 * The byte copies the 8-bit renderer spends its frame in, made word-wide.
 *
 * A sprite run (spritef.c) or a background row (screen.c putscreen) is
 * copied from flash to the screen at whatever x the game asks: source and
 * destination agree on their alignment only one time in four. The SDK's
 * memcpy then copied byte by byte (it only uses words when both agree), and
 * the engine's u8revcpy (flipped sprites) and u8pcpy (remapped ones) always
 * do. Here the destination is aligned first and the source read as aligned
 * words, each output word put together with shifts (little-endian). Only
 * aligned accesses: the core is built with -mno-unaligned-access.
 *
 * An aligned word read never reaches past the word holding the last byte
 * asked for, so it never leaves the source's memory.
 *
 * Built with -fno-builtin and -fno-tree-loop-distribute-patterns, so that
 * GCC does not turn the byte loops back into memcpy calls (see the SDK's
 * gw_core_bridge.c). GNW_FASTCOPY_TEST builds it on the PC with ob_ names
 * for tools/fastcopy_test.c.
 */
#include <stddef.h>
#include <stdint.h>
#ifndef GNW_FASTCOPY_TEST
#include "ob_timing.h"
#endif

#ifdef GNW_FASTCOPY_TEST
#define MEMCPY ob_memcpy
#define U8REVCPY ob_u8revcpy
#define U8PCPY ob_u8pcpy
#define U8REVPCPY ob_u8revpcpy
#else
#define MEMCPY memcpy
#define U8REVCPY u8revcpy
#define U8PCPY u8pcpy
#define U8REVPCPY u8revpcpy
#endif

#define HOT __attribute__((optimize("O2")))

/* little-endian word of s[0..3], s of any alignment (sw = its aligned word,
   sh = 8 * (s & 3), nonzero) */
#define MERGE(a, b, sh) (((a) >> (sh)) | ((b) << (32 - (sh))))

/* n >= 8; apart so that the short runs (most sprite runs are a few pixels)
   do not pay for its saved registers */
static HOT __attribute__((noinline)) void copy_long(uint8_t *d, const uint8_t *s, size_t n)
{
	{
		while((uintptr_t) d & 3) {
			*d++ = *s++;
			n--;
		}
		uint32_t *dw = (uint32_t *) d;
		unsigned off = (uintptr_t) s & 3;
		size_t nw = n >> 2;
		if(!off) {
			const uint32_t *sw = (const uint32_t *) s;
			for(; nw >= 4; nw -= 4) {
				uint32_t a = sw[0], b = sw[1], c = sw[2], e = sw[3];
				dw[0] = a; dw[1] = b; dw[2] = c; dw[3] = e;
				dw += 4; sw += 4;
			}
			while(nw--)
				*dw++ = *sw++;
		} else {
			const uint32_t *sw = (const uint32_t *) (s - off);
			unsigned sh = off * 8;
			uint32_t a = *sw++;
			for(; nw >= 2; nw -= 2) {
				uint32_t b = sw[0], c = sw[1];
				dw[0] = MERGE(a, b, sh);
				dw[1] = MERGE(b, c, sh);
				a = c; dw += 2; sw += 2;
			}
			if(nw) {
				uint32_t b = *sw;
				*dw++ = MERGE(a, b, sh);
			}
		}
		s += n & ~(size_t) 3;
		d = (uint8_t *) dw;
		n &= 3;
	}
	{
		volatile uint8_t *vd = d;
		while(n--)
			*vd++ = *s++;
	}
}

#ifdef GNW_TIMING
volatile uint32_t ob_cyc[16], ob_in_blit, ob_sd_stdio, ob_ss_ms[2], ob_ss_dif[3], ob_ss_pic[4];
volatile uint32_t ob_fl_test, ob_fl_ok, ob_fl_at, ob_fl_us[64];
static void copy_short(uint8_t *d, const uint8_t *s, size_t n);
HOT void *MEMCPY(void *dst, const void *src, size_t n)
{
	OB_T0();
	if(n >= 8)
		copy_long(dst, src, n);
	else
		copy_short(dst, src, n);
	if(!ob_in_blit) {
		if((uintptr_t) src - 0x90000000u < 0x10000000u) {
			OB_T1(0);
			ob_cyc[1] += n;
		} else
			OB_T1(2);
	}
	return dst;
}
static HOT __attribute__((noinline)) void copy_short(uint8_t *d, const uint8_t *s, size_t n)
{
	volatile uint8_t *vd = d;
	while(n--)
		*vd++ = *s++;
}
#else
HOT void *MEMCPY(void *dst, const void *src, size_t n)
{
	if(n >= 8)
		copy_long(dst, src, n);
	else {
		volatile uint8_t *vd = dst;
		const uint8_t *s = src;
		while(n--)
			*vd++ = *s++;
	}
	return dst;
}
#endif

/* pdest[0], pdest[-1], ... pdest[-(len-1)] = psrc[0], psrc[1], ... (a flipped
   sprite run: the destination goes left) */
HOT void U8REVCPY(unsigned char *pdest, const unsigned char *psrc, unsigned len)
{
	volatile uint8_t *d = pdest;
	const uint8_t *s = psrc;
	if(len >= 8) {
		/* until d - 3 is aligned: then whole words d-3..d */
		while(((uintptr_t) d & 3) != 3) {
			*d-- = *s++;
			len--;
		}
		uint32_t *dw = (uint32_t *) (d - 3);
		unsigned off = (uintptr_t) s & 3;
		unsigned nw = len >> 2;
		if(!off) {
			const uint32_t *sw = (const uint32_t *) s;
			while(nw--)
				*dw-- = __builtin_bswap32(*sw++);
		} else {
			const uint32_t *sw = (const uint32_t *) (s - off);
			unsigned sh = off * 8;
			uint32_t a = *sw++;
			while(nw--) {
				uint32_t b = *sw++;
				*dw-- = __builtin_bswap32(MERGE(a, b, sh));
				a = b;
			}
		}
		s += len & ~3u;
		d = (volatile uint8_t *) dw + 3;
		len &= 3;
	}
	while(len--)
		*d-- = *s++;
}

/* pdest[i] = pp[psrc[i]] (a remapped sprite run): four lookups, one store */
HOT void U8PCPY(unsigned char *pdest, const unsigned char *psrc, unsigned char *pp, unsigned len)
{
	volatile uint8_t *d = pdest;
	const uint8_t *s = psrc;
	if(len >= 8) {
		while((uintptr_t) d & 3) {
			*d++ = pp[*s++];
			len--;
		}
		uint32_t *dw = (uint32_t *) d;
		for(; len >= 4; len -= 4, s += 4)
			*dw++ = pp[s[0]] | (pp[s[1]] << 8) | (pp[s[2]] << 16) | ((uint32_t) pp[s[3]] << 24);
		d = (volatile uint8_t *) dw;
	}
	while(len--)
		*d++ = pp[*s++];
}

/* the flipped remapped run: pdest[0], pdest[-1], ... = pp[psrc[0]], ... */
HOT void U8REVPCPY(unsigned char *pdest, const unsigned char *psrc, unsigned char *pp, unsigned len)
{
	volatile uint8_t *d = pdest;
	const uint8_t *s = psrc;
	if(len >= 8) {
		while(((uintptr_t) d & 3) != 3) {
			*d-- = pp[*s++];
			len--;
		}
		uint32_t *dw = (uint32_t *) (d - 3);
		for(; len >= 4; len -= 4, s += 4)
			*dw-- = ((uint32_t) pp[s[0]] << 24) | (pp[s[1]] << 16) | (pp[s[2]] << 8) | pp[s[3]];
		d = (volatile uint8_t *) dw + 3;
	}
	while(len--)
		*d-- = pp[*s++];
}
