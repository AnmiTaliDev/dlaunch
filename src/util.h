#ifndef DLAUNCH_UTIL_H
#define DLAUNCH_UTIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PATH_LEN 1024

typedef struct {
    char **items;
    int count;
    int cap;
} StrList;

void strlist_push(StrList *list, const char *s);
void strlist_remove(StrList *list, int index);
void strlist_clear(StrList *list);
bool strlist_contains(const StrList *list, const char *s);

void str_copy(char *dst, size_t size, const char *src);
char *str_dup(const char *s);
bool str_ends_with_ci(const char *s, const char *suffix);
int str_cmp_ci(const char *a, const char *b);
void str_trim(char *s);

const char *path_basename(const char *path);
void path_join(char *dst, size_t size, const char *dir, const char *name);
void path_dirname(char *dst, size_t size, const char *path);
void path_stem(char *dst, size_t size, const char *path);
bool path_is_file(const char *path);
bool path_is_dir(const char *path);
int64_t path_size(const char *path);
int64_t path_mtime(const char *path);
bool path_ensure_dir(const char *path);
bool path_remove_tree(const char *path);
void path_shorten_home(char *dst, size_t size, const char *path);

void dir_list(const char *dir, StrList *names);

char *file_read_all(const char *path, size_t *size);
bool file_write_atomic(const char *path, const char *data, size_t size);

int64_t time_now(void);
void format_size(char *dst, size_t size, int64_t bytes);
void format_playtime(char *dst, size_t size, int64_t seconds);
void format_timestamp(char *dst, size_t size, int64_t unix_time);

#endif
