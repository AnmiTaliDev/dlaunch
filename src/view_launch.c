#include "app.h"
#include "wad.h"

static const char *const skill_short[SKILL_COUNT] = { "ITYTD", "HNTR", "HMP", "UV", "NM" };
static const char *const skill_long[SKILL_COUNT] = {
    "I'm Too Young To Die · -skill 1",
    "Hey, Not Too Rough · -skill 2",
    "Hurt Me Plenty · -skill 3",
    "Ultra-Violence · -skill 4",
    "Nightmare! · -skill 5",
};

static void profile_subtitle(App *app, const Profile *p, char *dst, size_t size)
{
    int enabled = 0;
    for (int i = 0; i < p->mod_count; i++)
        if (p->mods[i].enabled)
            enabled++;
    char files[32];
    if (enabled == 0)
        str_copy(files, sizeof(files), "no files");
    else
        SDL_snprintf(files, sizeof(files), "%d file%s", enabled, enabled == 1 ? "" : "s");
    Port *port = app_port(app, p);
    SDL_snprintf(dst, size, "%s · %s · %s", port ? port->name : "no port", p->iwad[0] ? path_basename(p->iwad) : "no IWAD", files);
}

static void draw_profiles(App *app, SDL_FRect area)
{
    ui_fill(area, COLOR_PANEL);
    ui_fill((SDL_FRect){ area.x + area.w - 2, area.y, 2, area.h }, COLOR_SHADOW);
    float x = area.x + 16;
    float w = area.w - 32 - 2;
    float y = area.y + 16;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Profiles", COLOR_TEXT2, ALIGN_LEFT);
    char count[16];
    SDL_snprintf(count, sizeof(count), "%d", app->profiles.count);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 24 }, count, COLOR_TEXT3, ALIGN_RIGHT);
    y += 24 + 16;

    float sort_w = 92;
    ui_text_input(ui_id("search", 0), (SDL_FRect){ x, y, w - sort_w - 8, 40 }, app->search, sizeof(app->search), "Find profile", FONT_BODY, ICON_SEARCH);
    if (ui_button(ui_id("sort-profiles", 0), (SDL_FRect){ x + w - sort_w, y, sort_w, 40 }, profile_sort_label(app->profiles.sort), BUTTON_RAISED, ICON_NONE, false, true))
        app_cycle_sort(app);
    y += 40 + 16;

    float bottom = area.y + area.h - 16 - 40;
    SDL_FRect list = { x, y, w, bottom - 16 - y };
    float off = ui_scroll_begin(ui_id("profiles", 0), &app->profile_scroll, list);
    float cy = list.y - off;
    int shown = 0;
    for (int i = 0; i < app->profiles.count; i++) {
        Profile *p = app->profiles.items[i];
        if (!profile_matches(p, app->search))
            continue;
        shown++;
        SDL_FRect row = { list.x, cy, list.w, 56 };
        cy += 56 + 4;
        if (row.y + row.h < list.y || row.y > list.y + list.h)
            continue;
        Uint64 id = ui_id("profile", i);
        bool clicked = ui_clicked(id, row);
        bool selected = i == app->selected;
        if (selected) {
            ui_fill(row, COLOR_SELECTED);
            ui_outline(row, 2, COLOR_ACCENT);
        } else if (ui.hot == id) {
            ui_fill(row, COLOR_RAISED);
        }
        char sub[256];
        profile_subtitle(app, p, sub, sizeof(sub));
        float name_w = row.w - 24;
        if (p->favorite) {
            ui_icon(ICON_STAR, row.x + row.w - 28, row.y + 6, COLOR_ACCENT_LIGHT);
            name_w -= 24;
        }
        if (p->tags[0]) {
            float tags_w = SDL_min(ui_text_width(FONT_SMALL, p->tags), name_w * 0.4f);
            ui_text(FONT_SMALL, (SDL_FRect){ row.x + 12 + name_w - tags_w, row.y + 10, tags_w, 18 }, p->tags, COLOR_TEXT3, ALIGN_RIGHT);
            name_w -= tags_w + 8;
        }
        ui_text(FONT_BODY, (SDL_FRect){ row.x + 12, row.y + 8, name_w, 20 }, p->name, COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ row.x + 12, row.y + 28, row.w - 24, 16 }, sub, COLOR_TEXT2, ALIGN_LEFT);
        if (clicked && !selected)
            app_select(app, i);
    }
    if (shown == 0)
        ui_text(FONT_BODY, (SDL_FRect){ list.x, list.y, list.w, 40 }, "No matching profiles", COLOR_TEXT3, ALIGN_LEFT);
    ui_scroll_end(&app->profile_scroll, list, SDL_max(0.0f, cy + off - list.y - 4));

    float import_w = 100;
    if (ui_button(ui_id("new-profile", 0), (SDL_FRect){ x, bottom, w - import_w - 8, 40 }, "New profile", BUTTON_RAISED, ICON_PLUS, false, true))
        app_new_profile(app);
    if (ui_button(ui_id("import-profile", 0), (SDL_FRect){ x + w - import_w, bottom, import_w, 40 }, "Import", BUTTON_RAISED, ICON_NONE, false, true))
        dialog_open(app->window, DIALOG_IMPORT_PROFILE, 0, NULL);
}

