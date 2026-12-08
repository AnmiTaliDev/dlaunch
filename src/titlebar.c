#include "titlebar.h"

#include "ui.h"

#define CONTROL_W 46
#define RESIZE_BORDER 6
#define DOUBLE_CLICK_NS SDL_MS_TO_NS(500)
#define SAME_PRESS_NS SDL_MS_TO_NS(30)

static SDL_AtomicInt interactive_from;
static SDL_AtomicInt interactive_to;
static SDL_AtomicInt controls_from;
static SDL_AtomicInt last_hit;
static Uint64 last_drag_press;

static int to_points(float logical)
{
    float density = SDL_GetWindowPixelDensity(ui.window);
    if (density <= 0.0f)
        density = 1.0f;
    return (int)(logical * ui.scale / density);
}

static bool in_drag_zone(float x, float y)
{
    return y < to_points(TITLEBAR_HEIGHT) && x < SDL_GetAtomicInt(&controls_from) &&
           (x < SDL_GetAtomicInt(&interactive_from) || x >= SDL_GetAtomicInt(&interactive_to));
}

static SDL_HitTestResult classify(SDL_Window *window, const SDL_Point *p)
{
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
        bool left = p->x < RESIZE_BORDER;
        bool right = p->x >= w - RESIZE_BORDER;
        bool top = p->y < RESIZE_BORDER;
        bool bottom = p->y >= h - RESIZE_BORDER;
        if (top && left)
            return SDL_HITTEST_RESIZE_TOPLEFT;
        if (top && right)
            return SDL_HITTEST_RESIZE_TOPRIGHT;
        if (bottom && left)
            return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        if (bottom && right)
            return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        if (top)
            return SDL_HITTEST_RESIZE_TOP;
        if (bottom)
            return SDL_HITTEST_RESIZE_BOTTOM;
        if (left)
            return SDL_HITTEST_RESIZE_LEFT;
        if (right)
            return SDL_HITTEST_RESIZE_RIGHT;
    }
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) && in_drag_zone(p->x, p->y))
        return SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}

static SDL_HitTestResult hit_test(SDL_Window *window, const SDL_Point *p, void *data)
{
    SDL_HitTestResult result = classify(window, p);
    SDL_SetAtomicInt(&last_hit, (int)result);
    return result;
}

static void toggle_maximized(void)
{
    if (SDL_GetWindowFlags(ui.window) & SDL_WINDOW_MAXIMIZED)
        SDL_RestoreWindow(ui.window);
    else
        SDL_MaximizeWindow(ui.window);
}

static void header_press(Uint64 timestamp)
{
    if (last_drag_press && timestamp - last_drag_press < SAME_PRESS_NS)
        return;
    if (last_drag_press && timestamp - last_drag_press <= DOUBLE_CLICK_NS) {
        last_drag_press = 0;
        toggle_maximized();
        return;
    }
    last_drag_press = timestamp;
}

void titlebar_handle_event(const SDL_Event *ev)
{
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (ev->button.button == SDL_BUTTON_LEFT && in_drag_zone(ev->button.x, ev->button.y))
            header_press(ev->common.timestamp);
        return;
    }
    if (ev->type != SDL_EVENT_WINDOW_HIT_TEST)
        return;
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!driver || SDL_strcmp(driver, "x11") != 0)
        return;
    bool maximized = (SDL_GetWindowFlags(ui.window) & SDL_WINDOW_MAXIMIZED) != 0;
    if (maximized || SDL_GetAtomicInt(&last_hit) == SDL_HITTEST_DRAGGABLE)
        header_press(ev->common.timestamp);
}

void titlebar_init(SDL_Window *window)
{
    SDL_SetWindowHitTest(window, hit_test, NULL);
}

void titlebar_set_interactive(float from, float to)
{
    SDL_SetAtomicInt(&interactive_from, to_points(from));
    SDL_SetAtomicInt(&interactive_to, to_points(to));
}

static bool control(int index, float x, IconKind icon, bool close)
{
    SDL_FRect r = { x, 0, CONTROL_W, TITLEBAR_HEIGHT - 2 };
    bool clicked = ui_clicked(ui_id("window-control", index), r);
    bool hover = ui.hot == ui_id("window-control", index);
    SDL_Color icon_color = COLOR_TEXT2;
    if (hover) {
        ui_fill(r, close ? COLOR_ACCENT : COLOR_RAISED_HOVER);
        icon_color = close ? COLOR_ON_ACCENT : COLOR_TEXT;
    }
    ui_icon(icon, x + (CONTROL_W - 16) / 2, (r.h - 16) / 2, icon_color);
    return clicked;
}

bool titlebar_controls(float *left)
{
    bool maximized = (SDL_GetWindowFlags(ui.window) & SDL_WINDOW_MAXIMIZED) != 0;
    float x = ui.width - 3 * CONTROL_W;
    *left = x;
    SDL_SetAtomicInt(&controls_from, to_points(x));
    if (control(0, x, ICON_MINIMIZE, false))
        SDL_MinimizeWindow(ui.window);
    if (control(1, x + CONTROL_W, maximized ? ICON_RESTORE : ICON_MAXIMIZE, false))
        toggle_maximized();
    return control(2, x + 2 * CONTROL_W, ICON_CLOSE, true);
}

void titlebar_draw_border(void)
{
    if (SDL_GetWindowFlags(ui.window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))
        return;
    ui_outline((SDL_FRect){ 0, 0, ui.width, ui.height }, 1, COLOR_LIGHT);
}
