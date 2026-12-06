#ifndef DLAUNCH_LIBRARY_H
#define DLAUNCH_LIBRARY_H

#include "util.h"

typedef struct {
    char path[PATH_LEN];
    char title[96];
    int64_t size;
} Iwad;

typedef struct {
    Iwad *iwads;
    int iwad_count;
    int iwad_cap;
    StrList mods;
    StrList system_dirs;
} Library;

void library_scan(Library *lib, const StrList *iwad_dirs, const StrList *mod_dirs);
void library_free(Library *lib);
const Iwad *library_find_iwad(const Library *lib, const char *path);
void iwad_title(char *dst, size_t size, const char *path);
bool is_mod_file(const char *name);

#endif
