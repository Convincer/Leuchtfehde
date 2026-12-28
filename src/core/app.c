#include "core/app.h"

void lf_start(LfApp *app, const LfPlatform *platform)
{
    *app = (LfApp){.running = true, .last_ns = platform->now_ns(platform->context)};
    platform->log(platform->context, "Started");
}

void lf_frame(LfApp *app, const LfPlatform *platform)
{
    if (!app->running)
        return;

    /* Charge the interval to the state at the previous frame boundary. */
    void *ctx = platform->context;
    uint64_t now = platform->now_ns(ctx);
    if (now >= app->last_ns) {
        uint64_t elapsed = now - app->last_ns;
        app->last_ns = now;
        app->wall_ns += elapsed;
        if (app->focused && !app->paused)
            app->active_ns += elapsed;
    }

    LfEvent event;
    while (platform->poll(ctx, &event)) {
        if (app->input &&
            ((app->focused && !app->paused) || event.type == LF_FOCUS || event.type == LF_PAUSE))
            app->input(app->context, event, app->width, app->height, app->active_ns);
        switch (event.type) {
        case LF_PAUSE_KEY:
        case LF_RESTART_KEY:
        case LF_FASTER_KEY:
        case LF_SLOWER_KEY:
        case LF_BONUS_KEY:
        case LF_PREVIOUS_KEY:
        case LF_NEXT_KEY:
        case LF_MODE_KEY:
            break;
        case LF_RESIZE:
            app->width = event.size.width;
            app->height = event.size.height;
            platform->log(ctx, "Resized");
            break;
        case LF_FOCUS:
            app->focused = event.enabled;
            if (!app->focused)
                app->pressed = false;
            platform->log(ctx, app->focused ? "Focus gained" : "Focus lost");
            break;
        case LF_PAUSE:
            app->paused = event.enabled;
            app->pressed = false;
            platform->log(ctx, app->paused ? "Paused" : "Resumed");
            break;
        case LF_POINTER_DOWN:
        case LF_POINTER_MOVE:
        case LF_POINTER_UP:
            if (app->focused && !app->paused) {
                app->x = event.point.x;
                app->y = event.point.y;
                if (event.type != LF_POINTER_MOVE)
                    app->pressed = event.type == LF_POINTER_DOWN;
            }
            break;
        case LF_QUIT:
            app->running = app->pressed = false;
            platform->log(ctx, "Stopped");
            return;
        }
    }
}
