#include "config.h"
#include "ini.h"
#include "profile.h"

#include <SDL3/SDL.h>

static void config_path(const Config *config, char *dst, size_t size)
{
    path_join(dst, size, config->data_dir, "dlaunch.ini");
}

static void on_entry(void *userdata, const char *section, const char *key, const char *value)
{
    Config *c = userdata;
    if (SDL_strcmp(section, "port") == 0) {
        if (!key) {
            portlist_add(&c->ports, "", "", FAMILY_GENERIC);
            return;
        }
        if (c->ports.count == 0)
            return;
        Port *p = &c->ports.items[c->ports.count - 1];
        if (SDL_strcmp(key, "name") == 0)
            str_copy(p->name, sizeof(p->name), value);
        else if (SDL_strcmp(key, "path") == 0)
            str_copy(p->path, sizeof(p->path), value);
        else if (SDL_strcmp(key, "family") == 0)
            p->family = family_from_id(value);
        return;
    }
    if (!key)
        return;
    if (SDL_strcmp(section, "iwad_dirs") == 0 && SDL_strcmp(key, "dir") == 0) {
        if (!strlist_contains(&c->iwad_dirs, value))
            strlist_push(&c->iwad_dirs, value);
    } else if (SDL_strcmp(section, "mod_dirs") == 0 && SDL_strcmp(key, "dir") == 0) {
        if (!strlist_contains(&c->mod_dirs, value))
            strlist_push(&c->mod_dirs, value);
    } else if (SDL_strcmp(section, "window") == 0) {
        if (SDL_strcmp(key, "x") == 0) {
            c->window_x = (int)ini_parse_int(value);
            c->window_has_pos = true;
        } else if (SDL_strcmp(key, "y") == 0) {
            c->window_y = (int)ini_parse_int(value);
        } else if (SDL_strcmp(key, "width") == 0) {
            c->window_w = (int)ini_parse_int(value);
        } else if (SDL_strcmp(key, "height") == 0) {
            c->window_h = (int)ini_parse_int(value);
        } else if (SDL_strcmp(key, "maximized") == 0) {
            c->window_maximized = ini_parse_bool(value);
        }
    } else if (SDL_strcmp(section, "general") == 0) {
        if (SDL_strcmp(key, "minimize_while_running") == 0)
            c->minimize_while_running = ini_parse_bool(value);
        else if (SDL_strcmp(key, "quit_after_launch") == 0)
            c->quit_after_launch = ini_parse_bool(value);
        else if (SDL_strcmp(key, "write_levelstat") == 0)
            c->write_levelstat = ini_parse_bool(value);
        else if (SDL_strcmp(key, "install_declined") == 0)
            c->install_declined = ini_parse_bool(value);
        else if (SDL_strcmp(key, "profile_sort") == 0)
            c->profile_sort = profile_sort_from_id(value);
        else if (SDL_strcmp(key, "last_profile") == 0)
            str_copy(c->last_profile, sizeof(c->last_profile), value);
    }
}

bool config_load(Config *config, const char *data_dir)
{
    SDL_zerop(config);
    str_copy(config->data_dir, sizeof(config->data_dir), data_dir);
    config->write_levelstat = true;

    char path[PATH_LEN];
    config_path(config, path, sizeof(path));
    if (!path_is_file(path))
        return false;
    ini_parse_file(path, on_entry, config);

    for (int i = config->ports.count - 1; i >= 0; i--)
        if (config->ports.items[i].name[0] == '\0' || config->ports.items[i].path[0] == '\0')
            portlist_remove(&config->ports, i);
    return true;
}

bool config_save(const Config *config)
{
    IniWriter w = { 0 };
    ini_section(&w, "general");
    ini_bool(&w, "minimize_while_running", config->minimize_while_running);
    ini_bool(&w, "quit_after_launch", config->quit_after_launch);
    ini_bool(&w, "write_levelstat", config->write_levelstat);
    ini_bool(&w, "install_declined", config->install_declined);
    ini_str(&w, "profile_sort", profile_sort_id((ProfileSort)config->profile_sort));
    ini_str(&w, "last_profile", config->last_profile);

    ini_section(&w, "window");
    if (config->window_has_pos) {
        ini_int(&w, "x", config->window_x);
        ini_int(&w, "y", config->window_y);
    }
    if (config->window_w > 0 && config->window_h > 0) {
        ini_int(&w, "width", config->window_w);
        ini_int(&w, "height", config->window_h);
    }
    ini_bool(&w, "maximized", config->window_maximized);

    ini_section(&w, "iwad_dirs");
    for (int i = 0; i < config->iwad_dirs.count; i++)
        ini_str(&w, "dir", config->iwad_dirs.items[i]);

    ini_section(&w, "mod_dirs");
    for (int i = 0; i < config->mod_dirs.count; i++)
        ini_str(&w, "dir", config->mod_dirs.items[i]);

    for (int i = 0; i < config->ports.count; i++) {
        const Port *p = &config->ports.items[i];
        ini_section(&w, "port");
        ini_str(&w, "name", p->name);
        ini_str(&w, "path", p->path);
        ini_str(&w, "family", family_info(p->family)->id);
    }

    char path[PATH_LEN];
    config_path(config, path, sizeof(path));
    return ini_save(&w, path);
}

void config_free(Config *config)
{
    SDL_free(config->ports.items);
    strlist_clear(&config->iwad_dirs);
    strlist_clear(&config->mod_dirs);
    SDL_zerop(config);
}
