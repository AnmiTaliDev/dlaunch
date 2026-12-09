#include "profile.h"
#include "ini.h"

#include <SDL3/SDL.h>

static void profile_ini_path(const Profile *p, char *dst, size_t size)
{
    path_join(dst, size, p->dir, "profile.ini");
}

static void on_entry(void *userdata, const char *section, const char *key, const char *value)
{
    Profile *p = userdata;
    if (!key)
        return;
    if (SDL_strcmp(section, "mods") == 0) {
        if (SDL_strcmp(key, "on") == 0 || SDL_strcmp(key, "off") == 0) {
            profile_add_mod(p, value);
            p->mods[p->mod_count - 1].enabled = SDL_strcmp(key, "on") == 0;
        }
        return;
    }
    if (SDL_strcmp(section, "stats") == 0) {
        if (SDL_strcmp(key, "map") == 0)
            str_copy(p->stat.map, sizeof(p->stat.map), value);
        else if (SDL_strcmp(key, "kills") == 0)
            str_copy(p->stat.kills, sizeof(p->stat.kills), value);
        else if (SDL_strcmp(key, "items") == 0)
            str_copy(p->stat.items, sizeof(p->stat.items), value);
        else if (SDL_strcmp(key, "secrets") == 0)
            str_copy(p->stat.secrets, sizeof(p->stat.secrets), value);
        else if (SDL_strcmp(key, "time") == 0)
            str_copy(p->stat.time, sizeof(p->stat.time), value);
        return;
    }
    if (SDL_strcmp(section, "profile") != 0)
        return;
    if (SDL_strcmp(key, "name") == 0)
        str_copy(p->name, sizeof(p->name), value);
    else if (SDL_strcmp(key, "port") == 0)
        str_copy(p->port, sizeof(p->port), value);
    else if (SDL_strcmp(key, "iwad") == 0)
        str_copy(p->iwad, sizeof(p->iwad), value);
    else if (SDL_strcmp(key, "skill") == 0)
        p->skill = SDL_clamp((int)ini_parse_int(value), 0, SKILL_COUNT - 1);
    else if (SDL_strcmp(key, "map") == 0)
        str_copy(p->map, sizeof(p->map), value);
    else if (SDL_strcmp(key, "mode") == 0)
        str_copy(p->mode, sizeof(p->mode), value);
    else if (SDL_strcmp(key, "compat") == 0)
        str_copy(p->compat, sizeof(p->compat), value);
    else if (SDL_strcmp(key, "fast") == 0)
        p->fast = ini_parse_bool(value);
    else if (SDL_strcmp(key, "respawn") == 0)
        p->respawn = ini_parse_bool(value);
    else if (SDL_strcmp(key, "nomonsters") == 0)
        p->nomonsters = ini_parse_bool(value);
    else if (SDL_strcmp(key, "record") == 0)
        p->record = ini_parse_bool(value);
    else if (SDL_strcmp(key, "args") == 0)
        str_copy(p->args, sizeof(p->args), value);
    else if (SDL_strcmp(key, "tags") == 0)
        str_copy(p->tags, sizeof(p->tags), value);
    else if (SDL_strcmp(key, "favorite") == 0)
        p->favorite = ini_parse_bool(value);
    else if (SDL_strcmp(key, "play_seconds") == 0)
        p->play_seconds = ini_parse_int(value);
    else if (SDL_strcmp(key, "last_run") == 0)
        p->last_run = ini_parse_int(value);
}

static void list_push(ProfileList *list, Profile *p)
{
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 16;
        list->items = SDL_realloc(list->items, (size_t)list->cap * sizeof(Profile *));
    }
    list->items[list->count++] = p;
}

static Profile *profile_alloc(const char *profiles_dir, const char *id)
{
    Profile *p = SDL_calloc(1, sizeof(Profile));
    str_copy(p->id, sizeof(p->id), id);
    path_join(p->dir, sizeof(p->dir), profiles_dir, id);
    p->skill = 2;
    return p;
}

static void profile_free(Profile *p)
{
    SDL_free(p->mods);
    SDL_free(p);
}

static void profiles_dir(const char *data_dir, char *dst, size_t size)
{
    path_join(dst, size, data_dir, "profiles");
}

void profiles_load(ProfileList *list, const char *data_dir)
{
    char dir[PATH_LEN];
    profiles_dir(data_dir, dir, sizeof(dir));
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int i = 0; i < names.count; i++) {
        Profile *p = profile_alloc(dir, names.items[i]);
        char ini[PATH_LEN];
        profile_ini_path(p, ini, sizeof(ini));
        if (!path_is_file(ini) || !ini_parse_file(ini, on_entry, p)) {
            profile_free(p);
            continue;
        }
        if (p->name[0] == '\0')
            str_copy(p->name, sizeof(p->name), p->id);
        list_push(list, p);
    }
    strlist_clear(&names);
    profiles_sort(list);
}

void profiles_free(ProfileList *list)
{
    for (int i = 0; i < list->count; i++)
        profile_free(list->items[i]);
    SDL_free(list->items);
    SDL_zerop(list);
}

