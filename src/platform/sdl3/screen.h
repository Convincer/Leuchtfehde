#ifndef LF_DESKTOP_SCREEN_H
#define LF_DESKTOP_SCREEN_H
#include "platform/board_screen.h"

bool board_open(BoardScreen *, SDL_Renderer *, bool persistent, bool audio, bool *quit);
bool font_open(SDL_Renderer *);
bool font_draw(SDL_Renderer *, SDL_FRect, const char *, SDL_Color);
#endif
