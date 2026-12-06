#ifndef DLAUNCH_WAD_H
#define DLAUNCH_WAD_H

#include "util.h"

typedef enum {
    WAD_NONE,
    WAD_IWAD,
    WAD_PWAD,
    WAD_ARCHIVE,
    WAD_DEHACKED,
    WAD_OTHER
} WadKind;

WadKind wad_kind(const char *path);
const char *wad_kind_tag(const char *path);
const StrList *wad_maps(const char *path);
void wad_sort_maps(StrList *maps);
void wad_cache_clear(void);

#endif
