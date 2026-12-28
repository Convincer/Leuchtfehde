#include "screen.h"
#include "core/app.h"
#include "platform/debug.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>

/* Keep packaged assets and saves together even when started by a shortcut.
   Development builds without adjacent data still use the launch directory. */
static bool package_directory(void)
{
    const char *base = SDL_GetBasePath();
    char *pack = NULL;
    if (!base || SDL_asprintf(&pack, "%sassets/leuchtfehde.lfa", base) < 0)
        return false;
    bool packaged = SDL_GetPathInfo(pack, NULL);
    SDL_free(pack);
    if (!packaged)
        return true;
    wchar_t *path = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", base, strlen(base) + 1);
    bool ok = path && _wchdir(path) == 0;
    SDL_free(path);
    return ok;
}
#endif

static uint64_t ticks(void *ctx)
{
    (void)ctx;
    return SDL_GetTicksNS();
}

static void log_message(void *ctx, const char *message)
{
    (void)ctx;
    (void)message;
    LF_DEBUG_LOG("%s\n", message);
}

static bool poll_event(void *ctx, LfEvent *out)
{
    (void)ctx;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            if (event.key.repeat)
                break;
            switch (event.key.key) {
            case SDLK_SPACE:
                out->type = LF_PAUSE_KEY;
                return true;
            case SDLK_R:
                out->type = LF_RESTART_KEY;
                return true;
            case SDLK_B:
                out->type = LF_BONUS_KEY;
                return true;
            case SDLK_LEFT:
                out->type = LF_PREVIOUS_KEY;
                return true;
            case SDLK_RIGHT:
                out->type = LF_NEXT_KEY;
                return true;
            case SDLK_M:
                out->type = LF_MODE_KEY;
                return true;
            case SDLK_EQUALS:
            case SDLK_PLUS:
            case SDLK_KP_PLUS:
                out->type = LF_FASTER_KEY;
                return true;
            case SDLK_MINUS:
            case SDLK_KP_MINUS:
                out->type = LF_SLOWER_KEY;
                return true;
            }
            break;
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            out->type = LF_QUIT;
            return true;
        case SDL_EVENT_WINDOW_RESIZED:
            *out = (LfEvent){LF_RESIZE, .size = {event.window.data1, event.window.data2}};
            return true;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            *out = (LfEvent){LF_FOCUS, .enabled = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED};
            return true;
        case SDL_EVENT_WINDOW_MINIMIZED:
        case SDL_EVENT_WINDOW_RESTORED:
            *out = (LfEvent){LF_PAUSE, .enabled = event.type == SDL_EVENT_WINDOW_MINIMIZED};
            return true;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button != SDL_BUTTON_LEFT)
                break;
            *out = (LfEvent){event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? LF_POINTER_DOWN
                                                                       : LF_POINTER_UP,
                             .point = {event.button.x, event.button.y}};
            return true;
        case SDL_EVENT_MOUSE_MOTION:
            *out = (LfEvent){LF_POINTER_MOVE, .point = {event.motion.x, event.motion.y}};
            return true;
        }
    }
    return false;
}

/* Exercise the native window and event loop with a bounded lifetime. */
static bool smoke_step(SDL_Window *window, const LfApp *app, int *step)
{
    switch (*step) {
    case 0:
        if (!app->focused)
            return true;
        if (!SDL_SetWindowSize(window, 640, 480))
            return false;
        break;
    case 1:
        if (app->width != 640 || app->height != 480)
            return true;
        if (!SDL_HideWindow(window))
            return false;
        break;
    case 2:
        if (app->focused)
            return true;
        if (!SDL_ShowWindow(window) || !SDL_RaiseWindow(window))
            return false;
        break;
    case 3: {
        if (!app->focused)
            return true;
        SDL_Event close = {.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED};
        close.window.windowID = SDL_GetWindowID(window);
        if (!SDL_PushEvent(&close))
            return false;
        break;
    }
    }
    ++*step;
    return true;
}

static bool capture(SDL_Renderer *renderer, const char *path)
{
    SDL_Surface *frame = SDL_RenderReadPixels(renderer, NULL);
    if (!frame)
        return false;
    bool ok = SDL_SaveBMP(frame, path);
    SDL_DestroySurface(frame);
    return ok;
}

