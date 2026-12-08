#include "idgames.h"
#include "archive.h"

#include <SDL3/SDL.h>

static const char *const mirrors[] = {
    "https://youfailit.net/pub/idgames/",
    "https://www.gamers.org/pub/idgames/",
    "https://ftpmirror1.infania.net/pub/idgames/",
    "https://ftp.fu-berlin.de/pc/games/idgames/",
};

int idgames_mirror_count(void)
{
    return (int)SDL_arraysize(mirrors);
}

void idgames_url(char *dst, size_t size, int mirror, const char *path)
{
    SDL_snprintf(dst, size, "%s%s", mirrors[mirror % idgames_mirror_count()], path);
}

static void push(IdIndex *index, const char *date, int64_t size, const char *path, size_t path_len)
{
    if (path_len == 0 || path_len >= sizeof(index->files[0].path))
        return;
    if (index->count == index->cap) {
        index->cap = index->cap ? index->cap * 2 : 4096;
        index->files = SDL_realloc(index->files, (size_t)index->cap * sizeof(IdFile));
    }
    IdFile *f = &index->files[index->count++];
    SDL_memcpy(f->path, path, path_len);
    f->path[path_len] = '\0';
    str_copy(f->date, sizeof(f->date), date);
    f->size = size;
}

static void parse_line(IdIndex *index, char *line)
{
    char date[12];
    if (SDL_strlen(line) < 14 || line[4] != '/' || line[7] != '/' || line[10] != ' ')
        return;
    SDL_memcpy(date, line, 10);
    date[10] = '\0';
    date[4] = '-';
    date[7] = '-';
    char *p = line + 10;
    while (*p == ' ')
        p++;
    char *end = NULL;
    long long size = SDL_strtoll(p, &end, 10);
    if (end == p)
        return;
    p = end;
    while (*p == ' ')
        p++;
    size_t len = SDL_strlen(p);
    while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == ' '))
        len--;
    if (len < 5 || SDL_strncasecmp(p + len - 4, ".zip", 4) != 0 || SDL_strncmp(p, "incoming/", 9) == 0)
        return;
    push(index, date, size, p, len);
}

bool idgames_load(IdIndex *index, const char *gz_path)
{
    idgames_free(index);
    size_t size = 0;
    char *text = gzip_load(gz_path, &size);
    if (!text)
        return false;
    char *line = text;
    while (line && *line) {
        char *next = SDL_strchr(line, '\n');
        if (next)
            *next++ = '\0';
        parse_line(index, line);
        line = next;
    }
    SDL_free(text);
    if (index->count == 0) {
        SDL_SetError("The file list is empty");
        return false;
    }
    return true;
}

void idgames_free(IdIndex *index)
{
    SDL_free(index->files);
    SDL_zerop(index);
}

void idgames_stem(char *dst, size_t size, const IdFile *file)
{
    path_stem(dst, size, file->path);
}

static bool contains_ci(const char *haystack, const char *needle, size_t needle_len)
{
    for (const char *h = haystack; *h; h++)
        if (SDL_strncasecmp(h, needle, needle_len) == 0)
            return true;
    return false;
}

static int score(const IdFile *file, const char *query)
{
    char stem[128];
    path_stem(stem, sizeof(stem), file->path);
    int best = 1;
    const char *p = query;
    while (*p) {
        while (*p == ' ')
            p++;
        size_t len = 0;
        while (p[len] && p[len] != ' ')
            len++;
        if (len == 0)
            break;
        if (!contains_ci(file->path, p, len))
            return 0;
        if (SDL_strlen(stem) == len && SDL_strncasecmp(stem, p, len) == 0)
            best = 3;
        else if (best < 2 && contains_ci(stem, p, len))
            best = 2;
        p += len;
    }
    return best;
}

typedef struct {
    const IdIndex *index;
    const int *scores;
} SortContext;

static int SDLCALL compare_results(void *userdata, const void *a, const void *b)
{
    const SortContext *ctx = userdata;
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (ctx->scores[x] != ctx->scores[y])
        return ctx->scores[y] - ctx->scores[x];
    return SDL_strcmp(ctx->index->files[y].date, ctx->index->files[x].date);
}

int idgames_search(const IdIndex *index, const char *query, int *results, int max)
{
    char trimmed[128];
    str_copy(trimmed, sizeof(trimmed), query);
    str_trim(trimmed);
    if (trimmed[0] == '\0' || index->count == 0)
        return 0;
    int *scores = SDL_calloc((size_t)index->count, sizeof(int));
    int *found = SDL_malloc((size_t)index->count * sizeof(int));
    if (!scores || !found) {
        SDL_free(scores);
        SDL_free(found);
        return 0;
    }
    int count = 0;
    for (int i = 0; i < index->count; i++) {
        scores[i] = score(&index->files[i], trimmed);
        if (scores[i] > 0)
            found[count++] = i;
    }
    SortContext ctx = { index, scores };
    SDL_qsort_r(found, (size_t)count, sizeof(int), compare_results, &ctx);
    int n = SDL_min(count, max);
    SDL_memcpy(results, found, (size_t)n * sizeof(int));
    SDL_free(scores);
    SDL_free(found);
    return n;
}
