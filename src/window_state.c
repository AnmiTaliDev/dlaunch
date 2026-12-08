#include "window_state.h"

#define SETTLE_MS 500

static bool on_screen(const SDL_Rect *r)
{
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    bool visible = false;
    for (int i = 0; displays && i < count && !visible; i++) {
        SDL_Rect bounds;
        if (SDL_GetDisplayUsableBounds(displays[i], &bounds))
            visible = SDL_HasRectIntersection(r, &bounds);
    }
    SDL_free(displays);
    return visible;
}

void window_state_restore(SDL_Window *window, const Config *config)
{
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (config->window_w >= WINDOW_MIN_W && config->window_h >= WINDOW_MIN_H) {
        w = config->window_w;
        h = config->window_h;
        SDL_SetWindowSize(window, w, h);
    }
    SDL_Rect r = { config->window_x, config->window_y, w, h };
    if (config->window_has_pos && on_screen(&r))
        SDL_SetWindowPosition(window, r.x, r.y);
    if (config->window_maximized)
        SDL_MaximizeWindow(window);
}

static SDL_Rect pending;
static bool pending_size;
static bool pending_pos;
static Uint64 pending_ticks;

static bool is_normal(SDL_Window *window)
{
    return !(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED));
}

void window_state_track(SDL_Window *window, Config *config, const SDL_Event *ev)
{
    switch (ev->type) {
    case SDL_EVENT_WINDOW_MAXIMIZED:
        config->window_maximized = true;
        pending_size = false;
        pending_pos = false;
        break;
    case SDL_EVENT_WINDOW_RESTORED:
        config->window_maximized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
        break;
    case SDL_EVENT_WINDOW_RESIZED:
        if (is_normal(window)) {
            pending.w = ev->window.data1;
            pending.h = ev->window.data2;
            pending_size = true;
            pending_ticks = SDL_GetTicks();
        }
        break;
    case SDL_EVENT_WINDOW_MOVED:
        if (is_normal(window)) {
            pending.x = ev->window.data1;
            pending.y = ev->window.data2;
            pending_pos = true;
            pending_ticks = SDL_GetTicks();
        }
        break;
    default:
        break;
    }
}

void window_state_commit(SDL_Window *window, Config *config, bool now)
{
    if (!pending_size && !pending_pos)
        return;
    if (!is_normal(window))
        return;
    if (!now && SDL_GetTicks() - pending_ticks < SETTLE_MS)
        return;
    if (pending_size) {
        config->window_w = pending.w;
        config->window_h = pending.h;
    }
    if (pending_pos) {
        config->window_x = pending.x;
        config->window_y = pending.y;
        config->window_has_pos = true;
    }
    pending_size = false;
    pending_pos = false;
}

bool window_state_pending(void)
{
    return pending_size || pending_pos;
}
