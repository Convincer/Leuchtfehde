#ifndef LF_PLATFORM_H
#define LF_PLATFORM_H
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LF_RESIZE,
    LF_FOCUS,
    LF_PAUSE,
    LF_POINTER_DOWN,
    LF_POINTER_MOVE,
    LF_POINTER_UP,
    LF_QUIT,
    LF_PAUSE_KEY,
    LF_RESTART_KEY,
    LF_FASTER_KEY,
    LF_SLOWER_KEY,
    LF_BONUS_KEY,
    LF_PREVIOUS_KEY,
    LF_NEXT_KEY,
    LF_MODE_KEY
} LfEventType;

typedef struct {
    LfEventType type;
    union {
        struct {
            int width, height;
        } size;
        struct {
            float x, y;
        } point; /* Window units from the top left. */
        bool enabled;
    };
} LfEvent;

typedef struct {
    void *context;
    uint64_t (*now_ns)(void *context);
    bool (*poll)(void *context, LfEvent *event);
    void (*log)(void *context, const char *message);
} LfPlatform;
#endif