static void draw_title(App *app, Profile *p, SDL_FRect r)
{
    if (app->renaming) {
        Uint64 id = ui_id("rename", 0);
        if (ui.focus != id)
            ui_focus(id, app->rename_buf);
        float bw = 96;
        SDL_FRect input = { r.x, r.y - 4, r.w - bw * 2 - 16, 40 };
        int res = ui_text_input(id, input, app->rename_buf, sizeof(app->rename_buf), "Profile name", FONT_BODY, ICON_NONE);
        bool save = ui_button(ui_id("rename-save", 0), (SDL_FRect){ r.x + r.w - bw * 2 - 8, r.y - 4, bw, 40 }, "Save", BUTTON_RAISED, ICON_NONE, false, true);
        bool cancel = ui_button(ui_id("rename-cancel", 0), (SDL_FRect){ r.x + r.w - bw, r.y - 4, bw, 40 }, "Cancel", BUTTON_RAISED, ICON_NONE, false, true);
        if (res & EDIT_CANCEL || cancel) {
            app->renaming = false;
            ui.focus = 0;
            SDL_StopTextInput(ui.window);
        } else if (res & EDIT_SUBMIT || save) {
            str_trim(app->rename_buf);
            if (app->rename_buf[0]) {
                str_copy(p->name, sizeof(p->name), app->rename_buf);
                app_profile_changed(app);
                app_resort(app);
            }
            app->renaming = false;
            ui.focus = 0;
            SDL_StopTextInput(ui.window);
        }
        return;
    }

    float pin_w = ui_text_width(FONT_BODY, p->favorite ? "Unpin" : "Pin") + 24 + 16 + 8;
    float del_w = ui_text_width(FONT_BODY, "Delete") + 24;
    float dup_w = ui_text_width(FONT_BODY, "Duplicate") + 24;
    float ren_w = ui_text_width(FONT_BODY, "Rename") + 24;
    float exp_w = ui_text_width(FONT_BODY, "Export") + 24;
    float buttons = pin_w + del_w + dup_w + exp_w + ren_w;

    ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ r.x, r.y, r.w - buttons - 16, 32 }, p->name, COLOR_TEXT, ALIGN_LEFT);
    float x = r.x + r.w - buttons;
    if (ui_button(ui_id("pin-profile", 0), (SDL_FRect){ x, r.y, pin_w, 32 }, p->favorite ? "Unpin" : "Pin", BUTTON_FLAT, ICON_STAR, false, true)) {
        p->favorite = !p->favorite;
        app_profile_changed(app);
        app_resort(app);
    }
    x += pin_w;
    if (ui_button(ui_id("rename-start", 0), (SDL_FRect){ x, r.y, ren_w, 32 }, "Rename", BUTTON_FLAT, ICON_NONE, false, true)) {
        app->renaming = true;
        str_copy(app->rename_buf, sizeof(app->rename_buf), p->name);
    }
    x += ren_w;
    if (ui_button(ui_id("duplicate", 0), (SDL_FRect){ x, r.y, dup_w, 32 }, "Duplicate", BUTTON_FLAT, ICON_NONE, false, true))
        app_duplicate_profile(app);
    x += dup_w;
    if (ui_button(ui_id("export-profile", 0), (SDL_FRect){ x, r.y, exp_w, 32 }, "Export", BUTTON_FLAT, ICON_NONE, false, true))
        app_export_profile(app);
    x += exp_w;
    if (ui_button(ui_id("delete-profile", 0), (SDL_FRect){ x, r.y, del_w, 32 }, "Delete", BUTTON_FLAT, ICON_NONE, false, true))
        app->modal = MODAL_DELETE_PROFILE;
}

static void draw_tags(App *app, Profile *p, SDL_FRect r)
{
    char meta[128] = "";
    char played[48];
    format_playtime(played, sizeof(played), p->play_seconds);
    if (p->last_run > 0) {
        char when[48];
        format_timestamp(when, sizeof(when), p->last_run);
        SDL_snprintf(meta, sizeof(meta), "%s · last run %s", played, when);
    } else {
        str_copy(meta, sizeof(meta), "never launched");
    }
    float meta_w = SDL_min(ui_text_width(FONT_MONO_SMALL, meta), 300.0f);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x + r.w - meta_w, r.y, meta_w, r.h }, meta, COLOR_TEXT3, ALIGN_RIGHT);
    SDL_FRect input = { r.x, r.y, r.w - meta_w - 16, r.h };
    int res = ui_text_input(ui_id("tags", 0), input, p->tags, sizeof(p->tags), "Tags, separated by commas", FONT_SMALL, ICON_NONE);
    if (res & EDIT_CHANGED)
        app_profile_changed(app);
    if (res & (EDIT_SUBMIT | EDIT_CANCEL)) {
        ui.focus = 0;
        SDL_StopTextInput(ui.window);
    }
}

