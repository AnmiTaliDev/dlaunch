#include "images.h"

#include "util.h"

#define THUMB_W 480
#define THUMB_H 300
#define MAX_THUMBS 256

typedef struct {
    char path[PATH_LEN];
    int64_t mtime;
    SDL_Texture *texture;
    bool failed;
} Image;

static SDL_Renderer *target;
static Image thumbs[MAX_THUMBS];
static int thumb_count;
static int thumb_next;
static Image full;
static bool loaded_this_frame;

void images_init(SDL_Renderer *renderer)
{
    target = renderer;
}

void images_begin_frame(void)
{
    loaded_this_frame = false;
}

static void image_clear(Image *img)
{
    if (img->texture)
        SDL_DestroyTexture(img->texture);
    SDL_zerop(img);
}

static SDL_Surface *load_scaled(const char *path, int max_w, int max_h)
{
    SDL_Surface *src = SDL_LoadSurface(path);
    if (!src)
        return NULL;
    if (max_w <= 0 || (src->w <= max_w && src->h <= max_h))
        return src;
    float k = SDL_min((float)max_w / (float)src->w, (float)max_h / (float)src->h);
    int w = SDL_max(1, (int)((float)src->w * k));
    int h = SDL_max(1, (int)((float)src->h * k));
    SDL_Surface *scaled = SDL_ScaleSurface(src, w, h, SDL_SCALEMODE_LINEAR);
    SDL_DestroySurface(src);
    return scaled;
}

static ImageState load(Image *img, const char *path, int64_t mtime, int max_w, int max_h)
{
    if (loaded_this_frame)
        return IMAGE_PENDING;
    loaded_this_frame = true;
    image_clear(img);
    str_copy(img->path, sizeof(img->path), path);
    img->mtime = mtime;
    SDL_Surface *surface = str_ends_with_ci(path, ".pcx") ? NULL : load_scaled(path, max_w, max_h);
    if (surface) {
        img->texture = SDL_CreateTextureFromSurface(target, surface);
        SDL_DestroySurface(surface);
    }
    img->failed = img->texture == NULL;
    return img->failed ? IMAGE_FAILED : IMAGE_READY;
}

static ImageState state_of(const Image *img, SDL_Texture **out)
{
    *out = img->texture;
    return img->failed ? IMAGE_FAILED : IMAGE_READY;
}

ImageState images_thumb(const char *path, int64_t mtime, SDL_Texture **out)
{
    *out = NULL;
    for (int i = 0; i < thumb_count; i++)
        if (thumbs[i].mtime == mtime && SDL_strcmp(thumbs[i].path, path) == 0)
            return state_of(&thumbs[i], out);
    Image *slot = &thumbs[thumb_count < MAX_THUMBS ? thumb_count : thumb_next];
    ImageState state = load(slot, path, mtime, THUMB_W, THUMB_H);
    if (state == IMAGE_PENDING)
        return state;
    if (thumb_count < MAX_THUMBS)
        thumb_count++;
    else
        thumb_next = (thumb_next + 1) % MAX_THUMBS;
    *out = slot->texture;
    return state;
}

ImageState images_full(const char *path, int64_t mtime, SDL_Texture **out)
{
    *out = NULL;
    if (full.path[0] && full.mtime == mtime && SDL_strcmp(full.path, path) == 0)
        return state_of(&full, out);
    int max = (int)SDL_GetNumberProperty(SDL_GetRendererProperties(target), SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
    ImageState state = load(&full, path, mtime, max, max);
    *out = full.texture;
    return state;
}

void images_forget(const char *path)
{
    for (int i = 0; i < thumb_count; i++) {
        if (SDL_strcmp(thumbs[i].path, path) == 0) {
            if (thumbs[i].texture)
                SDL_DestroyTexture(thumbs[i].texture);
            thumbs[i].texture = NULL;
            thumbs[i].failed = true;
            thumbs[i].mtime = -1;
        }
    }
    if (SDL_strcmp(full.path, path) == 0)
        image_clear(&full);
}

void images_shutdown(void)
{
    for (int i = 0; i < thumb_count; i++)
        image_clear(&thumbs[i]);
    thumb_count = 0;
    thumb_next = 0;
    image_clear(&full);
}
