#include "app.h"
#include "gamepad.h"
#include "images.h"
#include "install.h"
#include "titlebar.h"
#include "wad.h"
#include "window_state.h"

#include <stdarg.h>

static const char *const tab_labels[TAB_COUNT] = {
    "Launch", "IWADs & mods", "Ports", "Media", "idgames", "Settings"
};

void app_status(App *app, bool error, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(app->status, sizeof(app->status), fmt, ap);
    va_end(ap);
    app->status_error = error;
    app->status_ticks = SDL_GetTicks();
    if (error)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", app->status);
}

void app_save_config(App *app)
{
    if (!config_save(&app->config))
        app_status(app, true, "Cannot save settings: %s", SDL_GetError());
}

Profile *app_profile(App *app)
{
    if (app->selected < 0 || app->selected >= app->profiles.count)
        return NULL;
    return app->profiles.items[app->selected];
}

Port *app_port(App *app, const Profile *profile)
{
    if (!profile)
        return NULL;
    return portlist_find(&app->config.ports, profile->port);
}

void app_select(App *app, int index)
{
    if (index < 0 || index >= app->profiles.count)
        index = app->profiles.count > 0 ? 0 : -1;
    app->selected = index;
    app->renaming = false;
    app->maps_dirty = true;
    app->records_dirty = true;
    app->drag_mod = -1;
    app->main_scroll.offset = 0;
    app->side_scroll.offset = 0;
    Profile *p = app_profile(app);
    const char *id = p ? p->id : "";
    if (SDL_strcmp(app->config.last_profile, id) != 0) {
        str_copy(app->config.last_profile, sizeof(app->config.last_profile), id);
        app_save_config(app);
    }
}

void app_select_id(App *app, const char *id)
{
    app_select(app, profiles_index_of(&app->profiles, id));
}

void app_profile_changed(App *app)
{
    Profile *p = app_profile(app);
    if (!p)
        return;
    if (!profile_save(p))
        app_status(app, true, "Cannot save profile: %s", SDL_GetError());
    app->maps_dirty = true;
    app->records_dirty = true;
}

void app_resort(App *app)
{
    Profile *p = app_profile(app);
    char id[64] = "";
    if (p)
        str_copy(id, sizeof(id), p->id);
    profiles_sort(&app->profiles);
    app->selected = p ? profiles_index_of(&app->profiles, id) : -1;
}

void app_cycle_sort(App *app)
{
    app->profiles.sort = (ProfileSort)(((int)app->profiles.sort + 1) % SORT_COUNT);
    app->config.profile_sort = (int)app->profiles.sort;
    app_save_config(app);
    app_resort(app);
}

static void fill_defaults(App *app, Profile *p)
{
    if (app->config.ports.count > 0)
        str_copy(p->port, sizeof(p->port), app->config.ports.items[0].name);
    const Iwad *best = NULL;
    for (int i = 0; i < app->library.iwad_count; i++) {
        const Iwad *w = &app->library.iwads[i];
        if (SDL_strcasecmp(path_basename(w->path), "doom2.wad") == 0) {
            best = w;
            break;
        }
        if (!best)
            best = w;
    }
    if (best)
        str_copy(p->iwad, sizeof(p->iwad), best->path);
}

void app_new_profile(App *app)
{
    Profile *p = profile_create(&app->profiles, app->config.data_dir, "New profile");
    if (!p) {
        app_status(app, true, "Cannot create profile: %s", SDL_GetError());
        return;
    }
    fill_defaults(app, p);
    profile_save(p);
    app->tab = TAB_LAUNCH;
    app_select_id(app, p->id);
    app->renaming = true;
    str_copy(app->rename_buf, sizeof(app->rename_buf), p->name);
    ui.focus = 0;
}

void app_duplicate_profile(App *app)
{
    Profile *src = app_profile(app);
    if (!src)
        return;
    Profile *p = profile_duplicate(&app->profiles, app->config.data_dir, src);
    if (!p) {
        app_status(app, true, "Cannot duplicate profile: %s", SDL_GetError());
        return;
    }
    app_select_id(app, p->id);
}