typedef struct {
    Uint64 port;
    Uint64 iwad;
    Uint64 map;
    Uint64 mode;
    Uint64 compat;
} PopupIds;

static void draw_port_iwad(App *app, Profile *p, SDL_FRect r, const PopupIds *ids)
{
    float col = (r.w - 16) / 2;
    Port *port = app_port(app, p);

    ui_caption((SDL_FRect){ r.x, r.y, col, 20 }, "Port", COLOR_TEXT2, ALIGN_LEFT);
    char port_label[128];
    if (port)
        SDL_snprintf(port_label, sizeof(port_label), "%s", port->name);
    else
        str_copy(port_label, sizeof(port_label), app->config.ports.count ? "Choose a port" : "No ports configured");
    ui_dropdown(ids->port, (SDL_FRect){ r.x, r.y + 28, col, 40 }, port_label, FONT_BODY, NULL, true);
    char path[PATH_LEN];
    if (port) {
        path_shorten_home(path, sizeof(path), port->path);
        if (!path_is_file(port->path))
            SDL_snprintf(path + SDL_strlen(path), sizeof(path) - SDL_strlen(path), " · missing");
    } else {
        str_copy(path, sizeof(path), "Add a port on the Ports tab");
    }
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x, r.y + 76, col, 16 }, path, port && path_is_file(port->path) ? COLOR_TEXT3 : COLOR_ACCENT, ALIGN_LEFT);

    float x = r.x + col + 16;
    ui_caption((SDL_FRect){ x, r.y, col, 20 }, "IWAD", COLOR_TEXT2, ALIGN_LEFT);
    const char *iwad_name = p->iwad[0] ? path_basename(p->iwad) : "Choose an IWAD";
    ui_dropdown(ids->iwad, (SDL_FRect){ x, r.y + 28, col, 40 }, iwad_name, FONT_MONO, NULL, true);
    char sub[160];
    if (p->iwad[0]) {
        char title[96];
        iwad_title(title, sizeof(title), p->iwad);
        SDL_snprintf(sub, sizeof(sub), "%s · %s", title, path_is_file(p->iwad) ? "found" : "missing");
    } else {
        str_copy(sub, sizeof(sub), app->library.iwad_count ? "Not selected" : "No IWADs found, add a folder on the IWADs & mods tab");
    }
    ui_text(FONT_SMALL, (SDL_FRect){ x, r.y + 76, col, 16 }, sub, p->iwad[0] && path_is_file(p->iwad) ? COLOR_TEXT3 : COLOR_ACCENT, ALIGN_LEFT);
}

