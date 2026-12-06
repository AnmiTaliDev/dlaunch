#ifndef DLAUNCH_INI_H
#define DLAUNCH_INI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*IniHandler)(void *userdata, const char *section, const char *key, const char *value);

bool ini_parse_file(const char *path, IniHandler handler, void *userdata);

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} IniWriter;

void ini_section(IniWriter *w, const char *name);
void ini_str(IniWriter *w, const char *key, const char *value);
void ini_int(IniWriter *w, const char *key, int64_t value);
void ini_bool(IniWriter *w, const char *key, bool value);
bool ini_save(IniWriter *w, const char *path);

bool ini_parse_bool(const char *value);
int64_t ini_parse_int(const char *value);

#endif
