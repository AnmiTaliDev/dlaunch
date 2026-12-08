#include "app.h"
#include "font.h"
#include "icon.h"
#include "titlebar.h"
#include "ui.h"
#include "window_state.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

static void fail(const char *what)
{
    char msg[1024];
    SDL_snprintf(msg, sizeof(msg), "%s: %s", what, SDL_GetError());
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "dlaunch", msg, NULL);
}

static void handle_event(App *app, const SDL_Event *ev)
{
    switch (ev->type) {
    case SDL_EVENT_QUIT:
        app_request_quit(app);
        return;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        ui_update_metrics();
        fonts_set_scale(ui.scale);
        app_handle_event(app, ev);
        return;
    default:
        break;
    }
    titlebar_handle_event(ev);
    ui_handle_event(ev);
    app_handle_event(app, ev);
}

int main(int argc, char **argv)
{
    SDL_SetAppMetadata("dlaunch", DLAUNCH_VERSION, NULL);
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    SDL_SetHint(SDL_HINT_APP_ID, "dlaunch");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fail("Cannot initialize SDL");
        return 1;
    }

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Gamepads are not available: %s", SDL_GetError());

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_BORDERLESS | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
    if (!SDL_CreateWindowAndRenderer("dlaunch", 1280, 900, flags, &window, &renderer)) {
        fail("Cannot create window");
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, WINDOW_MIN_W, WINDOW_MIN_H);
    titlebar_init(window);
    icon_apply(window);
    SDL_SetRenderVSync(renderer, 1);

    ui_init(window, renderer);
    if (!fonts_init(renderer, ui.scale)) {
        SDL_SetError("%s", fonts_error());
        fail("Cannot load fonts");
        fonts_shutdown();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    static App app;
    if (!app_init(&app, window, renderer)) {
        fail("Cannot initialize dlaunch");
        fonts_shutdown();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    window_state_restore(window, &app.config);
    SDL_ShowWindow(window);

    while (!app.quit) {
        SDL_Event ev;
        bool got;
        if (ui.redraw)
            got = SDL_PollEvent(&ev);
        else if (app_busy(&app))
            got = SDL_WaitEventTimeout(&ev, 250);
        else
            got = SDL_WaitEvent(&ev);
        if (got) {
            handle_event(&app, &ev);
            while (!app.quit && SDL_PollEvent(&ev))
                handle_event(&app, &ev);
        }
        app_poll(&app);
        if (app.quit)
            break;
        app_frame(&app);
    }

    app_shutdown(&app);
    ui_shutdown();
    fonts_shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