/* Local diagnostic format for the level 1 host. */
static bool tape_file(LfTape *tape, bool write)
{
    FILE *file = fopen("local/replay.txt", write ? "w" : "r");
    if (!file)
        return false;
    bool ok = true;
    if (write) {
        for (unsigned i = 0; i < tape->count; ++i) {
            LfOrder order = tape->orders[i];
            if (fprintf(file, "%llu %u %u %u\n", (unsigned long long)order.tick, order.player,
                        order.from, order.to) < 0)
                ok = false;
        }
    } else {
        char line[96], extra;
        while (fgets(line, sizeof line, file)) {
            unsigned long long tick;
            LfOrder order;
            if (tape->count == LF_ORDERS ||
                sscanf(line, "%18llu %3u %3u %3u %c", &tick, &order.player, &order.from, &order.to,
                       &extra) != 4 ||
                (tape->count && tick < tape->orders[tape->count - 1].tick)) {
                ok = false;
                break;
            }
            order.tick = tick;
            tape->orders[tape->count++] = order;
        }
        ok = ok && !ferror(file) && tape->count;
    }
    return fclose(file) == 0 && ok;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    if (!package_directory()) {
        LF_DEBUG_LOG("Cannot access application directory\n");
        return 1;
    }
#endif
    bool smoke = argc == 2 && strcmp(argv[1], "--smoke") == 0;
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    int result = 1, step = 0;
    LfPlatform platform = {NULL, ticks, poll_event, log_message};
    LfApp app;
    static BoardScreen screen;
    bool replay = argc == 2 && strcmp(argv[1], "--replay") == 0;
    bool record = argc == 2 && strcmp(argv[1], "--record") == 0;
    bool capture_frames = argc == 2 && strcmp(argv[1], "--capture") == 0;
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("Leuchtfehde", 450, 720, SDL_WINDOW_RESIZABLE, &window,
                                     &renderer))
        goto error;

    LF_DEBUG_LOG("Video driver: %s\n", SDL_GetCurrentVideoDriver());
    bool quit = false;
    if (!board_open(&screen, renderer, argc == 1, !capture_frames && !smoke, &quit)) {
        if (!quit)
            goto error;
        result = 0;
        goto done;
    }
    sound_update(&screen.sound, screen.menu.sound, screen.game.speed, screen.game.state, false);
    lf_start(&app, &platform);
    if (replay && !tape_file(&screen.tape, false)) {
        LF_DEBUG_LOG("Cannot read local/replay.txt\n");
        goto done;
    }
    app.context = &screen;
    if (!replay)
        app.input = board_input;
    bool reported = false;
    SDL_GetWindowSize(window, &app.width, &app.height);
    app.focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    app.paused = (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0;
    while (app.running) {
        lf_frame(&app, &platform);
        if (!app.running) {
            board_save(&screen);
            break;
        }
        if (!board_step(&screen, app.active_ns)) {
            LF_DEBUG_LOG("Invalid replay order\n");
            goto done;
        }
        sound_update(&screen.sound, screen.menu.sound, screen.game.speed, screen.game.state,
                     app.focused && !app.paused);
        board_save(&screen);
        if (screen.game.state != LF_ENDED)
            reported = false;
        if (!reported && screen.game.state == LF_ENDED) {
            LF_DEBUG_LOG("%s at tick %llu\n", screen.game.won ? "Victory" : "Defeat",
                    (unsigned long long)screen.game.result_tick);
            reported = true;
        }
        if (!board_render(&screen, app.width, app.height))
            goto error;
        if (capture_frames && !capture(renderer, step ? "local/capture-b.bmp" : "local/capture-a.bmp"))
            goto error;
        if (!SDL_RenderPresent(renderer))
            goto error;
        if (capture_frames) {
            if (step++)
                break;
            if (!SDL_SetWindowSize(window, 540, 720) || !SDL_SyncWindow(window) ||
                !SDL_GetWindowSize(window, &app.width, &app.height))
                goto error;
        }
        if (smoke) {
            if (app.wall_ns > UINT64_C(10000000000)) {
                LF_DEBUG_LOG("Smoke timeout at step %d\n", step);
                goto done;
            }
            if (!smoke_step(window, &app, &step))
                goto error;
        }
        SDL_Delay(16);
    }
    if (record && !tape_file(&screen.tape, true)) {
        LF_DEBUG_LOG("Cannot save local/replay.txt\n");
        goto done;
    }
    result = smoke && step < 4;
    goto done;

error:
    LF_DEBUG_LOG("SDL error: %s\n", SDL_GetError());
done:
    sound_close(&screen.sound);
    SDL_free(screen.bytes);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
