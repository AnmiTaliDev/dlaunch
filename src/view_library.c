#include "app.h"
#include "wad.h"

static float folder_rows(SDL_FRect r, const StrList *fixed, StrList *dirs, const char *id_name, bool *changed)
{
    float row_h = 40;
    int rows = (fixed ? fixed->count : 0) + dirs->count;
    if (rows == 0)
        rows = 1;
    SDL_FRect box = { r.x, r.y, r.w, rows * row_h + 4 };
    ui_sunken(box, COLOR_SUNKEN);
    float y = box.y + 2;
    if (fixed) {
        for (int i = 0; i < fixed->count; i++) {
            char shown[PATH_LEN];
            path_shorten_home(shown, sizeof(shown), fixed->items[i]);
            bool exists = path_is_dir(fixed->items[i]);
            ui_text(FONT_MONO, (SDL_FRect){ box.x + 14, y, box.w - 140, row_h }, shown, exists ? COLOR_TEXT2 : COLOR_TEXT3, ALIGN_LEFT);
            ui_text(FONT_SMALL, (SDL_FRect){ box.x + box.w - 120, y, 106, row_h }, exists ? "standard" : "standard, absent", COLOR_TEXT3, ALIGN_RIGHT);
            ui_fill((SDL_FRect){ box.x + 2, y + row_h - 1, box.w - 4, 1 }, COLOR_RAISED);
            y += row_h;
        }
    }
    int remove = -1;
    for (int i = 0; i < dirs->count; i++) {
        char shown[PATH_LEN];
        path_shorten_home(shown, sizeof(shown), dirs->items[i]);
        bool exists = path_is_dir(dirs->items[i]);
        ui_text(FONT_MONO, (SDL_FRect){ box.x + 14, y, box.w - 140, row_h }, shown, exists ? COLOR_TEXT : COLOR_ACCENT, ALIGN_LEFT);
        if (!exists)
            ui_text(FONT_SMALL, (SDL_FRect){ box.x + box.w - 160, y, 100, row_h }, "missing", COLOR_ACCENT, ALIGN_RIGHT);
        SDL_FRect x_btn = { box.x + box.w - 44, y + 6, 28, 28 };
        Uint64 id = ui_id(id_name, i);
        if (ui_clicked(id, x_btn))
            remove = i;
        ui_icon(ICON_CLOSE, x_btn.x + 6, x_btn.y + 6, ui.hot == id ? COLOR_ACCENT : COLOR_TEXT2);
        ui_fill((SDL_FRect){ box.x + 2, y + row_h - 1, box.w - 4, 1 }, COLOR_RAISED);
        y += row_h;
    }
    if ((fixed ? fixed->count : 0) + dirs->count == 0)
        ui_text(FONT_BODY, (SDL_FRect){ box.x + 14, y, box.w - 28, row_h }, "No folders added", COLOR_TEXT3, ALIGN_LEFT);
    if (remove >= 0) {
        strlist_remove(dirs, remove);
        *changed = true;
    }
    return box.h;
}

static float header_row(SDL_FRect r, const char *title, int count)
{
    ui_caption((SDL_FRect){ r.x, r.y, r.w, 24 }, title, COLOR_TEXT2, ALIGN_LEFT);
    if (count >= 0) {
        char buf[16];
        SDL_snprintf(buf, sizeof(buf), "%d", count);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x, r.y, r.w, 24 }, buf, COLOR_TEXT3, ALIGN_RIGHT);
    }
    return 32;
}

static bool profile_has_mod(const Profile *p, const char *path)
{
    for (int i = 0; i < p->mod_count; i++)
        if (SDL_strcmp(p->mods[i].path, path) == 0)
            return true;
    return false;
}

