#include "wad.h"

#include <SDL3/SDL.h>

typedef struct {
    char *path;
    int64_t mtime;
    int64_t size;
    WadKind kind;
    StrList maps;
} WadEntry;

static WadEntry *cache;
static int cache_count;
static int cache_cap;

static uint32_t read_le32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t read_le16(const unsigned char *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static bool is_map_name(const char *name)
{
    if (SDL_strlen(name) == 4 && (name[0] == 'E' || name[0] == 'e') && SDL_isdigit((unsigned char)name[1]) &&
        (name[2] == 'M' || name[2] == 'm') && SDL_isdigit((unsigned char)name[3]))
        return true;
    if (SDL_strlen(name) >= 5 && SDL_strncasecmp(name, "MAP", 3) == 0) {
        for (const char *p = name + 3; *p; p++)
            if (!SDL_isdigit((unsigned char)*p))
                return false;
        return true;
    }
    return false;
}

static bool is_archive_ext(const char *path)
{
    return str_ends_with_ci(path, ".pk3") || str_ends_with_ci(path, ".zip") ||
           str_ends_with_ci(path, ".ipk3") || str_ends_with_ci(path, ".pke");
}

static void add_map(StrList *maps, const char *name)
{
    char upper[16];
    size_t i = 0;
    for (; name[i] && i < sizeof(upper) - 1; i++)
        upper[i] = (char)SDL_toupper((unsigned char)name[i]);
    upper[i] = '\0';
    if (!strlist_contains(maps, upper))
        strlist_push(maps, upper);
}

static WadKind read_wad(SDL_IOStream *io, StrList *maps)
{
    unsigned char header[12];
    if (SDL_ReadIO(io, header, sizeof(header)) != sizeof(header))
        return WAD_OTHER;
    WadKind kind;
    if (SDL_memcmp(header, "IWAD", 4) == 0)
        kind = WAD_IWAD;
    else if (SDL_memcmp(header, "PWAD", 4) == 0)
        kind = WAD_PWAD;
    else
        return WAD_OTHER;

    uint32_t numlumps = read_le32(header + 4);
    uint32_t offset = read_le32(header + 8);
    Sint64 file_size = SDL_GetIOSize(io);
    if (numlumps == 0 || numlumps > 1000000 || (Sint64)offset + (Sint64)numlumps * 16 > file_size)
        return kind;
    if (SDL_SeekIO(io, offset, SDL_IO_SEEK_SET) < 0)
        return kind;

    size_t dir_size = (size_t)numlumps * 16;
    unsigned char *dir = SDL_malloc(dir_size);
    if (SDL_ReadIO(io, dir, dir_size) != dir_size) {
        SDL_free(dir);
        return kind;
    }
    for (uint32_t i = 0; i < numlumps; i++) {
        char name[9];
        SDL_memcpy(name, dir + i * 16 + 8, 8);
        name[8] = '\0';
        if (!is_map_name(name) || i + 1 >= numlumps)
            continue;
        const char *next = (const char *)(dir + (i + 1) * 16 + 8);
        if (SDL_strncasecmp(next, "THINGS", 6) == 0 || SDL_strncasecmp(next, "TEXTMAP", 7) == 0)
            add_map(maps, name);
    }
    SDL_free(dir);
    return kind;
}

static void read_zip(SDL_IOStream *io, StrList *maps)
{
    Sint64 size = SDL_GetIOSize(io);
    if (size < 22)
        return;
    Sint64 tail_size = size < 65557 ? size : 65557;
    unsigned char *tail = SDL_malloc((size_t)tail_size);
    if (SDL_SeekIO(io, size - tail_size, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(io, tail, (size_t)tail_size) != (size_t)tail_size) {
        SDL_free(tail);
        return;
    }
    Sint64 eocd = -1;
    for (Sint64 i = tail_size - 22; i >= 0; i--) {
        if (read_le32(tail + i) == 0x06054b50) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) {
        SDL_free(tail);
        return;
    }
    uint32_t cd_size = read_le32(tail + eocd + 12);
    uint32_t cd_offset = read_le32(tail + eocd + 16);
    SDL_free(tail);
    if ((Sint64)cd_offset + (Sint64)cd_size > size)
        return;

    unsigned char *cd = SDL_malloc(cd_size);
    if (SDL_SeekIO(io, cd_offset, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(io, cd, cd_size) != cd_size) {
        SDL_free(cd);
        return;
    }
    size_t pos = 0;
    while (pos + 46 <= cd_size && read_le32(cd + pos) == 0x02014b50) {
        uint16_t name_len = read_le16(cd + pos + 28);
        uint16_t extra_len = read_le16(cd + pos + 30);
        uint16_t comment_len = read_le16(cd + pos + 32);
        if (pos + 46 + name_len > cd_size)
            break;
        char name[256];
        size_t n = name_len < sizeof(name) - 1 ? name_len : sizeof(name) - 1;
        SDL_memcpy(name, cd + pos + 46, n);
        name[n] = '\0';
        if (SDL_strncasecmp(name, "maps/", 5) == 0 && str_ends_with_ci(name, ".wad")) {
            char stem[64];
            path_stem(stem, sizeof(stem), name + 5);
            if (SDL_strchr(name + 5, '/') == NULL && is_map_name(stem))
                add_map(maps, stem);
        }
        pos += 46 + (size_t)name_len + extra_len + comment_len;
    }
    SDL_free(cd);
}

static WadEntry *lookup(const char *path)
{
    int64_t mtime = path_mtime(path);
    int64_t size = path_size(path);
    WadEntry *e = NULL;
    for (int i = 0; i < cache_count; i++) {
        if (SDL_strcmp(cache[i].path, path) == 0) {
            e = &cache[i];
            break;
        }
    }
    if (e) {
        if (e->mtime == mtime && e->size == size)
            return e;
        strlist_clear(&e->maps);
    } else {
        if (cache_count == cache_cap) {
            cache_cap = cache_cap ? cache_cap * 2 : 32;
            cache = SDL_realloc(cache, (size_t)cache_cap * sizeof(WadEntry));
        }
        e = &cache[cache_count++];
        SDL_zerop(e);
        e->path = str_dup(path);
    }
    e->mtime = mtime;
    e->size = size;

    if (size < 0) {
        e->kind = WAD_NONE;
        return e;
    }
    if (str_ends_with_ci(path, ".deh") || str_ends_with_ci(path, ".bex")) {
        e->kind = WAD_DEHACKED;
        return e;
    }
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    if (!io) {
        e->kind = WAD_NONE;
        return e;
    }
    if (is_archive_ext(path)) {
        e->kind = WAD_ARCHIVE;
        read_zip(io, &e->maps);
    } else {
        e->kind = read_wad(io, &e->maps);
    }
    SDL_CloseIO(io);
    wad_sort_maps(&e->maps);
    return e;
}

WadKind wad_kind(const char *path)
{
    return lookup(path)->kind;
}

const char *wad_kind_tag(const char *path)
{
    static char tag[8];
    const char *dot = SDL_strrchr(path_basename(path), '.');
    if (!dot || SDL_strlen(dot + 1) == 0 || SDL_strlen(dot + 1) > 4)
        return "FILE";
    size_t i = 0;
    for (const char *p = dot + 1; *p; p++)
        tag[i++] = (char)SDL_toupper((unsigned char)*p);
    tag[i] = '\0';
    return tag;
}

const StrList *wad_maps(const char *path)
{
    return &lookup(path)->maps;
}

static int map_order(const char *name)
{
    if (SDL_toupper((unsigned char)name[0]) == 'E')
        return (name[1] - '0') * 100 + (name[3] - '0');
    return 100000 + SDL_atoi(name + 3);
}

static int SDLCALL compare_maps(const void *a, const void *b)
{
    const char *x = *(const char *const *)a;
    const char *y = *(const char *const *)b;
    int ox = map_order(x);
    int oy = map_order(y);
    if (ox != oy)
        return ox < oy ? -1 : 1;
    return SDL_strcmp(x, y);
}

void wad_sort_maps(StrList *maps)
{
    if (maps->count > 1)
        SDL_qsort(maps->items, (size_t)maps->count, sizeof(char *), compare_maps);
}

void wad_cache_clear(void)
{
    for (int i = 0; i < cache_count; i++) {
        SDL_free(cache[i].path);
        strlist_clear(&cache[i].maps);
    }
    SDL_free(cache);
    cache = NULL;
    cache_count = 0;
    cache_cap = 0;
}
