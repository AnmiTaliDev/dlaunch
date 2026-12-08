#include "app.h"

#include "archive.h"
#include "fetch.h"
#include "idgames.h"

#define MAX_RESULTS 300
#define INDEX_MAX_AGE (7 * 24 * 3600)
#define ROW_H 52

typedef enum {
    JOB_NONE,
    JOB_INDEX,
    JOB_TEXT,
    JOB_ZIP
} JobKind;

static IdIndex index_data;
static bool index_tried;
static char query[128];
static int results[MAX_RESULTS];
static int result_count;
static bool searched;
static int selected = -1;

static StrList text_lines;
static int text_for = -1;

static Fetch fetch;
static JobKind job;
static int job_file = -1;
static int mirror;

static char message[300];
static bool message_error;
static ScrollState list_scroll;
static ScrollState text_scroll;

static void set_message(bool error, const char *fmt, const char *arg)
{
    SDL_snprintf(message, sizeof(message), fmt, arg);
    message_error = error;
}

static void cache_path(const App *app, char *dst, size_t size, const char *name)
{
    char dir[PATH_LEN];
    path_join(dir, sizeof(dir), app->config.data_dir, "idgames");
    path_join(dst, size, dir, name);
}

static void text_cache_path(const App *app, char *dst, size_t size, int file)
{
    char name[256];
    str_copy(name, sizeof(name), index_data.files[file].path);
    for (char *c = name; *c; c++)
        if (*c == '/')
            *c = '_';
    size_t len = SDL_strlen(name);
    if (len > 4)
        SDL_memcpy(name + len - 4, ".txt", 4);
    char texts[PATH_LEN];
    cache_path(app, texts, sizeof(texts), "texts");
    path_join(dst, size, texts, name);
}

static void download_dir(const App *app, char *dst, size_t size, int file)
{
    char stem[128];
    char dir[PATH_LEN];
    idgames_stem(stem, sizeof(stem), &index_data.files[file]);
    path_join(dir, sizeof(dir), app->config.data_dir, "downloads");
    path_join(dst, size, dir, stem);
}

static void remote_path(char *dst, size_t size, int file, const char *ext)
{
    str_copy(dst, size, index_data.files[file].path);
    size_t len = SDL_strlen(dst);
    if (len > 4 && ext)
        SDL_strlcpy(dst + len - 4, ext, size - (len - 4));
}

static bool start_job(App *app, JobKind kind, int file)
{
    char remote[256];
    char dest[PATH_LEN];
    if (kind == JOB_INDEX) {
        str_copy(remote, sizeof(remote), IDGAMES_INDEX);
        cache_path(app, dest, sizeof(dest), IDGAMES_INDEX);
    } else if (kind == JOB_TEXT) {
        remote_path(remote, sizeof(remote), file, ".txt");
        text_cache_path(app, dest, sizeof(dest), file);
    } else {
        char stem[128];
        char name[160];
        remote_path(remote, sizeof(remote), file, NULL);
        idgames_stem(stem, sizeof(stem), &index_data.files[file]);
        SDL_snprintf(name, sizeof(name), "%s.zip", stem);
        cache_path(app, dest, sizeof(dest), name);
    }
    char url[PATH_LEN];
    idgames_url(url, sizeof(url), mirror, remote);
    char error[256];
    if (!fetch_start(&fetch, url, dest, error, sizeof(error))) {
        set_message(true, "%s", error);
        return false;
    }
    job = kind;
    job_file = file;
    return true;
}

static void load_text(App *app, int file)
{
    strlist_clear(&text_lines);
    text_scroll.offset = 0;
    text_for = file;
    char path[PATH_LEN];
    text_cache_path(app, path, sizeof(path), file);
    size_t size = 0;
    char *data = file_read_all(path, &size);
    if (!data)
        return;
    char line[160];
    size_t n = 0;
    for (size_t i = 0; i <= size; i++) {
        unsigned char c = i < size ? (unsigned char)data[i] : '\n';
        if (c == '\n') {
            line[n] = '\0';
            strlist_push(&text_lines, line);
            n = 0;
        } else if (c == '\t') {
            do
                line[n++] = ' ';
            while (n % 8 != 0 && n + 1 < sizeof(line));
        } else if (c != '\r' && n + 1 < sizeof(line)) {
            line[n++] = (c >= 32 && c < 127) ? (char)c : '?';
        }
        if (n + 1 >= sizeof(line))
            n = sizeof(line) - 2;
    }
    SDL_free(data);
}

