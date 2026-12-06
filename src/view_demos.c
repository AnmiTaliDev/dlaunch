#include "app.h"

typedef struct {
    char id[64];
    RecordList demos;
} ProfileDemos;

static ProfileDemos *groups;
static int group_count;
static Uint64 scanned_at;
static bool scanned;

static void rescan(App *app)
{
    for (int i = 0; i < group_count; i++)
        records_clear(&groups[i].demos);
    SDL_free(groups);
    group_count = app->profiles.count;
    groups = SDL_calloc((size_t)SDL_max(1, group_count), sizeof(ProfileDemos));
    for (int i = 0; i < group_count; i++) {
        str_copy(groups[i].id, sizeof(groups[i].id), app->profiles.items[i]->id);
        demos_scan(&groups[i].demos, app->profiles.items[i]);
    }
    scanned_at = SDL_GetTicks();
    scanned = true;
}

void view_demos(App *app, SDL_FRect area)
{
    if (!scanned || SDL_GetTicks() - scanned_at > 1000 || group_count != app->profiles.count)
        rescan(app);

    float off = ui_scroll_begin(ui_id("demos", 0), &app->tab_scroll, area);
    float w = SDL_min(area.w - 64, 1100.0f);
    float x = area.x + (area.w - w) / 2;
    float y = area.y + 32 - off;

    int total = 0;
    for (int i = 0; i < group_count; i++)
        total += groups[i].demos.count;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Recorded demos", COLOR_TEXT2, ALIGN_LEFT);
    char count[16];
    SDL_snprintf(count, sizeof(count), "%d", total);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 24 }, count, COLOR_TEXT3, ALIGN_RIGHT);
    y += 32;
    if (total == 0) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 },
                        "No demos yet. Turn on Record demo in a profile and play, the recording is stored with the profile.",
                        COLOR_TEXT3, 2, 20);
        y += 40;
    }

    bool running = game_running(&app->game);
    for (int g = 0; g < group_count; g++) {
        RecordList *list = &groups[g].demos;
        if (list->count == 0)
            continue;
        int pindex = profiles_index_of(&app->profiles, groups[g].id);
        if (pindex < 0)
            continue;
        Profile *p = app->profiles.items[pindex];
        y += 8;
        ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ x, y, w - 200, 32 }, p->name, COLOR_TEXT, ALIGN_LEFT);
        char demos_dir[PATH_LEN];
        profile_subdir(p, "demos", demos_dir, sizeof(demos_dir));
        float fw = ui_text_width(FONT_BODY, "Open folder") + 24 + 16 + 8;
        if (ui_button(ui_id("demo-folder", g), (SDL_FRect){ x + w - fw, y, fw, 32 }, "Open folder", BUTTON_FLAT, ICON_FOLDER, false, true))
            app_open_folder(app, demos_dir);
        y += 40;
        for (int i = 0; i < list->count; i++) {
            const Record *r = &list->items[i];
            SDL_FRect row = { x, y, w, 48 };
            ui_raised(row, COLOR_RAISED);
            char when[48];
            char size[32];
            format_timestamp(when, sizeof(when), r->mtime);
            format_size(size, sizeof(size), r->size);
            char meta[96];
            SDL_snprintf(meta, sizeof(meta), "%s · %s", when, size);
            float bw = 120;
            ui_text(FONT_MONO, (SDL_FRect){ x + 12, y + 4, w - 2 * bw - 48, 20 }, r->title, COLOR_TEXT, ALIGN_LEFT);
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + 12, y + 26, w - 2 * bw - 48, 16 }, meta, COLOR_TEXT2, ALIGN_LEFT);
            Uint64 play_id = ui_id("demo-play", g * 100000 + i);
            Uint64 del_id = ui_id("demo-delete", g * 100000 + i);
            if (ui_button(play_id, (SDL_FRect){ x + w - 2 * bw - 16, y + 4, bw, 40 }, "Watch", BUTTON_RAISED, ICON_PLAY, false, !running)) {
                app_select(app, pindex);
                Record copy = *r;
                app_launch(app, (LaunchTarget){ LAUNCH_DEMO, &copy });
            }
            if (ui_button(del_id, (SDL_FRect){ x + w - bw - 8, y + 4, bw, 40 }, "Delete", BUTTON_RAISED, ICON_NONE, false, true)) {
                app->modal = MODAL_DELETE_DEMO;
                str_copy(app->modal_path, sizeof(app->modal_path), r->path);
                scanned = false;
            }
            y += 48 + 4;
        }
        y += 16;
    }
    y += 32;
    ui_scroll_end(&app->tab_scroll, area, y + off - area.y);
}
