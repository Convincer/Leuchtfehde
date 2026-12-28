/* Integration check with the Leuchtfehde pack. No profile I/O. */
#include "platform/sdl3/screen.h"
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "Line %d: %s %s\n", __LINE__, #x, SDL_GetError());                     \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static BoardScreen screen;
static int window_width, window_height;
static LfClip last, previous;
static uint64_t cue_tick, prior_tick;

static void trace(void *ctx, LfClip clip, uint64_t tick)
{
    (void)ctx;
    previous = last;
    prior_tick = cue_tick;
    last = clip;
    cue_tick = tick;
}

/* The dummy audio driver runs on a separate thread. Wait for the first
   samples to drain even when the test machine is busy. */
static bool playback_started(const Clip *music)
{
    const Uint64 start_ms = SDL_GetTicks();
    int queued;
    do {
        SDL_Delay(10);
        queued = SDL_GetAudioStreamQueued(music->stream);
    } while (queued == (int)music->size && SDL_GetTicks() - start_ms < 2000);
    return queued > 0 && queued < (int)music->size;
}

static void audio_test(const char *file)
{
    Sound sound = {0};
    CHECK(!SDL_GetPathInfo(file, NULL));
    CHECK(sound_open(&sound));
    for (unsigned mode = 0; mode < LF_SOUND_COUNT; ++mode) {
        CHECK(sound_save(file, mode) && sound_load(file) == mode);
        sound_update(&sound, mode, 6, LF_READY, false);
        CHECK((SDL_GetAudioDeviceGain(sound.device) == 0) == (mode == LF_SOUND_OFF));
        for (unsigned id = LF_DEFEAT; id < LF_MUSIC; ++id) {
            sound_play(&sound, id, 0);
            Clip *clip = &sound.clips[id - LF_DEFEAT];
            CHECK(SDL_GetAudioStreamQueued(clip->stream) ==
                  (mode == LF_SOUND_OFF ? 0 : (int)clip->size));
        }
    }
    CHECK(SDL_SaveFile(file, "9", 1) && sound_load(file) == LF_SOUND_ALL);
    CHECK(SDL_RemovePath(file));
    Clip *music = &sound.clips[LF_MUSIC - LF_DEFEAT];
    sound_update(&sound, LF_SOUND_ALL, 6, LF_PLAYING, true);
    CHECK(playback_started(music));
    CHECK(SDL_GetAudioStreamFrequencyRatio(music->stream) == 1.1f);
    CHECK(SDL_ClearAudioStream(music->stream));
    sound_update(&sound, LF_SOUND_EFFECTS, 12, LF_ENDED, true);
    CHECK(SDL_GetAudioStreamQueued(music->stream) > 0);
    CHECK(SDL_GetAudioStreamGain(music->stream) == 0);
    CHECK(SDL_GetAudioStreamFrequencyRatio(music->stream) == 1.5f);
    sound_close(&sound);
}

static void point(LfEventType type, LfPoint p, uint64_t tick)
{
    board_input(&screen, (LfEvent){type, .point = {p.x, p.y}}, window_width, window_height,
                tick * LF_STEP_NS);
}

static LfPoint button(LfAction action)
{
    LfLayout layout = board_layout(&screen, window_width, window_height);
    for (unsigned i = 0; i < layout.count; ++i) {
        LfItem item = layout.items[i];
        if (item.action == action)
            return (LfPoint){item.x + item.w / 2, item.y + item.h / 2};
    }
    fprintf(stderr, "Missing action %d\n", action);
    exit(1);
}

static void click(LfAction action)
{
    CHECK(board_render(&screen, window_width, window_height));
    LfPoint p = button(action);
    point(LF_POINTER_DOWN, p, screen.game.tick);
    point(LF_POINTER_UP, p, screen.game.tick);
    if (!screen.menu.random_match)
        lf_checkpoint(&screen.progress, &screen.game, 1);
}

static LfPoint site(unsigned i)
{
    LfView view;
    CHECK(board_view(&screen, &view, window_width, window_height));
    LfSite node = screen.game.board.sites[i];
    return lf_project(view, (LfPoint){node.x, node.y});
}