static bool find_by_name(const StrList *paths, const char *name, char *dst, size_t size)
{
    for (int i = 0; i < paths->count; i++) {
        if (SDL_strcasecmp(path_basename(paths->items[i]), name) == 0) {
            str_copy(dst, size, paths->items[i]);
            return true;
        }
    }
    return false;
}

static bool find_in_downloads(const App *app, const char *name, char *dst, size_t size)
{
    char root[PATH_LEN];
    path_join(root, sizeof(root), app->config.data_dir, "downloads");
    StrList dirs = { 0 };
    dir_list(root, &dirs);
    bool found = false;
    for (int i = 0; i < dirs.count && !found; i++) {
        char dir[PATH_LEN];
        path_join(dir, sizeof(dir), root, dirs.items[i]);
        path_join(dst, size, dir, name);
        found = path_is_file(dst);
    }
    strlist_clear(&dirs);
    return found;
}

void app_export_profile(App *app)
{
    Profile *p = app_profile(app);
    if (!p)
        return;
    char name[160];
    str_copy(name, sizeof(name), p->name);
    for (char *c = name; *c; c++)
        if (*c == '/' || *c == '\\' || *c == ':')
            *c = '_';
    char file[PATH_LEN];
    char location[PATH_LEN];
    SDL_snprintf(file, sizeof(file), "%s.ini", name);
    const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    path_join(location, sizeof(location), home ? home : "", file);
    dialog_open(app->window, DIALOG_EXPORT_PROFILE, 0, location);
}

void app_import_profile(App *app, const char *path)
{
    Profile *p = profile_import(&app->profiles, app->config.data_dir, path);
    if (!p) {
        app_status(app, true, "Cannot import: %s", SDL_GetError());
        return;
    }
    int missing = 0;
    if (p->iwad[0]) {
        const char *name = path_basename(p->iwad);
        char found[PATH_LEN];
        bool ok = false;
        for (int i = 0; i < app->library.iwad_count && !ok; i++) {
            if (SDL_strcasecmp(path_basename(app->library.iwads[i].path), name) == 0) {
                str_copy(found, sizeof(found), app->library.iwads[i].path);
                ok = true;
            }
        }
        str_copy(p->iwad, sizeof(p->iwad), ok ? found : name);
        missing += ok ? 0 : 1;
    }
    for (int i = 0; i < p->mod_count; i++) {
        char name[PATH_LEN];
        char found[PATH_LEN];
        str_copy(name, sizeof(name), path_basename(p->mods[i].path));
        bool ok = find_by_name(&app->library.mods, name, found, sizeof(found)) || find_in_downloads(app, name, found, sizeof(found));
        str_copy(p->mods[i].path, sizeof(p->mods[i].path), ok ? found : name);
        missing += ok ? 0 : 1;
    }
    if (p->port[0] && !portlist_find(&app->config.ports, p->port))
        str_copy(p->port, sizeof(p->port), app->config.ports.count > 0 ? app->config.ports.items[0].name : "");
    profile_save(p);
    app_select_id(app, p->id);
    app->tab = TAB_LAUNCH;
    if (missing > 0)
        app_status(app, true, "Imported %s, %d file%s not found", p->name, missing, missing == 1 ? "" : "s");
    else
        app_status(app, false, "Imported %s", p->name);
}

void app_rescan_library(App *app)
{
    library_scan(&app->library, &app->config.iwad_dirs, &app->config.mod_dirs);
    app->maps_dirty = true;
}

static void refresh_maps(App *app)
{
    strlist_clear(&app->maps);
    Profile *p = app_profile(app);
    if (p) {
        if (p->iwad[0]) {
            const StrList *m = wad_maps(p->iwad);
            for (int i = 0; i < m->count; i++)
                strlist_push(&app->maps, m->items[i]);
        }
        for (int i = 0; i < p->mod_count; i++) {
            if (!p->mods[i].enabled)
                continue;
            const StrList *m = wad_maps(p->mods[i].path);
            for (int j = 0; j < m->count; j++)
                if (!strlist_contains(&app->maps, m->items[j]))
                    strlist_push(&app->maps, m->items[j]);
        }
        wad_sort_maps(&app->maps);
    }
    app->maps_dirty = false;
}