static void draw_mods(App *app, Profile *p, SDL_FRect r, float *height)
{
    ui_caption((SDL_FRect){ r.x, r.y, r.w, 20 }, "PWAD, PK3 and DEH", COLOR_TEXT2, ALIGN_LEFT);
    ui_text(FONT_SMALL, (SDL_FRect){ r.x + 200, r.y, r.w - 200, 20 }, "Load order is top to bottom, later files override earlier ones", COLOR_TEXT3, ALIGN_RIGHT);
    float row_h = 40;
    int rows = p->mod_count + (p->mod_count == 0 ? 1 : 0) + 1;
    SDL_FRect box = { r.x, r.y + 28, r.w, rows * row_h + 4 };
    ui_sunken(box, COLOR_SUNKEN);
    float y = box.y + 2;
    float inner_x = box.x + 2;
    float inner_w = box.w - 4;

    if (p->mod_count == 0) {
        ui_text(FONT_BODY, (SDL_FRect){ inner_x + 12, y, inner_w - 24, row_h }, "No files, the IWAD will run on its own", COLOR_TEXT3, ALIGN_LEFT);
        ui_fill((SDL_FRect){ inner_x, y + row_h - 1, inner_w, 1 }, COLOR_RAISED);
        y += row_h;
    }

    int drop_target = -1;
    if (app->drag_mod >= 0 && app->drag_mod < p->mod_count) {
        float rel = ui.my - (box.y + 2);
        drop_target = SDL_clamp((int)SDL_floorf(rel / row_h + 0.5f), 0, p->mod_count);
    }

    int remove_index = -1;
    bool toggled = false;
    for (int i = 0; i < p->mod_count; i++) {
        ModFile *m = &p->mods[i];
        SDL_FRect row = { inner_x, y, inner_w, row_h };
        bool row_hover = ui_hover(row);
        if (i == app->drag_mod)
            ui_fill(row, COLOR_SELECTED);
        else if (row_hover && app->drag_mod < 0)
            ui_fill(row, (SDL_Color){ 0x1C, 0x18, 0x14, 0xFF });

        SDL_FRect grip = { row.x + 8, row.y, 24, row_h };
        Uint64 gid = ui_id("mod-grip", i);
        if (ui_hover(grip)) {
            ui.want_cursor = SDL_SYSTEM_CURSOR_MOVE;
            if (ui.mouse_pressed) {
                app->drag_mod = i;
                ui.active = gid;
            }
        }
        ui_icon(ICON_GRIP, row.x + 12, row.y + 12, COLOR_TEXT3);
        char num[8];
        SDL_snprintf(num, sizeof(num), "%02d", i + 1);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ row.x + 40, row.y, 20, row_h }, num, COLOR_TEXT3, ALIGN_LEFT);
        if (ui_checkbox(ui_id("mod-check", i), (SDL_FRect){ row.x + 68, row.y + 10, 20, 20 }, &m->enabled))
            toggled = true;

        bool exists = path_is_file(m->path);
        char size_text[32];
        format_size(size_text, sizeof(size_text), path_size(m->path));
        float right = row.x + row.w - 12;
        bool show_remove = row_hover && app->drag_mod < 0;
        SDL_FRect remove = { right - 28, row.y + 6, 28, 28 };
        if (show_remove) {
            if (ui_clicked(ui_id("mod-remove", i), remove))
                remove_index = i;
            ui_icon(ICON_CLOSE, remove.x + 6, remove.y + 6, ui.hot == ui_id("mod-remove", i) ? COLOR_ACCENT : COLOR_TEXT2);
        }
        right -= 36;
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ right - 64, row.y, 64, row_h }, exists ? size_text : "missing", exists ? COLOR_TEXT3 : COLOR_ACCENT, ALIGN_RIGHT);
        right -= 64 + 12;
        SDL_FRect tag = { right - 40, row.y + 11, 40, 18 };
        ui_outline(tag, 1, COLOR_LIGHT);
        ui_text(FONT_MONO_SMALL, tag, wad_kind_tag(m->path), COLOR_TEXT2, ALIGN_CENTER);
        right -= 40 + 12;
        float name_x = row.x + 100;
        ui_text(FONT_MONO, (SDL_FRect){ name_x, row.y, right - name_x, row_h }, path_basename(m->path), m->enabled ? COLOR_TEXT : COLOR_TEXT3, ALIGN_LEFT);
        ui_fill((SDL_FRect){ inner_x, y + row_h - 1, inner_w, 1 }, COLOR_RAISED);
        y += row_h;
    }

    if (drop_target >= 0 && drop_target != app->drag_mod && drop_target != app->drag_mod + 1)
        ui_fill((SDL_FRect){ inner_x, box.y + 2 + drop_target * row_h - 1, inner_w, 2 }, COLOR_ACCENT);

    if (app->drag_mod >= 0 && !ui.mouse_down) {
        if (drop_target >= 0) {
            int to = drop_target > app->drag_mod ? drop_target - 1 : drop_target;
            if (to != app->drag_mod) {
                profile_move_mod(p, app->drag_mod, to);
                app_profile_changed(app);
            }
        }
        app->drag_mod = -1;
        ui.redraw = true;
    }

    if (ui_button(ui_id("add-file", 0), (SDL_FRect){ inner_x, y, inner_w, row_h }, "Add file…", BUTTON_FLAT, ICON_PLUS, false, true)) {
        const char *loc = app->config.mod_dirs.count ? app->config.mod_dirs.items[0] : NULL;
        dialog_open(app->window, DIALOG_ADD_MODS, 0, loc);
    }

    if (remove_index >= 0) {
        profile_remove_mod(p, remove_index);
        app_profile_changed(app);
    } else if (toggled) {
        app_profile_changed(app);
    }
    *height = 28 + box.h;
}

static void draw_skill(App *app, Profile *p, SDL_FRect r)
{
    ui_caption((SDL_FRect){ r.x, r.y, r.w, 20 }, "Skill", COLOR_TEXT2, ALIGN_LEFT);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x, r.y, r.w, 20 }, skill_long[p->skill], COLOR_TEXT2, ALIGN_RIGHT);
    float w = (r.w - 4 * (SKILL_COUNT - 1)) / SKILL_COUNT;
    for (int i = 0; i < SKILL_COUNT; i++) {
        SDL_FRect b = { r.x + i * (w + 4), r.y + 28, w, 40 };
        if (ui_button(ui_id("skill", i), b, skill_short[i], BUTTON_RAISED, ICON_NONE, p->skill == i, true) && p->skill != i) {
            p->skill = i;
            app_profile_changed(app);
        }
    }
}

static int option_index(const PortOption *options, int count, const char *args)
{
    for (int i = 0; i < count; i++)
        if (SDL_strcmp(options[i].args, args) == 0)
            return i;
    return 0;
}

