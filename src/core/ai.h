#ifndef LF_AI_H
#define LF_AI_H
#include "core/game.h"

void lf_ai_reset(LfGame *game);
void lf_ai_start(LfGame *game);
void lf_ai_capture(LfGame *game, unsigned site, unsigned previous);
void lf_ai_update(LfGame *game);
#endif
