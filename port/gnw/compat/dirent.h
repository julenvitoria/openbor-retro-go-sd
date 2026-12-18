/* The engine lists directories only to find packs and to read a mod
   unpacked in a folder; the console does neither (gnw_libc.c: opendir
   fails). newlib's <dirent.h> is an #error on this target. */
#ifndef GNW_DIRENT_H
#define GNW_DIRENT_H

typedef struct gnw_dir DIR;
struct dirent {
	char d_name[256];
};

DIR *opendir(const char *name);
struct dirent *readdir(DIR *dir);
int closedir(DIR *dir);

#endif
