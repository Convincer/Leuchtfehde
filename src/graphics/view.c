#include "graphics/view.h"
#include <math.h>

bool lf_fit(LfView *view, const LfBoard *board, int width, int height, float extra)
{
    if (!board->count || width <= 0 || height <= 0 || extra < 0)
        return false;
    float left = board->sites[0].x, right = left;
    float bottom = board->sites[0].y, top = bottom;
    for (unsigned i = 1; i < board->count; ++i) {
        float x = board->sites[i].x, y = board->sites[i].y;
        if (x < left)
            left = x;
        if (x > right)
            right = x;
        if (y < bottom)
            bottom = y;
        if (y > top)
            top = y;
    }
    float horizontal = (right - left + 2) / (2 * ((float)width / height));
    float vertical = (top - bottom + 8) / 2;
    float size = (horizontal > vertical ? horizontal : vertical) + extra;
    LfView camera = {{(left + right) / 2, (bottom + top) / 2 - 1},
                     {width / 2.f, height / 2.f},
                     height / (2 * size)};
    if (!isfinite(camera.center.x) || !isfinite(camera.center.y) || !isfinite(camera.scale) ||
        camera.scale <= 0)
        return false;
    *view = camera;
    return true;
}

LfPoint lf_project(LfView camera, LfPoint point)
{
    return (LfPoint){camera.screen.x + (point.x - camera.center.x) * camera.scale,
                     camera.screen.y - (point.y - camera.center.y) * camera.scale};
}

LfPoint lf_unproject(LfView camera, LfPoint point)
{
    return (LfPoint){camera.center.x + (point.x - camera.screen.x) / camera.scale,
                     camera.center.y - (point.y - camera.screen.y) / camera.scale};
}

bool lf_draw_board(const LfBoard *board, LfView camera, LfDrawing drawing)
{
    LfPoint points[LF_MAX_NODES];
    for (unsigned i = 0; i < board->count; ++i)
        points[i] = lf_project(camera, (LfPoint){board->sites[i].x, board->sites[i].y});
    for (unsigned i = 0; i < board->count; ++i) {
        const LfSite *site = &board->sites[i];
        for (unsigned k = 0; k < site->count; ++k) {
            unsigned j = board->neighbours[site->first + k];
            if (i < j && !drawing.link(drawing.context, i, j, points[i], points[j], camera.scale))
                return false;
        }
    }
    for (unsigned i = 0; i < board->count; ++i)
        if (!drawing.site(drawing.context, points[i], camera.scale, &board->sites[i]))
            return false;
    return true;
}
