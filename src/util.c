#include "util.h"

#include <SDL3/SDL.h>

void strlist_push(StrList *list, const char *s)
{
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 8;
        list->items = SDL_realloc(list->items, (size_t)list->cap * sizeof(char *));
    }
    list->items[list->count++] = str_dup(s);
}

void strlist_remove(StrList *list, int index)
{
    SDL_free(list->items[index]);
    SDL_memmove(&list->items[index], &list->items[index + 1], (size_t)(list->count - index - 1) * sizeof(char *));
    list->count--;
}

void strlist_clear(StrList *list)
{
    for (int i = 0; i < list->count; i++)
        SDL_free(list->items[i]);
    SDL_free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

bool strlist_contains(const StrList *list, const char *s)
{
    for (int i = 0; i < list->count; i++)
        if (SDL_strcmp(list->items[i], s) == 0)
            return true;
    return false;
}

void str_copy(char *dst, size_t size, const char *src)
{
    SDL_strlcpy(dst, src ? src : "", size);
}

char *str_dup(const char *s)
{
    return SDL_strdup(s ? s : "");
}

bool str_ends_with_ci(const char *s, const char *suffix)
{
    size_t n = SDL_strlen(s);
    size_t m = SDL_strlen(suffix);
    return n >= m && SDL_strcasecmp(s + n - m, suffix) == 0;
}

int str_cmp_ci(const char *a, const char *b)
{
    return SDL_strcasecmp(a, b);
}

void str_trim(char *s)
{
    size_t start = 0;
    size_t len = SDL_strlen(s);
    while (start < len && SDL_isspace((unsigned char)s[start]))
        start++;
    while (len > start && SDL_isspace((unsigned char)s[len - 1]))
        len--;
    SDL_memmove(s, s + start, len - start);
    s[len - start] = '\0';
}

const char *path_basename(const char *path)
{
    const char *slash = SDL_strrchr(path, '/');
#ifdef SDL_PLATFORM_WINDOWS
    const char *bslash = SDL_strrchr(path, '\\');
    if (bslash && (!slash || bslash > slash))
        slash = bslash;
#endif
    return slash ? slash + 1 : path;
}

void path_join(char *dst, size_t size, const char *dir, const char *name)
{
    size_t n = SDL_strlen(dir);
    if (n > 0 && (dir[n - 1] == '/' || dir[n - 1] == '\\'))
        SDL_snprintf(dst, size, "%s%s", dir, name);
    else
        SDL_snprintf(dst, size, "%s/%s", dir, name);
}

void path_dirname(char *dst, size_t size, const char *path)
{
    const char *base = path_basename(path);
    size_t n = (size_t)(base - path);
    if (n == 0) {
        str_copy(dst, size, ".");
        return;
    }
    if (n > 1)
        n--;
    if (n + 1 > size)
        n = size - 1;
    SDL_memcpy(dst, path, n);
    dst[n] = '\0';
}

void path_stem(char *dst, size_t size, const char *path)
{
    str_copy(dst, size, path_basename(path));
    char *dot = SDL_strrchr(dst, '.');
    if (dot && dot != dst)
        *dot = '\0';
}

bool path_is_file(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

bool path_is_dir(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

int64_t path_size(const char *path)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info))
        return -1;
    return (int64_t)info.size;
}

int64_t path_mtime(const char *path)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info))
        return 0;
    return (int64_t)SDL_NS_TO_SECONDS(info.modify_time);
}

bool path_ensure_dir(const char *path)
{
    if (path_is_dir(path))
        return true;
    return SDL_CreateDirectory(path);
}

