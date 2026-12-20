/*
 * What the engine calls that neither the firmware's C library (through the
 * SDK bridge) nor libgcc/libm provides -- what the linker reported missing.
 *
 * The engine reads its pack with POSIX open/read/lseek/close (packfile.c);
 * here they sit on the firmware's FILE, a small table of handles.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "odroid_sdcard.h"
#include "ob_timing.h"

/* ---------------------------------------------------------- POSIX files */

#define MAX_FD 16
static FILE *fds[MAX_FD];

/* probe counters: is the engine waiting on the card, and how much */
volatile uint32_t ob_io_opens, ob_io_reads, ob_io_bytes, ob_io_seeks;

int open(const char *path, int flags, ...)
{
    const char *mode = "rb";
    if ((flags & O_ACCMODE) != O_RDONLY)
        mode = (flags & O_APPEND) ? "ab" : (flags & O_TRUNC || flags & O_CREAT) ? "wb" : "r+b";
    for (int fd = 3; fd < MAX_FD; fd++)
        if (!fds[fd]) {
            FILE *f = fopen(path, mode);
            ob_io_opens++;
            if (!f) return -1;
            fds[fd] = f;
            return fd;
        }
    return -1;
}

int close(int fd)
{
    if (fd < 0 || fd >= MAX_FD || !fds[fd]) return -1;
    fclose(fds[fd]);
    fds[fd] = NULL;
    return 0;
}

int read(int fd, void *buf, size_t n)
{
    if (fd < 0 || fd >= MAX_FD || !fds[fd]) return -1;
    ob_io_reads++;
    ob_io_bytes += n;
    OB_T0();
    int r = (int)fread(buf, 1, n, fds[fd]);
    OB_T1(8);
    return r;
}

int write(int fd, const void *buf, size_t n)
{
    if (fd == 1 || fd == 2) {
        printf("%.*s", (int)n, (const char *)buf);
        return (int)n;
    }
    if (fd < 0 || fd >= MAX_FD || !fds[fd]) return -1;
    return (int)fwrite(buf, 1, n, fds[fd]);
}

off_t lseek(int fd, off_t off, int whence)
{
    if (fd < 0 || fd >= MAX_FD || !fds[fd]) return -1;
    ob_io_seeks++;
    OB_T0();
    int r = fseek(fds[fd], (long)off, whence);
    OB_T1(8);
    if (r) return -1;
    return (off_t)ftell(fds[fd]);
}

int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    return odroid_sdcard_mkdir(path) ? 0 : -1;
}

/* ---------------------------------------------------------- C library */

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

int getc(FILE *f) { return fgetc(f); }
int fflush(FILE *f) { (void)f; return 0; }
char *strerror(int e) { (void)e; return "I/O error"; }
void perror(const char *s) { printf("%s: error\n", s ? s : ""); }

#include "rg_storage.h"

/* utils.c's dirExists(): only whether a path is a directory */
int stat(const char *path, struct stat *st)
{
    rg_stat_t s = rg_storage_stat(path);
    if (!s.exists) return -1;
    memset(st, 0, sizeof *st);
    st->st_mode = s.is_dir ? S_IFDIR : S_IFREG;
    st->st_size = (off_t)s.size;
    return 0;
}

double atof(const char *s) { return strtod(s, NULL); }
long atol(const char *s) { return strtol(s, NULL, 10); }
/* the format behind a volatile pointer: GCC turns printf("%c", c) into
   putchar(c), which here would call itself until the stack runs out */
static const char *volatile putchar_fmt = "%c";
int putchar(int c) { printf(putchar_fmt, c); return c; }