static void want_text(App *app)
{
    if (selected < 0 || text_for == selected)
        return;
    char path[PATH_LEN];
    text_cache_path(app, path, sizeof(path), selected);
    if (path_is_file(path)) {
        load_text(app, selected);
        return;
    }
    if (job == JOB_NONE) {
        mirror = 0;
        if (start_job(app, JOB_TEXT, selected)) {
            strlist_clear(&text_lines);
            text_for = -1;
        }
    }
}

static void load_index(App *app)
{
    char path[PATH_LEN];
    cache_path(app, path, sizeof(path), IDGAMES_INDEX);
    if (!idgames_load(&index_data, path)) {
        set_message(true, "Cannot read the file list: %s", SDL_GetError());
        return;
    }
    char count[32];
    SDL_snprintf(count, sizeof(count), "%d", index_data.count);
    set_message(false, "%s files in the archive", count);
}

static void ensure_index(App *app, bool refresh)
{
    char path[PATH_LEN];
    cache_path(app, path, sizeof(path), IDGAMES_INDEX);
    bool fresh = path_is_file(path) && time_now() - path_mtime(path) < INDEX_MAX_AGE;
    if (!refresh && (fresh || (path_is_file(path) && job != JOB_NONE))) {
        load_index(app);
        return;
    }
    if (job != JOB_NONE)
        return;
    mirror = 0;
    if (start_job(app, JOB_INDEX, -1))
        set_message(false, "%s", "Downloading the file list");
}

static void unpack(App *app, int file)
{
    char stem[128];
    char name[160];
    char zip[PATH_LEN];
    char dir[PATH_LEN];
    idgames_stem(stem, sizeof(stem), &index_data.files[file]);
    SDL_snprintf(name, sizeof(name), "%s.zip", stem);
    cache_path(app, zip, sizeof(zip), name);
    download_dir(app, dir, sizeof(dir), file);
    StrList files = { 0 };
    char error[256];
    bool ok = zip_extract(zip, dir, &files, error, sizeof(error));
    SDL_RemovePath(zip);
    if (ok)
        set_message(false, "Downloaded %s", stem);
    else
        set_message(true, "%s", error);
    strlist_clear(&files);
}

static void finish_job(App *app, FetchState state, const char *error)
{
    JobKind kind = job;
    int file = job_file;
    job = JOB_NONE;
    job_file = -1;
    if (state == FETCH_FAILED) {
        if (mirror + 1 < idgames_mirror_count()) {
            mirror++;
            start_job(app, kind, file);
            return;
        }
        if (kind == JOB_TEXT) {
            text_for = file;
            strlist_clear(&text_lines);
            strlist_push(&text_lines, "No description is available for this file.");
        } else {
            set_message(true, "%s", error);
        }
        return;
    }
    if (kind == JOB_INDEX)
        load_index(app);
    else if (kind == JOB_TEXT && file == selected)
        load_text(app, file);
    else if (kind == JOB_ZIP)
        unpack(app, file);
}

void view_idgames_poll(App *app)
{
    if (job == JOB_NONE)
        return;
    char error[256] = "";
    FetchState state = fetch_poll(&fetch, error, sizeof(error));
    if (state == FETCH_DONE || state == FETCH_FAILED)
        finish_job(app, state, error);
    if (job == JOB_NONE)
        want_text(app);
}

bool view_idgames_busy(void)
{
    return job != JOB_NONE;
}

void view_idgames_shutdown(void)
{
    fetch_cancel(&fetch);
    job = JOB_NONE;
    idgames_free(&index_data);
    strlist_clear(&text_lines);
}

static void collect_mods(const char *dir, StrList *out)
{
    StrList names = { 0 };
    dir_list(dir, &names);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < names.count; i++) {
            const char *n = names.items[i];
            bool patch = str_ends_with_ci(n, ".deh") || str_ends_with_ci(n, ".bex");
            if (!is_mod_file(n) || patch != (pass == 1))
                continue;
            char path[PATH_LEN];
            path_join(path, sizeof(path), dir, n);
            strlist_push(out, path);
        }
    }
    strlist_clear(&names);
}

