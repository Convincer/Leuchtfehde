#ifndef LF_PROGRESS_H
#define LF_PROGRESS_H
#include "core/game.h"

enum { LF_PACKED = 50 };
typedef struct {
    uint32_t level, unlocked, seed, retries;
    uint32_t minimum_level, minimum_day;
    unsigned speed;
    bool bonuses, dual;
    uint8_t color; /* Zero-based palette index, yellow in existing profiles. */
} LfProgress;

enum { LF_MIN_STARS = 5, LF_MAX_STARS = 50 };
typedef struct {
    unsigned stars, opponents, skill;
    bool extras;
} LfMatch;

bool lf_match_valid(LfMatch options);
void lf_random_board(LfBoard *, LfMatch, uint32_t seed);

LfProgress lf_new_progress(uint32_t seed);
void lf_generate(LfBoard *board, uint32_t level, uint32_t seed);
bool lf_has_dual(const LfBoard *board);
/* On failure both profile and running game are unchanged. */
bool lf_select(LfProgress *progress, LfGame *game, LfAssets assets, uint32_t level, bool dual,
               uint32_t day);
void lf_checkpoint(LfProgress *progress, const LfGame *game, uint32_t day);
#endif
