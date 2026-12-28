#include "core/progress.h"

LfProgress lf_new_progress(uint32_t seed)
{
    return (LfProgress){.level = 1, .unlocked = 1, .seed = seed, .speed = LF_DEFAULT_SPEED};
}

/* Dual starts require equal nonzero counts of primary owned sites and additional sites. */
bool lf_has_dual(const LfBoard *board)
{
    unsigned starts = 0, extra = 0;
    for (unsigned i = 0; i < board->count; ++i) {
        if (board->additional[i])
            ++extra;
        else if (board->sites[i].player)
            ++starts;
    }
    return starts && starts == extra;
}

bool lf_select(LfProgress *progress, LfGame *game, LfAssets assets, uint32_t level, bool dual,
               uint32_t day)
{
    if (!level || level > progress->unlocked)
        return false;
    LfBoard board;
    if (level > LF_PACKED)
        lf_generate(&board, level, progress->seed);
    else if (!lf_board_load(&board, assets, level))
        return false;
    if (dual && !lf_has_dual(&board))
        return false;
    if (!dual) {
        for (unsigned i = 0; i < board.count; ++i)
            if (board.additional[i])
                board.sites[i].player = 0;
    }
    if (progress->level != level)
        progress->retries = 0;
    progress->level = level;
    progress->dual = dual;
    bool limited =
        progress->minimum_day >= day && progress->minimum_level && progress->minimum_level != level;
    lf_game_start(game, &board, progress->speed, progress->bonuses, progress->retries, limited);
    return true;
}

void lf_checkpoint(LfProgress *progress, const LfGame *game, uint32_t day)
{
    progress->speed = game->speed;
    progress->bonuses = game->bonuses;
    progress->retries = game->ai.retries;
    if (game->state != LF_READY && game->ai.retries && !game->ai.difficulty) {
        progress->minimum_level = progress->level;
        progress->minimum_day = day;
    }
    if (game->state == LF_ENDED && game->won && progress->level == progress->unlocked &&
        progress->unlocked < INT32_MAX)
        ++progress->unlocked;
}
