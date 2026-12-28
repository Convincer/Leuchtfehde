#ifndef LF_SCREEN_H
#define LF_SCREEN_H
#include "ui/menu.h"
#include "audio/effects.h"
#include "platform/platform.h"
#include "content/save.h"
#include <stdio.h>
/* The build selects the backend that defines Sound and the file operations. */
#include "host.h"

#define SOUND_FILE "local/sound.txt"
#define LANGUAGE_FILE "local/language.txt"

bool sound_open(Sound *);
void sound_close(Sound *);
void sound_play(void *, LfClip, uint64_t);
void sound_update(Sound *, unsigned mode, unsigned speed, unsigned state, bool active);
unsigned sound_load(const char *);
bool sound_save(const char *, unsigned);

typedef struct {
    Sound sound;
    LfEffects fx;
    bool sound_error;
#ifndef LF_AMIGA
    SDL_Renderer *renderer;
    SDL_Texture *background[8], *circle, *ring, *glow, *wave, *halo, *unit;
    SDL_Texture *tick, *neutral, *hand, *focus, *arrow, *badge, *retry;
    SDL_Texture *bonus[4], *symbol[4];
#endif
    LfPoint pointer;
    uint64_t entered, liquid_us;
    float liquid[LF_MAX_NODES];
    LfMenu menu;
    uint32_t match_seed;
    bool match_error;
    bool language_error;
    LfGame game;
    LfTape tape;
    LfDrag drag;
    LfProgress progress;
    LfAsset index[716];
    LfAssets assets;
    void *bytes;
    bool persistent, saved;
    uint8_t previous[LF_SAVE_SIZE];
} BoardScreen;

void board_save_options(BoardScreen *);
void board_save(BoardScreen *);
void board_select(BoardScreen *, uint32_t level, bool dual);
void board_enter(BoardScreen *);
bool board_view(BoardScreen *, LfView *, int, int);
bool board_step(BoardScreen *, uint64_t);
bool board_finish(BoardScreen *);
unsigned board_palette_index(const BoardScreen *screen, unsigned player);
bool board_render(BoardScreen *, int, int);
LfLayout board_layout(BoardScreen *, int, int);
void board_input(void *, LfEvent, int, int, uint64_t);
#endif
