#include "gamepad.h"

static void step_tab(App *app, int delta)
{
    app_set_tab(app, (Tab)(((int)app->tab + delta + TAB_COUNT) % TAB_COUNT));
}

static void press(App *app, SDL_GamepadButton button)
{
    if (app->modal != MODAL_NONE) {
        if (button == SDL_GAMEPAD_BUTTON_SOUTH)
            ui.key_enter = true;
        else if (button == SDL_GAMEPAD_BUTTON_EAST)
            ui.key_escape = true;
        return;
    }
    if (ui.popup) {
        if (button == SDL_GAMEPAD_BUTTON_EAST)
            ui_close_popup();
        return;
    }
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        if (app->tab == TAB_LAUNCH && app->selected > 0)
            app_select(app, app->selected - 1);
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        if (app->tab == TAB_LAUNCH && app->selected + 1 < app->profiles.count)
            app_select(app, app->selected + 1);
        break;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        step_tab(app, -1);
        break;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        step_tab(app, 1);
        break;
    case SDL_GAMEPAD_BUTTON_SOUTH:
        if (app->tab == TAB_LAUNCH)
            app_launch(app, (LaunchTarget){ LAUNCH_PLAY, NULL });
        break;
    case SDL_GAMEPAD_BUTTON_START:
        app_set_tab(app, TAB_LAUNCH);
        app_launch(app, (LaunchTarget){ LAUNCH_PLAY, NULL });
        break;
    case SDL_GAMEPAD_BUTTON_EAST:
        ui.key_escape = true;
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        ui.key_left = true;
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        ui.key_right = true;
        break;
    default:
        break;
    }
}

void gamepad_handle_event(App *app, const SDL_Event *ev)
{
    switch (ev->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (!SDL_OpenGamepad(ev->gdevice.which))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot open gamepad: %s", SDL_GetError());
        break;
    case SDL_EVENT_GAMEPAD_REMOVED: {
        SDL_Gamepad *gamepad = SDL_GetGamepadFromID(ev->gdevice.which);
        if (gamepad)
            SDL_CloseGamepad(gamepad);
        break;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!game_running(&app->game))
            press(app, (SDL_GamepadButton)ev->gbutton.button);
        break;
    default:
        break;
    }
}
