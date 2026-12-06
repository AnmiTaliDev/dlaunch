#include "titlebar.h"

#include "ui.h"

#define CONTROL_W 46
#define RESIZE_BORDER 6

static SDL_AtomicInt interactive_from;
static SDL_AtomicInt interactive_to;
static SDL_AtomicInt controls_from;

static int to_points(float logical)
{
    float density = SDL_GetWindowPixelDensity(ui.window);
    if (density <= 0.0f)
        density = 1.0f;
    return (int)(logical * ui.scale / density);
}

static SDL_HitTestResult hit_test(SDL_Window *window, const SDL_Point *p, void *data)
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
    if (p->y < to_points(TITLEBAR_HEIGHT) && p->x < SDL_GetAtomicInt(&controls_from) &&
        (p->x < SDL_GetAtomicInt(&interactive_from) || p->x >= SDL_GetAtomicInt(&interactive_to)))
        return SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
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
    if (control(1, x + CONTROL_W, maximized ? ICON_RESTORE : ICON_MAXIMIZE, false)) {
        if (maximized)
            SDL_RestoreWindow(ui.window);
        else
            SDL_MaximizeWindow(ui.window);
    }
    return control(2, x + 2 * CONTROL_W, ICON_CLOSE, true);
}

void titlebar_draw_border(void)
{
    if (SDL_GetWindowFlags(ui.window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))
        return;
    ui_outline((SDL_FRect){ 0, 0, ui.width, ui.height }, 1, COLOR_LIGHT);
}