static void walk(int width, int height)
{
    window_width = width;
    window_height = height;
    LfGame *game = &screen.game;
    screen.fx.now = 0;
    screen.progress = lf_new_progress(136);
    board_select(&screen, 1, false);
    CHECK(game->state == LF_READY && game->board.count == 2);
    point(LF_POINTER_DOWN, button(UI_MENU), 0);
    point(LF_POINTER_UP, site(1), 0);
    CHECK(!screen.menu.panel && !screen.drag.count);
    point(LF_POINTER_DOWN, site(1), 0);
    board_input(&screen, (LfEvent){.type = LF_RESIZE}, window_width, window_height, 0);
    point(LF_POINTER_UP, site(0), 0);
    CHECK(!screen.tape.count);
    click(UI_MENU);
    CHECK(last == LF_CLICK && cue_tick == 0);
    click(UI_SETTINGS);
    click(UI_LANGUAGE);
    click(UI_SOUND);
    CHECK(screen.menu.sound == LF_SOUND_EFFECTS);
    click(UI_SOUND);
    CHECK(screen.menu.sound == LF_SOUND_OFF);
    click(UI_SOUND);
    CHECK(screen.menu.sound == LF_SOUND_ALL);
    click(UI_PLUS);
    click(UI_MINUS);
    click(UI_BONUS);
    CHECK(game->bonuses && game->speed == 6 && screen.menu.german);
    click(UI_BONUS);
    click(UI_CLOSE);
    click(UI_HELP);
    click(UI_ORBS);
    click(UI_CLOSE);
    click(UI_CLOSE);
    point(LF_POINTER_DOWN, site(1), 200);
    point(LF_POINTER_UP, site(0), 250);
    CHECK(game->state == LF_PLAYING);
    CHECK(board_step(&screen, 250 * LF_STEP_NS) && screen.fx.extra == 0);
    click(UI_MENU);
    CHECK(game->state == LF_PAUSED);
    CHECK(board_step(&screen, game->tick * LF_STEP_NS) && screen.fx.zoom_target == 6);
    click(UI_RESUME);
    CHECK(board_step(&screen, game->tick * LF_STEP_NS) && screen.fx.zoom_target == 0);
    while (game->tick < 1500 && game->state != LF_ENDED)
        CHECK(board_step(&screen, (game->tick + 1) * LF_STEP_NS));
    CHECK(game->won && game->result_tick == game->tick);
    CHECK(last == LF_VICTORY && previous == LF_GAIN && prior_tick == game->result_tick &&
          cue_tick == game->result_tick);
    CHECK(screen.fx.burst[0].tick == game->result_tick &&
          board_render(&screen, window_width, window_height));
    lf_checkpoint(&screen.progress, &screen.game, 1);
    CHECK(screen.progress.unlocked == 2);
    CHECK(screen.fx.burst[0].previous == 2 && screen.fx.next_spark > 0);
    CHECK(board_layout(&screen, window_width, window_height).count == 0);
    CHECK(board_step(&screen, (game->result_tick + 100) * LF_STEP_NS));
    click(UI_NEXT);
    CHECK(game->board.count == 3 && game->state == LF_READY && screen.menu.preview);
    CHECK(board_step(&screen, 0) && screen.fx.extra == 6);
    click(UI_START);
    CHECK(!screen.menu.preview && !screen.tape.count);
    point(LF_POINTER_DOWN, site(0), 0);
    point(LF_POINTER_UP, site(1), 0);
    point(LF_POINTER_DOWN, site(0), 25);
    point(LF_POINTER_UP, site(0), 25);
    CHECK(board_step(&screen, 30000 * LF_STEP_NS));
    fprintf(stderr, "%dx%d level 2 state %u win %d result %llu\n", window_width, window_height,
            game->state, game->won, (unsigned long long)game->result_tick);
    CHECK(game->state == LF_ENDED && !game->won && game->result_tick == 3551);
    CHECK(last == LF_DEFEAT && previous == LF_LOSS && prior_tick == game->result_tick &&
          cue_tick == game->result_tick);
    click(UI_RETRY);
    CHECK(game->state == LF_READY && game->ai.retries == 1);
    uint8_t bytes[LF_SAVE_SIZE];
    CHECK(lf_encode(bytes, &screen.progress));
    LfProgress loaded;
    CHECK(lf_decode(&loaded, bytes, sizeof bytes));
    CHECK(lf_select(&loaded, game, screen.assets, loaded.level, loaded.dual, 1));
    CHECK(game->state == LF_READY && game->ai.retries == 1 && game->board.id == 2);
    click(UI_MENU);
    click(UI_SETTINGS);
    click(UI_LANGUAGE);
    click(UI_CLOSE);
    click(UI_CLOSE);
    board_select(&screen, 2, false);
    point(LF_POINTER_DOWN, site(0), 0);
    point(LF_POINTER_MOVE, site(1), 0);
    CHECK(screen.drag.count == 2 && screen.menu.preview &&
          board_render(&screen, window_width, window_height));
    point(LF_POINTER_UP, site(1), 0);
    CHECK(!screen.menu.preview && game->state == LF_PLAYING && screen.tape.count == 1);
    for (unsigned tick = 1; tick <= 2000 && game->board.sites[1].player != 1; ++tick)
        CHECK(board_step(&screen, tick * LF_STEP_NS));
    CHECK(game->board.sites[1].player == 1 && board_render(&screen, window_width, window_height));
    LfLayout layout = board_layout(&screen, window_width, window_height);
    CHECK(layout.count == 2 && !strcmp(layout.items[0].text, "#2") &&
          layout.items[1].style == UI_DOTS);
    click(UI_MENU);
    click(UI_RETRY);
    board_select(&screen, 2, false);
    LfBoard before = game->board;
    click(UI_MENU);
    click(UI_SETTINGS);
    click(UI_BLUE);
    CHECK(screen.progress.color == 1 && !memcmp(&before, &game->board, sizeof before));
    click(UI_YELLOW);
    click(UI_BONUS);
    CHECK(game->bonuses && screen.menu.preview);
    click(UI_BONUS);
    LfPoint slider = button(UI_SPEED);
    point(LF_POINTER_DOWN, slider, game->tick);
    point(LF_POINTER_MOVE, (LfPoint){window_width, slider.y}, game->tick);
    CHECK(game->speed == LF_MAX_SPEED);
    point(LF_POINTER_UP, (LfPoint){0, slider.y}, game->tick);
    CHECK(game->speed == LF_MIN_SPEED && screen.menu.preview);
    click(UI_CLOSE);
    click(UI_CLOSE);
    game->speed = LF_DEFAULT_SPEED;
    for (unsigned id = 1; id <= 50; ++id) {
        screen.progress.unlocked = 50;
        board_select(&screen, id, false);
        CHECK(board_render(&screen, window_width, window_height));
        if (lf_has_dual(&game->initial)) {
            click(UI_MENU);
            click(UI_SETTINGS);
            click(UI_DUAL);
            CHECK(screen.progress.dual);
            if (screen.menu.preview) {
                click(UI_DUAL);
                CHECK(!screen.progress.dual && screen.menu.preview);
                click(UI_DUAL);
                CHECK(screen.progress.dual && screen.menu.preview);
            }
            click(UI_CLOSE);
            click(UI_CLOSE);
        }
    }
}