static void draw_selects(App *app, Profile *p, SDL_FRect r, const PopupIds *ids)
{
    float col = (r.w - 32) / 3;
    Port *port = app_port(app, p);
    const FamilyInfo *info = family_info(port ? port->family : FAMILY_GENERIC);

    ui_caption((SDL_FRect){ r.x, r.y, col, 20 }, "Start map", COLOR_TEXT2, ALIGN_LEFT);
    const char *map_label = p->map[0] ? p->map : "Title screen";
    if (p->map[0] && app->maps.count > 0 && !strlist_contains(&app->maps, p->map))
        ui_dropdown(ids->map, (SDL_FRect){ r.x, r.y + 28, col, 40 }, map_label, FONT_MONO, "not in files", true);
    else
        ui_dropdown(ids->map, (SDL_FRect){ r.x, r.y + 28, col, 40 }, map_label, p->map[0] ? FONT_MONO : FONT_BODY, NULL, true);

    float x = r.x + col + 16;
    ui_caption((SDL_FRect){ x, r.y, col, 20 }, "Mode", COLOR_TEXT2, ALIGN_LEFT);
    int mode = option_index(info->modes, info->mode_count, p->mode);
    ui_dropdown(ids->mode, (SDL_FRect){ x, r.y + 28, col, 40 }, info->modes[mode].label, FONT_BODY, NULL, info->mode_count > 1);

    x += col + 16;
    ui_caption((SDL_FRect){ x, r.y, col, 20 }, "Compatibility", COLOR_TEXT2, ALIGN_LEFT);
    int compat = option_index(info->compat, info->compat_count, p->compat);
    ui_dropdown(ids->compat, (SDL_FRect){ x, r.y + 28, col, 40 }, info->compat[compat].label, FONT_BODY, NULL, info->compat_count > 1);
}

static void draw_flags(App *app, Profile *p, SDL_FRect r)
{
    ui_caption((SDL_FRect){ r.x, r.y, r.w, 20 }, "Game options", COLOR_TEXT2, ALIGN_LEFT);
    struct {
        const char *label;
        const char *flag;
        bool *value;
    } flags[4] = {
        { "Fast monsters", "-fast", &p->fast },
        { "Respawn", "-respawn", &p->respawn },
        { "No monsters", "-nomonsters", &p->nomonsters },
        { "Record demo", "-record", &p->record },
    };
    float w = (r.w - 12) / 4;
    for (int i = 0; i < 4; i++) {
        SDL_FRect b = { r.x + i * (w + 4), r.y + 28, w, 48 };
        if (ui_toggle_card(ui_id("flag", i), b, flags[i].label, flags[i].flag, *flags[i].value, true)) {
            *flags[i].value = !*flags[i].value;
            app_profile_changed(app);
        }
    }
}

static void draw_args(App *app, Profile *p, SDL_FRect r)
{
    ui_sunken(r, COLOR_SUNKEN);
    float lw = ui_text_width(FONT_PIXEL, "EXTRA ARGUMENTS");
    ui_text(FONT_PIXEL, (SDL_FRect){ r.x + 10, r.y, lw, r.h }, "EXTRA ARGUMENTS", COLOR_TEXT2, ALIGN_LEFT);
    SDL_FRect input = { r.x + 10 + lw + 2, r.y, r.w - lw - 12, r.h };
    int res = ui_text_input(ui_id("args", 0), input, p->args, sizeof(p->args), "+set sv_cheats 1", FONT_MONO, ICON_NONE);
    if (res & EDIT_CHANGED)
        app_profile_changed(app);
    if (res & (EDIT_SUBMIT | EDIT_CANCEL)) {
        ui.focus = 0;
        SDL_StopTextInput(ui.window);
    }
}

static void stat_cell(SDL_FRect r, const char *label, const char *value)
{
    ui_sunken(r, COLOR_SUNKEN);
    ui_text(FONT_SMALL, (SDL_FRect){ r.x + 12, r.y + 8, r.w - 24, 16 }, label, COLOR_TEXT2, ALIGN_LEFT);
    ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ r.x + 12, r.y + 24, r.w - 24, 32 }, value[0] ? value : "-", COLOR_ACCENT, ALIGN_LEFT);
}

static void record_meta(const Record *r, char *dst, size_t size, bool with_size)
{
    char when[48];
    format_timestamp(when, sizeof(when), r->mtime);
    if (with_size) {
        char sz[32];
        format_size(sz, sizeof(sz), r->size);
        SDL_snprintf(dst, size, "%s · %s", when, sz);
    } else {
        str_copy(dst, size, when);
    }
}

