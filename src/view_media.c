#include "app.h"

void view_media(App *app, SDL_FRect area)
{
    float w = SDL_min(area.w - 64, 1100.0f);
    float x = area.x + (area.w - w) / 2;
    if (!app->shot_open) {
        if (ui_button(ui_id("media-demos", 0), (SDL_FRect){ x, area.y + 20, 140, 36 }, "Demos", BUTTON_RAISED, ICON_NONE, !app->media_shots, true) &&
            app->media_shots) {
            app->media_shots = false;
            app->tab_scroll.offset = 0;
        }
        if (ui_button(ui_id("media-shots", 0), (SDL_FRect){ x + 148, area.y + 20, 140, 36 }, "Screenshots", BUTTON_RAISED, ICON_NONE, app->media_shots, true) &&
            !app->media_shots) {
            app->media_shots = true;
            app->tab_scroll.offset = 0;
        }
        area.y += 64;
        area.h -= 64;
    }
    if (app->media_shots)
        view_shots(app, area);
    else
        view_demos(app, area);
}
