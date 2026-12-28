#ifndef LF_DESKTOP_HOST_H
#define LF_DESKTOP_HOST_H
#include <SDL3/SDL.h>
typedef struct {
    SDL_AudioStream *stream;
    Uint8 *bytes;
    Uint32 size;
} Clip;

typedef struct {
    SDL_AudioDeviceID device;
    Clip clips[6];
    unsigned mode;
    bool active;
} Sound;
#endif
