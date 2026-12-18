/* Directories: the console reads packs, never a mod unpacked in a folder
   (compat/dirent.h). Its own file: FatFs's DIR would clash with this one. */
#include <stddef.h>
#include "dirent.h"

DIR *opendir(const char *name) { (void)name; return NULL; }
struct dirent *readdir(DIR *dir) { (void)dir; return NULL; }
int closedir(DIR *dir) { (void)dir; return 0; }