/* Check camera timing at several frame rates using normalized node centers
   in a 210-pixel-wide view, with tolerance for frame and pixel rounding. */
static void timing(void)
{
    const unsigned rates[] = {30, 60, 144};
    for (unsigned j = 0; j < SDL_arraysize(rates); ++j) {
        LfEffects fx = {.result_tick = 100};
        lf_transition(&fx, 100 * LF_STEP_NS, LF_ENDED, 0);
        unsigned frame = 1;
        const int right[] = {150, 139, 130, 126};
        for (unsigned i = 0; i < 4; ++i) {
            uint64_t now = (100 + 10 * i) * LF_STEP_NS;
            while (frame * UINT64_C(1000000000) / rates[j] < now - 100 * LF_STEP_NS) {
                lf_transition(&fx, 100 * LF_STEP_NS + frame * UINT64_C(1000000000) / rates[j],
                              LF_ENDED, 0);
                ++frame;
            }
            lf_transition(&fx, now, LF_ENDED, 0);
            float x = 105 + 1.455f * 336 / (10.83f + 2 * fx.extra);
            CHECK(SDL_fabsf(x - right[i]) < 2);
        }
    }
}

static void snapshot(SDL_Surface *surface, const char *path, unsigned tick)
{
    CHECK(board_step(&screen, tick * LF_STEP_NS) &&
          board_render(&screen, window_width, window_height));
    CHECK(SDL_RenderPresent(screen.renderer) && SDL_SaveBMP(surface, path));
}