static void refresh_records(App *app)
{
    records_clear(&app->saves);
    records_clear(&app->demos);
    Profile *p = app_profile(app);
    if (p) {
        Port *port = app_port(app, p);
        saves_scan(&app->saves, p, port ? port->family : FAMILY_GENERIC);
        demos_scan(&app->demos, p);
    }
    app->records_dirty = false;
}

void app_add_mod_paths(App *app, const StrList *paths)
{
    Profile *p = app_profile(app);
    if (!p)
        return;
    int added = 0;
    for (int i = 0; i < paths->count; i++) {
        const char *path = paths->items[i];
        if (!path_is_file(path))
            continue;
        if (wad_kind(path) == WAD_IWAD) {
            str_copy(p->iwad, sizeof(p->iwad), path);
            added++;
            continue;
        }
        bool exists = false;
        for (int j = 0; j < p->mod_count; j++)
            if (SDL_strcmp(p->mods[j].path, path) == 0)
                exists = true;
        if (!exists) {
            profile_add_mod(p, path);
            added++;
        }
    }
    if (added)
        app_profile_changed(app);
}

static void encode_url(char *dst, size_t size, const char *path)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t n = SDL_strlcpy(dst, "file://", size);
    for (const unsigned char *p = (const unsigned char *)path; *p && n + 4 < size; p++) {
        if (SDL_isalnum(*p) || SDL_strchr("/-_.~", *p)) {
            dst[n++] = (char)*p;
        } else {
            dst[n++] = '%';
            dst[n++] = hex[*p >> 4];
            dst[n++] = hex[*p & 15];
        }
    }
    dst[n] = '\0';
}

void app_open_folder(App *app, const char *path)
{
    path_ensure_dir(path);
    char url[PATH_LEN * 3];
    encode_url(url, sizeof(url), path);
    if (!SDL_OpenURL(url))
        app_status(app, true, "Cannot open folder: %s", SDL_GetError());
}

void app_launch(App *app, LaunchTarget target)
{
    if (game_running(&app->game)) {
        app_status(app, true, "A game is already running");
        return;
    }
    Profile *p = app_profile(app);
    if (!p)
        return;
    Port *port = app_port(app, p);
    const char *problem = launch_check(p, port);
    if (problem) {
        app_status(app, true, "%s", problem);
        return;
    }
    ArgList args = { 0 };
    launch_build_args(&args, p, port, &app->config, target);
    char error[512];
    bool ok = game_start(&app->game, p, &args, error, sizeof(error));
    char cmd[4096];
    launch_command_string(&args, false, cmd, sizeof(cmd));
    args_clear(&args);
    if (!ok) {
        app_status(app, true, "%s", error);
        return;
    }
    SDL_Log("Started: %s", cmd);
    p->last_run = time_now();
    profile_save(p);
    app_resort(app);
    app_status(app, false, "Running %s", p->name);
    if (app->config.quit_after_launch) {
        SDL_DestroyProcess(app->game.process);
        app->game.process = NULL;
        app->quit = true;
        return;
    }
    if (app->config.minimize_while_running)
        SDL_MinimizeWindow(app->window);
}

void app_set_tab(App *app, Tab tab)
{
    if (app->tab == tab)
        return;
    app->tab = tab;
    app->tab_scroll.offset = 0;
    app->notice_open = false;
    app->shot_open = false;
    app->renaming = false;
}

void app_request_quit(App *app)
{
    if (game_running(&app->game))
        app->modal = MODAL_QUIT_RUNNING;
    else
        app->quit = true;
}

void app_stop_game(App *app, bool force)
{
    if (!game_stop(&app->game, force)) {
        app_status(app, true, "Cannot stop the game: %s", SDL_GetError());
        return;
    }
    app_status(app, false, force ? "Game killed" : "Closing the game");
}

