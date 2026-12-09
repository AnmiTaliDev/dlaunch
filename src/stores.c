#define _DEFAULT_SOURCE
#include "stores.h"

#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_LINUX

#include <limits.h>
#include <stdlib.h>

#define SEARCH_DEPTH 3

static const char *const game_words[] = { "doom", "heretic", "hexen", "strife", "hacx", "chex" };

static const char *const steam_roots[] = {
    ".local/share/Steam",
    ".steam/steam",
    ".steam/root",
    ".var/app/com.valvesoftware.Steam/.local/share/Steam",
};

static const char *const gog_roots[] = { "GOG Games" };

static bool is_game_name(const char *name)
{
    for (size_t i = 0; i < SDL_arraysize(game_words); i++)
        if (SDL_strcasestr(name, game_words[i]))
            return true;
    return false;
}

static bool has_wad(const char *dir)
{
    StrList names = { 0 };
    dir_list(dir, &names);
    bool found = false;
    for (int i = 0; i < names.count && !found; i++)
        found = str_ends_with_ci(names.items[i], ".wad");
    strlist_clear(&names);
    return found;
}

static void collect(StrList *dirs, const char *dir, int depth)
{
    if (has_wad(dir) && !strlist_contains(dirs, dir))
        strlist_push(dirs, dir);
    if (depth == 0)
        return;
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        char child[PATH_LEN];
        path_join(child, sizeof(child), dir, names.items[i]);
        if (path_is_dir(child))
            collect(dirs, child, depth - 1);
    }
    strlist_clear(&names);
}

static void collect_games(StrList *dirs, const char *games_dir)
{
    StrList names = { 0 };
    dir_list(games_dir, &names);
    for (int i = 0; i < names.count; i++) {
        char dir[PATH_LEN];
        path_join(dir, sizeof(dir), games_dir, names.items[i]);
        if (is_game_name(names.items[i]) && path_is_dir(dir))
            collect(dirs, dir, SEARCH_DEPTH);
    }
    strlist_clear(&names);
}

static bool real_dir(const char *path, char *dst, size_t size)
{
    char resolved[PATH_MAX];
    if (!realpath(path, resolved))
        return false;
    str_copy(dst, size, resolved);
    return true;
}

static void parse_libraries(const char *vdf, StrList *libraries)
{
    size_t size = 0;
    char *text = file_read_all(vdf, &size);
    if (!text)
        return;
    char *line = text;
    while (line && *line) {
        char *next = SDL_strchr(line, '\n');
        if (next)
            *next++ = '\0';
        str_trim(line);
        if (SDL_strncmp(line, "\"path\"", 6) == 0) {
            char *open = SDL_strchr(line + 6, '"');
            if (open) {
                char value[PATH_LEN];
                size_t n = 0;
                for (const char *c = open + 1; *c && *c != '"' && n + 1 < sizeof(value); c++) {
                    if (*c == '\\' && c[1])
                        c++;
                    value[n++] = *c;
                }
                value[n] = '\0';
                if (n > 0)
                    strlist_push(libraries, value);
            }
        }
        line = next;
    }
    SDL_free(text);
}

static void add_steam(StrList *dirs, StrList *seen, const char *home)
{
    for (size_t i = 0; i < SDL_arraysize(steam_roots); i++) {
        char root[PATH_LEN];
        char real[PATH_LEN];
        path_join(root, sizeof(root), home, steam_roots[i]);
        if (!real_dir(root, real, sizeof(real)) || strlist_contains(seen, real))
            continue;
        strlist_push(seen, real);

        StrList libraries = { 0 };
        strlist_push(&libraries, real);
        char vdf[PATH_LEN];
        path_join(vdf, sizeof(vdf), real, "steamapps/libraryfolders.vdf");
        parse_libraries(vdf, &libraries);
        for (int l = 0; l < libraries.count; l++) {
            char lib_real[PATH_LEN];
            if (!real_dir(libraries.items[l], lib_real, sizeof(lib_real)) || (l > 0 && strlist_contains(seen, lib_real)))
                continue;
            if (l > 0)
                strlist_push(seen, lib_real);
            char common[PATH_LEN];
            path_join(common, sizeof(common), lib_real, "steamapps/common");
            collect_games(dirs, common);
        }
        strlist_clear(&libraries);
    }
}

void stores_iwad_dirs(StrList *dirs)
{
    const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (!home)
        return;
    StrList seen = { 0 };
    add_steam(dirs, &seen, home);
    for (size_t i = 0; i < SDL_arraysize(gog_roots); i++) {
        char root[PATH_LEN];
        path_join(root, sizeof(root), home, gog_roots[i]);
        collect_games(dirs, root);
    }
    strlist_clear(&seen);
}

#else

void stores_iwad_dirs(StrList *dirs)
{
    (void)dirs;
}

#endif
