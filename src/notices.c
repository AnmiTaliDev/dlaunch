#include "notices.h"

#include "font.h"

typedef struct {
    const char *name;
    const char *use;
    const char *license;
    const char *copyright;
    const char *file;
} Notice;

static const Notice notices[] = {
    { "SDL", "Windowing, rendering and input", "zlib", "Copyright 1997-2026 Sam Lantinga", "SDL3.txt" },
    { "SDL_ttf", "Text rendering", "zlib", "Copyright 1997-2025 Sam Lantinga", "SDL3_ttf.txt" },
    { "FreeType", "Font rasterizer used by SDL_ttf", "FreeType License", "Copyright 1996-2002, 2006 David Turner, Robert Wilhelm, Werner Lemberg",
      "FreeType-FTL.txt" },
    { "HarfBuzz", "Text shaping used by SDL_ttf", "Old MIT", "Copyright 2010-2022 Google, Inc. and other contributors", "HarfBuzz.txt" },
    { "IBM Plex Sans", "Interface font", "SIL OFL 1.1", "Copyright 2017 IBM Corp. with Reserved Font Name \"Plex\"", "OFL-IBMPlexSans.txt" },
    { "JetBrains Mono", "Monospace font", "SIL OFL 1.1", "Copyright 2020 The JetBrains Mono Project Authors", "OFL-JetBrainsMono.txt" },
    { "Pixelify Sans", "Display font", "SIL OFL 1.1", "Copyright 2021 The Pixelify Sans Project Authors", "OFL-PixelifySans.txt" },
};

static StrList lines;
static char *loaded;
static int loaded_index = -1;
static ScrollState text_scroll;

static void open_notice(App *app, int index)
{
    strlist_clear(&lines);
    SDL_free(loaded);
    loaded = NULL;
    char dir[PATH_LEN];
    char path[PATH_LEN];
    path_join(dir, sizeof(dir), fonts_dir(), "../licenses");
    path_join(path, sizeof(path), dir, notices[index].file);
    size_t size = 0;
    loaded = file_read_all(path, &size);
    if (loaded) {
        char *start = loaded;
        for (char *c = loaded;; c++) {
            if (*c == '\r') {
                *c = ' ';
            } else if (*c == '\t') {
                *c = ' ';
            } else if (*c == '\n' || *c == '\0') {
                bool last = *c == '\0';
                *c = '\0';
                strlist_push(&lines, start);
                start = c + 1;
                if (last)
                    break;
            }
        }
    } else {
        strlist_push(&lines, "The license file was not found. Reinstall dlaunch or see the licenses folder in the source tree.");
    }
    loaded_index = index;
    text_scroll.offset = 0;
    app->notice_open = true;
    app->notice_index = index;
}

float notices_list(App *app, float x, float y, float w)
{
    for (int i = 0; i < (int)SDL_arraysize(notices); i++) {
        SDL_FRect row = { x, y, w, 56 };
        ui_fill(row, COLOR_PANEL);
        ui_text(FONT_BODY, (SDL_FRect){ x + 14, y + 8, w - 360, 20 }, notices[i].name, COLOR_TEXT, ALIGN_LEFT);
        ui_text(FONT_SMALL, (SDL_FRect){ x + 14, y + 32, w - 160, 16 }, notices[i].copyright, COLOR_TEXT3, ALIGN_LEFT);
        ui_text(FONT_SMALL, (SDL_FRect){ x + 200, y + 10, w - 360, 16 }, notices[i].use, COLOR_TEXT3, ALIGN_LEFT);
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ x + w - 280, y + 8, 160, 20 }, notices[i].license, COLOR_TEXT2, ALIGN_RIGHT);
        if (ui_button(ui_id("notice-view", i), (SDL_FRect){ x + w - 104, y + 8, 92, 40 }, "View", BUTTON_RAISED, ICON_NONE, false, true))
            open_notice(app, i);
        y += 56 + 4;
    }
    return y;
}

void notices_view(App *app, SDL_FRect area)
{
    float w = SDL_min(area.w - 64, 800.0f);
    float x = area.x + (area.w - w) / 2;
    const Notice *n = &notices[loaded_index];
    float y = area.y + 24;

    if (ui_button(ui_id("notice-back", 0), (SDL_FRect){ x, y, 100, 40 }, "Back", BUTTON_RAISED, ICON_NONE, false, true) || ui.key_escape)
        app->notice_open = false;
    ui_text(FONT_PIXEL_LARGE, (SDL_FRect){ x + 116, y, w - 116, 40 }, n->name, COLOR_TEXT, ALIGN_LEFT);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ x, y, w, 40 }, n->license, COLOR_TEXT3, ALIGN_RIGHT);
    y += 56;

    SDL_FRect view = { x, y, w, area.y + area.h - y - 24 };
    ui_sunken(view, COLOR_SUNKEN);
    float off = ui_scroll_begin(ui_id("notice-text", 0), &text_scroll, view);
    float line_h = 18;
    int first = SDL_max(0, (int)(off / line_h));
    int last = SDL_min(lines.count, (int)((off + view.h) / line_h) + 1);
    for (int i = first; i < last; i++)
        ui_text(FONT_MONO_SMALL, (SDL_FRect){ view.x + 16, view.y + 12 + i * line_h - off, view.w - 32, line_h }, lines.items[i], COLOR_TEXT2,
                ALIGN_LEFT);
    ui_scroll_end(&text_scroll, view, lines.count * line_h + 24);
}
