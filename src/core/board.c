#include "core/board.h"

static unsigned site_index(const LfBoard *board, uint32_t id)
{
    unsigned i = 0;
    while (i < board->count && board->sites[i].id != id)
        ++i;
    return i;
}

bool lf_board_linked(const LfBoard *board, unsigned from, unsigned to)
{
    const LfSite *site = &board->sites[from];
    for (unsigned k = 0; k < site->count; ++k)
        if (board->neighbours[site->first + k] == to)
            return true;
    return false;
}

bool lf_board_load(LfBoard *out, LfAssets assets, uint32_t id)
{
    LfLevel level = {0};
    for (size_t i = 0; i < assets.count; ++i) {
        LfLevel candidate;
        if (lf_level(&assets.items[i], &candidate) && candidate.id == id) {
            if (level.id)
                return false;
            level = candidate;
        }
    }
    if (!level.id || level.node_count > LF_MAX_NODES || level.edge_count > LF_MAX_ARCS)
        return false;

    LfBoard board = {.id = id, .difficulty = level.difficulty, .count = level.node_count};
    unsigned first = 0;
    for (unsigned i = 0; i < board.count; ++i) {
        LfNode node;
        if (!lf_node(&level, i, &node) || node.player > LF_MAX_PLAYER ||
            (node.disabled && (node.player || node.count)))
            return false;
        board.sites[i] = (LfSite){node.id, node.player,   node.units, node.bonus, node.x,
                                  node.y,  node.disabled, first,      0};
        first += node.count;
    }
    for (unsigned k = 0; k < level.start_count; ++k) {
        const uint8_t *start = level.starts + 8 * k;
        unsigned i = site_index(&board, lf_u32(start));
        uint32_t owner = lf_u32(start + 4);
        if (i == board.count || board.sites[i].disabled || board.sites[i].player || !owner ||
            owner > LF_MAX_PLAYER)
            return false;
        board.sites[i].player = owner;
        board.additional[i] = owner;
    }
    for (unsigned i = 0; i < board.count; ++i) {
        LfSite *site = &board.sites[i];
        unsigned end = i + 1 < board.count ? board.sites[i + 1].first : level.edge_count;
        for (unsigned k = site->first; k < end; ++k) {
            unsigned j = site_index(&board, lf_u32(level.edges + 4 * k));
            if (j == board.count || j == i || lf_board_linked(&board, i, j))
                return false;
            board.neighbours[k] = j;
            ++site->count;
        }
    }
    for (unsigned i = 0; i < board.count; ++i) {
        const LfSite *site = &board.sites[i];
        for (unsigned k = 0; k < site->count; ++k)
            if (!lf_board_linked(&board, board.neighbours[site->first + k], i))
                return false;
    }
    *out = board;
    return true;
}
