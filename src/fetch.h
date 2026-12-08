#ifndef DLAUNCH_FETCH_H
#define DLAUNCH_FETCH_H

#include "util.h"

#include <SDL3/SDL.h>

typedef enum {
    FETCH_IDLE,
    FETCH_RUNNING,
    FETCH_DONE,
    FETCH_FAILED
} FetchState;

typedef struct {
    SDL_Process *process;
    char dest[PATH_LEN];
    char part[PATH_LEN];
} Fetch;

bool fetch_start(Fetch *fetch, const char *url, const char *dest, char *error, size_t error_size);
FetchState fetch_poll(Fetch *fetch, char *error, size_t error_size);
int64_t fetch_received(const Fetch *fetch);
bool fetch_running(const Fetch *fetch);
void fetch_cancel(Fetch *fetch);

#endif