void app_poll(App *app)
{
    window_state_commit(app->window, &app->config, false);
    view_idgames_poll(app);
    int code = 0;
    int64_t seconds = 0;
    if (!game_finished(&app->game, &code, &seconds))
        return;
    int index = profiles_index_of(&app->profiles, app->game.profile_id);
    if (index >= 0) {
        Profile *p = app->profiles.items[index];
        p->play_seconds += seconds;
        char path[PATH_LEN];
        path_join(path, sizeof(path), p->dir, "levelstat.txt");
        LevelStat stat;
        if (levelstat_read(path, &stat))
            p->stat = stat;
        profile_save(p);
        app_resort(app);
    }
    app->records_dirty = true;
    if (app->modal == MODAL_QUIT_RUNNING)
        app->modal = MODAL_NONE;
    if (app->quit_pending)
        app->quit = true;
    if (app->config.minimize_while_running) {
        SDL_RestoreWindow(app->window);
        SDL_RaiseWindow(app->window);
    }
    if (code != 0)
        app_status(app, true, "Game exited with code %d", code);
    else
        app_status(app, false, "Game exited");
}

bool app_busy(const App *app)
{
    return game_running(&app->game) || window_state_pending() || view_idgames_busy() || (app->status[0] && SDL_GetTicks() - app->status_ticks < 6000) ||
           ui_wants_caret_blink();
}

static bool first_run_setup(App *app)
{
    int found = portlist_detect(&app->config.ports);
    app_save_config(app);
    return found > 0;
}

bool app_init(App *app, SDL_Window *window, SDL_Renderer *renderer)
{
    SDL_zerop(app);
    app->window = window;
    app->renderer = renderer;
    images_init(renderer);
    app->selected = -1;
    app->drag_mod = -1;

    char *pref = SDL_GetPrefPath(NULL, "dlaunch");
    if (!pref) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot get data directory: %s", SDL_GetError());
        return false;
    }
    char data_dir[PATH_LEN];
    str_copy(data_dir, sizeof(data_dir), pref);
    SDL_free(pref);
    size_t n = SDL_strlen(data_dir);
    if (n > 1 && (data_dir[n - 1] == '/' || data_dir[n - 1] == '\\'))
        data_dir[n - 1] = '\0';

    if (!dialogs_init()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot register events: %s", SDL_GetError());
        return false;
    }
    bool existed = config_load(&app->config, data_dir);
    if (!existed)
        first_run_setup(app);
    app_rescan_library(app);
    app->profiles.sort = (ProfileSort)app->config.profile_sort;
    profiles_load(&app->profiles, data_dir);
    if (app->profiles.count == 0) {
        Profile *p = profile_create(&app->profiles, data_dir, "Default");
        if (p) {
            fill_defaults(app, p);
            profile_save(p);
        }
    }
    int index = profiles_index_of(&app->profiles, app->config.last_profile);
    app_select(app, index >= 0 ? index : 0);
    if (!app->config.install_declined && install_available())
        app->modal = MODAL_INSTALL;
    return true;
}

void app_shutdown(App *app)
{
    window_state_commit(app->window, &app->config, true);
    config_save(&app->config);
    if (app->game.process) {
        SDL_DestroyProcess(app->game.process);
        app->game.process = NULL;
    }
    records_clear(&app->saves);
    records_clear(&app->demos);
    strlist_clear(&app->maps);
    profiles_free(&app->profiles);
    library_free(&app->library);
    config_free(&app->config);
    wad_cache_clear();
    images_shutdown();
    view_idgames_shutdown();
}

