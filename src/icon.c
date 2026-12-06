#include "icon.h"

static const char *const pixels[16] = {
    "..kkkkkkkkkkkk..",
    ".kbbbbbbbbbbbbk.",
    "kbbbbbbbbbbbbbbk",
    "kbbllllllrbbbbbk",
    "kbbrrrrrrrrbbbbk",
    "kbbrrbbbbrrrbbbk",
    "kbbrrbbbbbrrbbbk",
    "kbbrrbbbbbbrrbbk",
    "kbbrrbbbbbbrrbbk",
    "kbbrrbbbbbrrbbbk",
    "kbbrrbbbbrrrbbbk",
    "kbbrrrrrrrrbbbbk",
    "kbbdddddddbbbbbk",
    "kbbbbbbbbbbbbbbk",
    ".kbbbbbbbbbbbbk.",
    "..kkkkkkkkkkkk.."
};

void icon_apply(SDL_Window *window)
{
    SDL_Surface *small = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    if (!small)
        return;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            Uint8 r = 0;
            Uint8 g = 0;
            Uint8 b = 0;
            Uint8 a = 255;
            switch (pixels[y][x]) {
            case 'k':
                r = 0x0E, g = 0x0C, b = 0x0A;
                break;
            case 'b':
                r = 0x2A, g = 0x25, b = 0x1F;
                break;
            case 'r':
                r = 0xC8, g = 0x28, b = 0x1E;
                break;
            case 'l':
                r = 0xE8, g = 0x4F, b = 0x40;
                break;
            case 'd':
                r = 0x6E, g = 0x12, b = 0x0E;
                break;
            default:
                a = 0;
                break;
            }
            SDL_WriteSurfacePixel(small, x, y, r, g, b, a);
        }
    }
    SDL_Surface *icon = SDL_ScaleSurface(small, 64, 64, SDL_SCALEMODE_NEAREST);
    SDL_DestroySurface(small);
    if (!icon)
        return;
    SDL_SetWindowIcon(window, icon);
    SDL_DestroySurface(icon);
}
