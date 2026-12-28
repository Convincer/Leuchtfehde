#ifndef LF_COMBAT_H
#define LF_COMBAT_H
#include "core/game.h"

void lf_reset_station(LfGame *game, unsigned index);
void lf_update_flights(LfGame *game, LfImpact impact, void *context);
#endif
