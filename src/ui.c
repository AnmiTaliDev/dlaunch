#include "ui.h"
#include "util.h"

Ui ui;

static float point_to_logical = 1.0f;
static bool popup_seen;
static bool popup_opened;

void ui_init(SDL_Window *window, SDL_Renderer *renderer)
{
    SDL_zero(ui);
    ui.window = window;
    ui.renderer = renderer;
    ui.current_cursor = SDL_SYSTEM_CURSOR_DEFAULT;
    ui.want_cursor = SDL_SYSTEM_CURSOR_DEFAULT;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    ui_update_metrics();
}

void ui_shutdown(void)
{
    for (int i = 0; i < SDL_SYSTEM_CURSOR_COUNT; i++)
        if (ui.cursors[i])
            SDL_DestroyCursor(ui.cursors[i]);
    if (ui.focus)
        SDL_StopTextInput(ui.window);
}

void ui_update_metrics(void)
{
    float scale = SDL_GetWindowDisplayScale(ui.window);
    if (scale <= 0.0f)
        scale = 1.0f;
    float density = SDL_GetWindowPixelDensity(ui.window);
    if (density <= 0.0f)
        density = 1.0f;
    int pw = 0;
    int ph = 0;
    SDL_GetWindowSizeInPixels(ui.window, &pw, &ph);
    ui.scale = scale;
    ui.width = (float)pw / scale;
    ui.height = (float)ph / scale;
    point_to_logical = density / scale;
}

