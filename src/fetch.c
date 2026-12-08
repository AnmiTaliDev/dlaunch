#include "fetch.h"

static const char *curl_message(int code)
{
    switch (code) {
    case 6:
        return "Cannot resolve the mirror address";
    case 7:
        return "Cannot connect to the mirror";
    case 22:
        return "The mirror does not have this file";
    case 23:
        return "Cannot write the downloaded file";
    case 28:
        return "The download timed out";
    case 35:
    case 60:
        return "Secure connection to the mirror failed";
    default:
        return NULL;
    }
}

bool fetch_start(Fetch *fetch, const char *url, const char *dest, char *error, size_t error_size)
{
    if (fetch->process)
        fetch_cancel(fetch);
    char dir[PATH_LEN];
    path_dirname(dir, sizeof(dir), dest);
    if (!path_ensure_dir(dir)) {
        SDL_snprintf(error, error_size, "Cannot create %s", dir);
        return false;
    }
    str_copy(fetch->dest, sizeof(fetch->dest), dest);
    SDL_snprintf(fetch->part, sizeof(fetch->part), "%s.part", dest);
    SDL_RemovePath(fetch->part);
    const char *args[] = {
        "curl", "--fail", "--silent", "--show-error", "--location", "--retry", "2", "--connect-timeout", "20",
        "--user-agent", "dlaunch/" DLAUNCH_VERSION, "--output", fetch->part, url, NULL
    };
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_INHERITED);
    fetch->process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!fetch->process) {
        SDL_snprintf(error, error_size, "Cannot start curl, it is needed for downloads: %s", SDL_GetError());
        return false;
    }
    return true;
}

FetchState fetch_poll(Fetch *fetch, char *error, size_t error_size)
{
    if (!fetch->process)
        return FETCH_IDLE;
    int code = 0;
    if (!SDL_WaitProcess(fetch->process, false, &code))
        return FETCH_RUNNING;
    SDL_DestroyProcess(fetch->process);
    fetch->process = NULL;
    if (code == 0 && path_is_file(fetch->part) && SDL_RenamePath(fetch->part, fetch->dest))
        return FETCH_DONE;
    SDL_RemovePath(fetch->part);
    const char *message = curl_message(code);
    if (message)
        str_copy(error, error_size, message);
    else
        SDL_snprintf(error, error_size, "Download failed, curl exited with code %d", code);
    return FETCH_FAILED;
}

int64_t fetch_received(const Fetch *fetch)
{
    return fetch->process ? SDL_max(path_size(fetch->part), 0) : 0;
}

bool fetch_running(const Fetch *fetch)
{
    return fetch->process != NULL;
}

void fetch_cancel(Fetch *fetch)
{
    if (!fetch->process)
        return;
    SDL_KillProcess(fetch->process, true);
    SDL_WaitProcess(fetch->process, true, NULL);
    SDL_DestroyProcess(fetch->process);
    fetch->process = NULL;
    SDL_RemovePath(fetch->part);
}
