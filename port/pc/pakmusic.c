/* openbor_pakmusic: turn the Ogg Vorbis music of a .PAK into BOR music.
 *
 * usage: openbor_pakmusic in.pak out.pak [--rate HZ] [--wav DIR]
 *        openbor_pakmusic --even pack.pak
 *
 * The console core has no Vorbis decoder (no memory for one), so a module
 * with .ogg music plays silent. The engine tries its own ADPCM format on
 * whatever file name the module asks for, before anything else: an entry
 * keeps its name ("data/music/mission1.ogg") and only its contents change,
 * so no level or scene text needs an edit. Entries that are not Ogg are
 * copied as they are.
 *
 * Mono at 22050 Hz by default, as Beats of Rage's own music (11 KB/s from
 * the card). Make the flash image AFTER this: it holds the pack's offsets.
 *
 * --wav DIR writes what the engine's decoder gives back, to listen to.
 *
 * --even, in place and on BOR music only: a song recorded much lower than the
 * others of its game gets as loud as the middle one, up to twice, and its own
 * quiet parts a little more, up to four times: a song that takes 40 s to start
 * was not heard under the effects.
 *
 * GPL-2.0-or-later. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <vorbis/vorbisfile.h>
#include "adpcm.h"

#define HALF 32                 /* taps on each side, at the lower of the two rates */

static void die(const char *m, const char *a) { fprintf(stderr, "pakmusic: %s %s\n", m, a ? a : ""); exit(1); }
static void *need(void *p) { if (!p) die("out of memory", NULL); return p; }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t) p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* a part of a file: a pack can be bigger than the memory at hand */
static uint8_t *part(FILE *f, uint32_t at, uint32_t n) {
    uint8_t *p = need(malloc(n + 1));
    if (fseek(f, at, SEEK_SET) || fread(p, 1, n, f) != n) die("cannot read the pack", NULL);
    return p;
}

/* ---- Ogg in memory ---- */
typedef struct { const uint8_t *p; int64_t n, at; } mem_t;
static size_t m_read(void *d, size_t s, size_t n, void *h) {
    mem_t *m = h; int64_t w = (int64_t) (s * n);
    if (w > m->n - m->at) w = m->n - m->at;
    memcpy(d, m->p + m->at, w); m->at += w;
    return s ? w / s : 0;
}
static int m_seek(void *h, ogg_int64_t o, int wh) {
    mem_t *m = h; int64_t a = wh == SEEK_SET ? o : wh == SEEK_CUR ? m->at + o : m->n + o;
    if (a < 0 || a > m->n) return -1;
    m->at = a; return 0;
}
static long m_tell(void *h) { return ((mem_t *) h)->at; }

/* all of it as mono floats */
static float *decode_ogg(const uint8_t *p, uint32_t n, size_t *frames, long *rate, char *artist, char *title) {
    mem_t m = { p, n, 0 };
    ov_callbacks cb = { m_read, m_seek, NULL, m_tell };
    OggVorbis_File vf;
    if (ov_open_callbacks(&m, &vf, NULL, 0, cb) < 0) return NULL;
    *rate = ov_info(&vf, -1)->rate;
    vorbis_comment *vc = ov_comment(&vf, -1);
    const char *a = vorbis_comment_query(vc, "ARTIST", 0), *t = vorbis_comment_query(vc, "TITLE", 0);
    snprintf(artist, 64, "%s", a ? a : ""); snprintf(title, 64, "%s", t ? t : "");
    size_t cap = 1 << 20, len = 0;
    float *out = need(malloc(cap * sizeof *out)), **pcm;
    for (int bs;;) {
        long r = ov_read_float(&vf, &pcm, 4096, &bs);
        if (r == OV_HOLE) continue;
        if (r <= 0) break;
        vorbis_info *vi = ov_info(&vf, bs);
        if (vi->rate != *rate) die("a stream that changes its rate", NULL);
        if (len + r > cap) out = need(realloc(out, (cap *= 2) * sizeof *out));
        for (long i = 0; i < r; i++) {
            float s = 0;
            for (int c = 0; c < vi->channels; c++) s += pcm[c][i];
            out[len++] = s / vi->channels;
        }
    }
    ov_clear(&vf);
    *frames = len;
    return out;
}

/* windowed sinc at any ratio; the cut is just under the lower rate's half.
   The kernel comes from a table of PHASES fractions of a sample. */