bool ui_handle_event(const SDL_Event *ev)
{
    switch (ev->type) {
    case SDL_EVENT_MOUSE_MOTION:
        ui.mx = ev->motion.x * point_to_logical;
        ui.my = ev->motion.y * point_to_logical;
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        ui.mx = ev->button.x * point_to_logical;
        ui.my = ev->button.y * point_to_logical;
        if (ev->button.button == SDL_BUTTON_LEFT) {
            ui.mouse_down = true;
            ui.mouse_pressed = true;
        } else if (ev->button.button == SDL_BUTTON_RIGHT) {
            ui.right_pressed = true;
        }
        return true;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        ui.mx = ev->button.x * point_to_logical;
        ui.my = ev->button.y * point_to_logical;
        if (ev->button.button == SDL_BUTTON_LEFT) {
            ui.mouse_down = false;
            ui.mouse_released = true;
        }
        return true;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        ui.mx = -1000;
        ui.my = -1000;
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        ui.wheel += ev->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -ev->wheel.y : ev->wheel.y;
        return true;
    case SDL_EVENT_TEXT_INPUT:
        SDL_strlcat(ui.typed, ev->text.text, sizeof(ui.typed));
        return true;
    case SDL_EVENT_KEY_DOWN: {
        SDL_Keymod mod = ev->key.mod;
        bool ctrl = (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
        ui.shift = (mod & SDL_KMOD_SHIFT) != 0;
        ui.ctrl = ctrl;
        switch (ev->key.key) {
        case SDLK_BACKSPACE: ui.key_backspace = true; break;
        case SDLK_DELETE: ui.key_delete = true; break;
        case SDLK_LEFT: ui.key_left = true; break;
        case SDLK_RIGHT: ui.key_right = true; break;
        case SDLK_UP: ui.key_up = true; break;
        case SDLK_DOWN: ui.key_down = true; break;
        case SDLK_HOME: ui.key_home = true; break;
        case SDLK_END: ui.key_end = true; break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER: ui.key_enter = true; break;
        case SDLK_ESCAPE: ui.key_escape = true; break;
        case SDLK_A: if (ctrl) ui.key_select_all = true; break;
        case SDLK_C: if (ctrl) ui.key_copy = true; break;
        case SDLK_X: if (ctrl) ui.key_cut = true; break;
        case SDLK_V: if (ctrl) ui.key_paste = true; break;
        default: break;
        }
        return true;
    }
    case SDL_EVENT_KEY_UP:
        ui.shift = (ev->key.mod & SDL_KMOD_SHIFT) != 0;
        ui.ctrl = (ev->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
        return false;
    default:
        return false;
    }
}

void ui_begin_frame(void)
{
    ui.hot = 0;
    ui.focus_seen = false;
    popup_seen = false;
    ui.want_cursor = SDL_SYSTEM_CURSOR_DEFAULT;
    ui.input_layer = ui.modal ? LAYER_MODAL : (ui.popup ? LAYER_POPUP : LAYER_BASE);
    ui.layer = LAYER_BASE;
    ui.clip_depth = 0;
    ui.redraw = false;
    SDL_SetRenderClipRect(ui.renderer, NULL);
}

void ui_end_frame(void)
{
    if (ui.focus && !ui.focus_seen) {
        ui.focus = 0;
        SDL_StopTextInput(ui.window);
    }
    if (ui.popup && !popup_seen) {
        ui.popup = 0;
        ui.redraw = true;
    }
    if (ui.mouse_released)
        ui.active = 0;
    popup_opened = false;
    ui.mouse_pressed = false;
    ui.mouse_released = false;
    ui.right_pressed = false;
    ui.wheel = 0;
    ui.typed[0] = '\0';
    ui.key_backspace = ui.key_delete = ui.key_left = ui.key_right = false;
    ui.key_home = ui.key_end = ui.key_enter = ui.key_escape = false;
    ui.key_up = ui.key_down = false;
    ui.key_select_all = ui.key_copy = ui.key_cut = ui.key_paste = false;

    if (ui.want_cursor != ui.current_cursor) {
        if (!ui.cursors[ui.want_cursor])
            ui.cursors[ui.want_cursor] = SDL_CreateSystemCursor(ui.want_cursor);
        if (ui.cursors[ui.want_cursor])
            SDL_SetCursor(ui.cursors[ui.want_cursor]);
        ui.current_cursor = ui.want_cursor;
    }
    text_cache_end_frame();
}

bool ui_wants_caret_blink(void)
{
    return ui.focus != 0;
}

Uint64 ui_id(const char *name, int index)
{
    Uint64 h = 1469598103934665603ULL;
    for (const char *p = name; *p; p++) {
        h ^= (unsigned char)*p;
        h *= 1099511628211ULL;
    }
    h ^= (Uint64)(Uint32)index;
    h *= 1099511628211ULL;
    return h ? h : 1;
}

static SDL_FRect to_pixels(SDL_FRect r)
{
    float x0 = SDL_roundf(r.x * ui.scale);
    float y0 = SDL_roundf(r.y * ui.scale);
    float x1 = SDL_roundf((r.x + r.w) * ui.scale);
    float y1 = SDL_roundf((r.y + r.h) * ui.scale);
    return (SDL_FRect){ x0, y0, x1 - x0, y1 - y0 };
}

void ui_fill(SDL_FRect r, SDL_Color c)
{
    if (c.a == 0 || r.w <= 0 || r.h <= 0)
        return;
    SDL_FRect p = to_pixels(r);
    SDL_SetRenderDrawColor(ui.renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ui.renderer, &p);
}

void ui_image(SDL_Texture *texture, SDL_FRect r)
{
    float tw = 0;
    float th = 0;
    if (!texture || !SDL_GetTextureSize(texture, &tw, &th) || tw <= 0 || th <= 0 || r.w <= 0 || r.h <= 0)
        return;
    float k = SDL_min(r.w / tw, r.h / th);
    SDL_FRect fit = { r.x + (r.w - tw * k) / 2, r.y + (r.h - th * k) / 2, tw * k, th * k };
    SDL_FRect p = to_pixels(fit);
    SDL_RenderTexture(ui.renderer, texture, NULL, &p);
}

void ui_frame(SDL_FRect r, float width, SDL_Color top_left, SDL_Color bottom_right)
{
    ui_fill((SDL_FRect){ r.x, r.y, r.w, width }, top_left);
    ui_fill((SDL_FRect){ r.x, r.y, width, r.h }, top_left);
    ui_fill((SDL_FRect){ r.x, r.y + r.h - width, r.w, width }, bottom_right);
    ui_fill((SDL_FRect){ r.x + r.w - width, r.y, width, r.h }, bottom_right);
}

void ui_raised(SDL_FRect r, SDL_Color fill)
{
    ui_fill(r, fill);
    ui_frame(r, 2, COLOR_LIGHT, COLOR_SHADOW);
}

void ui_sunken(SDL_FRect r, SDL_Color fill)
{
    ui_fill(r, fill);
    ui_frame(r, 2, COLOR_SHADOW, COLOR_LIGHT);
}

void ui_outline(SDL_FRect r, float width, SDL_Color c)
{
    ui_frame(r, width, c, c);
}

static void px(float x, float y, float w, float h, SDL_Color c)
{
    ui_fill((SDL_FRect){ x, y, w, h }, c);
}

void ui_icon(IconKind icon, float x, float y, SDL_Color c)
{
    switch (icon) {
    case ICON_NONE:
        break;
    case ICON_SEARCH:
        px(x + 4, y + 2, 5, 2, c);
        px(x + 4, y + 10, 5, 2, c);
        px(x + 2, y + 4, 2, 5, c);
        px(x + 10, y + 4, 2, 5, c);
        px(x + 3, y + 3, 2, 2, c);
        px(x + 8, y + 3, 2, 2, c);
        px(x + 3, y + 8, 2, 2, c);
        px(x + 8, y + 8, 2, 2, c);
        for (int i = 0; i < 3; i++)
            px(x + 11 + i, y + 11 + i, 2, 2, c);
        break;
    case ICON_PLUS:
        px(x + 7, y + 3, 2, 10, c);
        px(x + 3, y + 7, 10, 2, c);
        break;
    case ICON_CHEVRON:
        for (int i = 0; i < 4; i++) {
            px(x + 3 + i, y + 5 + i, 2, 2, c);
            px(x + 11 - i, y + 5 + i, 2, 2, c);
        }
        break;
    case ICON_GRIP:
        for (int row = 0; row < 3; row++) {
            px(x + 5, y + 3 + row * 4, 2, 2, c);
            px(x + 9, y + 3 + row * 4, 2, 2, c);
        }
        break;
    case ICON_COPY:
        ui_outline((SDL_FRect){ x + 6, y + 6, 8, 8 }, 2, c);
        px(x + 2, y + 2, 8, 2, c);
        px(x + 2, y + 2, 2, 8, c);
        px(x + 2, y + 8, 4, 2, c);
        break;
    case ICON_PLAY: {
        SDL_FColor fc = { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f };
        SDL_Vertex v[3] = {
            { { (x + 4) * ui.scale, (y + 2) * ui.scale }, fc, { 0, 0 } },
            { { (x + 4) * ui.scale, (y + 14) * ui.scale }, fc, { 0, 0 } },
            { { (x + 13) * ui.scale, (y + 8) * ui.scale }, fc, { 0, 0 } },
        };
        SDL_RenderGeometry(ui.renderer, NULL, v, 3, NULL, 0);
        break;
    }
    case ICON_CLOSE:
        for (int i = 0; i < 9; i++) {
            px(x + 3 + i, y + 3 + i, 2, 2, c);
            px(x + 11 - i, y + 3 + i, 2, 2, c);
        }
        break;
    case ICON_FOLDER:
        px(x + 2, y + 3, 5, 2, c);
        px(x + 2, y + 3, 2, 10, c);
        px(x + 2, y + 11, 12, 2, c);
        px(x + 12, y + 5, 2, 8, c);
        px(x + 6, y + 5, 8, 2, c);
        break;
    case ICON_STAR: {
        SDL_FColor fc = { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f };
        SDL_Vertex v[30];
        float cx = x + 8;
        float cy = y + 8.6f;
        for (int i = 0; i < 10; i++) {
            float radius_a = i % 2 == 0 ? 7.0f : 3.0f;
            float radius_b = (i + 1) % 2 == 0 ? 7.0f : 3.0f;
            float angle_a = -1.5707964f + (float)i * 0.62831855f;
            float angle_b = -1.5707964f + (float)(i + 1) * 0.62831855f;
            v[i * 3] = (SDL_Vertex){ { cx * ui.scale, cy * ui.scale }, fc, { 0, 0 } };
            v[i * 3 + 1] = (SDL_Vertex){ { (cx + SDL_cosf(angle_a) * radius_a) * ui.scale, (cy + SDL_sinf(angle_a) * radius_a) * ui.scale }, fc, { 0, 0 } };
            v[i * 3 + 2] = (SDL_Vertex){ { (cx + SDL_cosf(angle_b) * radius_b) * ui.scale, (cy + SDL_sinf(angle_b) * radius_b) * ui.scale }, fc, { 0, 0 } };
        }
        SDL_RenderGeometry(ui.renderer, NULL, v, 30, NULL, 0);
        break;
    }
    case ICON_MINIMIZE:
        px(x + 3, y + 11, 10, 2, c);
        break;
    case ICON_MAXIMIZE:
        px(x + 3, y + 3, 10, 2, c);
        px(x + 3, y + 11, 10, 2, c);
        px(x + 3, y + 3, 2, 10, c);
        px(x + 11, y + 3, 2, 10, c);
        break;
    case ICON_RESTORE:
        px(x + 3, y + 6, 7, 2, c);
        px(x + 3, y + 12, 7, 2, c);
        px(x + 3, y + 6, 2, 8, c);
        px(x + 8, y + 6, 2, 8, c);
        px(x + 6, y + 2, 7, 2, c);
        px(x + 11, y + 2, 2, 8, c);
        px(x + 6, y + 2, 2, 4, c);
        px(x + 10, y + 8, 3, 2, c);
        break;
    }
}

float ui_text_width(FontId font, const char *text)
{
    return text_width(font, text, SDL_strlen(text));
}

void ui_text(FontId font, SDL_FRect r, const char *text, SDL_Color c, UiAlign align)
{
    size_t len = SDL_strlen(text);
    if (len == 0)
        return;
    float fh = font_height(font);
    float y = r.y + (r.h - fh) / 2;
    float w = text_width(font, text, len);
    if (w <= r.w) {
        float x = r.x;
        if (align == ALIGN_CENTER)
            x = r.x + (r.w - w) / 2;
        else if (align == ALIGN_RIGHT)
            x = r.x + r.w - w;
        text_draw(font, x, y, text, len, c);
        return;
    }
    static const char ellipsis[] = "\xE2\x80\xA6";
    float ew = text_width(font, ellipsis, 3);
    size_t fit = text_fit(font, text, len, r.w - ew);
    while (fit > 0 && ((unsigned char)text[fit] & 0xC0) == 0x80)
        fit--;
    char buf[1024];
    if (fit > sizeof(buf) - 4)
        fit = sizeof(buf) - 4;
    SDL_memcpy(buf, text, fit);
    SDL_memcpy(buf + fit, ellipsis, 4);
    text_draw(font, r.x, y, buf, fit + 3, c);
}

void ui_caption(SDL_FRect r, const char *text, SDL_Color c, UiAlign align)
{
    char buf[256];
    size_t i = 0;
    for (; text[i] && i + 1 < sizeof(buf); i++)
        buf[i] = (char)SDL_toupper((unsigned char)text[i]);
    buf[i] = '\0';
    ui_text(FONT_PIXEL, r, buf, c, align);
}

void ui_text_wrapped(FontId font, SDL_FRect r, const char *text, SDL_Color c, int max_lines, float line_h)
{
    size_t len = SDL_strlen(text);
    size_t pos = 0;
    for (int line = 0; line < max_lines && pos < len; line++) {
        SDL_FRect lr = { r.x, r.y + line * line_h, r.w, line_h };
        if (line == max_lines - 1) {
            ui_text(font, lr, text + pos, c, ALIGN_LEFT);
            return;
        }
        size_t fit = text_fit(font, text + pos, len - pos, r.w);
        while (fit > 0 && pos + fit < len && ((unsigned char)text[pos + fit] & 0xC0) == 0x80)
            fit--;
        if (fit == 0)
            fit = 1;
        size_t shown = fit;
        if (pos + fit < len && text[pos + fit] != ' ') {
            size_t space = fit;
            while (space > 0 && text[pos + space - 1] != ' ')
                space--;
            if (space > 0)
                shown = fit = space;
        }
        text_draw(font, lr.x, lr.y + (line_h - font_height(font)) / 2, text + pos, shown, c);
        pos += fit;
        while (pos < len && text[pos] == ' ')
            pos++;
    }
}

static SDL_FRect intersect(SDL_FRect a, SDL_FRect b)
{
    float x0 = SDL_max(a.x, b.x);
    float y0 = SDL_max(a.y, b.y);
    float x1 = SDL_min(a.x + a.w, b.x + b.w);
    float y1 = SDL_min(a.y + a.h, b.y + b.h);
    return (SDL_FRect){ x0, y0, SDL_max(0.0f, x1 - x0), SDL_max(0.0f, y1 - y0) };
}

static void apply_clip(void)
{
    if (ui.clip_depth == 0) {
        SDL_SetRenderClipRect(ui.renderer, NULL);
        return;
    }
    SDL_FRect p = to_pixels(ui.clips[ui.clip_depth - 1]);
    SDL_Rect r = { (int)p.x, (int)p.y, (int)p.w, (int)p.h };
    SDL_SetRenderClipRect(ui.renderer, &r);
}

void ui_push_clip(SDL_FRect r)
{
    if (ui.clip_depth > 0)
        r = intersect(r, ui.clips[ui.clip_depth - 1]);
    if (ui.clip_depth < (int)SDL_arraysize(ui.clips))
        ui.clips[ui.clip_depth++] = r;
    apply_clip();
}

void ui_pop_clip(void)
{
    if (ui.clip_depth > 0)
        ui.clip_depth--;
    apply_clip();
}

static bool point_in(SDL_FRect r, float x, float y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

bool ui_hover(SDL_FRect r)
{
    if (ui.layer != ui.input_layer)
        return false;
    if (ui.clip_depth > 0 && !point_in(ui.clips[ui.clip_depth - 1], ui.mx, ui.my))
        return false;
    return point_in(r, ui.mx, ui.my);
}

bool ui_clicked(Uint64 id, SDL_FRect r)
{
    bool hover = ui_hover(r);
    if (hover) {
        ui.hot = id;
        ui.want_cursor = SDL_SYSTEM_CURSOR_POINTER;
        if (ui.mouse_pressed)
            ui.active = id;
    }
    if (ui.active == id && ui.mouse_released && hover) {
        ui.redraw = true;
        return true;
    }
    return false;
}

static void upper(char *dst, size_t size, const char *src)
{
    size_t i = 0;
    for (; src[i] && i + 1 < size; i++)
        dst[i] = (char)SDL_toupper((unsigned char)src[i]);
    dst[i] = '\0';
}

bool ui_button(Uint64 id, SDL_FRect r, const char *label, ButtonStyle style, IconKind icon, bool selected, bool enabled)
{
    bool clicked = enabled && ui_clicked(id, r);
    bool hover = enabled && ui.hot == id;
    bool pressed = hover && ui.active == id && ui.mouse_down;
    FontId font = FONT_PIXEL;
    SDL_Color text = enabled ? COLOR_TEXT : COLOR_TEXT3;

    switch (style) {
    case BUTTON_RAISED:
        if (selected) {
            ui_fill(r, COLOR_SELECTED);
            ui_outline(r, 2, COLOR_ACCENT);
        } else if (pressed) {
            ui_sunken(r, COLOR_RAISED);
        } else {
            ui_raised(r, hover ? COLOR_RAISED_HOVER : COLOR_RAISED);
        }
        break;
    case BUTTON_PRIMARY:
        font = FONT_PIXEL_BOLD;
        if (!enabled) {
            ui_raised(r, COLOR_RAISED);
        } else {
            ui_fill(r, hover ? COLOR_ACCENT_LIGHT : COLOR_ACCENT);
            if (pressed)
                ui_frame(r, 2, COLOR_ACCENT_DARK, COLOR_ACCENT_LIGHT);
            else
                ui_frame(r, 2, COLOR_ACCENT_LIGHT, COLOR_ACCENT_DARK);
            text = COLOR_ON_ACCENT;
        }
        break;
    case BUTTON_TAB:
        if (selected) {
            ui_fill(r, COLOR_BG);
            ui_fill((SDL_FRect){ r.x, r.y + r.h - 4, r.w, 4 }, COLOR_ACCENT);
        } else {
            text = hover ? COLOR_TEXT : COLOR_TEXT2;
        }
        break;
    case BUTTON_FLAT:
        font = FONT_BODY;
        if (enabled)
            text = hover ? COLOR_TEXT : COLOR_TEXT2;
        break;
    }

    char buf[256];
    if (style == BUTTON_FLAT)
        str_copy(buf, sizeof(buf), label);
    else
        upper(buf, sizeof(buf), label);

    float icon_w = icon != ICON_NONE ? 16 : 0;
    float gap = (icon != ICON_NONE && buf[0]) ? (style == BUTTON_PRIMARY ? 12 : 8) : 0;
    float tw = ui_text_width(font, buf);
    float content = icon_w + gap + tw;
    float x;
    if (style == BUTTON_FLAT)
        x = r.x + 12;
    else
        x = r.x + SDL_max(8.0f, (r.w - content) / 2);
    if (icon != ICON_NONE)
        ui_icon(icon, x, r.y + (r.h - 16) / 2, text);
    float avail = r.x + r.w - (x + icon_w + gap) - 8;
    ui_text(font, (SDL_FRect){ x + icon_w + gap, r.y, avail, r.h }, buf, text, ALIGN_LEFT);
    return clicked;
}

bool ui_toggle_card(Uint64 id, SDL_FRect r, const char *label, const char *sub, bool selected, bool enabled)
{
    bool clicked = enabled && ui_clicked(id, r);
    bool hover = enabled && ui.hot == id;
    if (selected) {
        ui_fill(r, COLOR_SELECTED);
        ui_outline(r, 2, COLOR_ACCENT);
    } else {
        ui_raised(r, hover ? COLOR_RAISED_HOVER : COLOR_RAISED);
    }
    SDL_Color tc = enabled ? COLOR_TEXT : COLOR_TEXT3;
    float y = r.y + (r.h - 36) / 2;
    ui_text(FONT_BODY, (SDL_FRect){ r.x + 12, y, r.w - 24, 20 }, label, tc, ALIGN_LEFT);
    ui_text(FONT_MONO_SMALL, (SDL_FRect){ r.x + 12, y + 20, r.w - 24, 16 }, sub, enabled ? COLOR_TEXT2 : COLOR_TEXT3, ALIGN_LEFT);
    return clicked;
}

void ui_check_box_draw(SDL_FRect r, bool value)
{
    ui_sunken(r, value ? COLOR_ACCENT : COLOR_SUNKEN);
    if (value) {
        px(r.x + 4, r.y + 9, 2, 2, COLOR_ON_ACCENT);
        px(r.x + 5, r.y + 10, 2, 2, COLOR_ON_ACCENT);
        px(r.x + 6, r.y + 11, 2, 2, COLOR_ON_ACCENT);
        for (int i = 0; i < 6; i++)
            px(r.x + 8 + i, r.y + 10 - i, 2, 2, COLOR_ON_ACCENT);
    }
}

bool ui_checkbox(Uint64 id, SDL_FRect r, bool *value)
{
    SDL_FRect hit = { r.x - 10, r.y - 10, r.w + 20, r.h + 20 };
    bool clicked = ui_clicked(id, hit);
    if (clicked)
        *value = !*value;
    ui_check_box_draw(r, *value);
    return clicked;
}

static int prev_char(const char *s, int pos)
{
    if (pos <= 0)
        return 0;
    pos--;
    while (pos > 0 && ((unsigned char)s[pos] & 0xC0) == 0x80)
        pos--;
    return pos;
}

static int next_char(const char *s, int pos)
{
    int len = (int)SDL_strlen(s);
    if (pos >= len)
        return len;
    pos++;
    while (pos < len && ((unsigned char)s[pos] & 0xC0) == 0x80)
        pos++;
    return pos;
}

static void delete_range(char *buf, int a, int b)
{
    if (a > b) {
        int t = a;
        a = b;
        b = t;
    }
    SDL_memmove(buf + a, buf + b, SDL_strlen(buf + b) + 1);
    ui.cursor = a;
    ui.anchor = a;
}

static bool insert_text(char *buf, size_t size, const char *text)
{
    size_t len = SDL_strlen(buf);
    size_t n = 0;
    for (const char *p = text; *p; p++)
        if ((unsigned char)*p >= 32)
            n++;
    if (len + n + 1 > size)
        return false;
    SDL_memmove(buf + ui.cursor + n, buf + ui.cursor, len - (size_t)ui.cursor + 1);
    size_t i = 0;
    for (const char *p = text; *p; p++)
        if ((unsigned char)*p >= 32)
            buf[ui.cursor + i++] = *p;
    ui.cursor += (int)n;
    ui.anchor = ui.cursor;
    return true;
}

void ui_focus(Uint64 id, const char *buf)
{
    if (ui.focus != id) {
        ui.focus = id;
        ui.cursor = (int)SDL_strlen(buf);
        ui.anchor = 0;
        ui.edit_scroll = 0;
        SDL_StartTextInput(ui.window);
    }
    ui.caret_ticks = SDL_GetTicks();
    ui.focus_seen = true;
}

static int pos_from_x(FontId font, const char *buf, float rel)
{
    size_t len = SDL_strlen(buf);
    if (rel <= 0)
        return 0;
    size_t fit = text_fit(font, buf, len, rel);
    if (fit < len) {
        int next = next_char(buf, (int)fit);
        float a = text_width(font, buf, fit);
        float b = text_width(font, buf, (size_t)next);
        if (rel - a > b - rel)
            fit = (size_t)next;
    }
    return (int)fit;
}

int ui_text_input(Uint64 id, SDL_FRect r, char *buf, size_t size, const char *placeholder, FontId font, IconKind icon)
{
    int result = 0;
    bool hover = ui_hover(r);
    if (hover) {
        ui.hot = id;
        ui.want_cursor = SDL_SYSTEM_CURSOR_TEXT;
    }
    float text_x = r.x + 10 + (icon != ICON_NONE ? 24 : 0);
    float text_w = r.x + r.w - 10 - text_x;

    if (hover && ui.mouse_pressed) {
        bool was_focused = ui.focus == id;
        ui_focus(id, buf);
        ui.active = id;
        int pos = pos_from_x(font, buf, ui.mx - text_x + (was_focused ? ui.edit_scroll : 0));
        ui.cursor = pos;
        if (!ui.shift)
            ui.anchor = pos;
    }

    bool focused = ui.focus == id;
    if (focused) {
        ui.focus_seen = true;
        if (ui.mouse_pressed && !hover) {
            ui.focus = 0;
            SDL_StopTextInput(ui.window);
            focused = false;
            result |= EDIT_BLUR;
        }
    }

    if (focused) {
        int len = (int)SDL_strlen(buf);
        ui.cursor = SDL_clamp(ui.cursor, 0, len);
        ui.anchor = SDL_clamp(ui.anchor, 0, len);
        bool has_sel = ui.cursor != ui.anchor;

        if (ui.active == id && ui.mouse_down && !ui.mouse_pressed)
            ui.cursor = pos_from_x(font, buf, ui.mx - text_x + ui.edit_scroll);

        if (ui.key_select_all) {
            ui.anchor = 0;
            ui.cursor = len;
        }
        if ((ui.key_copy || ui.key_cut) && has_sel) {
            int a = SDL_min(ui.cursor, ui.anchor);
            int b = SDL_max(ui.cursor, ui.anchor);
            char *tmp = SDL_malloc((size_t)(b - a) + 1);
            SDL_memcpy(tmp, buf + a, (size_t)(b - a));
            tmp[b - a] = '\0';
            SDL_SetClipboardText(tmp);
            SDL_free(tmp);
            if (ui.key_cut) {
                delete_range(buf, ui.cursor, ui.anchor);
                result |= EDIT_CHANGED;
            }
        }
        if (ui.key_paste) {
            char *clip = SDL_GetClipboardText();
            if (clip && *clip) {
                if (ui.cursor != ui.anchor)
                    delete_range(buf, ui.cursor, ui.anchor);
                if (insert_text(buf, size, clip))
                    result |= EDIT_CHANGED;
            }
            SDL_free(clip);
        }
        if (ui.typed[0] && !ui.ctrl) {
            if (ui.cursor != ui.anchor)
                delete_range(buf, ui.cursor, ui.anchor);
            if (insert_text(buf, size, ui.typed))
                result |= EDIT_CHANGED;
        }
        if (ui.key_backspace) {
            if (ui.cursor != ui.anchor)
                delete_range(buf, ui.cursor, ui.anchor);
            else if (ui.cursor > 0)
                delete_range(buf, prev_char(buf, ui.cursor), ui.cursor);
            result |= EDIT_CHANGED;
        }
        if (ui.key_delete) {
            if (ui.cursor != ui.anchor)
                delete_range(buf, ui.cursor, ui.anchor);
            else
                delete_range(buf, ui.cursor, next_char(buf, ui.cursor));
            result |= EDIT_CHANGED;
        }
        if (ui.key_left) {
            if (!ui.shift && ui.cursor != ui.anchor)
                ui.cursor = SDL_min(ui.cursor, ui.anchor);
            else
                ui.cursor = prev_char(buf, ui.cursor);
            if (!ui.shift)
                ui.anchor = ui.cursor;
        }
        if (ui.key_right) {
            if (!ui.shift && ui.cursor != ui.anchor)
                ui.cursor = SDL_max(ui.cursor, ui.anchor);
            else
                ui.cursor = next_char(buf, ui.cursor);
            if (!ui.shift)
                ui.anchor = ui.cursor;
        }
        if (ui.key_home) {
            ui.cursor = 0;
            if (!ui.shift)
                ui.anchor = 0;
        }
        if (ui.key_end) {
            ui.cursor = (int)SDL_strlen(buf);
            if (!ui.shift)
                ui.anchor = ui.cursor;
        }
        if (ui.key_enter)
            result |= EDIT_SUBMIT;
        if (ui.key_escape)
            result |= EDIT_CANCEL;
        if (ui.typed[0] || ui.key_backspace || ui.key_delete || ui.key_left || ui.key_right || ui.key_home ||
            ui.key_end || ui.key_paste)
            ui.caret_ticks = SDL_GetTicks();

        float caret = text_width(font, buf, (size_t)ui.cursor);
        if (caret - ui.edit_scroll > text_w - 2)
            ui.edit_scroll = caret - text_w + 2;
        if (caret < ui.edit_scroll)
            ui.edit_scroll = caret;
        float total = ui_text_width(font, buf);
        if (total - ui.edit_scroll < text_w - 2)
            ui.edit_scroll = SDL_max(0.0f, total - text_w + 2);
    }

    ui_sunken(r, COLOR_SUNKEN);
    if (icon != ICON_NONE)
        ui_icon(icon, r.x + 10, r.y + (r.h - 16) / 2, COLOR_TEXT2);

    SDL_FRect area = { text_x, r.y + 2, text_w, r.h - 4 };
    ui_push_clip(area);
    float scroll = focused ? ui.edit_scroll : 0;
    float fh = font_height(font);
    float ty = r.y + (r.h - fh) / 2;
    if (buf[0] == '\0') {
        if (placeholder)
            ui_text(font, (SDL_FRect){ text_x, r.y, text_w, r.h }, placeholder, COLOR_TEXT3, ALIGN_LEFT);
    } else {
        if (focused && ui.cursor != ui.anchor) {
            int a = SDL_min(ui.cursor, ui.anchor);
            int b = SDL_max(ui.cursor, ui.anchor);
            float xa = text_width(font, buf, (size_t)a);
            float xb = text_width(font, buf, (size_t)b);
            ui_fill((SDL_FRect){ text_x - scroll + xa, ty, xb - xa, fh }, COLOR_SELECTED);
        }
        text_draw(font, text_x - scroll, ty, buf, SDL_strlen(buf), COLOR_TEXT);
    }
    if (focused && ((SDL_GetTicks() - ui.caret_ticks) / 530) % 2 == 0) {
        float cx = text_x - scroll + text_width(font, buf, (size_t)ui.cursor);
        ui_fill((SDL_FRect){ cx, ty, 2, fh }, COLOR_ACCENT);
    }
    ui_pop_clip();
    if (result)
        ui.redraw = true;
    return result;
}

bool ui_dropdown(Uint64 id, SDL_FRect r, const char *text, FontId font, const char *suffix, bool enabled)
{
    bool clicked = enabled && ui_clicked(id, r);
    bool hover = enabled && ui.hot == id;
    if (ui.popup == id) {
        ui_fill(r, COLOR_SELECTED);
        ui_outline(r, 2, COLOR_ACCENT);
        ui.popup_anchor = r;
    } else {
        ui_raised(r, hover ? COLOR_RAISED_HOVER : COLOR_RAISED);
    }
    SDL_Color tc = enabled ? COLOR_TEXT : COLOR_TEXT3;
    float avail = r.w - 20 - 24;
    float tw = ui_text_width(font, text);
    ui_text(font, (SDL_FRect){ r.x + 10, r.y, avail, r.h }, text, tc, ALIGN_LEFT);
    if (suffix && suffix[0] && tw + 8 < avail)
        ui_text(FONT_BODY, (SDL_FRect){ r.x + 10 + tw + 8, r.y, avail - tw - 8, r.h }, suffix, COLOR_TEXT2, ALIGN_LEFT);
    ui_icon(ICON_CHEVRON, r.x + r.w - 26, r.y + (r.h - 16) / 2, enabled ? COLOR_TEXT2 : COLOR_TEXT3);
    if (clicked) {
        ui.popup = id;
        ui.popup_anchor = r;
        ui.popup_scroll.offset = 0;
        ui.popup_scroll.content = 0;
        popup_opened = true;
    }
    return clicked;
}

void ui_close_popup(void)
{
    ui.popup = 0;
    ui.redraw = true;
}

int ui_popup_list(Uint64 id, const char *const *labels, const char *const *subs, int count, int selected, FontId font)
{
    if (ui.popup != id)
        return -1;
    popup_seen = true;
    UiLayer prev = ui.layer;
    ui.layer = LAYER_POPUP;
    int saved_depth = ui.clip_depth;
    ui.clip_depth = 0;
    SDL_SetRenderClipRect(ui.renderer, NULL);

    float item_h = subs ? 48 : 36;
    float content = SDL_max(1, count) * item_h;
    float h = SDL_min(content, 360.0f) + 4;
    float w = SDL_max(ui.popup_anchor.w, 240.0f);
    float x = SDL_min(ui.popup_anchor.x, ui.width - w - 8);
    float y = ui.popup_anchor.y + ui.popup_anchor.h + 2;
    if (y + h > ui.height - 8 && ui.popup_anchor.y - h - 2 > 8)
        y = ui.popup_anchor.y - h - 2;
    SDL_FRect box = { x, y, w, h };

    if (ui.popup_scroll.content == 0 && selected >= 0) {
        float target = selected * item_h - (h - 4) / 2 + item_h / 2;
        ui.popup_scroll.offset = SDL_clamp(target, 0.0f, SDL_max(0.0f, content - (h - 4)));
    }

    ui_fill((SDL_FRect){ x + 4, y + 4, w, h }, (SDL_Color){ 0, 0, 0, 90 });
    ui_raised(box, COLOR_RAISED);
    SDL_FRect view = { x + 2, y + 2, w - 4, h - 4 };
    float off = ui_scroll_begin(id, &ui.popup_scroll, view);
    int result = -1;
    if (count == 0)
        ui_text(FONT_BODY, (SDL_FRect){ view.x + 12, view.y, view.w - 24, item_h }, "Nothing to choose from", COLOR_TEXT3, ALIGN_LEFT);
    for (int i = 0; i < count; i++) {
        SDL_FRect row = { view.x, view.y + i * item_h - off, view.w, item_h };
        if (row.y + row.h < view.y || row.y > view.y + view.h)
            continue;
        Uint64 rid = ui_id("popup-item", i) ^ id;
        bool clicked = ui_clicked(rid, row);
        bool hover = ui.hot == rid;
        if (i == selected)
            ui_fill(row, COLOR_SELECTED);
        else if (hover)
            ui_fill(row, COLOR_RAISED_HOVER);
        if (i == selected)
            ui_fill((SDL_FRect){ row.x, row.y, 4, row.h }, COLOR_ACCENT);
        if (subs) {
            ui_text(font, (SDL_FRect){ row.x + 12, row.y + 6, row.w - 24, 20 }, labels[i], COLOR_TEXT, ALIGN_LEFT);
            ui_text(FONT_MONO_SMALL, (SDL_FRect){ row.x + 12, row.y + 26, row.w - 24, 16 }, subs[i] ? subs[i] : "", COLOR_TEXT2, ALIGN_LEFT);
        } else {
            ui_text(font, (SDL_FRect){ row.x + 12, row.y, row.w - 24, row.h }, labels[i], COLOR_TEXT, ALIGN_LEFT);
        }
        if (clicked)
            result = i;
    }
    ui_scroll_end(&ui.popup_scroll, view, content);

    if (result >= 0 || ui.key_escape || (ui.mouse_pressed && !popup_opened && !point_in(box, ui.mx, ui.my)))
        ui_close_popup();

    ui.layer = prev;
    ui.clip_depth = saved_depth;
    apply_clip();
    return result;
}

float ui_scroll_begin(Uint64 id, ScrollState *s, SDL_FRect view)
{
    if (ui.wheel != 0 && ui_hover(view)) {
        s->offset -= ui.wheel * 48;
        ui.wheel = 0;
        ui.redraw = true;
    }
    float max = SDL_max(0.0f, s->content - view.h);
    s->offset = SDL_clamp(s->offset, 0.0f, max);
    ui_push_clip(view);
    return s->offset;
}

void ui_scroll_end(ScrollState *s, SDL_FRect view, float content)
{
    ui_pop_clip();
    s->content = content;
    float max = SDL_max(0.0f, content - view.h);
    if (s->offset > max) {
        s->offset = max;
        ui.redraw = true;
    }
    if (content > view.h + 0.5f) {
        float track = view.h;
        float thumb = SDL_max(24.0f, track * view.h / content);
        float t = max > 0 ? s->offset / max : 0;
        ui_fill((SDL_FRect){ view.x + view.w - 4, view.y + (track - thumb) * t, 4, thumb }, COLOR_LIGHT);
    }
}

SDL_FRect ui_modal_begin(float w, float h)
{
    ui.layer = LAYER_MODAL;
    ui_fill((SDL_FRect){ 0, 0, ui.width, ui.height }, (SDL_Color){ 0x0E, 0x0C, 0x0A, 0xB0 });
    SDL_FRect r = { SDL_roundf((ui.width - w) / 2), SDL_roundf((ui.height - h) / 2), w, h };
    ui_fill(r, COLOR_PANEL);
    ui_frame(r, 2, COLOR_LIGHT, COLOR_SHADOW);
    return r;
}

void ui_modal_end(void)
{
    ui.layer = LAYER_BASE;
}
