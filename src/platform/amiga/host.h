#ifndef LF_AMIGA_HOST_H
#define LF_AMIGA_HOST_H
#include <stdlib.h>
#include <errno.h>
#include <string.h>
typedef struct {
    unsigned mode;
    bool active;
} Sound;
typedef FILE SDL_IOStream;
typedef int64_t Sint64;
#define SDL_min(a, b) ((a) < (b) ? (a) : (b))
#define SDL_clamp(v, a, b) ((v) < (a) ? (a) : SDL_min(v, b))
#define SDL_IOFromFile fopen
#define SDL_ReadIO(f, b, n) fread(b, 1, n, f)
#define SDL_CloseIO(f) (fclose(f) == 0)
#define SDL_GetError() strerror(errno)
#define SDL_free free
#define SDL_GetPathInfo(path, unused) file_exists(path)
bool file_exists(const char *);
bool SDL_CreateDirectory(const char *);
bool SDL_SaveFile(const char *, const void *, size_t);
bool SDL_RenamePath(const char *, const char *);
long SDL_GetIOSize(FILE *);
void *SDL_LoadFile(const char *, size_t *);
extern uint32_t *pixels;
extern unsigned char glyphs[256][8];
enum { LF_TITLE_WIDTH = 225, LF_TITLE_HEIGHT = 360,
       LF_TITLE_BYTES = LF_TITLE_WIDTH * LF_TITLE_HEIGHT * 3 };
void amiga_draw_title(const uint8_t *rgb, int w, int h, unsigned percent);
#endif
