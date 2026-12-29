#include "core/game.h"

static unsigned site_at(const LfBoard *board, float x, float y)
{
    /* Half the minimum spacing between sites on generated boards. */
    const float radius = .75f;
    float closest_squared = radius * radius;
    unsigned closest = LF_NONE;
    for (unsigned i = 0; i < board->count; ++i) {
        const LfSite *site = &board->sites[i];
        float dx = x - site->x, dy = y - site->y, distance_squared = dx * dx + dy * dy;
        if (!site->disabled && distance_squared < closest_squared) {
            closest = i;
            closest_squared = distance_squared;
        }
    }
    return closest;
}

void lf_drag_visit(LfDrag *drag, const LfGame *game, float x, float y, bool down)
{
    const LfBoard *board = &game->board;
    if (down)
        drag->count = 0;
    if (game->state >= LF_PAUSED || (!down && !drag->count))
        return;
    unsigned i = site_at(board, x, y);
    if (i == LF_NONE)
        return;
    for (unsigned k = 0; k < drag->count; ++k)
        if (drag->path[k] == i) {
            drag->count = k + 1;
            return;
        }
    if (down) {
        if (board->sites[i].player != 1)
            return;
    } else {
        unsigned last = drag->path[drag->count - 1];
        if (board->sites[last].player != 1 || !lf_board_linked(board, last, i))
            return;
    }
    drag->path[drag->count++] = i;
}

bool lf_release(LfDrag *drag, LfGame *game, LfTape *tape, float x, float y)
{
    lf_drag_visit(drag, game, x, y, false);
    unsigned path_length = drag->count;
    drag->count = 0;
    if (!path_length || site_at(&game->board, x, y) != drag->path[path_length - 1])
        return false;
    unsigned order_count = path_length == 1 ? 1 : path_length - 1;
    if (order_count > LF_ORDERS - tape->count)
        return false;
    for (unsigned k = 0; k < order_count; ++k)
        if (game->board.sites[drag->path[k]].player != 1)
            return false;
    for (unsigned k = 0; k < order_count; ++k) {
        unsigned to = path_length == 1 ? LF_NONE : drag->path[k + 1];
        if (!lf_record(game, tape, (LfOrder){game->tick, 1, drag->path[k], to}))
            return false;
    }
    return true;
}