void view_library(App *app, SDL_FRect area)
{
    float off = ui_scroll_begin(ui_id("library", 0), &app->tab_scroll, area);
    float w = SDL_min(area.w - 64, 1100.0f);
    float x = area.x + (area.w - w) / 2;
    float y = area.y + 32 - off;
    Profile *p = app_profile(app);
    bool changed = false;

    y += header_row((SDL_FRect){ x, y, w, 24 }, "IWAD folders", -1);
    y += folder_rows((SDL_FRect){ x, y, w, 0 }, &app->library.system_dirs, &app->config.iwad_dirs, "iwad-dir-remove", &changed);
    y += 8;
    float bw = 180;
    if (ui_button(ui_id("add-iwad-dir", 0), (SDL_FRect){ x, y, bw, 40 }, "Add folder", BUTTON_RAISED, ICON_FOLDER, false, true))
        dialog_open(app->window, DIALOG_ADD_IWAD_DIR, 0, NULL);
    if (ui_button(ui_id("rescan", 0), (SDL_FRect){ x + bw + 8, y, bw, 40 }, "Rescan", BUTTON_RAISED, ICON_NONE, false, true)) {
        app_rescan_library(app);
        app_status(app, false, "Found %d IWADs and %d mods", app->library.iwad_count, app->library.mods.count);
    }
    y += 40 + 32;

    y += header_row((SDL_FRect){ x, y, w, 24 }, "Found IWADs", app->library.iwad_count);
    if (app->library.iwad_count == 0) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 }, "No IWAD files found. Add the folder that holds DOOM.WAD, DOOM2.WAD or another IWAD.", COLOR_TEXT3, 2, 20);
        y += 40;
    }
    for (int i = 0; i < app->library.iwad_count; i++) {
        const Iwad *iw = &app->library.iwads[i];
        SDL_FRect row = { x, y, w, 56 };
        bool current = p && SDL_strcmp(p->iwad, iw->path) == 0;
        if (current) {
            ui_fill(row, COLOR_SELECTED);
            ui_outline(row, 2, COLOR_ACCENT);
        } else {
            ui_raised(row, COLOR_RAISED);
        }
        char shown[PATH_LEN];
        path_shorten_home(shown, sizeof(shown), iw->path);
        char meta[PATH_LEN + 64];
        char size[32];
        format_size(size, sizeof(size), iw->size);
        int maps = wad_maps(iw->path)->count;
        SDL_snprintf(meta, sizeof(meta), "%d maps · %s · %s", maps, size, shown);
        float bwidth = 160;
        ui_text(FONT_MONO, (SDL_FRect){ x + 12, y + 8, 200, 20 }, path_basename(iw->path), COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_BODY, (SDL_FRect){ x + 220, y + 8, w - 232 - bwidth, 20 }, iw->title, COLOR_TEXT2, ALIGN_LEFT);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + 12, y + 30, w - 24 - bwidth, 16 }, meta, COLOR_TEXT3, ALIGN_LEFT);
        if (p && !current) {
            if (ui_button(ui_id("use-iwad", i), (SDL_FRect){ x + w - bwidth - 8, y + 8, bwidth, 40 }, "Use in profile", BUTTON_RAISED, ICON_NONE, false, true)) {
                str_copy(p->iwad, sizeof(p->iwad), iw->path);
                app_profile_changed(app);
                app_status(app, false, "%s now uses %s", p->name, path_basename(iw->path));
            }
        } else if (current) {
            ui_text(FONT_SMALL, (SDL_FRect){ x + w - bwidth - 8, y, bwidth, 56 }, "In this profile", COLOR_TEXT2, ALIGN_CENTER);
        }
        y += 56 + 4;
    }
    y += 28;

    y += header_row((SDL_FRect){ x, y, w, 24 }, "Mod folders", -1);
    y += folder_rows((SDL_FRect){ x, y, w, 0 }, NULL, &app->config.mod_dirs, "mod-dir-remove", &changed);
    y += 8;
    if (ui_button(ui_id("add-mod-dir", 0), (SDL_FRect){ x, y, bw, 40 }, "Add folder", BUTTON_RAISED, ICON_FOLDER, false, true))
        dialog_open(app->window, DIALOG_ADD_MOD_DIR, 0, NULL);
    y += 40 + 32;

    y += header_row((SDL_FRect){ x, y, w, 24 }, "Mods in folders", app->library.mods.count);
    if (app->library.mods.count == 0) {
        ui_text(FONT_BODY, (SDL_FRect){ x, y, w, 20 }, "Add a folder with PWAD, PK3 or DEH files to list them here.", COLOR_TEXT3, ALIGN_LEFT);
        y += 20;
    }
    for (int i = 0; i < app->library.mods.count; i++) {
        const char *path = app->library.mods.items[i];
        SDL_FRect row = { x, y, w, 40 };
        if (row.y + row.h >= area.y && row.y <= area.y + area.h) {
            ui_fill(row, i % 2 ? COLOR_BG : COLOR_PANEL);
            SDL_FRect tag = { x + 12, y + 11, 40, 18 };
            ui_outline(tag, 1, COLOR_LIGHT);
            ui_text(FONT_MONO_SMALL, tag, wad_kind_tag(path), COLOR_TEXT2, ALIGN_CENTER);
            char size[32];
            format_size(size, sizeof(size), path_size(path));
            char dir[PATH_LEN];
            char shown[PATH_LEN];
            path_dirname(dir, sizeof(dir), path);
            path_shorten_home(shown, sizeof(shown), dir);
            float bwidth = 160;
            float name_w = SDL_min(ui_text_width(FONT_MONO, path_basename(path)), (w - bwidth) * 0.5f);
            ui_text(FONT_MONO, (SDL_FRect){ x + 64, y, name_w, 40 }, path_basename(path), COLOR_TEXT, ALIGN_LEFT);
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + 64 + name_w + 16, y, w - bwidth - name_w - 160, 40 }, shown, COLOR_TEXT3, ALIGN_LEFT);
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + w - bwidth - 88, y, 64, 40 }, size, COLOR_TEXT3, ALIGN_RIGHT);
            bool has = p && profile_has_mod(p, path);
            if (p && !has) {
                if (ui_button(ui_id("add-mod", i), (SDL_FRect){ x + w - bwidth - 8, y + 4, bwidth, 32 }, "Add to profile", BUTTON_FLAT, ICON_PLUS, false, true)) {
                    profile_add_mod(p, path);
                    app_profile_changed(app);
                    app_status(app, false, "Added %s to %s", path_basename(path), p->name);
                }
            } else if (has) {
                ui_text(FONT_SMALL, (SDL_FRect){ x + w - bwidth - 8, y, bwidth, 40 }, "In this profile", COLOR_TEXT3, ALIGN_CENTER);
            }
        }
        y += 40;
    }
    y += 32;
    ui_scroll_end(&app->tab_scroll, area, y + off - area.y);

    if (changed) {
        app_save_config(app);
        app_rescan_library(app);
    }
}