static float record_list(App *app, SDL_FRect r, const char *title, const RecordList *list, const char *empty,
                         const char *action, bool enabled, const char *id_name, LaunchKind kind)
{
    ui_caption((SDL_FRect){ r.x, r.y, r.w, 24 }, title, COLOR_TEXT2, ALIGN_LEFT);
    char count[16];
    SDL_snprintf(count, sizeof(count), "%d", list->count);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x, r.y, r.w, 24 }, count, COLOR_TEXT3, ALIGN_RIGHT);
    float y = r.y + 32;
    if (list->count == 0) {
        ui_text(FONT_BODY, (SDL_FRect){ r.x, y, r.w, 20 }, empty, COLOR_TEXT3, ALIGN_LEFT);
        return y + 20 - r.y;
    }
    bool running = game_running(&app->game);
    for (int i = 0; i < list->count; i++) {
        const Record *rec = &list->items[i];
        SDL_FRect b = { r.x, y, r.w, 48 };
        Uint64 id = ui_id(id_name, i);
        bool can = enabled && !running;
        bool clicked = can && ui_clicked(id, b);
        bool hover = can && ui.hot == id;
        ui_raised(b, hover ? COLOR_RAISED_HOVER : COLOR_RAISED);
        float aw = ui_text_width(FONT_SMALL, action);
        char meta[96];
        record_meta(rec, meta, sizeof(meta), kind == LAUNCH_DEMO);
        ui_text(kind == LAUNCH_DEMO ? FONT_MONO : FONT_BODY, (SDL_FRect){ b.x + 10, b.y + 4, b.w - aw - 32, 20 }, rec->title, COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ b.x + 10, b.y + 24, b.w - aw - 32, 16 }, meta, COLOR_TEXT2, ALIGN_LEFT);
        ui_text(FONT_SMALL, (SDL_FRect){ b.x + b.w - aw - 10, b.y, aw, b.h }, action, can ? COLOR_TEXT2 : COLOR_TEXT3, ALIGN_RIGHT);
        if (clicked)
            app_launch(app, (LaunchTarget){ kind, rec });
        y += 48 + 4;
    }
    return y - 4 - r.y;
}

static void draw_side(App *app, Profile *p, SDL_FRect area)
{
    ui_fill(area, COLOR_PANEL);
    ui_fill((SDL_FRect){ area.x, area.y, 2, area.h }, COLOR_SHADOW);
    SDL_FRect view = { area.x + 2, area.y, area.w - 2, area.h };
    float off = ui_scroll_begin(ui_id("side", 0), &app->side_scroll, view);
    float x = area.x + 24;
    float w = area.w - 48;
    float y = area.y + 24 - off;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Last level", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    Port *port = app_port(app, p);
    const FamilyInfo *info = family_info(port ? port->family : FAMILY_GENERIC);
    if (p->stat.map[0]) {
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 16 }, p->stat.map, COLOR_TEXT, ALIGN_LEFT);
        y += 24;
        float cw = (w - 8) / 2;
        stat_cell((SDL_FRect){ x, y, cw, 64 }, "Kills", p->stat.kills);
        stat_cell((SDL_FRect){ x + cw + 8, y, cw, 64 }, "Items", p->stat.items);
        stat_cell((SDL_FRect){ x, y + 72, cw, 64 }, "Secrets", p->stat.secrets);
        stat_cell((SDL_FRect){ x + cw + 8, y + 72, cw, 64 }, "Time", p->stat.time);
        y += 136;
    } else {
        const char *msg = info->levelstat ? (app->config.write_levelstat ? "Statistics appear after the next game" : "Level statistics are turned off in Settings")
                                          : "This port does not write level statistics";
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 }, msg, COLOR_TEXT3, 2, 20);
        y += 40;
    }
    y += 24;
    ui_fill((SDL_FRect){ x, y, w, 2 }, COLOR_SHADOW);
    y += 2 + 24;

    if (info->savedir_flag) {
        bool can_load = info->load_by_slot || info->load_by_name;
        y += record_list(app, (SDL_FRect){ x, y, w, 0 }, "Saves", &app->saves, "No saves yet",
                         can_load ? "Load" : "Load in game", can_load, "save", LAUNCH_LOAD);
    } else {
        ui_caption((SDL_FRect){ x, y, w, 24 }, "Saves", COLOR_TEXT2, ALIGN_LEFT);
        y += 32;
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 }, "This port keeps saves in its own folder", COLOR_TEXT3, 2, 20);
        y += 40;
    }
    y += 24;
    y += record_list(app, (SDL_FRect){ x, y, w, 0 }, "Demos", &app->demos, "No recordings yet", "Watch", true, "demo", LAUNCH_DEMO);
    y += 24;
    ui_scroll_end(&app->side_scroll, view, y + off - area.y);
}

