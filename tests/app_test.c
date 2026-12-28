#include "core/app.h"
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

typedef struct {
    uint64_t time;
    LfEvent events[8];
    int next, count;
    const char *last_log;
} Fake;

static uint64_t clock_ns(void *ctx)
{
    return ((Fake *)ctx)->time;
}

static bool poll(void *ctx, LfEvent *event)
{
    Fake *fake = ctx;
    if (fake->next == fake->count)
        return false;
    *event = fake->events[fake->next++];
    return true;
}

static void record(void *ctx, const char *message)
{
    ((Fake *)ctx)->last_log = message;
}

int main(void)
{
    Fake f = { .time = 100, .events = {
        { LF_RESIZE, .size = { 800, 600 } },
        { LF_FOCUS, .enabled = true },
        { LF_POINTER_DOWN, .point = { 1, 2 } },
        { LF_POINTER_MOVE, .point = { 3.5f, 4 } }
    }, .count = 4 };
    LfPlatform platform = { &f, clock_ns, poll, record };
    LfApp app;
    lf_start(&app, &platform);
    lf_frame(&app, &platform);
    CHECK(app.running && app.focused && app.width == 800 && app.height == 600);
    CHECK(app.pressed && app.x == 3.5f && app.y == 4);

    f.time += 10;
    f.events[f.count++] = (LfEvent){ LF_FOCUS, .enabled = false };
    f.events[f.count++] = (LfEvent){ LF_POINTER_DOWN, .point = { 8, 9 } };
    lf_frame(&app, &platform);
    CHECK(!app.pressed && !app.focused && app.y == 4);
    CHECK(strcmp(f.last_log, "Focus lost") == 0);

    f.time += 30;
    f.events[f.count++] = (LfEvent){ LF_PAUSE, .enabled = true };
    f.events[f.count++] = (LfEvent){ LF_FOCUS, .enabled = true };
    lf_frame(&app, &platform);
    CHECK(app.focused && app.paused && app.active_ns == 10);

    f.time += 20;
    f.next = f.count = 0;
    f.events[f.count++] = (LfEvent){ LF_PAUSE, .enabled = false };
    f.events[f.count++] = (LfEvent){ LF_POINTER_DOWN, .point = { 2, 1 } };
    f.events[f.count++] = (LfEvent){ LF_POINTER_UP, .point = { 6, 7 } };
    lf_frame(&app, &platform);
    CHECK(!app.paused && !app.pressed && app.x == 6 && app.y == 7);
    CHECK(app.wall_ns == 60 && app.active_ns == 10);

    f.time += 5;
    f.events[f.count++] = (LfEvent){ .type = LF_QUIT };
    f.events[f.count++] = (LfEvent){ LF_FOCUS, .enabled = false };
    lf_frame(&app, &platform);
    CHECK(!app.running && app.focused && app.wall_ns == 65 && app.active_ns == 15);
    CHECK(strcmp(f.last_log, "Stopped") == 0);
    return 0;
}
