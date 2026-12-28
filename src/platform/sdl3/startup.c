#include "artwork.h"
#include "platform/debug.h"
#include <math.h>

typedef struct {
    BoardScreen *board;
    SDL_AtomicInt progress;
    Uint8 *atlas;
    bool audio;
    char error[512];
} Loader;

static int SDLCALL load_assets(void *context)
{
    Loader *load = context;
    BoardScreen *screen = load->board;
    size_t size;
    screen->bytes = SDL_LoadFile("assets/leuchtfehde.lfa", &size);
    if (!screen->bytes)
        goto failed;
    SDL_SetAtomicInt(&load->progress, 20);
    if (!lf_assets_open(&screen->assets, screen->bytes, size, screen->index,
                        SDL_arraysize(screen->index))) {
        SDL_SetError("Invalid Leuchtfehde pack");
        goto failed;
    }
    SDL_SetAtomicInt(&load->progress, 30);
    load->atlas = liquid_atlas(screen->assets, &load->progress);
    if (!load->atlas) {
        SDL_SetError("Cannot prepare liquid textures");
        goto failed;
    }
    if (load->audio && !sound_open(&screen->sound))
        LF_DEBUG_LOG("Audio unavailable: %s\n", SDL_GetError());
    SDL_SetAtomicInt(&load->progress, 90);
    return 0;
failed:
    SDL_strlcpy(load->error, SDL_GetError(), sizeof load->error);
    SDL_SetAtomicInt(&load->progress, -1);
    return 1;
}

/* Two opposing light trails. The title needs no data from the game pack. */
static SDL_Texture *create_title_image(SDL_Renderer *renderer)
{
    SDL_Surface *surface = SDL_CreateSurface(450, 720, SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return NULL;
    Uint32 seed = 193;
    for (int y = 0; y < 720; ++y) {
        Uint8 *p = (Uint8 *)surface->pixels + y * surface->pitch;
        for (int x = 0; x < 450; ++x, p += 4) {
            float u = x - 225, v = y - 261;
            float radius = sqrtf(u * u + v * v);
            float angle = atan2f(v, u) + 3.141593f;
            float blue = 0, gold = 0, white = 0;
            for (int i = 0; i < 2; ++i) {
                float a = angle - .62f - i * 3.141593f;
                if (a < 0)
                    a += 6.283186f;
                float d = radius - 91 + 12 * a;
                float tail = SDL_max(0.f, 1 - a / 3.1f) * SDL_min(1.f, a * 5);
                float light = tail * tail * (155 / (1 + d * d * .04f) + 75 / (1 + d * d * .0015f));
                float dx = u + (i ? -74 : 74), dy = v + (i ? -53 : 53);
                float dist = sqrtf(dx * dx + dy * dy);
                light += 250 / (1 + dist * dist * .002f) + 150 / (1 + (dist - 22) * (dist - 22));
                white += 210 / (1 + dist * dist * .009f) + 160 / (1 + (dist - 22) * (dist - 22));
                if (i)
                    gold = light;
                else
                    blue = light;
            }
            seed = 1664525u * seed + 1013904223u;
            if ((seed >> 22) == 0)
                white += 40 + (seed & 127);
            float haze = 1 / (1 + radius * radius * .000045f);
            p[0] = (Uint8)SDL_min(255.f, 6 + 20 * haze + gold + .09f * blue + white);
            p[1] = (Uint8)SDL_min(255.f, 10 + 32 * haze + .66f * gold + .73f * blue + white);
            p[2] = (Uint8)SDL_min(255.f, 26 + 85 * haze + .04f * gold + blue + white);
            p[3] = 255;
        }
    }
    SDL_Texture *image = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    return image;
}

static bool draw_title(SDL_Renderer *renderer, SDL_Texture *image, int percent)
{
    int w, h;
    if (!SDL_GetRenderOutputSize(renderer, &w, &h))
        return false;
    float k = SDL_min(w / 450.f, h / 720.f);
    float x = (w - 450 * k) / 2, y = (h - 720 * k) / 2;
    SDL_FRect dst = {x, y, 450 * k, 720 * k};
    SDL_FRect bar = {x + 85 * k, y + 552 * k, 280 * k, 5 * k};
    SDL_FRect fill = bar;
    fill.w *= percent / 100.f;
    char label[16];
    SDL_snprintf(label, sizeof label, "%d %%", percent);
    return SDL_SetRenderDrawColor(renderer, 6, 10, 26, 255) && SDL_RenderClear(renderer) &&
           SDL_RenderTexture(renderer, image, NULL, &dst) &&
           font_draw(renderer, (SDL_FRect){x + 34 * k, y + 403 * k, 382 * k, 62 * k}, "LEUCHTFEHDE",
                     (SDL_Color){242, 248, 255, 255}) &&
           SDL_SetRenderDrawColor(renderer, 39, 55, 85, 255) &&
           SDL_RenderFillRect(renderer, &bar) &&
           SDL_SetRenderDrawColor(renderer, 72, 211, 255, 255) &&
           SDL_RenderFillRect(renderer, &fill) &&
           font_draw(renderer, (SDL_FRect){x + 155 * k, y + 568 * k, 140 * k, 28 * k}, label,
                     (SDL_Color){190, 225, 255, 255}) &&
           SDL_RenderPresent(renderer);
}

bool board_open(BoardScreen *screen, SDL_Renderer *renderer, bool persistent, bool audio,
                bool *quit)
{
    *screen = (BoardScreen){.renderer = renderer, .persistent = persistent};
    *quit = false;
    if (!font_open(renderer))
        return false;
    SDL_Texture *image = create_title_image(renderer);
    if (!image)
        return false;
    Loader load = {.board = screen, .audio = audio};
    bool ok = draw_title(renderer, image, 0);
    Uint64 start = SDL_GetTicks();
    SDL_Thread *worker = ok ? SDL_CreateThread(load_assets, "assets", &load) : NULL;
    if (!worker) {
        SDL_DestroyTexture(image);
        return false;
    }

    int shown = 0;
    while (ok) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                *quit = true;
        }
        if (*quit)
            break;
        int target = SDL_GetAtomicInt(&load.progress);
        if (target < 0)
            break;
        if (target == 90 && worker) {
            SDL_WaitThread(worker, NULL);
            worker = NULL;
            if (!artwork_open(screen, load.atlas) || !board_finish(screen)) {
                ok = false;
                break;
            }
        }
        if (!worker)
            target = 100;
        /* Smooth fast loads without ever overtaking completed work. */
        shown = SDL_min(target, shown + 3);
        ok = draw_title(renderer, image, shown);
        if (shown == 100 && (!persistent || SDL_GetTicks() - start >= 1100))
            break;
        SDL_Delay(persistent ? 16 : 1);
    }
    if (worker)
        SDL_WaitThread(worker, NULL);
    SDL_free(load.atlas);
    SDL_DestroyTexture(image);
    if (SDL_GetAtomicInt(&load.progress) < 0)
        return SDL_SetError("%s", load.error);
    return ok && !*quit;
}
