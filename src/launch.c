#include "launch.h"
#include "wad.h"

static void args_push(ArgList *args, const char *s)
{
    if (args->count + 1 >= args->cap) {
        args->cap = args->cap ? args->cap * 2 : 32;
        args->items = SDL_realloc(args->items, (size_t)args->cap * sizeof(char *));
    }
    args->items[args->count++] = str_dup(s);
    args->items[args->count] = NULL;
}

void args_clear(ArgList *args)
{
    for (int i = 0; i < args->count; i++)
        SDL_free(args->items[i]);
    SDL_free(args->items);
    SDL_zerop(args);
}

static void args_push_split(ArgList *args, const char *text)
{
    char word[1024];
    size_t len = 0;
    bool in_word = false;
    char quote = 0;
    for (const char *p = text;; p++) {
        char c = *p;
        if (c == '\0') {
            if (in_word) {
                word[len] = '\0';
                args_push(args, word);
            }
            return;
        }
        if (quote) {
            if (c == quote)
                quote = 0;
            else if (c == '\\' && quote == '"' && (p[1] == '"' || p[1] == '\\')) {
                p++;
                if (len < sizeof(word) - 1)
                    word[len++] = *p;
            } else if (len < sizeof(word) - 1)
                word[len++] = c;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            in_word = true;
        } else if (c == '\\' && p[1]) {
            if (len < sizeof(word) - 1)
                word[len++] = p[1];
            p++;
            in_word = true;
        } else if (SDL_isspace((unsigned char)c)) {
            if (in_word) {
                word[len] = '\0';
                args_push(args, word);
                len = 0;
                in_word = false;
            }
        } else {
            if (len < sizeof(word) - 1)
                word[len++] = c;
            in_word = true;
        }
    }
}

static const PortOption *find_option(const PortOption *options, int count, const char *args)
{
    for (int i = 0; i < count; i++)
        if (SDL_strcmp(options[i].args, args) == 0)
            return &options[i];
    return NULL;
}

static void push_warp(ArgList *args, const char *map)
{
    char buf[16];
    if ((map[0] == 'E' || map[0] == 'e') && SDL_strlen(map) == 4) {
        SDL_snprintf(buf, sizeof(buf), "%c", map[1]);
        args_push(args, "-warp");
        args_push(args, buf);
        SDL_snprintf(buf, sizeof(buf), "%c", map[3]);
        args_push(args, buf);
    } else if (SDL_strncasecmp(map, "MAP", 3) == 0) {
        SDL_snprintf(buf, sizeof(buf), "%d", SDL_atoi(map + 3));
        args_push(args, "-warp");
        args_push(args, buf);
    }
}

const char *launch_check(const Profile *profile, const Port *port)
{
    if (!port)
        return "No source port selected";
    if (!path_is_file(port->path))
        return "Source port executable not found";
    if (profile->iwad[0] == '\0')
        return "No IWAD selected";
    if (!path_is_file(profile->iwad))
        return "IWAD file not found";
    return NULL;
}

