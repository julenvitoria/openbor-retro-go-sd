/* PC check of port/gnw/gnw_fastcopy.c against plain byte loops: every
   source and destination alignment, every length up to 400.
   cc -O2 -DGNW_FASTCOPY_TEST -fno-builtin -fno-tree-loop-distribute-patterns \
      tools/fastcopy_test.c port/gnw/gnw_fastcopy.c -o fastcopy_test */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

void *ob_memcpy(void *, const void *, size_t);
void ob_u8revcpy(unsigned char *, const unsigned char *, unsigned);
void ob_u8pcpy(unsigned char *, const unsigned char *, unsigned char *, unsigned);
void ob_u8revpcpy(unsigned char *, const unsigned char *, unsigned char *, unsigned);

#define PAD 64
static unsigned char src[PAD + 420 + PAD], a[PAD + 420 + PAD], b[PAD + 420 + PAD], pp[256];

int main(void) {
	long bad = 0, n = 0;
	for(int i = 0; i < (int) sizeof(src); i++) src[i] = rand();
	for(int i = 0; i < 256; i++) pp[i] = rand();
	for(int f = 0; f < 4; f++)
		for(int so = 0; so < 4; so++)
			for(int doff = 0; doff < 4; doff++)
				for(unsigned len = 0; len <= 400; len++) {
					const unsigned char *s = src + PAD + so;
					unsigned char *da, *db;
					memset(a, 0xA5, sizeof(a)); memset(b, 0xA5, sizeof(b));
					if(f == 0) {
						da = a + PAD + doff; db = b + PAD + doff;
						for(unsigned k = 0; k < len; k++) db[k] = s[k];
						ob_memcpy(da, s, len);
					} else if(f == 1) {
						da = a + PAD + 410 + doff; db = b + PAD + 410 + doff;
						for(unsigned k = 0; k < len; k++) db[-(long) k] = s[k];
						ob_u8revcpy(da, s, len);
					} else if(f == 2) {
						da = a + PAD + doff; db = b + PAD + doff;
						for(unsigned k = 0; k < len; k++) db[k] = pp[s[k]];
						ob_u8pcpy(da, s, pp, len);
					} else {
						da = a + PAD + 410 + doff; db = b + PAD + 410 + doff;
						for(unsigned k = 0; k < len; k++) db[-(long) k] = pp[s[k]];
						ob_u8revpcpy(da, s, pp, len);
					}
					n++;
					if(memcmp(a, b, sizeof(a))) {
						if(bad++ < 5) printf("DIFF f=%d so=%d do=%d len=%u\n", f, so, doff, len);
					}
				}
	printf("%ld cases, %ld differ\n", n, bad);
	return bad != 0;
}