static void handle_dialog(App *app, DialogResult *r)
{
    switch (r->kind) {
    case DIALOG_ADD_MODS:
        app_add_mod_paths(app, &r->files);
        break;
    case DIALOG_PICK_IWAD: {
        Profile *p = app_profile(app);
        if (!p)
            break;
        str_copy(p->iwad, sizeof(p->iwad), r->files.items[0]);
        app_profile_changed(app);
        if (!library_find_iwad(&app->library, p->iwad) && wad_kind(p->iwad) == WAD_IWAD) {
            char dir[PATH_LEN];
            path_dirname(dir, sizeof(dir), p->iwad);
            if (!strlist_contains(&app->config.iwad_dirs, dir)) {
                strlist_push(&app->config.iwad_dirs, dir);
                app_save_config(app);
                app_rescan_library(app);
            }
        }
        break;
    }
    case DIALOG_ADD_IWAD_DIR:
    case DIALOG_ADD_MOD_DIR: {
        StrList *dirs = r->kind == DIALOG_ADD_IWAD_DIR ? &app->config.iwad_dirs : &app->config.mod_dirs;
        if (!strlist_contains(dirs, r->files.items[0]))
            strlist_push(dirs, r->files.items[0]);
        app_save_config(app);
        app_rescan_library(app);
        break;
    }
    case DIALOG_ADD_PORT: {
        char name[64];
        port_default_name(name, sizeof(name), r->files.items[0]);
        char unique[64];
        str_copy(unique, sizeof(unique), name);
        for (int n = 2; portlist_find(&app->config.ports, unique); n++)
            SDL_snprintf(unique, sizeof(unique), "%s (%d)", name, n);
        portlist_add(&app->config.ports, unique, r->files.items[0], family_guess(r->files.items[0]));
        app_save_config(app);
        Profile *p = app_profile(app);
        if (p && p->port[0] == '\0') {
            str_copy(p->port, sizeof(p->port), unique);
            app_profile_changed(app);
        }
        break;
    }
    case DIALOG_IMPORT_PROFILE:
        app_import_profile(app, r->files.items[0]);
        break;
    case DIALOG_EXPORT_PROFILE: {
        Profile *p = app_profile(app);
        if (!p)
            break;
        if (profile_export(p, r->files.items[0]))
            app_status(app, false, "Exported %s", p->name);
        else
            app_status(app, true, "Cannot export: %s", SDL_GetError());
        break;
    }
    case DIALOG_SET_PORT_PATH:
        if (r->tag >= 0 && r->tag < app->config.ports.count) {
            str_copy(app->config.ports.items[r->tag].path, PATH_LEN, r->files.items[0]);
            app_save_config(app);
        }
        break;
    }
}

static void handle_shortcut(App *app, const SDL_KeyboardEvent *key)
{
    if (ui.focus || ui.popup || app->modal != MODAL_NONE)
        return;
    bool ctrl = (key->mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
    if (ctrl && (key->key == SDLK_RETURN || key->key == SDLK_KP_ENTER)) {
        app_launch(app, (LaunchTarget){ LAUNCH_PLAY, NULL });
    } else if (ctrl && key->key == SDLK_N) {
        app_new_profile(app);
    } else if (ctrl && key->key == SDLK_Q) {
        app_request_quit(app);
    } else if (key->key == SDLK_F2 && app->tab == TAB_LAUNCH && app_profile(app)) {
        app->renaming = true;
        str_copy(app->rename_buf, sizeof(app->rename_buf), app_profile(app)->name);
    } else if (app->tab == TAB_LAUNCH && !ctrl && key->key == SDLK_UP && app->selected > 0) {
        app_select(app, app->selected - 1);
    } else if (app->tab == TAB_LAUNCH && !ctrl && key->key == SDLK_DOWN && app->selected + 1 < app->profiles.count) {
        app_select(app, app->selected + 1);
    } else if (ctrl && key->key >= SDLK_1 && key->key < SDLK_1 + TAB_COUNT) {
        app_set_tab(app, (Tab)(key->key - SDLK_1));
    }
}

void app_handle_event(App *app, const SDL_Event *ev)
{
    if (ev->type == dialogs_event_type()) {
        DialogResult *r = ev->user.data1;
        handle_dialog(app, r);
        dialog_result_free(r);
        return;
    }
    window_state_track(app->window, &app->config, ev);
    gamepad_handle_event(app, ev);
    switch (ev->type) {
    case SDL_EVENT_DROP_FILE:
        if (app_profile(app)) {
            StrList list = { 0 };
            strlist_push(&list, ev->drop.data);
            app->tab = TAB_LAUNCH;
            app_add_mod_paths(app, &list);
            strlist_clear(&list);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        handle_shortcut(app, &ev->key);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        app->records_dirty = true;
        break;
    default:
        break;
    }
}

static void draw_header(App *app)
{
    SDL_FRect bar = { 0, 0, ui.width, TITLEBAR_HEIGHT };
    ui_fill(bar, COLOR_BAR);
    ui_fill((SDL_FRect){ 0, TITLEBAR_HEIGHT - 2, ui.width, 2 }, COLOR_SHADOW);
    float logo_w = ui_text_width(FONT_PIXEL_BOLD, "dlaunch");
    ui_text(FONT_PIXEL_BOLD, (SDL_FRect){ 24, 0, logo_w, 54 }, "dlaunch", COLOR_TEXT, ALIGN_LEFT);
    float x = 24 + logo_w + 32;
    for (int i = 0; i < TAB_COUNT; i++) {
        char upper[64];
        str_copy(upper, sizeof(upper), tab_labels[i]);
        for (char *c = upper; *c; c++)
            *c = (char)SDL_toupper((unsigned char)*c);
        float w = ui_text_width(FONT_PIXEL, upper) + 32;
        if (ui_button(ui_id("tab", i), (SDL_FRect){ x, 0, w, 54 }, tab_labels[i], BUTTON_TAB, ICON_NONE, app->tab == (Tab)i, true))
            app_set_tab(app, (Tab)i);
        x += w + 4;
    }
    titlebar_set_interactive(24 + logo_w + 32, x);
    float controls_left;
    if (titlebar_controls(&controls_left))
        app_request_quit(app);
    float right = controls_left - 16;
    float avail = right - x - 16;
    bool show_status = app->status[0] && (SDL_GetTicks() - app->status_ticks < 6000 || game_running(&app->game));
    if (show_status && avail > 40) {
        ui_text(FONT_SMALL, (SDL_FRect){ x + 16, 0, avail, 54 }, app->status,
                app->status_error ? COLOR_ACCENT : COLOR_TEXT2, ALIGN_RIGHT);
    } else if (avail > 40) {
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + 16, 0, avail, 54 }, "v" DLAUNCH_VERSION, COLOR_TEXT3, ALIGN_RIGHT);
    }
}

