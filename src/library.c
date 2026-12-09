#include "library.h"
#include "stores.h"
#include "wad.h"

#include <SDL3/SDL.h>

typedef struct {
    const char *file;
    const char *title;
} KnownIwad;

static const KnownIwad known_iwads[] = {
    { "doom1.wad", "Doom (shareware)" },
    { "doom.wad", "Doom" },
    { "doomu.wad", "The Ultimate Doom" },
    { "doom2.wad", "Doom II: Hell on Earth" },
    { "doom2f.wad", "Doom II (French)" },
    { "tnt.wad", "Final Doom: TNT Evilution" },
    { "plutonia.wad", "Final Doom: The Plutonia Experiment" },
    { "freedoom1.wad", "Freedoom: Phase 1" },
    { "freedoom2.wad", "Freedoom: Phase 2" },
    { "freedm.wad", "FreeDM" },
    { "heretic1.wad", "Heretic (shareware)" },
    { "heretic.wad", "Heretic" },
    { "hexen.wad", "Hexen" },
    { "hexdd.wad", "Hexen: Deathkings of the Dark Citadel" },
    { "strife1.wad", "Strife" },
    { "chex.wad", "Chex Quest" },
    { "chex3.wad", "Chex Quest 3" },
    { "hacx.wad", "HACX" },
    { "rekkrsa.wad", "REKKR" },
};

void iwad_title(char *dst, size_t size, const char *path)
{
    const char *base = path_basename(path);
    for (size_t i = 0; i < SDL_arraysize(known_iwads); i++) {
        if (SDL_strcasecmp(base, known_iwads[i].file) == 0) {
            if (SDL_strcasecmp(base, "doom.wad") == 0 && strlist_contains(wad_maps(path), "E4M1"))
                str_copy(dst, size, "The Ultimate Doom");
            else
                str_copy(dst, size, known_iwads[i].title);
            return;
        }
    }
    const StrList *maps = wad_maps(path);
    if (maps->count > 0 && maps->items[0][0] == 'E')
        str_copy(dst, size, "Episodic IWAD");
    else if (maps->count > 0)
        str_copy(dst, size, "MAPxx IWAD");
    else
        str_copy(dst, size, "IWAD");
}

bool is_mod_file(const char *name)
{
    return str_ends_with_ci(name, ".wad") || str_ends_with_ci(name, ".pk3") || str_ends_with_ci(name, ".pk7") ||
           str_ends_with_ci(name, ".zip") || str_ends_with_ci(name, ".deh") || str_ends_with_ci(name, ".bex") ||
           str_ends_with_ci(name, ".pke");
}

static void push_dir(StrList *dirs, const char *dir)
{
    if (dir && *dir && !strlist_contains(dirs, dir))
        strlist_push(dirs, dir);
}

static void system_dirs(StrList *dirs)
{
    push_dir(dirs, SDL_getenv("DOOMWADDIR"));
    const char *wadpath = SDL_getenv("DOOMWADPATH");
    if (wadpath) {
        char *copy = str_dup(wadpath);
#ifdef SDL_PLATFORM_WINDOWS
        const char sep = ';';
#else
        const char sep = ':';
#endif
        char *cursor = copy;
        while (cursor) {
            char *next = SDL_strchr(cursor, sep);
            if (next)
                *next++ = '\0';
            push_dir(dirs, cursor);
            cursor = next;
        }
        SDL_free(copy);
    }
#ifndef SDL_PLATFORM_WINDOWS
    const char *data_home = SDL_getenv("XDG_DATA_HOME");
    char buf[PATH_LEN];
    if (data_home && *data_home) {
        path_join(buf, sizeof(buf), data_home, "games/doom");
        push_dir(dirs, buf);
    } else {
        const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
        if (home) {
            path_join(buf, sizeof(buf), home, ".local/share/games/doom");
            push_dir(dirs, buf);
        }
    }
    push_dir(dirs, "/usr/local/share/games/doom");
    push_dir(dirs, "/usr/share/games/doom");
    push_dir(dirs, "/usr/local/share/doom");
    push_dir(dirs, "/usr/share/doom");
#endif
    StrList store_dirs = { 0 };
    stores_iwad_dirs(&store_dirs);
    for (int i = 0; i < store_dirs.count; i++)
        push_dir(dirs, store_dirs.items[i]);
    strlist_clear(&store_dirs);
}

