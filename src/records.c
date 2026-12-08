#include "records.h"

#include <SDL3/SDL.h>

static Record *push(RecordList *list)
{
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 16;
        list->items = SDL_realloc(list->items, (size_t)list->cap * sizeof(Record));
    }
    Record *r = &list->items[list->count++];
    SDL_zerop(r);
    return r;
}

void records_clear(RecordList *list)
{
    SDL_free(list->items);
    SDL_zerop(list);
}

static int SDLCALL compare_newest(const void *a, const void *b)
{
    const Record *x = a;
    const Record *y = b;
    if (x->mtime != y->mtime)
        return x->mtime > y->mtime ? -1 : 1;
    return SDL_strcmp(x->path, y->path);
}

static int trailing_number(const char *stem)
{
    size_t n = SDL_strlen(stem);
    size_t i = n;
    while (i > 0 && SDL_isdigit((unsigned char)stem[i - 1]))
        i--;
    if (i == n)
        return -1;
    return SDL_atoi(stem + i);
}

static void read_dsg_title(const char *path, char *dst, size_t size)
{
    dst[0] = '\0';
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    if (!io)
        return;
    char buf[25] = { 0 };
    size_t n = SDL_ReadIO(io, buf, 24);
    SDL_CloseIO(io);
    buf[n] = '\0';
    for (size_t i = 0; i < n && buf[i]; i++) {
        if ((unsigned char)buf[i] < 32 || (unsigned char)buf[i] > 126) {
            buf[i] = '\0';
            break;
        }
    }
    str_trim(buf);
    str_copy(dst, size, buf);
}

void saves_scan(RecordList *list, const Profile *profile, PortFamily family)
{
    const FamilyInfo *info = family_info(family);
    if (!info->savedir_flag)
        return;
    const char *ext = SDL_strchr(info->save_pattern, '.');
    char dir[PATH_LEN];
    profile_subdir(profile, "saves", dir, sizeof(dir));
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        const char *name = names.items[i];
        if (!str_ends_with_ci(name, ext) || SDL_strncasecmp(name, "demosav", 7) == 0)
            continue;
        Record *r = push(list);
        path_join(r->path, sizeof(r->path), dir, name);
        r->mtime = path_mtime(r->path);
        r->size = path_size(r->path);
        char stem[128];
        path_stem(stem, sizeof(stem), name);
        r->slot = trailing_number(stem);
        if (str_ends_with_ci(name, ".dsg"))
            read_dsg_title(r->path, r->title, sizeof(r->title));
        if (r->title[0] == '\0') {
            if (r->slot >= 0 && info->load_by_slot)
                SDL_snprintf(r->title, sizeof(r->title), "Slot %d", r->slot);
            else
                str_copy(r->title, sizeof(r->title), stem);
        }
    }
    strlist_clear(&names);
    if (list->count > 1)
        SDL_qsort(list->items, (size_t)list->count, sizeof(Record), compare_newest);
}

void demos_scan(RecordList *list, const Profile *profile)
{
    char dir[PATH_LEN];
    profile_subdir(profile, "demos", dir, sizeof(dir));
    StrList names = { 0 };
    dir_list(dir, &names);
    int first = list->count;
    for (int i = 0; i < names.count; i++) {
        if (!str_ends_with_ci(names.items[i], ".lmp"))
            continue;
        Record *r = push(list);
        path_join(r->path, sizeof(r->path), dir, names.items[i]);
        str_copy(r->title, sizeof(r->title), names.items[i]);
        r->mtime = path_mtime(r->path);
        r->size = path_size(r->path);
        r->slot = -1;
    }
    strlist_clear(&names);
    if (list->count - first > 1)
        SDL_qsort(list->items + first, (size_t)(list->count - first), sizeof(Record), compare_newest);
}

static bool is_image(const char *name)
{
    return str_ends_with_ci(name, ".png") || str_ends_with_ci(name, ".bmp") || str_ends_with_ci(name, ".pcx");
}

static void scan_images(RecordList *list, const char *dir)
{
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        if (!is_image(names.items[i]))
            continue;
        Record *r = push(list);
        path_join(r->path, sizeof(r->path), dir, names.items[i]);
        if (!path_is_file(r->path)) {
            list->count--;
            continue;
        }
        str_copy(r->title, sizeof(r->title), names.items[i]);
        r->mtime = path_mtime(r->path);
        r->size = path_size(r->path);
        r->slot = -1;
    }
    strlist_clear(&names);
}

void shots_scan(RecordList *list, const Profile *profile)
{
    char dir[PATH_LEN];
    profile_subdir(profile, "screenshots", dir, sizeof(dir));
    int first = list->count;
    scan_images(list, dir);
    scan_images(list, profile->dir);
    if (list->count - first > 1)
        SDL_qsort(list->items + first, (size_t)(list->count - first), sizeof(Record), compare_newest);
}

static void read_field(const char *line, const char *tag, char *dst, size_t size)
{
    dst[0] = '\0';
    const char *p = SDL_strstr(line, tag);
    if (!p)
        return;
    p += SDL_strlen(tag);
    while (*p == ' ')
        p++;
    size_t n = 0;
    while (p[n] && p[n] != ' ' && p[n] != '\r' && n + 1 < size)
        n++;
    SDL_memcpy(dst, p, n);
    dst[n] = '\0';
}

bool levelstat_read(const char *path, LevelStat *out)
{
    size_t size = 0;
    char *data = file_read_all(path, &size);
    if (!data)
        return false;

    char *last = NULL;
    char *line = data;
    while (line && *line) {
        char *next = SDL_strchr(line, '\n');
        if (next)
            *next++ = '\0';
        if (SDL_strstr(line, " - ") && SDL_strstr(line, "K:"))
            last = line;
        line = next;
    }
    bool ok = false;
    if (last) {
        LevelStat s;
        SDL_zero(s);
        const char *dash = SDL_strstr(last, " - ");
        size_t n = (size_t)(dash - last);
        if (n >= sizeof(s.map))
            n = sizeof(s.map) - 1;
        SDL_memcpy(s.map, last, n);
        s.map[n] = '\0';
        str_trim(s.map);

        const char *t = dash + 3;
        while (*t == ' ')
            t++;
        size_t tn = 0;
        while (t[tn] && t[tn] != ' ' && tn + 1 < sizeof(s.time))
            tn++;
        SDL_memcpy(s.time, t, tn);
        s.time[tn] = '\0';
        char *dot = SDL_strchr(s.time, '.');
        if (dot)
            *dot = '\0';

        read_field(last, "K:", s.kills, sizeof(s.kills));
        read_field(last, "I:", s.items, sizeof(s.items));
        read_field(last, "S:", s.secrets, sizeof(s.secrets));
        if (s.map[0] && s.kills[0]) {
            *out = s;
            ok = true;
        }
    }
    SDL_free(data);
    return ok;
}