#define PHASES 256
static short *resample(const float *in, size_t n, long from, long to, size_t *outn) {
    double ratio = (double) from / to, cut = (ratio > 1 ? 1 / ratio : 1) * 0.94;
    int span = (int) ceil(HALF * (ratio > 1 ? ratio : 1)), taps = 2 * span;
    float *tab = need(malloc((size_t) PHASES * taps * sizeof *tab));
    for (int ph = 0; ph < PHASES; ph++) {
        float *h = tab + (size_t) ph * taps; double g = 0;
        for (int i = 0; i < taps; i++) {
            double x = i - span + 1 - (double) ph / PHASES, y = M_PI * x * cut;
            h[i] = (fabs(y) < 1e-9 ? 1 : sin(y) / y) * (fabs(x) < span ? 0.5 + 0.5 * cos(M_PI * x / span) : 0);
            g += h[i];
        }
        for (int i = 0; i < taps; i++) h[i] /= g;
    }
    size_t m = (size_t) (n / ratio);
    short *out = need(malloc((m + 2) * sizeof *out));
    for (size_t k = 0; k < m; k++) {
        /* the position in whole samples and a remainder: exact, no drift */
        uint64_t pos = (uint64_t) k * from;
        long c = pos / to; int ph = (int) ((pos % to) * PHASES / to);
        const float *h = tab + (size_t) ph * taps; long a = c - span + 1; float v = 0;
        if (a >= 0 && (size_t) (a + taps) <= n) for (int i = 0; i < taps; i++) v += h[i] * in[a + i];
        else for (int i = 0; i < taps; i++) if (a + i >= 0 && (size_t) (a + i) < n) v += h[i] * in[a + i];
        v *= 32767;
        out[k] = v > 32767 ? 32767 : v < -32768 ? -32768 : (short) lrintf(v);
    }
    if (m & 1) { out[m] = out[m - 1]; m++; }     /* two samples a byte */
    free(tab);
    *outn = m;
    return out;
}

static void write_wav(const char *dir, const char *name, const short *s, size_t n, long rate) {
    char p[1024], b[256];
    snprintf(b, sizeof b, "%s", name);
    for (char *q = b; *q; q++) if (*q == '/' || *q == '\\') *q = '_';
    snprintf(p, sizeof p, "%s/%s.wav", dir, b);
    FILE *f = fopen(p, "wb"); if (!f) die("cannot write", p);
    uint8_t h[44] = "RIFF....WAVEfmt ";
    wr32(h + 4, 36 + n * 2); wr32(h + 16, 16); h[20] = 1; h[22] = 1; wr32(h + 24, rate); wr32(h + 28, rate * 2);
    h[32] = 2; h[34] = 16; memcpy(h + 36, "data", 4); wr32(h + 40, n * 2);
    fwrite(h, 1, 44, f); fwrite(s, 2, n, f); fclose(f);
}

/* ---- a song much lower than the others ---- */
#define EVEN_SECONDS 30         /* a shorter one is a jingle */
#define EVEN_BELOW 0.6          /* of the middle one's rms */
#define EVEN_MOST 2.0
#define EVEN_PART 5             /* seconds of a part */
#define EVEN_PART_MOST 4.0
#define EVEN_KNEE 24000.0       /* from here on the peaks are rounded, not cut */

static int by_size(const void *a, const void *b) {
    double x = *(const double *) a, y = *(const double *) b;
    return (x > y) - (x < y);
}

/* a BOR song's samples, NULL if it is not one or is short; *at: where its data starts */
static short *bor_song(const uint8_t *p, uint32_t n, uint32_t *at, int *channels, double *rms) {
    if (n < 160 || memcmp(p, "BOR music", 9)) return NULL;
    uint32_t rate = rd32(p + 148);
    *channels = rd32(p + 152); *at = rd32(p + 156);
    if (*channels < 1 || *channels > 2 || !rate || *at < 160 || *at >= n) return NULL;
    size_t m = (size_t) (n - *at) * 2;
    if (m / *channels / rate < EVEN_SECONDS) return NULL;
    short *s = need(malloc(m * 2 + 16));
    adpcm_reset();
    adpcm_decode((uint8_t *) p + *at, s, n - *at, *channels);
    double q = 0;
    for (size_t i = 0; i < m; i++) q += (double) s[i] * s[i];
    *rms = sqrt(q / m);
    return s;
}

