#include "platform/board_screen.h"

bool file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    fclose(file);
    return true;
}

long SDL_GetIOSize(FILE *file)
{
    if (fseek(file, 0, SEEK_END))
        return -1;
    long size_bytes = ftell(file);
    rewind(file);
    return size_bytes;
}

void *SDL_LoadFile(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    long size_bytes = SDL_GetIOSize(file);
    void *data = size_bytes > 0 ? malloc(size_bytes) : NULL;
    if (data && fread(data, 1, size_bytes, file) != (size_t)size_bytes) {
        free(data);
        data = NULL;
    }
    fclose(file);
    if (data)
        *size = size_bytes;
    return data;
}

bool SDL_SaveFile(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    if (!file)
        return false;
    bool ok = fwrite(data, 1, size, file) == size;
    return fclose(file) == 0 && ok;
}

/* AmigaDOS Rename cannot replace an existing destination. */
bool SDL_RenamePath(const char *from, const char *to)
{
    if (!rename(from, to))
        return true;
    if (!file_exists(to))
        return false;
    char backup[80];
    snprintf(backup, sizeof backup, "%s.old", to);
    remove(backup);
    if (rename(to, backup))
        return false;
    if (rename(from, to)) {
        rename(backup, to);
        return false;
    }
    remove(backup);
    return true;
}

unsigned sound_load(const char *path)
{
    size_t size_bytes;
    char *data = SDL_LoadFile(path, &size_bytes);
    unsigned mode = data && size_bytes == 1 ? (unsigned)(*data - '0') : LF_SOUND_ALL;
    free(data);
    return mode < LF_SOUND_COUNT ? mode : LF_SOUND_ALL;
}

bool sound_save(const char *path, unsigned mode)
{
    char digit = '0' + mode;
    return SDL_SaveFile(path, &digit, 1);
}