static void draw_details(App *app, SDL_FRect r)
{
    ui_fill(r, COLOR_PANEL);
    float x = r.x + 20;
    float w = r.w - 40;
    float y = r.y + 20;
    if (selected < 0) {
        ui_text_wrapped(FONT_BODY, (SDL_FRect){ x, y, w, 60 },
                        "Search the idgames archive by file name or folder, for example scythe or megawads.", COLOR_TEXT3, 3, 20);
        return;
    }
    const IdFile *f = &index_data.files[selected];
    char stem[128];
    idgames_stem(stem, sizeof(stem), f);
    ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ x, y, w, 32 }, stem, COLOR_TEXT, ALIGN_LEFT);
    y += 36;
    char size[32];
    char meta[300];
    format_size(size, sizeof(size), f->size);
    SDL_snprintf(meta, sizeof(meta), "%s · %s · %s", f->path, size, f->date);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 18 }, meta, COLOR_TEXT2, ALIGN_LEFT);
    y += 30;

    char dir[PATH_LEN];
    download_dir(app, dir, sizeof(dir), selected);
    StrList mods = { 0 };
    collect_mods(dir, &mods);
    bool downloading = job == JOB_ZIP && job_file == selected;
    Profile *p = app_profile(app);
    if (downloading) {
        int64_t got = fetch_received(&fetch);
        float t = f->size > 0 ? SDL_clamp((float)got / (float)f->size, 0.0f, 1.0f) : 0.0f;
        SDL_FRect bar = { x, y, w - 128, 40 };
        ui_sunken(bar, COLOR_SUNKEN);
        ui_fill((SDL_FRect){ bar.x + 2, bar.y + 2, (bar.w - 4) * t, bar.h - 4 }, COLOR_ACCENT_DARK);
        char done[32];
        char progress[96];
        format_size(done, sizeof(done), got);
        SDL_snprintf(progress, sizeof(progress), "%s of %s", done, size);
        ui_text(FONT_MONO_SMALL, bar, progress, COLOR_TEXT, ALIGN_CENTER);
        if (ui_button(ui_id("idg-cancel", 0), (SDL_FRect){ x + w - 120, y, 120, 40 }, "Cancel", BUTTON_RAISED, ICON_NONE, false, true)) {
            fetch_cancel(&fetch);
            job = JOB_NONE;
            set_message(false, "%s", "Download cancelled");
        }
    } else if (mods.count > 0) {
        if (ui_button(ui_id("idg-add", 0), (SDL_FRect){ x, y, w - 188, 40 }, "Add to profile", BUTTON_PRIMARY, ICON_PLUS, false, p != NULL)) {
            app_add_mod_paths(app, &mods);
            char added[256];
            SDL_snprintf(added, sizeof(added), "%s to %s", stem, p->name);
            set_message(false, "Added %s", added);
        }
        if (ui_button(ui_id("idg-folder", 0), (SDL_FRect){ x + w - 180, y, 180, 40 }, "Open folder", BUTTON_RAISED, ICON_FOLDER, false, true))
            app_open_folder(app, dir);
    } else {
        bool busy = job != JOB_NONE && job != JOB_TEXT;
        if (ui_button(ui_id("idg-download", 0), (SDL_FRect){ x, y, 200, 40 }, "Download", BUTTON_PRIMARY, ICON_NONE, false, !busy)) {
            if (job == JOB_TEXT) {
                fetch_cancel(&fetch);
                job = JOB_NONE;
                text_for = -1;
            }
            mirror = 0;
            start_job(app, JOB_ZIP, selected);
        }
    }
    strlist_clear(&mods);
    y += 56;

    SDL_FRect view = { r.x + 12, y, r.w - 24, r.y + r.h - y - 12 };
    ui_sunken(view, COLOR_SUNKEN);
    float off = ui_scroll_begin(ui_id("idg-text", 0), &text_scroll, view);
    float line_h = 18;
    if (text_for != selected) {
        ui_text(FONT_SMALL, (SDL_FRect){ view.x + 16, view.y + 12, view.w - 32, line_h }, "Loading the description", COLOR_TEXT3, ALIGN_LEFT);
    } else {
        int first = SDL_max(0, (int)(off / line_h));
        int last = SDL_min(text_lines.count, (int)((off + view.h) / line_h) + 1);
        for (int i = first; i < last; i++)
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ view.x + 12, view.y + 12 + (float)i * line_h - off, view.w - 24, line_h },
                    text_lines.items[i], COLOR_TEXT2, ALIGN_LEFT);
    }
    ui_scroll_end(&text_scroll, view, (float)text_lines.count * line_h + 24);
}