/* louder: g times, and each part more the quieter it is than the middle one */
static void raise_song(short *s, size_t m, size_t part, double g) {
    int n = (int) ((m + part - 1) / part);
    double *own = need(malloc(n * sizeof *own)), *order = need(malloc(n * sizeof *own));
    for (int k = 0; k < n; k++) {
        size_t a = k * part, b = a + part < m ? a + part : m; double q = 0;
        for (size_t i = a; i < b; i++) q += (double) s[i] * s[i];
        order[k] = own[k] = sqrt(q / (b - a)) + 1;
    }
    qsort(order, n, sizeof *order, by_size);
    double middle = order[n / 2];
    for (int k = 0; k < n; k++) {
        own[k] = own[k] < middle ? g * sqrt(middle / own[k]) : g;
        if (own[k] > EVEN_PART_MOST) own[k] = EVEN_PART_MOST;
    }
    for (size_t i = 0; i < m; i++) {            /* from the middle of a part to that of the next, little by little */
        double at = (double) i / part - 0.5, room = 32767 - EVEN_KNEE; int k = (int) floor(at);
        double a = own[k < 0 ? 0 : k], b = own[k + 1 < n ? k + 1 : n - 1];
        double x = s[i] * (a + (b - a) * (at - k)), y = fabs(x);
        if (y > EVEN_KNEE) x = copysign(EVEN_KNEE + room * tanh((y - EVEN_KNEE) / room), x);
        s[i] = (short) lrint(x);
    }
    free(own); free(order);
}