static int SDLCALL compare_profiles(void *userdata, const void *a, const void *b)
{
    ProfileSort sort = *(const ProfileSort *)userdata;
    const Profile *x = *(const Profile *const *)a;
    const Profile *y = *(const Profile *const *)b;
    if (x->favorite != y->favorite)
        return x->favorite ? -1 : 1;
    if (sort == SORT_RECENT && x->last_run != y->last_run)
        return x->last_run > y->last_run ? -1 : 1;
    if (sort == SORT_PLAYED && x->play_seconds != y->play_seconds)
        return x->play_seconds > y->play_seconds ? -1 : 1;
    int c = SDL_strcasecmp(x->name, y->name);
    return c ? c : SDL_strcmp(x->id, y->id);
}

void profiles_sort(ProfileList *list)
{
    if (list->count > 1)
        SDL_qsort_r(list->items, (size_t)list->count, sizeof(Profile *), compare_profiles, &list->sort);
}

static const struct {
    const char *id;
    const char *label;
} sort_modes[SORT_COUNT] = {
    [SORT_NAME] = { "name", "Name" },
    [SORT_RECENT] = { "recent", "Recent" },
    [SORT_PLAYED] = { "played", "Played" },
};

const char *profile_sort_id(ProfileSort sort)
{
    return sort_modes[sort >= 0 && sort < SORT_COUNT ? sort : SORT_NAME].id;
}

const char *profile_sort_label(ProfileSort sort)
{
    return sort_modes[sort >= 0 && sort < SORT_COUNT ? sort : SORT_NAME].label;
}

ProfileSort profile_sort_from_id(const char *id)
{
    for (int i = 0; i < SORT_COUNT; i++)
        if (SDL_strcmp(sort_modes[i].id, id) == 0)
            return (ProfileSort)i;
    return SORT_NAME;
}

static bool contains_ci(const char *text, const char *needle, size_t len)
{
    for (const char *s = text; *s; s++)
        if (SDL_strncasecmp(s, needle, len) == 0)
            return true;
    return false;
}

bool profile_matches(const Profile *profile, const char *query)
{
    size_t len = SDL_strlen(query);
    return len == 0 || contains_ci(profile->name, query, len) || contains_ci(profile->tags, query, len);
}

int profiles_index_of(const ProfileList *list, const char *id)
{
    for (int i = 0; i < list->count; i++)
        if (SDL_strcmp(list->items[i]->id, id) == 0)
            return i;
    return -1;
}

static Profile *profile_new_dir(const char *data_dir)
{
    char dir[PATH_LEN];
    profiles_dir(data_dir, dir, sizeof(dir));
    char id[64];
    char full[PATH_LEN];
    for (int n = 0;; n++) {
        if (n == 0)
            SDL_snprintf(id, sizeof(id), "p%" SDL_PRIs64, time_now());
        else
            SDL_snprintf(id, sizeof(id), "p%" SDL_PRIs64 "-%d", time_now(), n);
        path_join(full, sizeof(full), dir, id);
        if (!path_is_dir(full))
            break;
    }
    if (!path_ensure_dir(full))
        return NULL;
    return profile_alloc(dir, id);
}

Profile *profile_create(ProfileList *list, const char *data_dir, const char *name)
{
    Profile *p = profile_new_dir(data_dir);
    if (!p)
        return NULL;
    str_copy(p->name, sizeof(p->name), name);
    profile_save(p);
    list_push(list, p);
    profiles_sort(list);
    return p;
}

Profile *profile_duplicate(ProfileList *list, const char *data_dir, const Profile *src)
{
    Profile *p = profile_new_dir(data_dir);
    if (!p)
        return NULL;
    char id[64];
    char dir[PATH_LEN];
    str_copy(id, sizeof(id), p->id);
    str_copy(dir, sizeof(dir), p->dir);
    *p = *src;
    str_copy(p->id, sizeof(p->id), id);
    str_copy(p->dir, sizeof(p->dir), dir);
    p->mods = NULL;
    p->mod_count = 0;
    p->mod_cap = 0;
    for (int i = 0; i < src->mod_count; i++) {
        profile_add_mod(p, src->mods[i].path);
        p->mods[i].enabled = src->mods[i].enabled;
    }
    SDL_snprintf(p->name, sizeof(p->name), "%s (copy)", src->name);
    p->play_seconds = 0;
    p->last_run = 0;
    SDL_zero(p->stat);
    profile_save(p);
    list_push(list, p);
    profiles_sort(list);
    return p;
}