static void gallery(SDL_Surface *surface)
{
    window_width = 450;
    window_height = 720;
    screen.progress.unlocked = 4;
    snapshot(surface, "build/tutorial.bmp", 75);
    point(LF_POINTER_DOWN, site(1), 100);
    point(LF_POINTER_UP, site(0), 100);
    snapshot(surface, "build/play.bmp", 216);
    snapshot(surface, "build/win.bmp", 305);
    snapshot(surface, "build/burst.bmp", 320);
    snapshot(surface, "build/ripple.bmp", 350);
    snapshot(surface, "build/fireworks.bmp", 400);
    snapshot(surface, "build/next.bmp", 470);
    board_select(&screen, 4, false);
    snapshot(surface, "build/preview.bmp", 530);
    click(UI_START);
    CHECK(board_step(&screen, 530 * LF_STEP_NS));
    snapshot(surface, "build/four.bmp", 590);
    click(UI_MENU);
    snapshot(surface, "build/menu.bmp", 600);
    click(UI_CLOSE);
    point(LF_POINTER_DOWN, site(0), 620);
    point(LF_POINTER_UP, site(2), 620);
    snapshot(surface, "build/attack.bmp", 720);
    click(UI_MENU);
    click(UI_RETRY);
    screen.progress.unlocked = 18;
    screen.progress.bonuses = true;
    board_select(&screen, 18, false);
    click(UI_START);
    snapshot(surface, "build/bonus.bmp", 820);
    screen.progress.unlocked = 599;
    screen.progress.seed = 136;
    board_select(&screen, 598, false);
    click(UI_MENU);
    click(UI_SETTINGS);
    click(UI_BLUE);
    snapshot(surface, "build/options.bmp", 900);
    click(UI_DUAL);
    CHECK(screen.progress.dual && screen.progress.color == 1);
    click(UI_CLOSE);
    click(UI_CLOSE);
    snapshot(surface, "build/dual.bmp", 980);
}

