#include "graphics/view.h"
#include <math.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed: %s\n", #x); return 1; } } while (0)

static bool edge(void *ctx, unsigned i, unsigned j, LfPoint a, LfPoint b, float scale)
{
    int *calls = ctx;
    return (*calls)++ == 0 && i == 0 && j == 1 && scale == 60 && a.x < b.x;
}

static bool site(void *ctx, LfPoint p, float scale, const LfSite *s)
{
    int *calls = ctx;
    return ++*calls == (s->id == 9 ? 2 : 3) && p.y == 300 && scale == 60;
}

int main(void)
{
    /* Two sites with sparse descending IDs, x = -2 and +2. */
    uint8_t data[128] = {
        [0]=7, [22]=128, [23]=63, [24]=2, [28]=2, [32]=1, [36]=1,
        [40]=9, [47]=192, [52]=4, [56]=1, [72]=1,
        [76]=3, [83]=64, [104]=1, [108]=1,
        [112]=3, [116]=9, [120]=3, [124]=2
    };
    LfAsset a = {.kind=LF_LEVEL, .size=sizeof data, .data=data};
    LfAssets assets = {&a, 1};
    LfBoard b;
    CHECK(!lf_board_load(&b, assets, 8));
    CHECK(lf_board_load(&b, assets, 7));
    CHECK(b.sites[0].id == 9 && b.sites[0].player == 1 && b.sites[0].units == 4);
    CHECK(b.sites[1].player == 2 && b.neighbours[0] == 1 && b.neighbours[1] == 0);
    LfView v;
    CHECK(!lf_fit(&v, &b, 0, 720, 0));
    CHECK(lf_fit(&v, &b, 360, 720, 0) && v.scale == 60);
    int calls = 0;
    CHECK(lf_draw_board(&b, v, (LfDrawing){&calls, edge, site}) && calls == 3);
    CHECK(lf_fit(&v, &b, 720, 720, 6) && v.scale == 36);
    for (int w = 405; w <= 1080; w += 135) {
        CHECK(lf_fit(&v, &b, w, 720, 0));
        LfPoint p = {12.75f, 693.2f};
        LfPoint q = lf_project(v, lf_unproject(v, p));
        CHECK(fabsf(q.x-p.x) < .001f && fabsf(q.y-p.y) < .001f);
    }
    data[124] = 7;
    CHECK(!lf_board_load(&b, assets, 7));
    data[124] = 2;
    data[120] = 9;
    CHECK(!lf_board_load(&b, assets, 7));
    data[120] = 3;
    data[112] = 9;
    CHECK(!lf_board_load(&b, assets, 7));
    data[112] = 3;
    data[72] = 2;
    data[104] = 2;
    data[108] = 0;
    data[116] = 3;
    CHECK(!lf_board_load(&b, assets, 7));
    data[72] = 1;
    data[104] = 1;
    data[28] = 1;
    data[120] = 2;
    a.size -= 4;
    CHECK(!lf_board_load(&b, assets, 7));
    return 0;
}
