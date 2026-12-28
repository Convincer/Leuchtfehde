#include "core/progress.h"
#include "core/random.h"

static float distance_squared(const LfSite *from, const LfSite *to)
{
    float dx = from->x - to->x, dy = from->y - to->y;
    return dx * dx + dy * dy;
}

/* Place staggered rows, omitting selected edge and corner sites. */
static void place_grid(LfBoard *board, unsigned size)
{
    unsigned width = 3 + 2 * size, last_row = size ? 6 + 2 * size : 4;
    for (unsigned row = 0; row <= last_row; row += 2) {
        for (unsigned x = 0; x < width; ++x) {
            if (!row && !(x % 2))
                continue;
            if (size && (!row || row == last_row) && (x < 2 || x == width - 2))
                continue;
            if (size && (row == 2 || row == last_row) && (!x || x == width - 1))
                continue;
            LfSite *site = &board->sites[board->count++];
            site->x = ((float)x - width / 2) * (size ? 1.75f : 2);
            site->y = (row + x % 2) * 1.75f - 4;
        }
    }
}

/* Sample points on a fine lattice with a minimum spacing of 1.5 board units. */
static void scatter_sites(LfBoard *board, unsigned size, uint32_t *rng)
{
    unsigned target_count = size == 0 ? 9 : size == 1 ? 15 : 29;
    for (unsigned attempt = 0; board->count < target_count && attempt < 2048; ++attempt) {
        LfSite *site = &board->sites[board->count];
        site->x = lf_random_below(rng, 49 + 16 * size) / 8.f - 3 - size;
        site->y = lf_random_below(rng, 81 + 32 * size) / 8.f - 5 - 2 * size;
        unsigned i = 0;
        while (i < board->count && distance_squared(site, &board->sites[i]) >= 2.25f)
            ++i;
        if (i == board->count)
            ++board->count;
    }
    if (board->count < target_count) {
        board->count = 0;
        place_grid(board, size);
    }
}

/* Gabriel graph on active points. Contains a spanning tree and is reciprocal. */
static void connect_sites(LfBoard *board)
{
    unsigned edge = 0;
    for (unsigned i = 0; i < board->count; ++i) {
        LfSite *from = &board->sites[i];
        from->first = edge;
        if (from->disabled)
            continue;
        for (unsigned j = 0; j < board->count; ++j) {
            LfSite *to = &board->sites[j];
            if (i == j || to->disabled)
                continue;
            float edge_length_squared = distance_squared(from, to);
            unsigned k = 0;
            for (; k < board->count; ++k) {
                LfSite *candidate = &board->sites[k];
                if (!candidate->disabled &&
                    distance_squared(from, candidate) + distance_squared(to, candidate) <
                        edge_length_squared)
                    break;
            }
            if (k == board->count) {
                board->neighbours[edge++] = j;
                ++from->count;
            }
        }
    }
}

static unsigned choose_active_sites(LfBoard *board, unsigned players, unsigned *order,
                                    uint32_t *rng)
{
    for (unsigned i = 0; i < board->count; ++i) {
        board->sites[i].id = i;
        unsigned j = lf_random_below(rng, i + 1);
        if (j != i)
            order[i] = order[j];
        order[j] = i;
    }
    unsigned active_count = board->count - board->count * (20 + lf_random_below(rng, 10)) / 100;
    if (active_count < 2 * players)
        active_count = 2 * players;
    for (unsigned i = active_count; i < board->count; ++i)
        board->sites[order[i]].disabled = true;
    return active_count;
}

static void assign_primary_starts(LfBoard *board, unsigned players, unsigned *order,
                                  unsigned active_count)
{
    /* Maximize the distance to the nearest start already assigned. */
    for (unsigned i = 0; i < players; ++i) {
        float largest_gap = -1;
        unsigned chosen_position = i;
        for (unsigned j = i; j < active_count; ++j) {
            float nearest = 10000;
            for (unsigned k = 0; k < i; ++k) {
                float distance = distance_squared(&board->sites[order[j]], &board->sites[order[k]]);
                if (distance < nearest)
                    nearest = distance;
            }
            if (nearest > largest_gap) {
                largest_gap = nearest;
                chosen_position = j;
            }
        }
        unsigned previous = order[i];
        order[i] = order[chosen_position];
        order[chosen_position] = previous;
        board->sites[order[i]].player = i + 1;
    }
}

