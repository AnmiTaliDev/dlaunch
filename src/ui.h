#ifndef DLAUNCH_UI_H
#define DLAUNCH_UI_H

#include "font.h"

#include <SDL3/SDL.h>

#define COLOR_BG ((SDL_Color){ 0x18, 0x15, 0x12, 0xFF })
#define COLOR_PANEL ((SDL_Color){ 0x21, 0x1D, 0x18, 0xFF })
#define COLOR_BAR ((SDL_Color){ 0x2A, 0x25, 0x1F, 0xFF })
#define COLOR_RAISED ((SDL_Color){ 0x2F, 0x29, 0x22, 0xFF })
#define COLOR_RAISED_HOVER ((SDL_Color){ 0x37, 0x30, 0x28, 0xFF })
#define COLOR_SUNKEN ((SDL_Color){ 0x14, 0x11, 0x0E, 0xFF })
#define COLOR_SELECTED ((SDL_Color){ 0x3A, 0x30, 0x27, 0xFF })
#define COLOR_LIGHT ((SDL_Color){ 0x4D, 0x43, 0x37, 0xFF })
#define COLOR_SHADOW ((SDL_Color){ 0x0E, 0x0C, 0x0A, 0xFF })
#define COLOR_TEXT ((SDL_Color){ 0xEA, 0xDF, 0xCB, 0xFF })
#define COLOR_TEXT2 ((SDL_Color){ 0xBD, 0xB1, 0x9B, 0xFF })
#define COLOR_TEXT3 ((SDL_Color){ 0x9A, 0x8E, 0x7A, 0xFF })
#define COLOR_ACCENT ((SDL_Color){ 0xC8, 0x28, 0x1E, 0xFF })
#define COLOR_ACCENT_LIGHT ((SDL_Color){ 0xE8, 0x4F, 0x40, 0xFF })
#define COLOR_ACCENT_DARK ((SDL_Color){ 0x6E, 0x12, 0x0E, 0xFF })
#define COLOR_ON_ACCENT ((SDL_Color){ 0xF6, 0xEC, 0xDA, 0xFF })
#define COLOR_TRANSPARENT ((SDL_Color){ 0, 0, 0, 0 })

typedef enum {
    LAYER_BASE,
    LAYER_POPUP,
    LAYER_MODAL
} UiLayer;

typedef enum {
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT
} UiAlign;

typedef enum {
    BUTTON_RAISED,
    BUTTON_FLAT,
    BUTTON_PRIMARY,
    BUTTON_TAB
} ButtonStyle;

typedef enum {
    ICON_NONE,
    ICON_SEARCH,
    ICON_PLUS,
    ICON_CHEVRON,
    ICON_GRIP,
    ICON_COPY,
    ICON_PLAY,
    ICON_CLOSE,
    ICON_FOLDER,
    ICON_MINIMIZE,
    ICON_MAXIMIZE,
    ICON_RESTORE,
    ICON_STAR
} IconKind;

enum {
    EDIT_CHANGED = 1,
    EDIT_SUBMIT = 2,
    EDIT_CANCEL = 4,
    EDIT_BLUR = 8
};

typedef struct {
    float offset;
    float content;
} ScrollState;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    float scale;
    float width;
    float height;

    float mx;
    float my;
    bool mouse_down;
    bool mouse_pressed;
    bool mouse_released;
    bool right_pressed;
    float wheel;

    char typed[128];
    bool key_backspace;
    bool key_delete;
    bool key_left;
    bool key_right;
    bool key_home;
    bool key_end;
    bool key_enter;
    bool key_escape;
    bool key_up;
    bool key_down;
    bool key_select_all;
    bool key_copy;
    bool key_cut;
    bool key_paste;
    bool shift;
    bool ctrl;

    Uint64 hot;
    Uint64 active;
    Uint64 focus;
    bool focus_seen;
    int cursor;
    int anchor;
    float edit_scroll;
    Uint64 caret_ticks;

    Uint64 popup;
    SDL_FRect popup_anchor;
    ScrollState popup_scroll;
    bool modal;
    UiLayer layer;
    UiLayer input_layer;

    SDL_FRect clips[16];
    int clip_depth;

    bool redraw;
    SDL_SystemCursor want_cursor;
    SDL_SystemCursor current_cursor;
    SDL_Cursor *cursors[SDL_SYSTEM_CURSOR_COUNT];
} Ui;

extern Ui ui;

void ui_init(SDL_Window *window, SDL_Renderer *renderer);
void ui_shutdown(void);
void ui_update_metrics(void);
bool ui_handle_event(const SDL_Event *ev);
void ui_begin_frame(void);
void ui_end_frame(void);
bool ui_wants_caret_blink(void);

Uint64 ui_id(const char *name, int index);

void ui_fill(SDL_FRect r, SDL_Color c);
void ui_image(SDL_Texture *texture, SDL_FRect r);
void ui_frame(SDL_FRect r, float width, SDL_Color top_left, SDL_Color bottom_right);
void ui_raised(SDL_FRect r, SDL_Color fill);
void ui_sunken(SDL_FRect r, SDL_Color fill);
void ui_outline(SDL_FRect r, float width, SDL_Color c);
void ui_icon(IconKind icon, float x, float y, SDL_Color c);
void ui_text(FontId font, SDL_FRect r, const char *text, SDL_Color c, UiAlign align);
float ui_text_width(FontId font, const char *text);
void ui_caption(SDL_FRect r, const char *text, SDL_Color c, UiAlign align);
void ui_text_wrapped(FontId font, SDL_FRect r, const char *text, SDL_Color c, int max_lines, float line_h);

void ui_push_clip(SDL_FRect r);
void ui_pop_clip(void);
bool ui_hover(SDL_FRect r);
bool ui_clicked(Uint64 id, SDL_FRect r);

bool ui_button(Uint64 id, SDL_FRect r, const char *label, ButtonStyle style, IconKind icon, bool selected, bool enabled);
bool ui_toggle_card(Uint64 id, SDL_FRect r, const char *label, const char *sub, bool selected, bool enabled);
void ui_check_box_draw(SDL_FRect r, bool value);
bool ui_checkbox(Uint64 id, SDL_FRect r, bool *value);
int ui_text_input(Uint64 id, SDL_FRect r, char *buf, size_t size, const char *placeholder, FontId font, IconKind icon);
void ui_focus(Uint64 id, const char *buf);

bool ui_dropdown(Uint64 id, SDL_FRect r, const char *text, FontId font, const char *suffix, bool enabled);
int ui_popup_list(Uint64 id, const char *const *labels, const char *const *subs, int count, int selected, FontId font);
void ui_close_popup(void);

float ui_scroll_begin(Uint64 id, ScrollState *s, SDL_FRect view);
void ui_scroll_end(ScrollState *s, SDL_FRect view, float content);

SDL_FRect ui_modal_begin(float w, float h);
void ui_modal_end(void);

#endif