static int even(const char *pak) {
    FILE *f = fopen(pak, "r+b"); if (!f) die("cannot open", pak);
    fseek(f, 0, SEEK_END); long size = ftell(f); rewind(f);
    uint8_t head[4];
    if (size < 12 || fread(head, 1, 4, f) != 4 || memcmp(head, "PACK", 4)) die("not a PACK file:", pak);
    uint8_t *d = part(f, size - 4, 4);
    uint32_t tab = rd32(d), end = size - 4 - tab;
    if (tab < 8 || tab > (uint32_t) size - 4) die("damaged table in", pak);
    free(d); d = part(f, tab, end);
    static double all[4096], own[4096];         /* their rms: sorted, and in the table's order */
    double middle = 0;
    int n = 0, done = 0;
    for (int pass = 0, k = 0; pass < 2; pass++, k = 0) {
        for (uint32_t p = 0, ln; p + 12 <= end && (ln = rd32(d + p)); p += ln) {
            uint32_t start = rd32(d + p + 4), len = rd32(d + p + 8), at; int ch; double rms;
            if (ln < 13 || p + ln > end || start > (uint32_t) size || len > (uint32_t) size - start) die("damaged table in", pak);
            if (len < 160) continue;
            uint8_t *h = part(f, start, 9); int bor = !memcmp(h, "BOR music", 9); free(h);
            if (!bor) continue;
            if (pass && (k >= n || own[k] <= 0 || own[k] >= EVEN_BELOW * middle)) { k++; continue; }
            uint8_t *file = part(f, start, len);
            short *s = bor_song(file, len, &at, &ch, &rms);
            if (!pass) {
                if (n < 4096) own[n++] = s && rms > 300 ? rms : 0;
            } else if (s) {
                double g = middle / rms; if (g > EVEN_MOST) g = EVEN_MOST;
                size_t m = (size_t) (len - at) * 2;
                raise_song(s, m, (size_t) rd32(file + 148) * ch * EVEN_PART, g);
                adpcm_reset();
                int coded = adpcm_encode(s, file + at, m * 2, ch);
                if (coded != (int) (len - at) || fseek(f, start + at, SEEK_SET) || fwrite(file + at, 1, coded, f) != (size_t) coded)
                    die("cannot write", pak);
                printf("  %.*s: %.1f times louder\n", (int) (ln - 12), (char *) d + p + 12, g);
                done++;
            }
            free(s); free(file); k++;
        }
        if (!pass) {
            int m = 0;
            for (int i = 0; i < n; i++) if (own[i] > 0) all[m++] = own[i];
            qsort(all, m, sizeof *all, by_size);
            if (m < 3) break;
            middle = all[m / 2];
        }
    }
    if (fclose(f)) die("cannot write", pak);
    printf("%d songs made louder\n", done);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--even")) return even(argv[2]);
    const char *src = NULL, *dst = NULL, *wav = NULL; long want = 22050;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rate") && i + 1 < argc) want = atol(argv[++i]);
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!src) src = argv[i];
        else if (!dst) dst = argv[i];
        else die("unknown option", argv[i]);
    }
    if (!dst) die("usage: openbor_pakmusic in.pak out.pak [--rate HZ] [--wav DIR]", NULL);
    if (want < 11025 || want > 44100) die("the engine plays 11025 to 44100 Hz", NULL);

    FILE *f = fopen(src, "rb"); if (!f) die("cannot open", src);
    fseek(f, 0, SEEK_END); long size = ftell(f); rewind(f);
    uint8_t head[8], *d;        /* d: its table of names; the files are read one at a time */
    if (size < 12 || fread(head, 1, 8, f) != 8) die("cannot read", src);
    if (memcmp(head, "PACK", 4)) die("not a PACK file:", src);
    d = part(f, size - 4, 4);
    uint32_t tab = rd32(d), at = 8, end = size - 4 - tab;
    if (tab < 8 || tab > (uint32_t) size - 4) die("damaged table in", src);
    free(d); d = part(f, tab, end);
    struct stat a, b;
    if (!stat(src, &a) && !stat(dst, &b) && a.st_dev == b.st_dev && a.st_ino == b.st_ino) die("the output is the input:", dst);
    FILE *o = fopen(dst, "wb"); if (!o) die("cannot write", dst);
    fwrite(head, 1, 8, o);
    uint8_t *table = need(malloc(end + 1)); size_t tn = 0;
    int entries = 0, songs = 0, bad = 0; uint64_t before = 0, after = 0; double seconds = 0;

    for (uint32_t p = 0; p + 12 <= end;) {
        uint32_t ln = rd32(d + p), start = rd32(d + p + 4), n = rd32(d + p + 8);
        if (!ln) break;
        if (ln < 13 || p + ln > end || start > (uint32_t) size || n > (uint32_t) size - start) die("damaged table in", src);
        char name[256]; snprintf(name, sizeof name, "%.*s", (int) (ln - 12), (char *) d + p + 12);
        uint8_t *file = part(f, start, n), *made = NULL; const uint8_t *body = file;
        if (n > 4 && !memcmp(body, "OggS", 4)) {
            size_t frames, m; long rate; char artist[64] = { 0 }, title[64] = { 0 };
            float *pcm = decode_ogg(body, n, &frames, &rate, artist, title);
            if (!pcm || !frames) { printf("  %-40s NOT DECODED, copied as it is\n", name); bad++; free(pcm); }
            else {
                long to = rate < want ? rate : want;
                if (to < 11025) to = 11025;
                short *s = resample(pcm, frames, rate, to, &m);
                made = need(calloc(1, 160 + m / 2 + 1));
                memcpy(made, "BOR music", 9); memcpy(made + 16, artist, 64); memcpy(made + 80, title, 64);
                wr32(made + 144, 0x00010000); wr32(made + 148, to); wr32(made + 152, 1); wr32(made + 156, 160);
                adpcm_reset();
                int coded = adpcm_encode(s, made + 160, m * 2, 1);
                short *back = need(malloc(m * 2));
                adpcm_reset();
                adpcm_decode(made + 160, back, coded, 1);
                double e = 0, q = 0;
                for (size_t i = 0; i < m; i++) { double r = back[i] - s[i]; e += r * r; q += (double) s[i] * s[i]; }
                printf("  %-40s %6.1f s  %ld -> %ld Hz  %5u -> %5d KB  noise %.0f dB\n", name, (double) m / to, rate, to,
                       n / 1024, (160 + coded) / 1024, q > 0 ? 10 * log10((e + 1) / q) : 0);
                if (wav) write_wav(wav, name, back, m, to);
                before += n; n = 160 + coded; after += n; body = made; songs++; seconds += (double) m / to;
                free(back); free(s); free(pcm);
            }
        }
        memcpy(table + tn, d + p, ln); wr32(table + tn + 4, at); wr32(table + tn + 8, n); tn += ln;
        if (fwrite(body, 1, n, o) != n) die("cannot write", dst);
        at += n; entries++; free(made); free(file); p += ln;
    }
    uint8_t tail[4]; wr32(tail, at);
    fwrite(table, 1, tn, o); fwrite(tail, 1, 4, o);
    if (fclose(o)) die("cannot write", dst);
    printf("%d files, %d songs (%.0f min) converted, %.1f -> %.1f MB of music -> %s\n", entries, songs, seconds / 60, before / 1e6, after / 1e6, dst);
    return bad ? 2 : 0;
}
