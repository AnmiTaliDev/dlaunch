#include "archive.h"
#include "inflate.h"

#include <SDL3/SDL.h>

#define ZIP_EOCD 0x06054b50u
#define ZIP_CENTRAL 0x02014b50u
#define ZIP_LOCAL 0x04034b50u

static uint32_t le16(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | (le16(p + 2) << 16);
}

char *gzip_load(const char *path, size_t *size)
{
    size_t len = 0;
    uint8_t *data = (uint8_t *)file_read_all(path, &len);
    if (!data)
        return NULL;
    char *result = NULL;
    if (len >= 18 && data[0] == 0x1f && data[1] == 0x8b && data[2] == 8) {
        uint8_t flags = data[3];
        size_t pos = 10;
        if ((flags & 4) && pos + 2 <= len)
            pos += 2 + le16(data + pos);
        if (flags & 8)
            while (pos < len && data[pos++] != 0) {
            }
        if (flags & 16)
            while (pos < len && data[pos++] != 0) {
            }
        if (flags & 2)
            pos += 2;
        uint8_t *out = NULL;
        size_t out_len = 0;
        size_t used = 0;
        if (pos < len && inflate_raw(data + pos, len - pos, le32(data + len - 4), &out, &out_len, &used) &&
            pos + used + 8 <= len && SDL_crc32(0, out, out_len) == le32(data + pos + used)) {
            result = SDL_realloc(out, out_len + 1);
            if (result) {
                result[out_len] = '\0';
                *size = out_len;
            } else {
                SDL_free(out);
            }
        } else {
            SDL_free(out);
        }
    }
    SDL_free(data);
    if (!result)
        SDL_SetError("%s is not a valid gzip file", path_basename(path));
    return result;
}

static bool safe_name(const char *name)
{
    return name[0] && SDL_strcmp(name, ".") != 0 && SDL_strcmp(name, "..") != 0;
}

static bool fail(char *error, size_t error_size, const char *fmt, const char *arg)
{
    SDL_snprintf(error, error_size, fmt, arg);
    return false;
}

static bool extract_entry(const uint8_t *data, size_t len, const uint8_t *entry, const char *dest_dir, StrList *files,
                          char *error, size_t error_size)
{
    uint32_t flags = le16(entry + 8);
    uint32_t method = le16(entry + 10);
    uint32_t crc = le32(entry + 16);
    size_t csize = le32(entry + 20);
    size_t usize = le32(entry + 24);
    size_t nlen = le16(entry + 28);
    size_t offset = le32(entry + 42);

    char name[256];
    SDL_snprintf(name, sizeof(name), "%.*s", (int)SDL_min(nlen, sizeof(name) - 1), (const char *)entry + 46);
    if (nlen == 0 || name[SDL_strlen(name) - 1] == '/' || name[SDL_strlen(name) - 1] == '\\')
        return true;
    const char *base = name;
    for (const char *p = name; *p; p++)
        if (*p == '/' || *p == '\\')
            base = p + 1;
    if (!safe_name(base))
        return true;
    if (flags & 1)
        return fail(error, error_size, "%s is encrypted", base);
    if (offset + 30 > len || le32(data + offset) != ZIP_LOCAL)
        return fail(error, error_size, "Damaged archive entry %s", base);
    size_t start = offset + 30 + le16(data + offset + 26) + le16(data + offset + 28);
    if (start > len || csize > len - start)
        return fail(error, error_size, "Damaged archive entry %s", base);

    uint8_t *out = NULL;
    size_t out_len = 0;
    if (method == 0) {
        out = SDL_malloc(SDL_max(csize, 1));
        if (out) {
            SDL_memcpy(out, data + start, csize);
            out_len = csize;
        }
    } else if (method == 8) {
        if (!inflate_raw(data + start, csize, usize, &out, &out_len, NULL))
            out = NULL;
    } else {
        return fail(error, error_size, "%s uses an unsupported compression method", base);
    }
    if (!out || out_len != usize || SDL_crc32(0, out, out_len) != crc) {
        SDL_free(out);
        return fail(error, error_size, "Cannot unpack %s", base);
    }
    char path[PATH_LEN];
    path_join(path, sizeof(path), dest_dir, base);
    bool ok = file_write_atomic(path, (const char *)out, out_len);
    SDL_free(out);
    if (!ok)
        return fail(error, error_size, "Cannot write %s", base);
    strlist_push(files, path);
    return true;
}

bool zip_extract(const char *zip_path, const char *dest_dir, StrList *files, char *error, size_t error_size)
{
    size_t len = 0;
    uint8_t *data = (uint8_t *)file_read_all(zip_path, &len);
    if (!data)
        return fail(error, error_size, "Cannot read %s", path_basename(zip_path));
    const uint8_t *eocd = NULL;
    size_t lowest = len > 65557 ? len - 65557 : 0;
    for (size_t i = len >= 22 ? len - 22 : 0; len >= 22 && i + 1 > lowest; i--) {
        if (le32(data + i) == ZIP_EOCD) {
            eocd = data + i;
            break;
        }
        if (i == 0)
            break;
    }
    bool ok = eocd != NULL;
    if (!ok)
        fail(error, error_size, "%s is not a zip archive", path_basename(zip_path));
    if (ok && !path_ensure_dir(dest_dir))
        ok = fail(error, error_size, "Cannot create %s", dest_dir);
    size_t pos = ok ? le32(eocd + 16) : 0;
    uint32_t count = ok ? le16(eocd + 10) : 0;
    for (uint32_t i = 0; ok && i < count; i++) {
        if (pos + 46 > len || le32(data + pos) != ZIP_CENTRAL) {
            ok = fail(error, error_size, "%s has a damaged directory", path_basename(zip_path));
            break;
        }
        ok = extract_entry(data, len, data + pos, dest_dir, files, error, error_size);
        pos += 46 + le16(data + pos + 28) + le16(data + pos + 30) + le16(data + pos + 32);
    }
    SDL_free(data);
    return ok;
}