static void assign_extra_starts(LfBoard *board, unsigned players, const unsigned *order,
                                unsigned active_count)
{
    for (unsigned i = 0; i < players; ++i) {
        float nearest_distance = 10000;
        unsigned chosen_site = 0;
        for (unsigned j = players; j < active_count; ++j) {
            unsigned k = order[j];
            float distance = distance_squared(&board->sites[order[i]], &board->sites[k]);
            if (!board->additional[k] && distance < nearest_distance) {
                nearest_distance = distance;
                chosen_site = k;
            }
        }
        board->additional[chosen_site] = board->sites[chosen_site].player = i + 1;
    }
}

void lf_generate(LfBoard *board, uint32_t level, uint32_t seed)
{
    _Static_assert(LF_MAX_NODES >= 30 && LF_MAX_ARCS >= 30 * 29, "generator bounds");
    uint32_t rng = seed ^ (level * UINT32_C(2654435761));
    unsigned roll = lf_random_below(&rng, 100), size = roll < 15 ? 0 : roll < 50 ? 1 : 2;
    bool free_layout = lf_random_below(&rng, 10) != 0;
    unsigned players =
        size == 0 ? 2 + lf_random_below(&rng, 2) : (size == 1 ? 2 : 4) + lf_random_below(&rng, 3);
    *board =
        (LfBoard){.id = level,
                  .difficulty = level <= 75 ? 1 + lf_random_below(&rng, 3)
                                            : (level <= 100 ? 2 : 3) + lf_random_below(&rng, 2)};
    if (free_layout)
        scatter_sites(board, size, &rng);
    else
        place_grid(board, size);

    unsigned order[30];
    unsigned active_count = choose_active_sites(board, players, order, &rng);
    connect_sites(board);

    assign_primary_starts(board, players, order, active_count);
    assign_extra_starts(board, players, order, active_count);

    for (unsigned i = 0; i < active_count; ++i) {
        LfSite *site = &board->sites[order[i]];
        site->units = 1 + lf_random_below(&rng, 5);
        if (!site->player && !lf_random_below(&rng, 4))
            site->bonus = 1 + lf_random_below(&rng, 4);
    }
}

bool lf_match_valid(LfMatch options)
{
    return options.stars >= LF_MIN_STARS && options.stars <= LF_MAX_STARS &&
           options.opponents && options.opponents < LF_MAX_PLAYER &&
           options.opponents < options.stars && options.skill <= 2;
}

/* Random matches have no campaign level. Keep their draws independent of saved levels. */
void lf_random_board(LfBoard *board, LfMatch options, uint32_t seed)
{
    if (!lf_match_valid(options))
        return;
    unsigned players = options.opponents + 1;
    unsigned order[LF_MAX_STARS];
    *board = (LfBoard){.difficulty = options.skill * 2};
    /* Grow the sampling area if packing gets tight. Never fall back to a grid. */
    unsigned width = 48;
    while (width * width < 240 * options.stars)
        width += 8;
    for (unsigned i = 0; i < options.stars; ++i) {
        LfSite *site = &board->sites[i];
        for (unsigned attempt = 0;; ++attempt) {
            if (attempt && attempt % 128 == 0)
                width += 8;
            site->x = (float)lf_random_below(&seed, width) / 8 - width / 16.f;
            site->y = (float)lf_random_below(&seed, width * 3 / 2) / 8 - width * 3 / 32.f;
            unsigned j = 0;
            while (j < i && distance_squared(site, &board->sites[j]) >= 2.25f)
                ++j;
            if (j == i)
                break;
        }
        site->id = order[i] = i;
        ++board->count;
    }

    /* Begin with a diameter, then maximize each new start's nearest gap. */
    float diameter = 0;
    unsigned first = 0;
    for (unsigned i = 0; i < board->count; ++i)
        for (unsigned j = 0; j < i; ++j) {
            float d = distance_squared(&board->sites[i], &board->sites[j]);
            if (d > diameter) {
                diameter = d;
                first = i;
            }
        }
    order[first] = 0;
    order[0] = first;
    assign_primary_starts(board, players, order, board->count);
    unsigned offset = lf_random_below(&seed, players);
    for (unsigned i = 0; i < players; ++i) {
        LfSite *site = &board->sites[order[i]];
        site->player = 1 + (i + offset) % players;
        site->units = 5;
    }
    for (unsigned i = players; i < board->count; ++i) {
        LfSite *site = &board->sites[order[i]];
        site->units = 1 + lf_random_below(&seed, 5);
        if (options.extras && (i == players || !lf_random_below(&seed, 4)))
            site->bonus = 1 + lf_random_below(&seed, 4);
    }
    connect_sites(board);
}
