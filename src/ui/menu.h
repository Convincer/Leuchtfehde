#ifndef LF_MENU_H
#define LF_MENU_H
#include "core/progress.h"
#include "graphics/view.h"

typedef enum {
    UI_NONE,
    UI_MENU,
    UI_CLOSE,
    UI_HELP,
    UI_SETTINGS,
    UI_LANGUAGE,
    UI_ORBS,
    UI_FIRST,
    UI_PREV,
    UI_NEXT,
    UI_LAST,
    UI_MODE,
    UI_CONFIRM,
    UI_RESUME,
    UI_RETRY,
    UI_MINUS,
    UI_PLUS,
    UI_BONUS,
    UI_SOUND,
    UI_START,
    UI_YELLOW,
    UI_BLUE,
    UI_RED,
    UI_PINK,
    UI_GREEN,
    UI_CYAN,
    UI_SPEED,
    UI_CAMPAIGN, UI_RANDOM, UI_HOME, UI_REROLL,
    UI_FEWER, UI_MORE, UI_LESS_AI, UI_MORE_AI, UI_SKILL, UI_EXTRAS,
    UI_DUAL
} LfAction;

typedef struct {
    LfAction panel, pressed;
    bool german, preview;
    unsigned sound;
    bool random_match;
    LfMatch options;
} LfMenu;

typedef struct {
    float x, y, w, h;
    LfAction action;
    enum { UI_TEXT, UI_DOTS, UI_BADGE, UI_BACK, UI_FORWARD, UI_AGAIN, UI_SWATCH, UI_SLIDER } style;
    char text[128];
} LfItem;

typedef struct {
    LfItem items[16];
    unsigned count;
    bool modal;
} LfLayout;

LfLayout lf_layout(const LfMenu *, const LfGame *, const LfProgress *, LfAssets, int width,
                   int height, bool save_error);
LfAction lf_hit(const LfLayout *, float x, float y);
bool lf_ui_view(LfView *, const LfBoard *, int width, int height);
#endif
