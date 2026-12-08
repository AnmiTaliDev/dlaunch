#include "app.h"

#include "images.h"

#define COLUMNS 4
#define GAP 12

typedef struct {
    char id[64];
    RecordList shots;
} ProfileShots;

static ProfileShots *groups;
static int group_count;
static Uint64 scanned_at;
static bool scanned;
static int viewer_group = -1;
static int viewer_index;

static void rescan(App *app)
{
    for (int i = 0; i < group_count; i++)
        records_clear(&groups[i].shots);
    SDL_free(groups);
    group_count = app->profiles.count;
    groups = SDL_calloc((size_t)SDL_max(1, group_count), sizeof(ProfileShots));
    for (int i = 0; i < group_count; i++) {
        str_copy(groups[i].id, sizeof(groups[i].id), app->profiles.items[i]->id);
        shots_scan(&groups[i].shots, app->profiles.items[i]);
    }
    scanned_at = SDL_GetTicks();
    scanned = true;
}

void view_shots_invalidate(void)
{
    scanned = false;
}

static bool find_shot(const char *path, int *group, int *index)
{
    for (int g = 0; g < group_count; g++) {
        for (int i = 0; i < groups[g].shots.count; i++) {
            if (SDL_strcmp(groups[g].shots.items[i].path, path) == 0) {
                *group = g;
                *index = i;
                return true;
            }
        }
    }
    return false;
}

static void draw_preview(SDL_FRect r, ImageState state, SDL_Texture *texture)
{
    ui_fill(r, COLOR_SUNKEN);
    if (state == IMAGE_READY)
        ui_image(texture, r);
    else if (state == IMAGE_FAILED)
        ui_text(FONT_SMALL, r, "No preview", COLOR_TEXT3, ALIGN_CENTER);
    else
        ui.redraw = true;
}

static void draw_viewer(App *app, SDL_FRect area)
{
    int g = 0;
    int i = 0;
    if (!find_shot(app->shot_path, &g, &i)) {
        ui.redraw = true;
        if (viewer_group >= 0 && viewer_group < group_count && groups[viewer_group].shots.count > 0) {
            int next = SDL_min(viewer_index, groups[viewer_group].shots.count - 1);
            str_copy(app->shot_path, sizeof(app->shot_path), groups[viewer_group].shots.items[next].path);
        } else {
            app->shot_open = false;
        }
        viewer_group = -1;
        return;
    }
    viewer_group = g;
    viewer_index = i;
    const RecordList *list = &groups[g].shots;
    const Record *r = &list->items[i];
    float x = area.x + 24;
    float y = area.y + 16;
    float w = area.w - 48;

    bool back = ui_button(ui_id("shot-back", 0), (SDL_FRect){ x, y, 100, 40 }, "Back", BUTTON_RAISED, ICON_NONE, false, true);
    char when[48];
    char size[32];
    char meta[160];
    format_timestamp(when, sizeof(when), r->mtime);
    format_size(size, sizeof(size), r->size);
    SDL_snprintf(meta, sizeof(meta), "%d / %d · %s · %s", i + 1, list->count, when, size);
    ui_text(FONT_MONO, (SDL_FRect){ x + 120, y, w - 640, 20 }, r->title, COLOR_TEXT, ALIGN_LEFT);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + 120, y + 22, w - 640, 18 }, meta, COLOR_TEXT2, ALIGN_LEFT);

    float bx = x + w - 500;
    bool prev = ui_button(ui_id("shot-prev", 0), (SDL_FRect){ bx, y, 100, 40 }, "Previous", BUTTON_RAISED, ICON_NONE, false, i > 0);
    bool next = ui_button(ui_id("shot-next", 0), (SDL_FRect){ bx + 108, y, 100, 40 }, "Next", BUTTON_RAISED, ICON_NONE, false, i + 1 < list->count);
    if (ui_button(ui_id("shot-folder", 0), (SDL_FRect){ bx + 216, y, 160, 40 }, "Open folder", BUTTON_RAISED, ICON_FOLDER, false, true)) {
        char dir[PATH_LEN];
        path_dirname(dir, sizeof(dir), r->path);
        app_open_folder(app, dir);
    }
    if (ui_button(ui_id("shot-delete", 0), (SDL_FRect){ bx + 384, y, 116, 40 }, "Delete", BUTTON_RAISED, ICON_NONE, false, true)) {
        app->modal = MODAL_DELETE_SHOT;
        str_copy(app->modal_path, sizeof(app->modal_path), r->path);
    }

    SDL_FRect image = { x, y + 56, w, area.y + area.h - (y + 56) - 24 };
    SDL_Texture *texture = NULL;
    ImageState state = images_full(r->path, r->mtime, &texture);
    draw_preview(image, state, texture);

    bool keys = ui.focus == 0 && app->modal == MODAL_NONE;
    if (prev || (keys && ui.key_left && i > 0))
        str_copy(app->shot_path, sizeof(app->shot_path), list->items[i - 1].path);
    else if (next || (keys && ui.key_right && i + 1 < list->count))
        str_copy(app->shot_path, sizeof(app->shot_path), list->items[i + 1].path);
    if (back || (keys && ui.key_escape))
        app->shot_open = false;
}