static void draw_modal(App *app)
{
    if (app->modal == MODAL_NONE)
        return;
    SDL_FRect r = ui_modal_begin(440, 180);
    char title[64] = "";
    char body[512] = "";
    switch (app->modal) {
    case MODAL_DELETE_PROFILE: {
        Profile *p = app_profile(app);
        str_copy(title, sizeof(title), "Delete profile");
        SDL_snprintf(body, sizeof(body), "\"%s\" and its saves and demos will be deleted.", p ? p->name : "");
        break;
    }
    case MODAL_DELETE_SHOT:
        str_copy(title, sizeof(title), "Delete screenshot");
        SDL_snprintf(body, sizeof(body), "%s will be deleted.", path_basename(app->modal_path));
        break;
    case MODAL_DELETE_DEMO:
        str_copy(title, sizeof(title), "Delete demo");
        SDL_snprintf(body, sizeof(body), "%s will be deleted.", path_basename(app->modal_path));
        break;
    case MODAL_REMOVE_PORT:
        str_copy(title, sizeof(title), "Remove port");
        if (app->modal_index >= 0 && app->modal_index < app->config.ports.count)
            SDL_snprintf(body, sizeof(body), "%s will be removed from the list. The executable stays on disk.",
                         app->config.ports.items[app->modal_index].name);
        break;
    case MODAL_QUIT_RUNNING:
        str_copy(title, sizeof(title), "Game is running");
        str_copy(body, sizeof(body), "The game will be closed first, then dlaunch will quit.");
        break;
    case MODAL_INSTALL:
        str_copy(title, sizeof(title), "Install dlaunch");
        str_copy(body, sizeof(body), "Install dlaunch for the current user and add it to the application menu?");
        break;
    case MODAL_NONE:
        break;
    }
    ui_caption((SDL_FRect){ r.x + 24, r.y + 24, r.w - 48, 20 }, title, COLOR_TEXT2, ALIGN_LEFT);
    ui_text_wrapped(FONT_BODY, (SDL_FRect){ r.x + 24, r.y + 56, r.w - 48, 40 }, body, COLOR_TEXT, 2, 20);

    SDL_FRect cancel = { r.x + r.w - 24 - 160 - 8 - 120, r.y + r.h - 24 - 40, 120, 40 };
    SDL_FRect confirm = { r.x + r.w - 24 - 160, r.y + r.h - 24 - 40, 160, 40 };
    const char *confirm_label = "Delete";
    const char *cancel_label = "Cancel";
    if (app->modal == MODAL_QUIT_RUNNING)
        confirm_label = "Stop and quit";
    if (app->modal == MODAL_INSTALL) {
        confirm_label = "Install";
        cancel_label = "Skip";
    }
    bool do_cancel = ui_button(ui_id("modal-cancel", 0), cancel, cancel_label, BUTTON_RAISED, ICON_NONE, false, true) || ui.key_escape;
    bool do_confirm = ui_button(ui_id("modal-ok", 0), confirm, confirm_label, BUTTON_RAISED, ICON_NONE, true, true) || ui.key_enter;
    ui_modal_end();

    if (do_confirm) {
        switch (app->modal) {
        case MODAL_DELETE_PROFILE:
            if (app_profile(app)) {
                int index = app->selected;
                profile_delete(&app->profiles, index);
                if (app->profiles.count == 0) {
                    Profile *p = profile_create(&app->profiles, app->config.data_dir, "Default");
                    if (p) {
                        fill_defaults(app, p);
                        profile_save(p);
                    }
                }
                app_select(app, SDL_min(index, app->profiles.count - 1));
            }
            break;
        case MODAL_DELETE_SHOT:
            if (!SDL_RemovePath(app->modal_path))
                app_status(app, true, "Cannot delete screenshot: %s", SDL_GetError());
            images_forget(app->modal_path);
            view_shots_invalidate();
            break;
        case MODAL_DELETE_DEMO:
            if (!SDL_RemovePath(app->modal_path))
                app_status(app, true, "Cannot delete demo: %s", SDL_GetError());
            app->records_dirty = true;
            break;
        case MODAL_REMOVE_PORT:
            if (app->modal_index >= 0 && app->modal_index < app->config.ports.count) {
                portlist_remove(&app->config.ports, app->modal_index);
                app_save_config(app);
                app->records_dirty = true;
            }
            break;
        case MODAL_QUIT_RUNNING:
            if (game_running(&app->game)) {
                app->quit_pending = true;
                app_stop_game(app, false);
            } else {
                app->quit = true;
            }
            break;
        case MODAL_INSTALL: {
            char target[PATH_LEN];
            char error[512];
            if (install_run(target, sizeof(target), error, sizeof(error))) {
                char shown[PATH_LEN];
                path_shorten_home(shown, sizeof(shown), target);
                app_status(app, false, "Installed to %s", shown);
            } else {
                app_status(app, true, "%s", error);
            }
            break;
        }
        case MODAL_NONE:
            break;
        }
        app->modal = MODAL_NONE;
    } else if (do_cancel) {
        if (app->modal == MODAL_INSTALL) {
            app->config.install_declined = true;
            app_save_config(app);
        }
        app->modal = MODAL_NONE;
    }
}

