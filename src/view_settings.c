#include "app.h"

#include "install.h"
#include "notices.h"

#include <SDL3_ttf/SDL_ttf.h>

static float option_row(SDL_FRect r, Uint64 id, bool *value, const char *label, const char *detail, bool *changed)
{
    SDL_FRect hit = { r.x, r.y, r.w, 56 };
    bool clicked = ui_clicked(id, hit);
    bool hover = ui.hot == id;
    ui_fill(hit, hover ? COLOR_RAISED : COLOR_PANEL);
    ui_check_box_draw((SDL_FRect){ r.x + 14, r.y + 18, 20, 20 }, *value);
    if (clicked) {
        *value = !*value;
        *changed = true;
    }
    ui_text(FONT_BODY, (SDL_FRect){ r.x + 50, r.y + 8, r.w - 64, 20 }, label, COLOR_TEXT, ALIGN_LEFT);
    ui_text(FONT_SMALL, (SDL_FRect){ r.x + 50, r.y + 30, r.w - 64, 16 }, detail, COLOR_TEXT3, ALIGN_LEFT);
    return 56 + 4;
}

static float draw_about(App *app, float x, float y, float w)
{
    ui_caption((SDL_FRect){ x, y, w, 24 }, "About", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ x, y, w, 32 }, "dlaunch", COLOR_TEXT, ALIGN_LEFT);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 32 }, "v" DLAUNCH_VERSION, COLOR_TEXT3, ALIGN_RIGHT);
    y += 36;
    ui_text(FONT_BODY, (SDL_FRect){ x, y, w, 24 }, "Launcher for Doom source ports.", COLOR_TEXT2, ALIGN_LEFT);
    y += 28;
    ui_text(FONT_BODY, (SDL_FRect){ x, y, w, 24 }, "Licensed under GPL-3.0-or-later.", COLOR_TEXT2, ALIGN_LEFT);
    y += 28;
    int sdl = SDL_GetVersion();
    int ttf = TTF_Version();
    char libs[128];
    SDL_snprintf(libs, sizeof(libs), "SDL %d.%d.%d, SDL_ttf %d.%d.%d", SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
                 SDL_VERSIONNUM_MICRO(sdl), SDL_VERSIONNUM_MAJOR(ttf), SDL_VERSIONNUM_MINOR(ttf), SDL_VERSIONNUM_MICRO(ttf));
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 20 }, libs, COLOR_TEXT3, ALIGN_LEFT);
    y += 20 + 28;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Notices", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    y = notices_list(app, x, y, w);
    ui_text_wrapped(FONT_SMALL, (SDL_FRect){ x, y + 4, w, 32 },
                    "dlaunch is free software under the GNU General Public License, version 3 or later. The components above are used under their own licenses.",
                    COLOR_TEXT3, 2, 16);
    return y + 4 + 32;
}

void view_settings(App *app, SDL_FRect area)
{
    if (app->notice_open) {
        notices_view(app, area);
        return;
    }
    float off = ui_scroll_begin(ui_id("settings", 0), &app->tab_scroll, area);
    float w = SDL_min(area.w - 64, 800.0f);
    float x = area.x + (area.w - w) / 2;
    float y = area.y + 32 - off;
    bool changed = false;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "While a game runs", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    y += option_row((SDL_FRect){ x, y, w, 56 }, ui_id("opt-minimize", 0), &app->config.minimize_while_running,
                    "Minimize the launcher", "The window comes back when the game exits", &changed);
    y += option_row((SDL_FRect){ x, y, w, 56 }, ui_id("opt-quit", 0), &app->config.quit_after_launch,
                    "Quit after launching", "Play time and level statistics are not recorded in this mode", &changed);
    y += option_row((SDL_FRect){ x, y, w, 56 }, ui_id("opt-levelstat", 0), &app->config.write_levelstat,
                    "Record level statistics", "Passes -levelstat to DSDA-Doom and the Woof family", &changed);
    y += 28;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Data folder", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    char shown[PATH_LEN];
    path_shorten_home(shown, sizeof(shown), app->config.data_dir);
    float bw = 200;
    SDL_FRect box = { x, y, w - bw - 8, 40 };
    ui_sunken(box, COLOR_SUNKEN);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ box.x + 10, box.y, box.w - 20, box.h }, shown, COLOR_TEXT, ALIGN_LEFT);
    if (ui_button(ui_id("open-data", 0), (SDL_FRect){ x + w - bw, y, bw, 40 }, "Open folder", BUTTON_RAISED, ICON_FOLDER, false, true))
        app_open_folder(app, app->config.data_dir);
    y += 40 + 8;
    ui_text_wrapped(FONT_SMALL, (SDL_FRect){ x, y, w, 32 },
                    "Settings, profiles, saves, demos and level statistics are stored here. Each profile has its own folder.",
                    COLOR_TEXT3, 2, 16);
    y += 32 + 28;

    if (install_available()) {
        ui_caption((SDL_FRect){ x, y, w, 24 }, "Installation", COLOR_TEXT2, ALIGN_LEFT);
        y += 32;
        ui_text(FONT_BODY, (SDL_FRect){ x, y, w - 240, 40 }, "Running from a portable folder", COLOR_TEXT2, ALIGN_LEFT);
        if (ui_button(ui_id("install", 0), (SDL_FRect){ x + w - 220, y, 220, 40 }, "Install for this user", BUTTON_RAISED, ICON_NONE, false, true))
            app->modal = MODAL_INSTALL;
        y += 40 + 28;
    }

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Keyboard", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    static const char *const keys[][2] = {
        { "Ctrl+Enter", "Play the selected profile" },
        { "Ctrl+N", "New profile" },
        { "F2", "Rename the selected profile" },
        { "Up, Down", "Select the previous or next profile" },
        { "Ctrl+1 ... Ctrl+6", "Switch tabs" },
        { "Ctrl+Q", "Quit" },
    };
    for (size_t i = 0; i < SDL_arraysize(keys); i++) {
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, 180, 24 }, keys[i][0], COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_BODY, (SDL_FRect){ x + 200, y, w - 200, 24 }, keys[i][1], COLOR_TEXT2, ALIGN_LEFT);
        y += 28;
    }
    y += 28;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Gamepad", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    static const char *const pad[][2] = {
        { "A", "Play the selected profile, confirm a dialog" },
        { "Start", "Play from any tab" },
        { "B", "Go back, close a dialog or a list" },
        { "D-pad left, right", "Previous or next screenshot" },
        { "D-pad up, down", "Select the previous or next profile" },
        { "LB, RB", "Switch tabs" },
    };
    for (size_t i = 0; i < SDL_arraysize(pad); i++) {
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, 180, 24 }, pad[i][0], COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_BODY, (SDL_FRect){ x + 200, y, w - 200, 24 }, pad[i][1], COLOR_TEXT2, ALIGN_LEFT);
        y += 28;
    }
    y += 16;
    ui_text(FONT_SMALL, (SDL_FRect){ x, y, w, 20 }, "Files dropped on the window are added to the selected profile.", COLOR_TEXT3, ALIGN_LEFT);
    y += 20 + 32;
    y = draw_about(app, x, y, w) + 32;
    ui_scroll_end(&app->tab_scroll, area, y + off - area.y);

    if (changed)
        app_save_config(app);
}
