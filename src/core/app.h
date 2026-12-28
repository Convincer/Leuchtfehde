#ifndef LF_APP_H
#define LF_APP_H
#include "platform/platform.h"

typedef struct {
    void (*input)(void *, LfEvent, int, int, uint64_t);
    void *context;
    uint64_t last_ns, wall_ns, active_ns;
    int width, height;
    float x, y;
    bool running, focused, paused, pressed;
} LfApp;

void lf_start(LfApp *app, const LfPlatform *platform);
void lf_frame(LfApp *app, const LfPlatform *platform);
#endif
