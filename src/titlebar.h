#ifndef DLAUNCH_TITLEBAR_H
#define DLAUNCH_TITLEBAR_H

#include <SDL3/SDL.h>

#define TITLEBAR_HEIGHT 56

void titlebar_init(SDL_Window *window);
bool titlebar_controls(float *left);
void titlebar_set_interactive(float from, float to);
void titlebar_draw_border(void);

#endif
