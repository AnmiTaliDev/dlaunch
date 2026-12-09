#ifndef DLAUNCH_APP_H
#define DLAUNCH_APP_H

#include "config.h"
#include "dialogs.h"
#include "launch.h"
#include "library.h"
#include "profile.h"
#include "records.h"
#include "ui.h"

typedef enum {
    TAB_LAUNCH,
    TAB_LIBRARY,
    TAB_PORTS,
    TAB_DEMOS,
    TAB_IDGAMES,
    TAB_SETTINGS,
    TAB_COUNT
} Tab;

typedef enum {
    MODAL_NONE,
    MODAL_DELETE_PROFILE,
    MODAL_DELETE_DEMO,
    MODAL_REMOVE_PORT,
    MODAL_QUIT_RUNNING,
    MODAL_INSTALL,
    MODAL_DELETE_SHOT
} ModalKind;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Config config;
    Library library;
    ProfileList profiles;
    int selected;
    Tab tab;
    Game game;
    bool quit;
    bool quit_pending;

    RecordList saves;
    RecordList demos;
    bool records_dirty;
    StrList maps;
    bool maps_dirty;

    char search[128];
    bool renaming;
    char rename_buf[128];

    ModalKind modal;
    char modal_path[PATH_LEN];
    int modal_index;

    char status[256];
    bool status_error;
    Uint64 status_ticks;

    int drag_mod;
    ScrollState profile_scroll;
    ScrollState main_scroll;
    ScrollState side_scroll;
    ScrollState tab_scroll;
    bool notice_open;
    bool media_shots;
    bool shot_open;
    char shot_path[PATH_LEN];
    int notice_index;
} App;

bool app_init(App *app, SDL_Window *window, SDL_Renderer *renderer);
void app_shutdown(App *app);
void app_frame(App *app);
void app_request_quit(App *app);
void app_stop_game(App *app, bool force);
void app_handle_event(App *app, const SDL_Event *ev);
void app_poll(App *app);
bool app_busy(const App *app);

Profile *app_profile(App *app);
Port *app_port(App *app, const Profile *profile);
void app_set_tab(App *app, Tab tab);
void app_select(App *app, int index);
void app_select_id(App *app, const char *id);
void app_profile_changed(App *app);
void app_resort(App *app);
void app_cycle_sort(App *app);
void app_new_profile(App *app);
void app_duplicate_profile(App *app);
void app_export_profile(App *app);
void app_import_profile(App *app, const char *path);
void app_launch(App *app, LaunchTarget target);
void app_status(App *app, bool error, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(3);
void app_save_config(App *app);
void app_rescan_library(App *app);
void app_add_mod_paths(App *app, const StrList *paths);
void app_open_folder(App *app, const char *path);

void view_launch(App *app, SDL_FRect area);
void view_launch_footer(App *app, SDL_FRect area);
void view_library(App *app, SDL_FRect area);
void view_ports(App *app, SDL_FRect area);
void view_demos(App *app, SDL_FRect area);
void view_shots(App *app, SDL_FRect area);
void view_shots_invalidate(void);
void view_media(App *app, SDL_FRect area);
void view_idgames(App *app, SDL_FRect area);
void view_idgames_poll(App *app);
bool view_idgames_busy(void);
void view_idgames_shutdown(void);
void view_settings(App *app, SDL_FRect area);

#endif
