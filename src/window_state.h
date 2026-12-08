#ifndef DLAUNCH_WINDOW_STATE_H
#define DLAUNCH_WINDOW_STATE_H

#include "config.h"

#include <SDL3/SDL.h>

#define WINDOW_MIN_W 1200
#define WINDOW_MIN_H 680

void window_state_restore(SDL_Window *window, const Config *config);
void window_state_track(SDL_Window *window, Config *config, const SDL_Event *ev);
void window_state_commit(SDL_Window *window, Config *config, bool now);
bool window_state_pending(void);

#endif
