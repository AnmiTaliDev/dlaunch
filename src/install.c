#include "install.h"

#include "util.h"

#ifdef SDL_PLATFORM_LINUX

#include <sys/stat.h>

#define EXE_NAME "dlaunch"

static const char *const managed_prefixes[] = { "/usr/", "/opt/", "/nix/", "/app/", "/snap/", "/bin/", "/sbin/" };

static void share_root(char *dst, size_t size)
{
    char data[PATH_LEN];
    char *pref = SDL_GetPrefPath(NULL, "dlaunch");
    str_copy(data, sizeof(data), pref ? pref : "");
    SDL_free(pref);
    size_t n = SDL_strlen(data);
    if (n > 1 && data[n - 1] == '/')
        data[n - 1] = '\0';
    path_dirname(dst, size, data);
}

static void bin_dir(char *dst, size_t size)
{
    path_join(dst, size, SDL_GetUserFolder(SDL_FOLDER_HOME), ".local/bin");
}

static void bundle_share(char *dst, size_t size)
{
    char up[PATH_LEN];
    path_join(up, sizeof(up), SDL_GetBasePath(), "../share");
    str_copy(dst, size, up);
}

static bool copy_dir(const char *from, const char *to)
{
    StrList names = { 0 };
    dir_list(from, &names);
    bool ok = path_ensure_dir(to);
    for (int i = 0; ok && i < names.count; i++) {
        char src[PATH_LEN];
        char dst[PATH_LEN];
        path_join(src, sizeof(src), from, names.items[i]);
        path_join(dst, sizeof(dst), to, names.items[i]);
        ok = SDL_CopyFile(src, dst);
    }
    strlist_clear(&names);
    return ok;
}

bool install_available(void)
{
    if (SDL_getenv("APPIMAGE"))
        return false;
    const char *base = SDL_GetBasePath();
    if (!base)
        return false;
    for (size_t i = 0; i < SDL_arraysize(managed_prefixes); i++)
        if (SDL_strncmp(base, managed_prefixes[i], SDL_strlen(managed_prefixes[i])) == 0)
            return false;
    char home_local[PATH_LEN];
    path_join(home_local, sizeof(home_local), SDL_GetUserFolder(SDL_FOLDER_HOME), ".local/");
    if (SDL_strncmp(base, home_local, SDL_strlen(home_local)) == 0)
        return false;

    char share[PATH_LEN];
    char fonts[PATH_LEN];
    char exe[PATH_LEN];
    bundle_share(share, sizeof(share));
    path_join(fonts, sizeof(fonts), share, "dlaunch/fonts");
    path_join(exe, sizeof(exe), base, EXE_NAME);
    if (!path_is_dir(fonts) || !path_is_file(exe))
        return false;

    char bin[PATH_LEN];
    char installed[PATH_LEN];
    bin_dir(bin, sizeof(bin));
    path_join(installed, sizeof(installed), bin, EXE_NAME);
    return !path_is_file(installed);
}

bool install_run(char *target, size_t target_size, char *error, size_t error_size)
{
    char from_share[PATH_LEN];
    char to_share[PATH_LEN];
    char bin[PATH_LEN];
    char path_from[PATH_LEN];
    char path_to[PATH_LEN];
    bundle_share(from_share, sizeof(from_share));
    share_root(to_share, sizeof(to_share));
    bin_dir(bin, sizeof(bin));

    if (!path_ensure_dir(bin)) {
        SDL_snprintf(error, error_size, "Cannot create %s: %s", bin, SDL_GetError());
        return false;
    }
    path_join(path_from, sizeof(path_from), SDL_GetBasePath(), EXE_NAME);
    path_join(target, target_size, bin, EXE_NAME);
    if (!SDL_CopyFile(path_from, target) || chmod(target, 0755) != 0) {
        SDL_snprintf(error, error_size, "Cannot install %s: %s", target, SDL_GetError());
        return false;
    }

    static const char *const dirs[] = { "dlaunch/fonts", "dlaunch/licenses" };
    for (size_t i = 0; i < SDL_arraysize(dirs); i++) {
        path_join(path_from, sizeof(path_from), from_share, dirs[i]);
        path_join(path_to, sizeof(path_to), to_share, dirs[i]);
        if (!copy_dir(path_from, path_to)) {
            SDL_snprintf(error, error_size, "Cannot copy %s: %s", dirs[i], SDL_GetError());
            return false;
        }
    }

    char icons[PATH_LEN];
    path_join(icons, sizeof(icons), to_share, "icons/hicolor/scalable/apps");
    path_join(path_from, sizeof(path_from), from_share, "icons/hicolor/scalable/apps/dlaunch.svg");
    path_join(path_to, sizeof(path_to), icons, "dlaunch.svg");
    if (!path_ensure_dir(icons) || !SDL_CopyFile(path_from, path_to)) {
        SDL_snprintf(error, error_size, "Cannot install the icon: %s", SDL_GetError());
        return false;
    }

    char apps[PATH_LEN];
    path_join(apps, sizeof(apps), to_share, "applications");
    path_join(path_from, sizeof(path_from), from_share, "applications/dlaunch.desktop");
    path_join(path_to, sizeof(path_to), apps, "dlaunch.desktop");
    size_t size = 0;
    char *entry = file_read_all(path_from, &size);
    if (!entry || !path_ensure_dir(apps)) {
        SDL_free(entry);
        SDL_snprintf(error, error_size, "Cannot read the desktop entry: %s", SDL_GetError());
        return false;
    }
    char out[4096];
    char *line = entry;
    size_t used = 0;
    while (*line && used < sizeof(out) - PATH_LEN - 8) {
        char *end = SDL_strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : SDL_strlen(line);
        if (SDL_strncmp(line, "Exec=", 5) == 0)
            used += (size_t)SDL_snprintf(out + used, sizeof(out) - used, "Exec=%s\n", target);
        else
            used += (size_t)SDL_snprintf(out + used, sizeof(out) - used, "%.*s\n", (int)len, line);
        line += len + (end ? 1 : 0);
    }
    bool ok = file_write_atomic(path_to, out, used);
    SDL_free(entry);
    if (!ok)
        SDL_snprintf(error, error_size, "Cannot write the desktop entry: %s", SDL_GetError());
    return ok;
}

#else

bool install_available(void)
{
    return false;
}

bool install_run(char *target, size_t target_size, char *error, size_t error_size)
{
    return false;
}

#endif
