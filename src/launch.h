#ifndef DLAUNCH_LAUNCH_H
#define DLAUNCH_LAUNCH_H

#include "config.h"
#include "profile.h"
#include "records.h"

#include <SDL3/SDL.h>

typedef enum {
    LAUNCH_PLAY,
    LAUNCH_LOAD,
    LAUNCH_DEMO
} LaunchKind;

typedef struct {
    LaunchKind kind;
    const Record *record;
} LaunchTarget;

typedef struct {
    char **items;
    int count;
    int cap;
} ArgList;

typedef struct {
    SDL_Process *process;
    char profile_id[64];
    Uint64 start_ticks;
} Game;

const char *launch_check(const Profile *profile, const Port *port);
void launch_build_args(ArgList *args, const Profile *profile, const Port *port, const Config *config, LaunchTarget target);
void launch_command_string(const ArgList *args, bool shorten, char *dst, size_t size);
void args_clear(ArgList *args);

bool game_start(Game *game, const Profile *profile, const ArgList *args, char *error, size_t error_size);
bool game_finished(Game *game, int *exit_code, int64_t *seconds);
bool game_running(const Game *game);
bool game_stop(Game *game, bool force);

#endif
