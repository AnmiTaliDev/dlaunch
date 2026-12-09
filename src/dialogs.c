#include "dialogs.h"

static Uint32 event_type;

typedef struct {
    DialogKind kind;
    int tag;
} DialogRequest;

static const SDL_DialogFileFilter mod_filters[] = {
    { "Doom mods (wad, pk3, pk7, zip, deh, bex)", "wad;pk3;pk7;zip;pke;deh;bex" },
    { "All files", "*" },
};

static const SDL_DialogFileFilter profile_filters[] = {
    { "dlaunch profiles (ini)", "ini" },
    { "All files", "*" },
};

static const SDL_DialogFileFilter iwad_filters[] = {
    { "IWAD files", "wad" },
    { "All files", "*" },
};

bool dialogs_init(void)
{
    event_type = SDL_RegisterEvents(1);
    return event_type != 0;
}

Uint32 dialogs_event_type(void)
{
    return event_type;
}

static void SDLCALL on_result(void *userdata, const char *const *filelist, int filter)
{
    DialogRequest *req = userdata;
    if (filelist && filelist[0]) {
        DialogResult *result = SDL_calloc(1, sizeof(DialogResult));
        result->kind = req->kind;
        result->tag = req->tag;
        for (int i = 0; filelist[i]; i++)
            strlist_push(&result->files, filelist[i]);
        SDL_Event ev;
        SDL_zero(ev);
        ev.type = event_type;
        ev.user.data1 = result;
        if (!SDL_PushEvent(&ev))
            dialog_result_free(result);
    }
    SDL_free(req);
}

void dialog_open(SDL_Window *window, DialogKind kind, int tag, const char *default_location)
{
    DialogRequest *req = SDL_malloc(sizeof(DialogRequest));
    req->kind = kind;
    req->tag = tag;
    const char *loc = default_location && *default_location ? default_location : NULL;
    switch (kind) {
    case DIALOG_ADD_MODS:
        SDL_ShowOpenFileDialog(on_result, req, window, mod_filters, (int)SDL_arraysize(mod_filters), loc, true);
        break;
    case DIALOG_PICK_IWAD:
        SDL_ShowOpenFileDialog(on_result, req, window, iwad_filters, (int)SDL_arraysize(iwad_filters), loc, false);
        break;
    case DIALOG_IMPORT_PROFILE:
        SDL_ShowOpenFileDialog(on_result, req, window, profile_filters, (int)SDL_arraysize(profile_filters), loc, false);
        break;
    case DIALOG_EXPORT_PROFILE:
        SDL_ShowSaveFileDialog(on_result, req, window, profile_filters, (int)SDL_arraysize(profile_filters), loc);
        break;
    case DIALOG_ADD_IWAD_DIR:
    case DIALOG_ADD_MOD_DIR:
        SDL_ShowOpenFolderDialog(on_result, req, window, loc, false);
        break;
    case DIALOG_ADD_PORT:
    case DIALOG_SET_PORT_PATH:
        SDL_ShowOpenFileDialog(on_result, req, window, NULL, 0, loc, false);
        break;
    }
}

void dialog_result_free(DialogResult *result)
{
    strlist_clear(&result->files);
    SDL_free(result);
}