static void draw_results(SDL_FRect r)
{
    ui_fill(r, COLOR_BG);
    float off = ui_scroll_begin(ui_id("idg-list", 0), &list_scroll, r);
    if (result_count == 0) {
        const char *hint = searched ? "Nothing found" : (index_data.count > 0 ? "Type a name and press Enter" : "");
        ui_text(FONT_BODY, (SDL_FRect){ r.x + 16, r.y + 16 - off, r.w - 32, 24 }, hint, COLOR_TEXT3, ALIGN_LEFT);
    }
    int first = SDL_max(0, (int)(off / ROW_H));
    int last = SDL_min(result_count, (int)((off + r.h) / ROW_H) + 1);
    for (int i = first; i < last; i++) {
        const IdFile *f = &index_data.files[results[i]];
        SDL_FRect row = { r.x, r.y + (float)i * ROW_H - off, r.w - 8, ROW_H - 4 };
        Uint64 id = ui_id("idg-row", i);
        bool clicked = ui_clicked(id, row);
        bool sel = results[i] == selected;
        ui_fill(row, sel ? COLOR_SELECTED : (ui.hot == id ? COLOR_RAISED : COLOR_PANEL));
        if (sel)
            ui_fill((SDL_FRect){ row.x, row.y, 3, row.h }, COLOR_ACCENT);
        char stem[128];
        char size[32];
        char dir[220];
        char meta[300];
        idgames_stem(stem, sizeof(stem), f);
        format_size(size, sizeof(size), f->size);
        path_dirname(dir, sizeof(dir), f->path);
        SDL_snprintf(meta, sizeof(meta), "%s · %s · %s", dir, size, f->date);
        ui_text(FONT_MONO, (SDL_FRect){ row.x + 14, row.y + 4, row.w - 28, 20 }, stem, COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ row.x + 14, row.y + 26, row.w - 28, 16 }, meta, COLOR_TEXT3, ALIGN_LEFT);
        if (clicked) {
            selected = results[i];
            text_scroll.offset = 0;
        }
    }
    ui_scroll_end(&list_scroll, r, (float)result_count * ROW_H);
}

void view_idgames(App *app, SDL_FRect area)
{
    if (!index_tried) {
        index_tried = true;
        ensure_index(app, false);
    }
    float x = area.x + 24;
    float w = area.w - 48;
    float y = area.y + 20;

    bool ready = index_data.count > 0;
    int res = ui_text_input(ui_id("idg-query", 0), (SDL_FRect){ x, y, w - 360, 40 }, query, sizeof(query),
                            ready ? "Search idgames" : "Waiting for the file list", FONT_BODY, ICON_SEARCH);
    bool search = ui_button(ui_id("idg-search", 0), (SDL_FRect){ x + w - 352, y, 120, 40 }, "Search", BUTTON_RAISED, ICON_NONE, false, ready);
    if (ready && (search || (res & EDIT_SUBMIT))) {
        result_count = idgames_search(&index_data, query, results, MAX_RESULTS);
        searched = true;
        list_scroll.offset = 0;
    }
    bool refreshing = job == JOB_INDEX;
    if (ui_button(ui_id("idg-refresh", 0), (SDL_FRect){ x + w - 224, y, 224, 40 }, "Update file list", BUTTON_RAISED, ICON_NONE, false,
                  job == JOB_NONE))
        ensure_index(app, true);
    y += 48;
    const char *status = refreshing ? "Downloading the file list" : message;
    ui_text(FONT_SMALL, (SDL_FRect){ x, y, w, 20 }, status, message_error && !refreshing ? COLOR_ACCENT : COLOR_TEXT3, ALIGN_LEFT);
    y += 28;

    float list_w = SDL_floorf(w * 0.48f);
    SDL_FRect list = { x, y, list_w, area.y + area.h - y - 20 };
    SDL_FRect details = { x + list_w + 16, y, w - list_w - 16, list.h };
    draw_results(list);
    draw_details(app, details);
    want_text(app);
}
