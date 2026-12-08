#include "ports.h"

#include <SDL3/SDL.h>

static const PortOption single_mode[] = {
    { "Single player", "" },
};

static const PortOption zdoom_modes[] = {
    { "Single player", "" },
    { "Cooperative, host 2 players", "-host 2" },
    { "Deathmatch, host 2 players", "-host 2 -deathmatch" },
};

static const PortOption no_compat[] = {
    { "Port default", "" },
};

static const PortOption dsda_compat[] = {
    { "Port default", "" },
    { "Doom 1.9 (complevel 2)", "-complevel 2" },
    { "Ultimate Doom (complevel 3)", "-complevel 3" },
    { "Final Doom (complevel 4)", "-complevel 4" },
    { "Boom (complevel 9)", "-complevel 9" },
    { "MBF (complevel 11)", "-complevel 11" },
    { "MBF21 (complevel 21)", "-complevel 21" },
};

static const PortOption woof_compat[] = {
    { "Port default", "" },
    { "Vanilla", "-complevel vanilla" },
    { "Boom", "-complevel boom" },
    { "MBF", "-complevel mbf" },
    { "MBF21", "-complevel mbf21" },
};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const FamilyInfo families[FAMILY_COUNT] = {
    [FAMILY_GENERIC] = { "generic", "Generic", NULL, NULL, false, false, false,
                         no_compat, COUNT(no_compat), single_mode, COUNT(single_mode), NULL },
    [FAMILY_ZDOOM] = { "zdoom", "GZDoom family", "-savedir", "*.zds", false, true, false,
                       no_compat, COUNT(no_compat), zdoom_modes, COUNT(zdoom_modes), "-shotdir" },
    [FAMILY_DSDA] = { "dsda", "DSDA-Doom", "-save", "*.dsg", true, false, true,
                      dsda_compat, COUNT(dsda_compat), single_mode, COUNT(single_mode), "-shotdir" },
    [FAMILY_WOOF] = { "woof", "Woof family", "-save", "*.dsg", false, false, true,
                      woof_compat, COUNT(woof_compat), single_mode, COUNT(single_mode), "-shotdir" },
    [FAMILY_CHOCOLATE] = { "chocolate", "Chocolate family", "-savedir", "*.dsg", true, false, false,
                           no_compat, COUNT(no_compat), single_mode, COUNT(single_mode), NULL },
};

typedef struct {
    const char *exe;
    const char *name;
    PortFamily family;
} KnownPort;

static const KnownPort known_ports[] = {
    { "gzdoom", "GZDoom", FAMILY_ZDOOM },
    { "uzdoom", "UZDoom", FAMILY_ZDOOM },
    { "lzdoom", "LZDoom", FAMILY_ZDOOM },
    { "dsda-doom", "DSDA-Doom", FAMILY_DSDA },
    { "woof", "Woof!", FAMILY_WOOF },
    { "nugget-doom", "Nugget Doom", FAMILY_WOOF },
    { "crispy-doom", "Crispy Doom", FAMILY_CHOCOLATE },
    { "chocolate-doom", "Chocolate Doom", FAMILY_CHOCOLATE },
    { "prboom-plus", "PrBoom+", FAMILY_GENERIC },
    { "eternity", "Eternity", FAMILY_GENERIC },
};

const FamilyInfo *family_info(PortFamily family)
{
    if (family < 0 || family >= FAMILY_COUNT)
        family = FAMILY_GENERIC;
    return &families[family];
}

PortFamily family_from_id(const char *id)
{
    for (int i = 0; i < FAMILY_COUNT; i++)
        if (SDL_strcmp(families[i].id, id) == 0)
            return (PortFamily)i;
    return FAMILY_GENERIC;
}

static void exe_stem(char *dst, size_t size, const char *exe_path)
{
    str_copy(dst, size, path_basename(exe_path));
    if (str_ends_with_ci(dst, ".exe"))
        dst[SDL_strlen(dst) - 4] = '\0';
    for (char *p = dst; *p; p++)
        *p = (char)SDL_tolower((unsigned char)*p);
}

static const KnownPort *find_known(const char *exe_path)
{
    char stem[128];
    exe_stem(stem, sizeof(stem), exe_path);
    for (int i = 0; i < COUNT(known_ports); i++)
        if (SDL_strcmp(stem, known_ports[i].exe) == 0)
            return &known_ports[i];
    return NULL;
}

PortFamily family_guess(const char *exe_path)
{
    const KnownPort *k = find_known(exe_path);
    return k ? k->family : FAMILY_GENERIC;
}

void port_default_name(char *dst, size_t size, const char *exe_path)
{
    const KnownPort *k = find_known(exe_path);
    if (k)
        str_copy(dst, size, k->name);
    else
        exe_stem(dst, size, exe_path);
}

Port *portlist_add(PortList *list, const char *name, const char *path, PortFamily family)
{
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 8;
        list->items = SDL_realloc(list->items, (size_t)list->cap * sizeof(Port));
    }
    Port *p = &list->items[list->count++];
    SDL_zerop(p);
    str_copy(p->name, sizeof(p->name), name);
    str_copy(p->path, sizeof(p->path), path);
    p->family = family;
    return p;
}

void portlist_remove(PortList *list, int index)
{
    SDL_memmove(&list->items[index], &list->items[index + 1], (size_t)(list->count - index - 1) * sizeof(Port));
    list->count--;
}

Port *portlist_find(PortList *list, const char *name)
{
    for (int i = 0; i < list->count; i++)
        if (SDL_strcmp(list->items[i].name, name) == 0)
            return &list->items[i];
    return NULL;
}

static bool has_path(const PortList *list, const char *path)
{
    for (int i = 0; i < list->count; i++)
        if (SDL_strcmp(list->items[i].path, path) == 0)
            return true;
    return false;
}

static void unique_name(const PortList *list, char *name, size_t size)
{
    char base[64];
    str_copy(base, sizeof(base), name);
    for (int n = 2;; n++) {
        bool taken = false;
        for (int i = 0; i < list->count; i++)
            if (SDL_strcmp(list->items[i].name, name) == 0)
                taken = true;
        if (!taken)
            return;
        SDL_snprintf(name, size, "%s (%d)", base, n);
    }
}

int portlist_detect(PortList *list)
{
    const char *env = SDL_getenv("PATH");
    if (!env)
        return 0;
#ifdef SDL_PLATFORM_WINDOWS
    const char sep = ';';
    const char *suffix = ".exe";
#else
    const char sep = ':';
    const char *suffix = "";
#endif
    int added = 0;
    for (int k = 0; k < COUNT(known_ports); k++) {
        char *copy = str_dup(env);
        char *cursor = copy;
        while (cursor) {
            char *next = SDL_strchr(cursor, sep);
            if (next)
                *next++ = '\0';
            if (*cursor) {
                char exe[64];
                char full[PATH_LEN];
                SDL_snprintf(exe, sizeof(exe), "%s%s", known_ports[k].exe, suffix);
                path_join(full, sizeof(full), cursor, exe);
                if (path_is_file(full)) {
                    if (!has_path(list, full)) {
                        char name[64];
                        str_copy(name, sizeof(name), known_ports[k].name);
                        unique_name(list, name, sizeof(name));
                        portlist_add(list, name, full, known_ports[k].family);
                        added++;
                    }
                    break;
                }
            }
            cursor = next;
        }
        SDL_free(copy);
    }
    return added;
}