bool profile_export(const Profile *p, const char *path)
{
    IniWriter w = { 0 };
    ini_section(&w, "dlaunch-profile");
    ini_int(&w, "version", 1);

    ini_section(&w, "profile");
    ini_str(&w, "name", p->name);
    ini_str(&w, "port", p->port);
    ini_str(&w, "iwad", path_basename(p->iwad));
    ini_int(&w, "skill", p->skill);
    ini_str(&w, "map", p->map);
    ini_str(&w, "mode", p->mode);
    ini_str(&w, "compat", p->compat);
    ini_bool(&w, "fast", p->fast);
    ini_bool(&w, "respawn", p->respawn);
    ini_bool(&w, "nomonsters", p->nomonsters);
    ini_bool(&w, "record", p->record);
    ini_str(&w, "args", p->args);
    ini_str(&w, "tags", p->tags);

    ini_section(&w, "mods");
    for (int i = 0; i < p->mod_count; i++)
        ini_str(&w, p->mods[i].enabled ? "on" : "off", path_basename(p->mods[i].path));
    return ini_save(&w, path);
}

typedef struct {
    Profile *profile;
    bool valid;
} ImportState;

static void on_import_entry(void *userdata, const char *section, const char *key, const char *value)
{
    ImportState *state = userdata;
    if (key && SDL_strcmp(section, "dlaunch-profile") == 0 && SDL_strcmp(key, "version") == 0)
        state->valid = ini_parse_int(value) == 1;
    else if (SDL_strcmp(section, "stats") != 0)
        on_entry(state->profile, section, key, value);
}

Profile *profile_import(ProfileList *list, const char *data_dir, const char *path)
{
    Profile *p = profile_new_dir(data_dir);
    if (!p)
        return NULL;
    ImportState state = { p, false };
    if (!ini_parse_file(path, on_import_entry, &state) || !state.valid) {
        path_remove_tree(p->dir);
        profile_free(p);
        SDL_SetError("%s is not a dlaunch profile", path_basename(path));
        return NULL;
    }
    if (p->name[0] == '\0')
        path_stem(p->name, sizeof(p->name), path);
    p->favorite = false;
    p->play_seconds = 0;
    p->last_run = 0;
    profile_save(p);
    list_push(list, p);
    profiles_sort(list);
    return p;
}

void profile_delete(ProfileList *list, int index)
{
    Profile *p = list->items[index];
    path_remove_tree(p->dir);
    profile_free(p);
    SDL_memmove(&list->items[index], &list->items[index + 1], (size_t)(list->count - index - 1) * sizeof(Profile *));
    list->count--;
}

bool profile_save(const Profile *p)
{
    IniWriter w = { 0 };
    ini_section(&w, "profile");
    ini_str(&w, "name", p->name);
    ini_str(&w, "port", p->port);
    ini_str(&w, "iwad", p->iwad);
    ini_int(&w, "skill", p->skill);
    ini_str(&w, "map", p->map);
    ini_str(&w, "mode", p->mode);
    ini_str(&w, "compat", p->compat);
    ini_bool(&w, "fast", p->fast);
    ini_bool(&w, "respawn", p->respawn);
    ini_bool(&w, "nomonsters", p->nomonsters);
    ini_bool(&w, "record", p->record);
    ini_str(&w, "args", p->args);
    ini_str(&w, "tags", p->tags);
    ini_bool(&w, "favorite", p->favorite);
    ini_int(&w, "play_seconds", p->play_seconds);
    ini_int(&w, "last_run", p->last_run);

    ini_section(&w, "mods");
    for (int i = 0; i < p->mod_count; i++)
        ini_str(&w, p->mods[i].enabled ? "on" : "off", p->mods[i].path);

    ini_section(&w, "stats");
    ini_str(&w, "map", p->stat.map);
    ini_str(&w, "kills", p->stat.kills);
    ini_str(&w, "items", p->stat.items);
    ini_str(&w, "secrets", p->stat.secrets);
    ini_str(&w, "time", p->stat.time);

    path_ensure_dir(p->dir);
    char path[PATH_LEN];
    profile_ini_path(p, path, sizeof(path));
    return ini_save(&w, path);
}

void profile_subdir(const Profile *profile, const char *name, char *dst, size_t size)
{
    path_join(dst, size, profile->dir, name);
}

void profile_add_mod(Profile *p, const char *path)
{
    if (p->mod_count == p->mod_cap) {
        p->mod_cap = p->mod_cap ? p->mod_cap * 2 : 8;
        p->mods = SDL_realloc(p->mods, (size_t)p->mod_cap * sizeof(ModFile));
    }
    ModFile *m = &p->mods[p->mod_count++];
    str_copy(m->path, sizeof(m->path), path);
    m->enabled = true;
}

void profile_remove_mod(Profile *p, int index)
{
    SDL_memmove(&p->mods[index], &p->mods[index + 1], (size_t)(p->mod_count - index - 1) * sizeof(ModFile));
    p->mod_count--;
}

void profile_move_mod(Profile *p, int from, int to)
{
    if (from == to)
        return;
    ModFile m = p->mods[from];
    if (from < to)
        SDL_memmove(&p->mods[from], &p->mods[from + 1], (size_t)(to - from) * sizeof(ModFile));
    else
        SDL_memmove(&p->mods[to + 1], &p->mods[to], (size_t)(from - to) * sizeof(ModFile));
    p->mods[to] = m;
}
