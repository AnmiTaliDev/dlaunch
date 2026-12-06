#include "font.h"
#include "util.h"

#include <SDL3_ttf/SDL_ttf.h>

typedef struct {
    const char *file;
    float size;
    bool bold;
} FontSpec;

static const FontSpec specs[FONT_COUNT] = {
    [FONT_BODY] = { "IBMPlexSans.ttf", 14, false },
    [FONT_SMALL] = { "IBMPlexSans.ttf", 12, false },
    [FONT_MONO] = { "JetBrainsMono.ttf", 14, false },
    [FONT_MONO_SMALL] = { "JetBrainsMono.ttf", 12, false },
    [FONT_PIXEL] = { "PixelifySans.ttf", 16, false },
    [FONT_PIXEL_LARGE] = { "PixelifySans.ttf", 24, false },
    [FONT_PIXEL_BOLD] = { "PixelifySans.ttf", 24, true },
};

typedef struct {
    Uint64 hash;
    FontId font;
    char *str;
    TTF_Text *text;
    Uint64 last_frame;
} CacheEntry;

static TTF_Font *fonts[FONT_COUNT];
static TTF_TextEngine *engine;
static float font_scale = 1.0f;
static CacheEntry *cache;
static int cache_count;
static int cache_cap;
static Uint64 frame;
static char error[512];
static char font_dir[PATH_LEN];

static bool find_font_dir(char *dst, size_t size)
{
    const char *base = SDL_GetBasePath();
    char candidates[4][PATH_LEN];
    int n = 0;
    const char *env = SDL_getenv("DLAUNCH_FONT_DIR");
    if (env && *env)
        str_copy(candidates[n++], PATH_LEN, env);
    if (base) {
        SDL_snprintf(candidates[n++], PATH_LEN, "%s../share/dlaunch/fonts", base);
        SDL_snprintf(candidates[n++], PATH_LEN, "%s../assets/fonts", base);
    }
    str_copy(candidates[n++], PATH_LEN, DLAUNCH_DATADIR "/fonts");
    for (int i = 0; i < n; i++) {
        char probe[PATH_LEN];
        path_join(probe, sizeof(probe), candidates[i], specs[FONT_BODY].file);
        if (path_is_file(probe)) {
            str_copy(dst, size, candidates[i]);
            return true;
        }
    }
    return false;
}

const char *fonts_dir(void)
{
    return font_dir;
}

const char *fonts_error(void)
{
    return error;
}

bool fonts_init(SDL_Renderer *renderer, float scale)
{
    if (!TTF_Init()) {
        SDL_snprintf(error, sizeof(error), "TTF_Init failed: %s", SDL_GetError());
        return false;
    }
    char *dir = font_dir;
    if (!find_font_dir(font_dir, sizeof(font_dir))) {
        SDL_snprintf(error, sizeof(error), "Font files not found. Install dlaunch or set DLAUNCH_FONT_DIR.");
        return false;
    }
    font_scale = scale;
    for (int i = 0; i < FONT_COUNT; i++) {
        char path[PATH_LEN];
        path_join(path, sizeof(path), dir, specs[i].file);
        fonts[i] = TTF_OpenFont(path, specs[i].size * scale);
        if (!fonts[i]) {
            SDL_snprintf(error, sizeof(error), "Cannot open font %s: %s", path, SDL_GetError());
            return false;
        }
        if (specs[i].bold)
            TTF_SetFontStyle(fonts[i], TTF_STYLE_BOLD);
        TTF_SetFontHinting(fonts[i], TTF_HINTING_LIGHT);
    }
    engine = TTF_CreateRendererTextEngine(renderer);
    if (!engine) {
        SDL_snprintf(error, sizeof(error), "Cannot create text engine: %s", SDL_GetError());
        return false;
    }
    return true;
}

static void cache_clear(void)
{
    for (int i = 0; i < cache_count; i++) {
        TTF_DestroyText(cache[i].text);
        SDL_free(cache[i].str);
    }
    cache_count = 0;
}

bool fonts_set_scale(float scale)
{
    if (scale == font_scale)
        return true;
    cache_clear();
    font_scale = scale;
    for (int i = 0; i < FONT_COUNT; i++)
        if (!TTF_SetFontSize(fonts[i], specs[i].size * scale))
            return false;
    return true;
}

void fonts_shutdown(void)
{
    cache_clear();
    SDL_free(cache);
    cache = NULL;
    cache_cap = 0;
    if (engine)
        TTF_DestroyRendererTextEngine(engine);
    engine = NULL;
    for (int i = 0; i < FONT_COUNT; i++) {
        if (fonts[i])
            TTF_CloseFont(fonts[i]);
        fonts[i] = NULL;
    }
    TTF_Quit();
}

float font_height(FontId font)
{
    return (float)TTF_GetFontHeight(fonts[font]) / font_scale;
}

float text_width(FontId font, const char *text, size_t len)
{
    if (len == 0)
        return 0;
    int w = 0;
    int h = 0;
    TTF_GetStringSize(fonts[font], text, len, &w, &h);
    return (float)w / font_scale;
}

size_t text_fit(FontId font, const char *text, size_t len, float max_width)
{
    if (len == 0 || max_width <= 0)
        return 0;
    int measured_w = 0;
    size_t measured_len = 0;
    TTF_MeasureString(fonts[font], text, len, (int)(max_width * font_scale), &measured_w, &measured_len);
    return measured_len;
}

static Uint64 hash_string(const char *s, size_t len, FontId font)
{
    Uint64 h = 1469598103934665603ULL ^ (Uint64)font;
    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static TTF_Text *cached_text(FontId font, const char *s, size_t len)
{
    Uint64 h = hash_string(s, len, font);
    for (int i = 0; i < cache_count; i++) {
        CacheEntry *e = &cache[i];
        if (e->hash == h && e->font == font && SDL_strlen(e->str) == len && SDL_memcmp(e->str, s, len) == 0) {
            e->last_frame = frame;
            return e->text;
        }
    }
    TTF_Text *text = TTF_CreateText(engine, fonts[font], s, len);
    if (!text)
        return NULL;
    if (cache_count == cache_cap) {
        cache_cap = cache_cap ? cache_cap * 2 : 256;
        cache = SDL_realloc(cache, (size_t)cache_cap * sizeof(CacheEntry));
    }
    CacheEntry *e = &cache[cache_count++];
    e->hash = h;
    e->font = font;
    e->str = SDL_malloc(len + 1);
    SDL_memcpy(e->str, s, len);
    e->str[len] = '\0';
    e->text = text;
    e->last_frame = frame;
    return text;
}

void text_draw(FontId font, float x, float y, const char *s, size_t len, SDL_Color color)
{
    if (len == 0)
        return;
    TTF_Text *text = cached_text(font, s, len);
    if (!text)
        return;
    TTF_SetTextColor(text, color.r, color.g, color.b, color.a);
    TTF_DrawRendererText(text, SDL_roundf(x * font_scale), SDL_roundf(y * font_scale));
}

void text_cache_end_frame(void)
{
    frame++;
    for (int i = 0; i < cache_count;) {
        if (frame - cache[i].last_frame > 300) {
            TTF_DestroyText(cache[i].text);
            SDL_free(cache[i].str);
            cache[i] = cache[--cache_count];
        } else {
            i++;
        }
    }
}