void app_frame(App *app)
{
    if (app->maps_dirty)
        refresh_maps(app);
    if (app->records_dirty)
        refresh_records(app);

    ui.modal = app->modal != MODAL_NONE;
    ui_begin_frame();
    images_begin_frame();
    SDL_SetRenderDrawColor(app->renderer, COLOR_BG.r, COLOR_BG.g, COLOR_BG.b, 255);
    SDL_RenderClear(app->renderer);

    draw_header(app);
    SDL_FRect body = { 0, 56, ui.width, ui.height - 56 };
    switch (app->tab) {
    case TAB_LAUNCH: {
        SDL_FRect content = { 0, 56, ui.width, ui.height - 56 - 88 };
        view_launch_footer(app, (SDL_FRect){ 0, ui.height - 88, ui.width, 88 });
        view_launch(app, content);
        break;
    }
    case TAB_LIBRARY:
        view_library(app, body);
        break;
    case TAB_PORTS:
        view_ports(app, body);
        break;
    case TAB_DEMOS:
        view_media(app, body);
        break;
    case TAB_IDGAMES:
        view_idgames(app, body);
        break;
    case TAB_SETTINGS:
        view_settings(app, body);
        break;
    case TAB_COUNT:
        break;
    }
    draw_modal(app);
    titlebar_draw_border();
    ui_end_frame();
    SDL_RenderPresent(app->renderer);
}