void launch_build_args(ArgList *args, const Profile *profile, const Port *port, const Config *config, LaunchTarget target)
{
    const FamilyInfo *info = family_info(port ? port->family : FAMILY_GENERIC);
    args_push(args, port ? port->path : "");
    args_push(args, "-iwad");
    args_push(args, profile->iwad);

    int file_count = 0;
    for (int i = 0; i < profile->mod_count; i++) {
        const ModFile *m = &profile->mods[i];
        if (!m->enabled || str_ends_with_ci(m->path, ".deh") || str_ends_with_ci(m->path, ".bex"))
            continue;
        if (file_count++ == 0)
            args_push(args, "-file");
        args_push(args, m->path);
    }
    int deh_count = 0;
    for (int i = 0; i < profile->mod_count; i++) {
        const ModFile *m = &profile->mods[i];
        if (!m->enabled || !(str_ends_with_ci(m->path, ".deh") || str_ends_with_ci(m->path, ".bex")))
            continue;
        if (deh_count++ == 0)
            args_push(args, "-deh");
        args_push(args, m->path);
    }

    const PortOption *compat = find_option(info->compat, info->compat_count, profile->compat);
    if (compat && compat->args[0])
        args_push_split(args, compat->args);

    if (info->shotdir_flag) {
        char dir[PATH_LEN];
        profile_subdir(profile, "screenshots", dir, sizeof(dir));
        args_push(args, info->shotdir_flag);
        args_push(args, dir);
    }

    if (target.kind == LAUNCH_DEMO) {
        args_push(args, "-playdemo");
        args_push(args, target.record->path);
        if (profile->args[0])
            args_push_split(args, profile->args);
        return;
    }

    if (info->savedir_flag) {
        char dir[PATH_LEN];
        profile_subdir(profile, "saves", dir, sizeof(dir));
        args_push(args, info->savedir_flag);
        args_push(args, dir);
    }

    if (target.kind == LAUNCH_LOAD) {
        args_push(args, "-loadgame");
        if (info->load_by_slot) {
            char slot[16];
            SDL_snprintf(slot, sizeof(slot), "%d", target.record->slot);
            args_push(args, slot);
        } else {
            args_push(args, path_basename(target.record->path));
        }
    } else {
        if (profile->map[0])
            push_warp(args, profile->map);
        char skill[8];
        SDL_snprintf(skill, sizeof(skill), "%d", profile->skill + 1);
        args_push(args, "-skill");
        args_push(args, skill);

        const PortOption *mode = find_option(info->modes, info->mode_count, profile->mode);
        if (mode && mode->args[0])
            args_push_split(args, mode->args);
        if (profile->fast)
            args_push(args, "-fast");
        if (profile->respawn)
            args_push(args, "-respawn");
        if (profile->nomonsters)
            args_push(args, "-nomonsters");
        if (profile->record) {
            char dir[PATH_LEN];
            char name[PATH_LEN];
            char base[64];
            SDL_DateTime dt;
            SDL_TimeToDateTime(SDL_SECONDS_TO_NS(time_now()), &dt, true);
            SDL_snprintf(base, sizeof(base), "%s-%04d%02d%02d-%02d%02d%02d", profile->map[0] ? profile->map : "demo",
                         dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
            for (char *c = base; *c; c++)
                *c = (char)SDL_tolower((unsigned char)*c);
            profile_subdir(profile, "demos", dir, sizeof(dir));
            path_join(name, sizeof(name), dir, base);
            args_push(args, "-record");
            args_push(args, name);
        }
    }

    if (config->write_levelstat && info->levelstat)
        args_push(args, "-levelstat");

    if (profile->args[0])
        args_push_split(args, profile->args);
}

static bool needs_quotes(const char *s)
{
    if (*s == '\0')
        return true;
    for (const char *p = s; *p; p++)
        if (!(SDL_isalnum((unsigned char)*p) || SDL_strchr("-_./+=:,@%~", *p) || (unsigned char)*p >= 0x80))
            return true;
    return false;
}

void launch_command_string(const ArgList *args, bool shorten, char *dst, size_t size)
{
    size_t len = 0;
    dst[0] = '\0';
    for (int i = 0; i < args->count; i++) {
        char item[PATH_LEN];
        if (shorten)
            path_shorten_home(item, sizeof(item), args->items[i]);
        else
            str_copy(item, sizeof(item), args->items[i]);
        if (i > 0 && len + 1 < size)
            dst[len++] = ' ';
        bool quote = needs_quotes(item);
        if (quote && len + 1 < size)
            dst[len++] = '\'';
        for (const char *p = item; *p && len + 5 < size; p++) {
            if (quote && *p == '\'') {
                SDL_memcpy(dst + len, "'\\''", 4);
                len += 4;
            } else {
                dst[len++] = *p;
            }
        }
        if (quote && len + 1 < size)
            dst[len++] = '\'';
        dst[len] = '\0';
    }
}

bool game_start(Game *game, const Profile *profile, const ArgList *args, char *error, size_t error_size)
{
    char dir[PATH_LEN];
    path_ensure_dir(profile->dir);
    profile_subdir(profile, "saves", dir, sizeof(dir));
    path_ensure_dir(dir);
    profile_subdir(profile, "demos", dir, sizeof(dir));
    path_ensure_dir(dir);
    profile_subdir(profile, "screenshots", dir, sizeof(dir));
    path_ensure_dir(dir);
    char levelstat[PATH_LEN];
    path_join(levelstat, sizeof(levelstat), profile->dir, "levelstat.txt");
    if (path_is_file(levelstat))
        SDL_RemovePath(levelstat);

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args->items);
    SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, profile->dir);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_INHERITED);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_INHERITED);
    game->process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!game->process) {
        SDL_snprintf(error, error_size, "Launch failed: %s", SDL_GetError());
        return false;
    }
    str_copy(game->profile_id, sizeof(game->profile_id), profile->id);
    game->start_ticks = SDL_GetTicks();
    return true;
}

bool game_finished(Game *game, int *exit_code, int64_t *seconds)
{
    if (!game->process)
        return false;
    if (!SDL_WaitProcess(game->process, false, exit_code))
        return false;
    *seconds = (int64_t)((SDL_GetTicks() - game->start_ticks) / 1000);
    SDL_DestroyProcess(game->process);
    game->process = NULL;
    return true;
}

bool game_stop(Game *game, bool force)
{
    return game->process && SDL_KillProcess(game->process, force);
}

bool game_running(const Game *game)
{
    return game->process != NULL;
}