static SDL_EnumerationResult SDLCALL remove_entry(void *userdata, const char *dirname, const char *fname)
{
    char path[PATH_LEN];
    path_join(path, sizeof(path), dirname, fname);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(path, remove_entry, NULL);
    SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

bool path_remove_tree(const char *path)
{
    if (!path_is_dir(path))
        return SDL_RemovePath(path);
    SDL_EnumerateDirectory(path, remove_entry, NULL);
    return SDL_RemovePath(path);
}

void path_shorten_home(char *dst, size_t size, const char *path)
{
    const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (home) {
        size_t n = SDL_strlen(home);
        if (n > 0 && (home[n - 1] == '/' || home[n - 1] == '\\'))
            n--;
        if (n > 0 && SDL_strncmp(path, home, n) == 0 && (path[n] == '/' || path[n] == '\\')) {
            SDL_snprintf(dst, size, "~%s", path + n);
            return;
        }
    }
    str_copy(dst, size, path);
}

static SDL_EnumerationResult SDLCALL list_entry(void *userdata, const char *dirname, const char *fname)
{
    strlist_push(userdata, fname);
    return SDL_ENUM_CONTINUE;
}

void dir_list(const char *dir, StrList *names)
{
    if (path_is_dir(dir))
        SDL_EnumerateDirectory(dir, list_entry, names);
}

char *file_read_all(const char *path, size_t *size)
{
    size_t n = 0;
    char *data = SDL_LoadFile(path, &n);
    if (size)
        *size = n;
    return data;
}

bool file_write_atomic(const char *path, const char *data, size_t size)
{
    char tmp[PATH_LEN];
    SDL_snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (!SDL_SaveFile(tmp, data, size))
        return false;
    if (!SDL_RenamePath(tmp, path)) {
        SDL_RemovePath(tmp);
        return false;
    }
    return true;
}

int64_t time_now(void)
{
    SDL_Time t = 0;
    SDL_GetCurrentTime(&t);
    return (int64_t)SDL_NS_TO_SECONDS(t);
}

void format_size(char *dst, size_t size, int64_t bytes)
{
    if (bytes < 0)
        str_copy(dst, size, "");
    else if (bytes < 1024)
        SDL_snprintf(dst, size, "%d B", (int)bytes);
    else if (bytes < 1024 * 1024)
        SDL_snprintf(dst, size, "%d KB", (int)((bytes + 512) / 1024));
    else if (bytes < 10LL * 1024 * 1024)
        SDL_snprintf(dst, size, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    else
        SDL_snprintf(dst, size, "%d MB", (int)((bytes + 512 * 1024) / (1024 * 1024)));
}

void format_playtime(char *dst, size_t size, int64_t seconds)
{
    int64_t minutes = seconds / 60;
    if (minutes < 60)
        SDL_snprintf(dst, size, "%dm played", (int)minutes);
    else
        SDL_snprintf(dst, size, "%dh %02dm played", (int)(minutes / 60), (int)(minutes % 60));
}

static const char *const month_names[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

void format_timestamp(char *dst, size_t size, int64_t unix_time)
{
    SDL_DateTime dt, now;
    if (!SDL_TimeToDateTime(SDL_SECONDS_TO_NS(unix_time), &dt, true) ||
        !SDL_TimeToDateTime(SDL_SECONDS_TO_NS(time_now()), &now, true)) {
        str_copy(dst, size, "");
        return;
    }
    int day_index = dt.year * 366 + SDL_GetDayOfYear(dt.year, dt.month, dt.day);
    int now_index = now.year * 366 + SDL_GetDayOfYear(now.year, now.month, now.day);
    if (day_index == now_index)
        SDL_snprintf(dst, size, "today, %02d:%02d", dt.hour, dt.minute);
    else if (now_index - day_index == 1 || (now.year == dt.year + 1 && now.month == 1 && now.day == 1 && dt.month == 12 && dt.day == 31))
        SDL_snprintf(dst, size, "yesterday, %02d:%02d", dt.hour, dt.minute);
    else if (dt.year == now.year)
        SDL_snprintf(dst, size, "%s %d, %02d:%02d", month_names[dt.month - 1], dt.day, dt.hour, dt.minute);
    else
        SDL_snprintf(dst, size, "%s %d, %d", month_names[dt.month - 1], dt.day, dt.year);
}
