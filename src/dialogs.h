#ifndef DLAUNCH_DIALOGS_H
#define DLAUNCH_DIALOGS_H

#include "util.h"

#include <SDL3/SDL.h>

typedef enum {
    DIALOG_ADD_MODS,
    DIALOG_PICK_IWAD,
    DIALOG_ADD_IWAD_DIR,
    DIALOG_ADD_MOD_DIR,
    DIALOG_ADD_PORT,
    DIALOG_SET_PORT_PATH,
    DIALOG_IMPORT_PROFILE,
    DIALOG_EXPORT_PROFILE
} DialogKind;

typedef struct {
    DialogKind kind;
    int tag;
    StrList files;
} DialogResult;

bool dialogs_init(void);
Uint32 dialogs_event_type(void);
void dialog_open(SDL_Window *window, DialogKind kind, int tag, const char *default_location);
void dialog_result_free(DialogResult *result);

#endif