void view_shots(App *app, SDL_FRect area)
{
    if (!scanned || SDL_GetTicks() - scanned_at > 1000 || group_count != app->profiles.count)
        rescan(app);
    if (app->shot_open) {
        draw_viewer(app, area);
        return;
    }

    float off = ui_scroll_begin(ui_id("shots", 0), &app->tab_scroll, area);
    float w = SDL_min(area.w - 64, 1100.0f);
    float x = area.x + (area.w - w) / 2;
    float y = area.y + 16 - off;

    int total = 0;
    for (int g = 0; g < group_count; g++)
        total += groups[g].shots.count;
    ui_caption((SDL_FRect){ x, y, w, 24 }, "Screenshots", COLOR_TEXT2, ALIGN_LEFT);
    char count[16];
    SDL_snprintf(count, sizeof(count), "%d", total);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 24 }, count, COLOR_TEXT3, ALIGN_RIGHT);
    y += 32;
    if (total == 0) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 },
                        "No screenshots yet. Screenshots taken in the game are stored with the profile.", COLOR_TEXT3, 2, 20);
        y += 40;
    }

    float cell_w = (w - GAP * (COLUMNS - 1)) / COLUMNS;
    float image_h = SDL_floorf(cell_w * 10 / 16);
    float cell_h = image_h + 28;
    for (int g = 0; g < group_count; g++) {
        RecordList *list = &groups[g].shots;
        if (list->count == 0)
            continue;
        int pindex = profiles_index_of(&app->profiles, groups[g].id);
        if (pindex < 0)
            continue;
        Profile *p = app->profiles.items[pindex];
        y += 8;
        ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ x, y, w - 200, 32 }, p->name, COLOR_TEXT, ALIGN_LEFT);
        float fw = ui_text_width(FONT_BODY, "Open folder") + 24 + 16 + 8;
        if (ui_button(ui_id("shots-folder", g), (SDL_FRect){ x + w - fw, y, fw, 32 }, "Open folder", BUTTON_FLAT, ICON_FOLDER, false, true)) {
            char dir[PATH_LEN];
            profile_subdir(p, "screenshots", dir, sizeof(dir));
            app_open_folder(app, dir);
        }
        y += 40;
        for (int i = 0; i < list->count; i++) {
            const Record *r = &list->items[i];
            float cx = x + (float)(i % COLUMNS) * (cell_w + GAP);
            float cy = y + (float)(i / COLUMNS) * (cell_h + GAP);
            SDL_FRect cell = { cx, cy, cell_w, cell_h };
            bool visible = cy + cell_h >= area.y && cy <= area.y + area.h;
            if (!visible)
                continue;
            Uint64 id = ui_id("shot", g * 100000 + i);
            bool clicked = ui_clicked(id, cell);
            ui_raised(cell, ui.hot == id ? COLOR_RAISED_HOVER : COLOR_RAISED);
            SDL_FRect img = { cx + 4, cy + 4, cell_w - 8, image_h - 4 };
            SDL_Texture *texture = NULL;
            ImageState state = images_thumb(r->path, r->mtime, &texture);
            draw_preview(img, state, texture);
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ cx + 8, cy + image_h + 4, cell_w - 16, 20 }, r->title, COLOR_TEXT2, ALIGN_LEFT);
            if (clicked) {
                app->shot_open = true;
                str_copy(app->shot_path, sizeof(app->shot_path), r->path);
            }
        }
        int rows = (list->count + COLUMNS - 1) / COLUMNS;
        y += (float)rows * (cell_h + GAP) + 16;
    }
    y += 32;
    ui_scroll_end(&app->tab_scroll, area, y + off - area.y);
}