static void draw_popups(App *app, Profile *p, const PopupIds *ids)
{
    if (ui.popup == ids->port) {
        int n = app->config.ports.count;
        const char **labels = SDL_malloc(sizeof(char *) * (size_t)(n + 1));
        const char **subs = SDL_malloc(sizeof(char *) * (size_t)(n + 1));
        char (*paths)[PATH_LEN] = SDL_malloc(sizeof(*paths) * (size_t)(n + 1));
        int selected = -1;
        for (int i = 0; i < n; i++) {
            Port *port = &app->config.ports.items[i];
            labels[i] = port->name;
            path_shorten_home(paths[i], PATH_LEN, port->path);
            subs[i] = paths[i];
            if (SDL_strcmp(port->name, p->port) == 0)
                selected = i;
        }
        labels[n] = "Add port…";
        subs[n] = "Choose an executable";
        int pick = ui_popup_list(ids->port, labels, subs, n + 1, selected, FONT_BODY);
        if (pick >= 0 && pick < n) {
            str_copy(p->port, sizeof(p->port), app->config.ports.items[pick].name);
            app_profile_changed(app);
        } else if (pick == n) {
            dialog_open(app->window, DIALOG_ADD_PORT, 0, NULL);
        }
        SDL_free(labels);
        SDL_free(subs);
        SDL_free(paths);
    } else if (ui.popup == ids->iwad) {
        int n = app->library.iwad_count;
        const char **labels = SDL_malloc(sizeof(char *) * (size_t)(n + 1));
        const char **subs = SDL_malloc(sizeof(char *) * (size_t)(n + 1));
        char (*meta)[PATH_LEN] = SDL_malloc(sizeof(*meta) * (size_t)(n + 1));
        int selected = -1;
        for (int i = 0; i < n; i++) {
            const Iwad *w = &app->library.iwads[i];
            labels[i] = path_basename(w->path);
            char dir[PATH_LEN];
            path_shorten_home(dir, sizeof(dir), w->path);
            SDL_snprintf(meta[i], PATH_LEN, "%s · %s", w->title, dir);
            subs[i] = meta[i];
            if (SDL_strcmp(w->path, p->iwad) == 0)
                selected = i;
        }
        labels[n] = "Browse…";
        subs[n] = "Choose an IWAD file";
        int pick = ui_popup_list(ids->iwad, labels, subs, n + 1, selected, FONT_MONO);
        if (pick >= 0 && pick < n) {
            str_copy(p->iwad, sizeof(p->iwad), app->library.iwads[pick].path);
            app_profile_changed(app);
        } else if (pick == n) {
            const char *loc = app->config.iwad_dirs.count ? app->config.iwad_dirs.items[0] : NULL;
            dialog_open(app->window, DIALOG_PICK_IWAD, 0, loc);
        }
        SDL_free(labels);
        SDL_free(subs);
        SDL_free(meta);
    } else if (ui.popup == ids->map) {
        int n = app->maps.count;
        const char **labels = SDL_malloc(sizeof(char *) * (size_t)(n + 1));
        labels[0] = "Title screen";
        int selected = 0;
        for (int i = 0; i < n; i++) {
            labels[i + 1] = app->maps.items[i];
            if (SDL_strcmp(app->maps.items[i], p->map) == 0)
                selected = i + 1;
        }
        int pick = ui_popup_list(ids->map, labels, NULL, n + 1, selected, FONT_MONO);
        if (pick == 0) {
            p->map[0] = '\0';
            app_profile_changed(app);
        } else if (pick > 0) {
            str_copy(p->map, sizeof(p->map), app->maps.items[pick - 1]);
            app_profile_changed(app);
        }
        SDL_free(labels);
    } else {
        Port *port = app_port(app, p);
        const FamilyInfo *info = family_info(port ? port->family : FAMILY_GENERIC);
        if (ui.popup == ids->mode || ui.popup == ids->compat) {
            bool is_mode = ui.popup == ids->mode;
            const PortOption *options = is_mode ? info->modes : info->compat;
            int n = is_mode ? info->mode_count : info->compat_count;
            char *target = is_mode ? p->mode : p->compat;
            const char *labels[16];
            for (int i = 0; i < n && i < 16; i++)
                labels[i] = options[i].label;
            int pick = ui_popup_list(ui.popup, labels, NULL, n, option_index(options, n, target), FONT_BODY);
            if (pick >= 0) {
                str_copy(target, 64, options[pick].args);
                app_profile_changed(app);
            }
        }
    }
}

