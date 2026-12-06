#include "app.h"

static int editing = -1;
static char name_buf[64];

static void rename_port(App *app, int index)
{
    Port *port = &app->config.ports.items[index];
    str_trim(name_buf);
    if (name_buf[0] == '\0' || SDL_strcmp(name_buf, port->name) == 0)
        return;
    Port *other = portlist_find(&app->config.ports, name_buf);
    if (other && other != port) {
        app_status(app, true, "A port named %s already exists", name_buf);
        return;
    }
    for (int i = 0; i < app->profiles.count; i++) {
        Profile *p = app->profiles.items[i];
        if (SDL_strcmp(p->port, port->name) == 0) {
            str_copy(p->port, sizeof(p->port), name_buf);
            profile_save(p);
        }
    }
    str_copy(port->name, sizeof(port->name), name_buf);
    app_save_config(app);
}

static int profiles_using(App *app, const char *name)
{
    int n = 0;
    for (int i = 0; i < app->profiles.count; i++)
        if (SDL_strcmp(app->profiles.items[i]->port, name) == 0)
            n++;
    return n;
}

void view_ports(App *app, SDL_FRect area)
{
    float off = ui_scroll_begin(ui_id("ports", 0), &app->tab_scroll, area);
    float w = SDL_min(area.w - 64, 1100.0f);
    float x = area.x + (area.w - w) / 2;
    float y = area.y + 32 - off;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Source ports", COLOR_TEXT2, ALIGN_LEFT);
    char count[16];
    SDL_snprintf(count, sizeof(count), "%d", app->config.ports.count);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 24 }, count, COLOR_TEXT3, ALIGN_RIGHT);
    y += 32;

    if (app->config.ports.count == 0) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 },
                        "No ports configured. Use Detect to search PATH for GZDoom, DSDA-Doom, Woof and others, or add an executable.",
                        COLOR_TEXT3, 2, 20);
        y += 48;
    }

    float name_w = 220;
    float family_w = 200;
    Uint64 family_popup = 0;
    int family_index = -1;
    int remove = -1;
    for (int i = 0; i < app->config.ports.count; i++) {
        Port *port = &app->config.ports.items[i];
        SDL_FRect row = { x, y, w, 88 };
        ui_raised(row, COLOR_RAISED);

        Uint64 name_id = ui_id("port-name", i);
        char tmp[64];
        char *buf = editing == i ? name_buf : tmp;
        if (editing != i)
            str_copy(tmp, sizeof(tmp), port->name);
        int res = ui_text_input(name_id, (SDL_FRect){ x + 12, y + 12, name_w, 40 }, buf, 64, "Name", FONT_BODY, ICON_NONE);
        if (ui.focus == name_id && editing != i) {
            editing = i;
            str_copy(name_buf, sizeof(name_buf), port->name);
        }
        if (editing == i && (res & (EDIT_SUBMIT | EDIT_BLUR))) {
            rename_port(app, i);
            editing = -1;
            if (res & EDIT_SUBMIT) {
                ui.focus = 0;
                SDL_StopTextInput(ui.window);
            }
        } else if (editing == i && (res & EDIT_CANCEL)) {
            editing = -1;
            ui.focus = 0;
            SDL_StopTextInput(ui.window);
        }

        Uint64 fid = ui_id("port-family", i);
        ui_dropdown(fid, (SDL_FRect){ x + 12 + name_w + 12, y + 12, family_w, 40 }, family_info(port->family)->label, FONT_BODY, NULL, true);
        if (ui.popup == fid) {
            family_popup = fid;
            family_index = i;
        }

        float px = x + 12 + name_w + 12 + family_w + 12;
        float bw = 120;
        float path_w = w - (px - x) - bw - 12 - 44;
        char shown[PATH_LEN];
        path_shorten_home(shown, sizeof(shown), port->path);
        bool exists = path_is_file(port->path);
        SDL_FRect path_box = { px, y + 12, path_w, 40 };
        ui_sunken(path_box, COLOR_SUNKEN);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ px + 10, y + 12, path_w - 20, 40 }, shown, exists ? COLOR_TEXT : COLOR_ACCENT, ALIGN_LEFT);
        if (ui_button(ui_id("port-path", i), (SDL_FRect){ px + path_w + 8, y + 12, bw, 40 }, "Change", BUTTON_RAISED, ICON_NONE, false, true))
            dialog_open(app->window, DIALOG_SET_PORT_PATH, i, NULL);

        SDL_FRect x_btn = { x + w - 40, y + 18, 28, 28 };
        Uint64 xid = ui_id("port-remove", i);
        if (ui_clicked(xid, x_btn))
            remove = i;
        ui_icon(ICON_CLOSE, x_btn.x + 6, x_btn.y + 6, ui.hot == xid ? COLOR_ACCENT : COLOR_TEXT2);

        const FamilyInfo *info = family_info(port->family);
        char caps[256];
        int used = profiles_using(app, port->name);
        SDL_snprintf(caps, sizeof(caps), "%s%s%s%s · used by %d profile%s", exists ? "" : "executable missing · ",
                     info->savedir_flag ? "saves per profile" : "saves in port folder",
                     info->compat_count > 1 ? " · complevel" : "",
                     info->levelstat ? " · levelstat" : "", used, used == 1 ? "" : "s");
        ui_text(FONT_SMALL, (SDL_FRect){ x + 12, y + 60, w - 24, 20 }, caps, exists ? COLOR_TEXT3 : COLOR_ACCENT, ALIGN_LEFT);
        y += 88 + 8;
    }

    y += 8;
    float bw = 200;
    if (ui_button(ui_id("add-port", 0), (SDL_FRect){ x, y, bw, 40 }, "Add port", BUTTON_RAISED, ICON_PLUS, false, true))
        dialog_open(app->window, DIALOG_ADD_PORT, 0, NULL);
    if (ui_button(ui_id("detect-ports", 0), (SDL_FRect){ x + bw + 8, y, bw, 40 }, "Detect", BUTTON_RAISED, ICON_SEARCH, false, true)) {
        int found = portlist_detect(&app->config.ports);
        app_save_config(app);
        if (found)
            app_status(app, false, "Added %d port(s) from PATH", found);
        else
            app_status(app, false, "No new ports found in PATH");
    }
    y += 40 + 32;

    ui_caption((SDL_FRect){ x, y, w, 24 }, "Families", COLOR_TEXT2, ALIGN_LEFT);
    y += 32;
    static const char *const notes[] = {
        "GZDoom family: GZDoom, UZDoom, LZDoom. Saves go to the profile folder (-savedir), multiplayer hosting with -host.",
        "DSDA-Doom: saves in the profile folder (-save), -complevel, level statistics with -levelstat.",
        "Woof family: Woof!, Nugget Doom. Saves in the profile folder (-save), -complevel, -levelstat. Saves load from the game menu.",
        "Chocolate family: Chocolate Doom, Crispy Doom. Saves in the profile folder (-savedir).",
        "Generic: any other port. Only common flags are passed: -iwad, -file, -deh, -warp, -skill and game options.",
    };
    for (size_t i = 0; i < SDL_arraysize(notes); i++) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 40 }, notes[i], COLOR_TEXT3, 2, 20);
        y += 28;
    }
    y += 32;
    ui_scroll_end(&app->tab_scroll, area, y + off - area.y);

    if (family_popup) {
        const char *labels[FAMILY_COUNT];
        for (int i = 0; i < FAMILY_COUNT; i++)
            labels[i] = family_info((PortFamily)i)->label;
        int pick = ui_popup_list(family_popup, labels, NULL, FAMILY_COUNT, app->config.ports.items[family_index].family, FONT_BODY);
        if (pick >= 0) {
            app->config.ports.items[family_index].family = (PortFamily)pick;
            app_save_config(app);
            app->records_dirty = true;
        }
    }
    if (remove >= 0) {
        app->modal = MODAL_REMOVE_PORT;
        app->modal_index = remove;
    }
}
