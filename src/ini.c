#include "ini.h"
#include "util.h"

#include <SDL3/SDL.h>

bool ini_parse_file(const char *path, IniHandler handler, void *userdata)
{
    size_t size = 0;
    char *data = file_read_all(path, &size);
    if (!data)
        return false;

    char section[128] = "";
    char *line = data;
    while (line && *line) {
        char *next = SDL_strchr(line, '\n');
        if (next)
            *next++ = '\0';
        str_trim(line);
        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') {
            line = next;
            continue;
        }
        if (line[0] == '[') {
            char *end = SDL_strchr(line, ']');
            if (end) {
                *end = '\0';
                str_copy(section, sizeof(section), line + 1);
                str_trim(section);
                handler(userdata, section, NULL, NULL);
            }
            line = next;
            continue;
        }
        char *eq = SDL_strchr(line, '=');
        if (eq) {
            *eq = '\0';
            char *key = line;
            char *value = eq + 1;
            str_trim(key);
            str_trim(value);
            handler(userdata, section, key, value);
        }
        line = next;
    }
    SDL_free(data);
    return true;
}

static void writer_append(IniWriter *w, const char *s)
{
    size_t n = SDL_strlen(s);
    if (w->len + n + 1 > w->cap) {
        w->cap = (w->len + n + 1) * 2;
        w->data = SDL_realloc(w->data, w->cap);
    }
    SDL_memcpy(w->data + w->len, s, n);
    w->len += n;
    w->data[w->len] = '\0';
}

void ini_section(IniWriter *w, const char *name)
{
    if (w->len > 0)
        writer_append(w, "\n");
    writer_append(w, "[");
    writer_append(w, name);
    writer_append(w, "]\n");
}

void ini_str(IniWriter *w, const char *key, const char *value)
{
    writer_append(w, key);
    writer_append(w, " = ");
    for (const char *p = value; *p; p++) {
        char c[2] = { (*p == '\n' || *p == '\r') ? ' ' : *p, '\0' };
        writer_append(w, c);
    }
    writer_append(w, "\n");
}

void ini_int(IniWriter *w, const char *key, int64_t value)
{
    char buf[32];
    SDL_snprintf(buf, sizeof(buf), "%" SDL_PRIs64, value);
    ini_str(w, key, buf);
}

void ini_bool(IniWriter *w, const char *key, bool value)
{
    ini_str(w, key, value ? "true" : "false");
}

bool ini_save(IniWriter *w, const char *path)
{
    bool ok = file_write_atomic(path, w->data ? w->data : "", w->len);
    SDL_free(w->data);
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
    return ok;
}

bool ini_parse_bool(const char *value)
{
    return SDL_strcasecmp(value, "true") == 0 || SDL_strcmp(value, "1") == 0 || SDL_strcasecmp(value, "yes") == 0;
}

int64_t ini_parse_int(const char *value)
{
    return (int64_t)SDL_strtoll(value, NULL, 10);
}