int main(int argc, char **argv)
{
    bool capture = argc == 2 && !strcmp(argv[1], "--gallery");
    bool startup = argc == 2 && !strcmp(argv[1], "--startup");
    if (argc == 2 && !capture && !startup) {
        audio_test(argv[1]);
        SDL_Quit();
        return 0;
    }
    if (!startup)
        CHECK(!sound_open(&screen.sound));
    sound_play(&screen.sound, LF_CLICK, 0);
    sound_close(&screen.sound);
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface *surface = SDL_CreateSurface(capture ? 450 : 720, 720, SDL_PIXELFORMAT_RGBA32);
    CHECK(surface);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    bool quit = false;
    CHECK(renderer);
    if (startup) {
        SDL_Event close = {.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED};
        CHECK(SDL_PushEvent(&close));
        CHECK(!board_open(&screen, renderer, false, false, &quit) && quit);
        SDL_free(screen.bytes);
        CHECK(board_open(&screen, renderer, false, true, &quit) && !quit);
        CHECK(screen.sound.device && screen.wave && screen.game.board.count);
        sound_close(&screen.sound);
        goto done;
    }
    CHECK(board_open(&screen, renderer, false, false, &quit));
    screen.fx.play = trace;
    if (capture) {
        CHECK(SDL_SaveBMP(surface, "build/title.bmp"));
        gallery(surface);
        goto done;
    }
    timing();
    window_width = 405;
    window_height = 720;
    static const LfPoint expected[] = {{156.61f, 373.09f}, {127.86f, 381.29f}, {106.01f, 387.52f}};
    for (unsigned tick = 0; tick <= 40; tick += 20) {
        /* Leave the gold rim unobscured for the raster measurement. */
        screen.drag.count = 1;
        screen.drag.path[0] = 1;
        CHECK(board_step(&screen, tick * LF_STEP_NS));
        screen.pointer = site(1);
        CHECK(board_render(&screen, window_width, window_height));
        screen.drag.count = 0;
        LfPoint p = site(1);
        fprintf(stderr, "tick %u extra %.5f yellow %.2f %.2f\n", tick, screen.fx.extra, p.x, p.y);
        CHECK(SDL_fabsf(p.x - expected[tick / 20].x) < .01f);
        CHECK(SDL_fabsf(p.y - expected[tick / 20].y) < .01f);
        CHECK(SDL_RenderPresent(renderer));
        int left = window_width, right = 0, top = window_height, bottom = 0;
        for (int y = 240; y < 520; ++y)
            for (int x = 0; x < 200; ++x) {
                Uint8 *rgb = (Uint8 *)surface->pixels + y * surface->pitch + 4 * x;
                if (rgb[0] != 255 || rgb[1] != 207 || rgb[2])
                    continue;
                if (x < left)
                    left = x;
                if (x > right)
                    right = x;
                if (y < top)
                    top = y;
                if (y > bottom)
                    bottom = y;
            }
        fprintf(stderr, "gold bounds %d-%d %d-%d\n", left, right, top, bottom);
        CHECK(left < right && top < bottom);
        CHECK(SDL_fabsf((left + right + 1) * .5f - p.x) < 1.5f);
        CHECK(SDL_fabsf((top + bottom + 1) * .5f - p.y) < 1.5f);
        CHECK(tick == 0    ? screen.fx.extra == 6
              : tick == 20 ? screen.fx.extra > 1.59f && screen.fx.extra < 1.61f
                           : screen.fx.extra > 0 && screen.fx.extra < .1f);
    }
    walk(405, 720);
    walk(640, 360);
    walk(320, 480);
    screen.menu.panel = UI_MENU;
    screen.game.state = LF_READY;
    LfProgress campaign = screen.progress;
    click(UI_RANDOM);
    CHECK(screen.menu.random_match && screen.menu.preview);
    click(UI_MORE);
    click(UI_MORE_AI);
    click(UI_SKILL);
    click(UI_EXTRAS);
    CHECK(screen.game.board.count == 21 && screen.game.ai.difficulty == 4);
    LfBoard preview = screen.game.initial;
    click(UI_REROLL);
    CHECK(memcmp(&preview, &screen.game.initial, sizeof preview));
    preview = screen.game.initial;
    click(UI_START);
    CHECK(!screen.menu.preview && !memcmp(&preview, &screen.game.initial, sizeof preview));
    screen.game.state = LF_ENDED;
    screen.game.won = true;
    screen.game.tick = 200;
    screen.game.result_tick = 0;
    click(UI_RETRY);
    CHECK(!screen.menu.preview && !memcmp(&preview, &screen.game.initial, sizeof preview));
    click(UI_MENU);
    click(UI_REROLL);
    CHECK(screen.menu.preview && memcmp(&preview, &screen.game.initial, sizeof preview));
    click(UI_HOME);
    CHECK(!screen.menu.random_match && screen.menu.panel == UI_MENU);
    CHECK(screen.progress.level == campaign.level && screen.progress.unlocked == campaign.unlocked);
    CHECK(screen.progress.retries == campaign.retries && screen.progress.bonuses == campaign.bonuses);
done:
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    SDL_free(screen.bytes);
    SDL_Quit();
    return 0;
}