void view_launch(App *app, SDL_FRect area)
{
    float left_w = 280;
    float right_w = 320;
    draw_profiles(app, (SDL_FRect){ area.x, area.y, left_w, area.h });

    Profile *p = app_profile(app);
    SDL_FRect main = { area.x + left_w, area.y, area.w - left_w - right_w, area.h };
    if (!p) {
        ui_text(FONT_BODY, (SDL_FRect){ main.x + 24, main.y + 24, main.w - 48, 20 }, "Create a profile to start", COLOR_TEXT3, ALIGN_LEFT);
        return;
    }
    draw_side(app, p, (SDL_FRect){ area.x + area.w - right_w, area.y, right_w, area.h });

    PopupIds ids = { ui_id("dd-port", 0), ui_id("dd-iwad", 0), ui_id("dd-map", 0), ui_id("dd-mode", 0), ui_id("dd-compat", 0) };
    float off = ui_scroll_begin(ui_id("main", 0), &app->main_scroll, main);
    float x = main.x + 24;
    float w = main.w - 48;
    float y = main.y + 24 - off;

    draw_title(app, p, (SDL_FRect){ x, y, w, 32 });
    y += 32 + 12;
    draw_tags(app, p, (SDL_FRect){ x, y, w, 32 });
    y += 32 + 24;
    draw_port_iwad(app, p, (SDL_FRect){ x, y, w, 92 }, &ids);
    y += 92 + 24;
    float mods_h = 0;
    draw_mods(app, p, (SDL_FRect){ x, y, w, 0 }, &mods_h);
    y += mods_h + 24;
    draw_skill(app, p, (SDL_FRect){ x, y, w, 68 });
    y += 68 + 24;
    draw_selects(app, p, (SDL_FRect){ x, y, w, 68 }, &ids);
    y += 68 + 24;
    draw_flags(app, p, (SDL_FRect){ x, y, w, 76 });
    y += 76 + 24;
    draw_args(app, p, (SDL_FRect){ x, y, w, 40 });
    y += 40 + 24;
    ui_scroll_end(&app->main_scroll, main, y + off - main.y);

    draw_popups(app, p, &ids);
}

void view_launch_footer(App *app, SDL_FRect area)
{
    ui_fill(area, COLOR_BAR);
    ui_fill((SDL_FRect){ area.x, area.y, area.w, 2 }, COLOR_LIGHT);
    Profile *p = app_profile(app);
    float play_w = 200;
    float copy_w = ui_text_width(FONT_PIXEL, "COPY") + 16 + 8 + 32;
    float x = area.x + 24;
    float cmd_w = area.w - 48 - play_w - copy_w - 48;

    ui_text(FONT_PIXEL, (SDL_FRect){ x, area.y + 12, cmd_w, 20 }, "COMMAND LINE", COLOR_TEXT2, ALIGN_LEFT);
    SDL_FRect box = { x, area.y + 36, cmd_w, 40 };
    ui_sunken(box, COLOR_SUNKEN);

    char display[4096] = "";
    char exact[4096] = "";
    Port *port = p ? app_port(app, p) : NULL;
    const char *problem = p ? launch_check(p, port) : "No profile";
    if (p) {
        ArgList args = { 0 };
        launch_build_args(&args, p, port, &app->config, (LaunchTarget){ LAUNCH_PLAY, NULL });
        if (port) {
            char *base = str_dup(path_basename(port->path));
            SDL_free(args.items[0]);
            args.items[0] = base;
        }
        launch_command_string(&args, true, display, sizeof(display));
        args_clear(&args);
        args = (ArgList){ 0 };
        launch_build_args(&args, p, port, &app->config, (LaunchTarget){ LAUNCH_PLAY, NULL });
        launch_command_string(&args, false, exact, sizeof(exact));
        args_clear(&args);
    }
    ui_text_wrapped(FONT_MONO_SMALL, (SDL_FRect){ box.x + 10, box.y + 4, box.w - 20, 32 }, display, COLOR_TEXT, 2, 16);
    if (problem) {
        float lw = ui_text_width(FONT_PIXEL, "COMMAND LINE") + 24;
        ui_text(FONT_SMALL, (SDL_FRect){ x + lw, area.y + 12, cmd_w - lw, 20 }, problem, COLOR_ACCENT, ALIGN_RIGHT);
    }

    float bx = x + cmd_w + 24;
    if (ui_button(ui_id("copy", 0), (SDL_FRect){ bx, area.y + 36, copy_w, 40 }, "Copy", BUTTON_RAISED, ICON_COPY, false, p != NULL)) {
        if (SDL_SetClipboardText(exact))
            app_status(app, false, "Command copied");
        else
            app_status(app, true, "Cannot copy: %s", SDL_GetError());
    }
    bx += copy_w + 24;
    bool running = game_running(&app->game);
    bool ready = p && !problem && !running;
    if (running) {
        float kill_w = 72;
        if (ui_button(ui_id("stop", 0), (SDL_FRect){ bx, area.y + 16, play_w - kill_w - 8, 56 }, "Stop", BUTTON_PRIMARY, ICON_CLOSE, false, true))
            app_stop_game(app, false);
        if (ui_button(ui_id("kill", 0), (SDL_FRect){ bx + play_w - kill_w, area.y + 16, kill_w, 56 }, "Kill", BUTTON_RAISED, ICON_NONE, false, true))
            app_stop_game(app, true);
    } else if (ui_button(ui_id("play", 0), (SDL_FRect){ bx, area.y + 16, play_w, 56 }, "Play", BUTTON_PRIMARY, ICON_PLAY, false, ready)) {
        app_launch(app, (LaunchTarget){ LAUNCH_PLAY, NULL });
    }
}
