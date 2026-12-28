#ifndef LF_ARTWORK_H
#define LF_ARTWORK_H
#include "screen.h"

#define LF_PI 3.14159265f
enum { LIQUID_SIDE = 53, LIQUID_PHASES = 20, LIQUID_LEVELS = LF_CAP * 4 };

Uint8 *liquid_atlas(LfAssets, SDL_AtomicInt *);
bool artwork_open(BoardScreen *, const Uint8 *);
#endif
