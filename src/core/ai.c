#include "core/ai.h"
#include "core/random.h"

typedef struct {
    unsigned interval_us, idle_rounds, skip_percent;
} Policy;

/* Planning intervals, idle rounds and skip rates, indexed by effective difficulty. */
static const Policy policies[] = {
    {15000000, 6, 30}, {11000000, 4, 20}, {10000000, 2, 15}, {5000000, 2, 0}, {2500000, 1, 0}};

void lf_ai_reset(LfGame *game)
{
    LfAi *ai = &game->ai;
    unsigned base_difficulty = game->initial.difficulty;
    if (base_difficulty > 4)
        base_difficulty = 4;
    unsigned reduction = ai->retries / 3;
    if (ai->limited && reduction > 1)
        reduction = 1;
    *ai = (LfAi){.random = ai->random,
                 .limited = ai->limited,
                 .retries = ai->retries,
                 .difficulty = reduction < base_difficulty ? base_difficulty - reduction : 0};
    for (unsigned i = 0; i < game->initial.count; ++i)
        ai->distance[i] = LF_NONE;
}

/* Assign distances once per update in acquisition order. The last known friendly
   neighbour wins during propagation, even if an earlier one was closer. */
static void update_distances(LfGame *game, LfPlanner *planner)
{
    const LfBoard *board = &game->board;
    unsigned *distance = game->ai.distance;
    planner->changed = true;
    for (unsigned k = 0; k < planner->count; ++k)
        distance[planner->sites[k]] = LF_NONE;
    for (unsigned pass = 0; pass < planner->count; ++pass) {
        bool progress = false;
        for (unsigned k = 0; k < planner->count; ++k) {
            unsigned i = planner->sites[k];
            if (distance[i] != LF_NONE)
                continue;
            const LfSite *site = &board->sites[i];
            for (unsigned n = 0; n < site->count; ++n) {
                unsigned j = board->neighbours[site->first + n];
                if (board->sites[j].player != site->player) {
                    distance[i] = 0;
                    break;
                }
                if (distance[j] != LF_NONE)
                    distance[i] = distance[j] + 1;
            }
            progress |= distance[i] != LF_NONE;
        }
        if (!progress)
            break;
    }
}

void lf_ai_capture(LfGame *game, unsigned site, unsigned previous)
{
    LfAi *ai = &game->ai;
    ai->distance[site] = LF_NONE;
    if (previous > 1) {
        LfPlanner *planner = &ai->players[previous];
        unsigned kept = 0;
        for (unsigned k = 0; k < planner->count; ++k)
            if (planner->sites[k] != site)
                planner->sites[kept++] = planner->sites[k];
        planner->count = kept;
        update_distances(game, planner);
    }
    unsigned owner = game->board.sites[site].player;
    if (owner > 1) {
        LfPlanner *planner = &ai->players[owner];
        planner->sites[planner->count++] = site;
        update_distances(game, planner);
    }
}

static unsigned choose_target(LfGame *game, LfPlanner *planner, const LfSite *site)
{
    unsigned candidates[LF_MAX_NODES], count = 0, neutral_count = 0;
    unsigned closest_ally = LF_NONE, best_distance = LF_NONE;
    for (unsigned n = 0; n < site->count; ++n) {
        unsigned j = game->board.neighbours[site->first + n];
        unsigned owner = game->board.sites[j].player;
        if (owner != site->player) {
            candidates[count++] = j;
            if (!owner)
                ++neutral_count;
        } else if (game->ai.distance[j] < best_distance) {
            best_distance = game->ai.distance[j];
            closest_ally = j;
        }
    }
    if (!count)
        return closest_ally;
    /* Prefer unowned neighbours while planning the opening orders. */
    if (planner->first && neutral_count) {
        unsigned kept = 0;
        for (unsigned k = 0; k < count; ++k)
            if (!game->board.sites[candidates[k]].player)
                candidates[kept++] = candidates[k];
        planner->first = false;
        count = kept;
    }
    return candidates[lf_random_below(&game->ai.random, count)];
}

static void plan_orders(LfGame *game, LfPlanner *planner)
{
    LfAi *ai = &game->ai;
    Policy policy = policies[ai->difficulty];
    planner->next_us =
        game->elapsed_us + policy.interval_us - lf_random_below(&ai->random, 1000001);
    if (!planner->changed && planner->skipped < policy.idle_rounds) {
        ++planner->skipped;
        return;
    }
    planner->changed = false;
    planner->skipped = 0;
    for (unsigned k = 0; k < planner->count; ++k) {
        unsigned i = planner->sites[k];
        if (!planner->first && lf_random_below(&ai->random, 100) < policy.skip_percent)
            continue;
        game->stations[i].target = choose_target(game, planner, &game->board.sites[i]);
    }
}

void lf_ai_start(LfGame *game)
{
    lf_ai_reset(game);
    for (unsigned i = 0; i < game->board.count; ++i) {
        unsigned owner = game->board.sites[i].player;
        if (owner <= 1)
            continue;
        LfPlanner *planner = &game->ai.players[owner];
        planner->sites[planner->count++] = i;
    }
    for (unsigned owner = 2; owner <= LF_MAX_PLAYER; ++owner) {
        LfPlanner *planner = &game->ai.players[owner];
        if (!planner->count)
            continue;
        planner->first = true;
        update_distances(game, planner);
        /* Preserve the random sequence by consuming the unused initial delay draw. */
        lf_random_below(&game->ai.random, 1000001);
        plan_orders(game, planner);
    }
}

void lf_ai_update(LfGame *game)
{
    for (unsigned owner = 2; owner <= LF_MAX_PLAYER; ++owner) {
        LfPlanner *planner = &game->ai.players[owner];
        if (planner->count && game->elapsed_us > planner->next_us)
            plan_orders(game, planner);
    }
}
