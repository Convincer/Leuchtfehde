#ifndef LF_VIEW_H
#define LF_VIEW_H
#include "core/board.h"

typedef struct {
    float x, y;
} LfPoint;
typedef struct {
    LfPoint center, screen;
    float scale;
} LfView;

/* Top-left window units, Y up on the board. An extra of 6 fits the paused/results view. */
bool lf_fit(LfView *view, const LfBoard *board, int width, int height, float extra);
LfPoint lf_project(LfView camera, LfPoint point);
LfPoint lf_unproject(LfView camera, LfPoint point);

typedef struct {
    void *context;
    bool (*link)(void *, unsigned from, unsigned to, LfPoint, LfPoint, float scale);
    bool (*site)(void *, LfPoint, float scale, const LfSite *);
} LfDrawing;

bool lf_draw_board(const LfBoard *board, LfView camera, LfDrawing drawing);
#endif
