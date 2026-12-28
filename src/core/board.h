#ifndef LF_BOARD_H
#define LF_BOARD_H
#include "content/assets.h"

/* Bounds for the packaged boards, independent of sparse source IDs. */
enum { LF_MAX_NODES = 128, LF_MAX_ARCS = 1024, LF_MAX_PLAYER = 6 };

typedef struct {
    uint32_t id, player, units, bonus;
    float x, y;
    bool disabled;
    unsigned first, count;
} LfSite;

typedef struct {
    uint32_t id, difficulty;
    unsigned count;
    LfSite sites[LF_MAX_NODES];
    unsigned neighbours[LF_MAX_ARCS];  /* Site indices in source order. */
    uint32_t additional[LF_MAX_NODES]; /* Extra owners by index for Dual. */
} LfBoard;

/* Both endpoints are board indices. */
bool lf_board_linked(const LfBoard *board, unsigned from, unsigned to);

/* Input must come from lf_assets_open. No borrowed data after loading. */
bool lf_board_load(LfBoard *out, LfAssets assets, uint32_t id);
#endif
