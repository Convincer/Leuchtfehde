#include "core/game.h"
#include "core/ai.h"
#include "core/combat.h"

bool lf_overflow(const LfSite *site)
{
    return site->units >= LF_CAP;
}

static void reset_round(LfGame *game)
{
    lf_ai_reset(game);
    game->board = game->initial;
    game->state = LF_READY;
    game->won = false;
    game->result_tick = 0;
    game->flying = 0;
    game->elapsed_us = 0;
    for (unsigned i = 0; i < game->board.count; ++i) {
        lf_reset_station(game, i);
        LfSite *site = &game->board.sites[i];
        /* Neutral sites defend with shields until their first capture. */
        if (!site->player) {
            game->stations[i].shields = site->units;
            site->units = 0;
        }
    }
}

void lf_game_init(LfGame *game, const LfBoard *board)
{
    lf_game_start(game, board, LF_DEFAULT_SPEED, false, 0, false);
}

void lf_game_start(LfGame *game, const LfBoard *board, unsigned speed, bool bonuses,
                   uint32_t retries, bool limited)
{
    *game = (LfGame){.initial = *board,
                     .speed = speed,
                     .bonuses = bonuses,
                     .ai = {.random = 136, .retries = retries, .limited = limited}};
    reset_round(game);
}

static bool apply_control(LfGame *game, unsigned command, unsigned value)
{
    switch (command) {
    case LF_TOGGLE:
        if (game->state != LF_PLAYING && game->state != LF_PAUSED)
            return false;
        game->state = game->state == LF_PLAYING ? LF_PAUSED : LF_PLAYING;
        return true;
    case LF_RESTART:
        if (game->state != LF_READY && !game->won && game->ai.retries < UINT32_MAX)
            ++game->ai.retries;
        reset_round(game);
        return true;
    case LF_SET_SPEED:
        if (value < LF_MIN_SPEED || value > LF_MAX_SPEED)
            return false;
        game->speed = value;
        return true;
    case LF_SET_BONUSES:
        if (game->state != LF_READY || value > 1)
            return false;
        game->bonuses = value != 0;
        return true;
    default:
        return false;
    }
}

void lf_set_target(LfGame *game, unsigned from, unsigned to)
{
    if (to != LF_NONE && game->board.sites[from].player == game->board.sites[to].player &&
        game->stations[to].target == from)
        game->stations[to].target = LF_NONE;
    game->stations[from].target = to;
}

static bool apply_order(LfGame *game, LfOrder order)
{
    LfBoard *board = &game->board;
    if (order.tick != game->tick)
        return false;
    if (!order.player)
        return apply_control(game, order.from, order.to);
    if (game->state >= LF_PAUSED || order.from >= board->count ||
        board->sites[order.from].player != order.player ||
        (order.to != LF_NONE && !lf_board_linked(board, order.from, order.to)))
        return false;
    if (game->state == LF_READY) {
        if (order.to == LF_NONE)
            return false;
        game->state = LF_PLAYING;
        for (unsigned i = 0; i < board->count; ++i) {
            if (!board->sites[i].player)
                continue;
            lf_reset_station(game, i);
        }
        lf_ai_start(game);
    }
    lf_set_target(game, order.from, order.to);
    return true;
}

bool lf_record(LfGame *game, LfTape *tape, LfOrder order)
{
    if (tape->cursor != tape->count || tape->count >= LF_ORDERS || !apply_order(game, order))
        return false;
    tape->orders[tape->count++] = order;
    ++tape->cursor;
    return true;
}

bool lf_advance(LfGame *game, LfTape *tape, uint64_t active_ns)
{
    return lf_observe(game, tape, active_ns, NULL, NULL);
}

static void simulate_tick(LfGame *game, LfImpact impact, void *context)
{
    ++game->tick;
    game->elapsed_us += 2500u * game->speed;
    lf_ai_update(game);
    for (unsigned i = 0; i < game->board.count; ++i)
        lf_station_update(game, i);
    lf_update_flights(game, impact, context);
}

bool lf_observe(LfGame *game, LfTape *tape, uint64_t active_ns, LfImpact impact, void *context)
{
    uint64_t end = active_ns / LF_STEP_NS;
    if (end < game->tick)
        return false;
    for (;;) {
        while (tape->cursor < tape->count && tape->orders[tape->cursor].tick <= game->tick) {
            if (!apply_order(game, tape->orders[tape->cursor]))
                return false;
            ++tape->cursor;
        }
        if (game->tick == end)
            return true;
        /* Paused games still consume orders. Skip directly to the next one. */
        if (game->state != LF_PLAYING) {
            game->tick = tape->cursor < tape->count && tape->orders[tape->cursor].tick < end
                             ? tape->orders[tape->cursor].tick
                             : end;
            continue;
        }
        simulate_tick(game, impact, context);
    }
}
