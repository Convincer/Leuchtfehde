#include "platform/board_screen.h"
#include "platform/debug.h"
#include <string.h>
#include <time.h>

#define PROFILE "local/profile.lfp"

#define OPTIONS "local/random.bin"

void board_save_options(BoardScreen *screen)
{
    LfMatch m = screen->menu.options;
    uint8_t bytes[] = {m.stars, m.opponents, m.skill, m.extras};
    if (screen->persistent)
        screen->match_error = !SDL_SaveFile(OPTIONS, bytes, sizeof bytes);
}

static void load_options(BoardScreen *screen)
{
    screen->match_seed = (uint32_t)time(NULL);
    screen->menu.options = (LfMatch){20, 2, 1, screen->progress.bonuses};
    if (!screen->persistent)
        return;
    size_t size;
    uint8_t *bytes = SDL_LoadFile(OPTIONS, &size);
    if (bytes && size == 4 && bytes[3] <= 1) {
        LfMatch m = {bytes[0], bytes[1], bytes[2], bytes[3]};
        if (lf_match_valid(m))
            screen->menu.options = m;
    }
    SDL_free(bytes);
}

static uint32_t current_day(void)
{
    time_t now = time(NULL);
    return now > 0 ? (uint32_t)(now / 86400) + 1 : 1;
}

void board_save(BoardScreen *screen)
{
    if (!screen->persistent)
        return;
    if (!screen->menu.random_match)
        lf_checkpoint(&screen->progress, &screen->game, current_day());
    uint8_t data[LF_SAVE_SIZE];
    if (!lf_encode(data, &screen->progress))
        return;
    if (screen->saved && !memcmp(data, screen->previous, sizeof data))
        return;
    if (!SDL_SaveFile(PROFILE ".tmp", data, sizeof data) ||
        !SDL_RenamePath(PROFILE ".tmp", PROFILE)) {
        LF_DEBUG_LOG("Cannot save profile: %s\n", SDL_GetError());
        screen->saved = false;
        return;
    }
    memcpy(screen->previous, data, sizeof data);
    screen->saved = true;
}

void board_select(BoardScreen *screen, uint32_t level, bool dual)
{
    if (screen->game.state == LF_PLAYING)
        return;
    board_save(screen);
    if (lf_select(&screen->progress, &screen->game, screen->assets, level, dual, current_day()) ||
        (dual && level != screen->progress.level &&
         lf_select(&screen->progress, &screen->game, screen->assets, level, false,
                   current_day()))) {
        screen->menu.random_match = false;
        board_enter(screen);
        screen->tape.count = screen->tape.cursor = screen->drag.count = 0;
        board_save(screen);
    }
}

static bool restore_profile(BoardScreen *screen)
{
    LfProgress progress = lf_new_progress((uint32_t)time(NULL));
    if (screen->persistent && SDL_GetPathInfo(PROFILE, NULL)) {
        SDL_IOStream *file = SDL_IOFromFile(PROFILE, "rb");
        if (!file)
            return false;
        Sint64 size = SDL_GetIOSize(file);
        bool read_ok = size != LF_SAVE_SIZE ||
                       SDL_ReadIO(file, screen->previous, LF_SAVE_SIZE) == LF_SAVE_SIZE;
        if (!SDL_CloseIO(file) || size < 0 || !read_ok)
            return false;
        if (size == LF_SAVE_SIZE && lf_decode(&progress, screen->previous, LF_SAVE_SIZE) &&
            lf_select(&progress, &screen->game, screen->assets, progress.level, progress.dual,
                      current_day())) {
            screen->progress = progress;
            screen->saved = true;
            return true;
        }
        LF_DEBUG_LOG("Invalid profile, moving to " PROFILE ".bad\n");
        if (!SDL_RenamePath(PROFILE, PROFILE ".bad"))
            return false;
        progress = lf_new_progress((uint32_t)time(NULL));
    }
    screen->progress = progress;
    return lf_select(&screen->progress, &screen->game, screen->assets, 1, false, current_day());
}

bool board_finish(BoardScreen *screen)
{
    if (screen->persistent) {
        size_t size;
        if (!SDL_CreateDirectory("local"))
            return false;
        screen->menu.sound = sound_load(SOUND_FILE);
        char *language = SDL_LoadFile(LANGUAGE_FILE, &size);
        screen->menu.german = language && size == 2 && !memcmp(language, "de", 2);
        SDL_free(language);
    }
    if (!restore_profile(screen))
        return false;
    load_options(screen);
    if (screen->persistent)
        screen->menu.panel = UI_MENU;
    screen->fx.play = sound_play;
    screen->fx.context = &screen->sound;
    board_enter(screen);
    return true;
}
