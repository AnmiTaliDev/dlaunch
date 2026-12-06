#ifndef DLAUNCH_FONT_H
#define DLAUNCH_FONT_H

#include <SDL3/SDL.h>

typedef enum {
    FONT_BODY,
    FONT_SMALL,
    FONT_MONO,
    FONT_MONO_SMALL,
    FONT_PIXEL,
    FONT_PIXEL_LARGE,
    FONT_PIXEL_BOLD,
    FONT_COUNT
} FontId;

bool fonts_init(SDL_Renderer *renderer, float scale);
bool fonts_set_scale(float scale);
void fonts_shutdown(void);
const char *fonts_error(void);
const char *fonts_dir(void);

float font_height(FontId font);
float text_width(FontId font, const char *text, size_t len);
size_t text_fit(FontId font, const char *text, size_t len, float max_width);
void text_draw(FontId font, float x, float y, const char *text, size_t len, SDL_Color color);
void text_cache_end_frame(void);

#endif
