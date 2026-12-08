#ifndef DLAUNCH_IMAGES_H
#define DLAUNCH_IMAGES_H

#include <SDL3/SDL.h>

typedef enum {
    IMAGE_PENDING,
    IMAGE_READY,
    IMAGE_FAILED
} ImageState;

void images_init(SDL_Renderer *renderer);
void images_begin_frame(void);
ImageState images_thumb(const char *path, int64_t mtime, SDL_Texture **out);
ImageState images_full(const char *path, int64_t mtime, SDL_Texture **out);
void images_forget(const char *path);
void images_shutdown(void);

#endif
