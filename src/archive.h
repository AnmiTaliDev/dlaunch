#ifndef DLAUNCH_ARCHIVE_H
#define DLAUNCH_ARCHIVE_H

#include "util.h"

char *gzip_load(const char *path, size_t *size);
bool zip_extract(const char *zip_path, const char *dest_dir, StrList *files, char *error, size_t error_size);

#endif