static void add_iwad(Library *lib, const char *path)
{
    for (int i = 0; i < lib->iwad_count; i++)
        if (SDL_strcmp(lib->iwads[i].path, path) == 0)
            return;
    if (lib->iwad_count == lib->iwad_cap) {
        lib->iwad_cap = lib->iwad_cap ? lib->iwad_cap * 2 : 16;
        lib->iwads = SDL_realloc(lib->iwads, (size_t)lib->iwad_cap * sizeof(Iwad));
    }
    Iwad *w = &lib->iwads[lib->iwad_count++];
    str_copy(w->path, sizeof(w->path), path);
    iwad_title(w->title, sizeof(w->title), path);
    w->size = path_size(path);
}

static void scan_iwad_dir(Library *lib, const char *dir)
{
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        if (!str_ends_with_ci(names.items[i], ".wad"))
            continue;
        char path[PATH_LEN];
        path_join(path, sizeof(path), dir, names.items[i]);
        if (path_is_file(path) && wad_kind(path) == WAD_IWAD)
            add_iwad(lib, path);
    }
    strlist_clear(&names);
}

static void scan_mod_dir(Library *lib, const char *dir)
{
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        if (!is_mod_file(names.items[i]))
            continue;
        char path[PATH_LEN];
        path_join(path, sizeof(path), dir, names.items[i]);
        if (path_is_file(path) && !strlist_contains(&lib->mods, path) && wad_kind(path) != WAD_IWAD)
            strlist_push(&lib->mods, path);
    }
    strlist_clear(&names);
}

static int SDLCALL compare_iwads(const void *a, const void *b)
{
    const Iwad *x = a;
    const Iwad *y = b;
    int c = SDL_strcasecmp(path_basename(x->path), path_basename(y->path));
    return c ? c : SDL_strcmp(x->path, y->path);
}

static int SDLCALL compare_paths(const void *a, const void *b)
{
    const char *x = *(const char *const *)a;
    const char *y = *(const char *const *)b;
    int c = SDL_strcasecmp(path_basename(x), path_basename(y));
    return c ? c : SDL_strcmp(x, y);
}

void library_scan(Library *lib, const StrList *iwad_dirs, const StrList *mod_dirs)
{
    library_free(lib);
    system_dirs(&lib->system_dirs);
    for (int i = 0; i < lib->system_dirs.count; i++)
        scan_iwad_dir(lib, lib->system_dirs.items[i]);
    for (int i = 0; i < iwad_dirs->count; i++)
        scan_iwad_dir(lib, iwad_dirs->items[i]);
    for (int i = 0; i < mod_dirs->count; i++)
        scan_mod_dir(lib, mod_dirs->items[i]);
    if (lib->iwad_count > 1)
        SDL_qsort(lib->iwads, (size_t)lib->iwad_count, sizeof(Iwad), compare_iwads);
    if (lib->mods.count > 1)
        SDL_qsort(lib->mods.items, (size_t)lib->mods.count, sizeof(char *), compare_paths);
}

void library_free(Library *lib)
{
    SDL_free(lib->iwads);
    strlist_clear(&lib->mods);
    strlist_clear(&lib->system_dirs);
    SDL_zerop(lib);
}

const Iwad *library_find_iwad(const Library *lib, const char *path)
{
    for (int i = 0; i < lib->iwad_count; i++)
        if (SDL_strcmp(lib->iwads[i].path, path) == 0)
            return &lib->iwads[i];
    return NULL;
}
