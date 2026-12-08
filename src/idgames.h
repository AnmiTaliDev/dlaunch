#ifndef DLAUNCH_IDGAMES_H
#define DLAUNCH_IDGAMES_H

#include "util.h"

#define IDGAMES_INDEX "fullsort.gz"

typedef struct {
    char path[200];
    char date[12];
    int64_t size;
} IdFile;

typedef struct {
    IdFile *files;
    int count;
    int cap;
} IdIndex;

int idgames_mirror_count(void);
void idgames_url(char *dst, size_t size, int mirror, const char *path);
bool idgames_load(IdIndex *index, const char *gz_path);
void idgames_free(IdIndex *index);
int idgames_search(const IdIndex *index, const char *query, int *results, int max);
void idgames_stem(char *dst, size_t size, const IdFile *file);

#endif
