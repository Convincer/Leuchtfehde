#include "platform/board_screen.h"
#include <math.h>

uint32_t *pixels;
unsigned char glyphs[256][8];
static int width, height;
static const uint32_t palette[] = {0xe9ebff, 0xffcf00, 0x369aff, 0xff493d,
                                   0xff43c9, 0x87ff21, 0x01efd6};
enum { INK = 0x17142e, PAPER = 0xeef4ff, GOLD = 0xffcf00 };

static uint32_t team_color(BoardScreen *screen, unsigned player)
{
    return palette[board_palette_index(screen, player)];
}

static void fill_box(int x, int y, int w, int h, uint32_t color)
{
    int right = SDL_min(x + w, width), bottom = SDL_min(y + h, height);
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    for (; y < bottom; y++)
        for (int i = x; i < right; i++)
            pixels[y * width + i] = color | 0xff000000u;
}

static void fill_disc(int x, int y, int r, uint32_t color, int top)
{
    int dx = r;
    for (int dy = 0; dy <= r; dy++) {
        while (dx * dx + dy * dy > r * r)
            dx--;
        if (y + dy >= top)
            fill_box(x - dx, y + dy, 2 * dx + 1, 1, color);
        if (dy && y - dy >= top)
            fill_box(x - dx, y - dy, 2 * dx + 1, 1, color);
    }
}

static void draw_line(LfPoint a, LfPoint b, int r, uint32_t color)
{
    int x = a.x, y = a.y, ex = b.x, ey = b.y;
    int dx = abs(ex - x), dy = -abs(ey - y), sx = x < ex ? 1 : -1, sy = y < ey ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fill_box(x - r, y - r, 2 * r + 1, 2 * r + 1, color);
        if (x == ex && y == ey)
            return;
        int e = err * 2;
        if (e >= dy) {
            err += dy;
            x += sx;
        }
        if (e <= dx) {
            err += dx;
            y += sy;
        }
    }
}

static void draw_label(int cx, int cy, int w, int h, const char *text, uint32_t color)
{
    unsigned char chars[128];
    int n = 0;
    const unsigned char *p = (const unsigned char *)text;
    while (*p && n < 128) {
        unsigned c = *p++;
        if (c == 195 && *p)
            c = (*p++) + 64;
        chars[n++] = c;
    }
    if (!n)
        return;
    int scale = SDL_clamp(SDL_min(w / (8 * n), h / 10), 1, 3);
    int advance = SDL_min(8 * scale, w / n);
    if (advance < 1)
        advance = 1;
    int left = cx - n * advance / 2;
    for (int i = 0; i < n; i++)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                if (glyphs[chars[i]][y] & (128 >> x))
                    fill_box(left + i * advance + x * advance / 8, cy + (y - 4) * scale, scale,
                             scale, color);
}

static bool draw_edge(void *ctx, unsigned i, unsigned j, LfPoint a, LfPoint b, float scale)
{
    BoardScreen *screen = ctx;
    LfGame *game = &screen->game;
    bool forward = game->stations[i].target == j && game->board.sites[i].player == 1;
    bool backward = game->stations[j].target == i && game->board.sites[j].player == 1;
    for (unsigned k = 1; k < screen->drag.count; k++) {
        unsigned drag_from = screen->drag.path[k - 1], drag_to = screen->drag.path[k];
        if (drag_from == i && drag_to == j)
            forward = true;
        if (drag_from == j && drag_to == i)
            backward = true;
    }
    draw_line(a, b, scale / 30, forward || backward ? team_color(screen, 1) : 0x645886);
    if (forward || backward) {
        float t = (game->tick % 75) / 75.f;
        if (backward)
            t = 1 - t;
        fill_disc(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, scale * .09f, PAPER, 0);
    }
    return true;
}

static bool draw_orb(void *ctx, LfPoint p, float scale, const LfSite *site)
{
    if (site->disabled)
        return true;
    BoardScreen *screen = ctx;
    unsigned i = site - screen->game.board.sites;
    int x = p.x, y = p.y, r = scale * .48f;
    if (r < 4)
        r = 4;
    uint32_t color = team_color(screen, site->player);
    fill_disc(x, y, r + 3, 0x30274f, 0);
    fill_disc(x, y, r, color, 0);
    int inner = r - r / 7 - 1;
    fill_disc(x, y, inner, INK, 0);
    int top = y + inner + 1 - (int)((2 * inner + 1) * screen->liquid[i] / LF_CAP);
    fill_disc(x, y, inner, color, top);
    if (site->units) {
        char count[16];
        snprintf(count, sizeof count, "%lu", (unsigned long)site->units);
        fill_box(x - 9, y - 5, 18, 11, INK);
        draw_label(x, y, 18, 10, count, PAPER);
    }
    if (screen->game.bonuses && site->bonus && site->bonus <= 4) {
        static const char *icons[] = {"", "+", ">", "S", "*"};
        fill_disc(x, y - r, 6, color, 0);
        draw_label(x, y - r, 12, 10, icons[site->bonus], INK);
    }
    unsigned shields = screen->game.stations[i].shields;
    for (unsigned k = 0; k < shields && k < 16; k++) {
        static const int dx[] = {0, 7, 10, 7, 0, -7, -10, -7}, dy[] = {-10, -7, 0, 7, 10, 7, 0, -7};
        int d = r + 4 + 5 * (k / 8);
        fill_disc(x + dx[k % 8] * d / 10, y + dy[k % 8] * d / 10, 2, color, 0);
    }
    return true;
}

static void draw_controls(BoardScreen *screen)
{
    LfLayout layout = board_layout(screen, width, height);
    if (layout.modal)
        fill_box(0, 0, width, height, INK);
    if (screen->game.state == LF_ENDED && !layout.modal)
        draw_label(width / 2, height / 6, width, 32,
                   screen->game.won ? (screen->menu.german ? "Sieg" : "Victory")
                                    : (screen->menu.german ? "Niederlage" : "Defeat"),
                   PAPER);
    for (unsigned i = 0; i < layout.count; i++) {
        LfItem item = layout.items[i];
        int x = item.x, y = item.y, w = item.w, h = item.h, cx = x + w / 2, cy = y + h / 2;
        uint32_t foreground = PAPER;
        if (item.action) {
            uint32_t background = item.action == screen->menu.pressed ? GOLD : PAPER;
            if (item.style == UI_SWATCH)
                background = palette[1 + item.action - UI_YELLOW];
            int r = SDL_min(h, w) / 4;
            fill_box(x + r, y, w - 2 * r, h, background);
            fill_box(x, y + r, w, h - 2 * r, background);
            for (int j = 0; j < 4; j++)
                fill_disc(j & 1 ? x + w - r - 1 : x + r, j & 2 ? y + h - r - 1 : y + r, r,
                          background, 0);
            foreground = INK;
        }
        if (item.style == UI_SLIDER) {
            int dx =
                (w * 8 / 10) * (screen->game.speed - LF_MIN_SPEED) / (LF_MAX_SPEED - LF_MIN_SPEED);
            fill_box(x + w / 10, y + h - 5, dx, 3, 0x369aff);
        }
        const char *text = item.text;
        if (item.style == UI_DOTS)
            text = "...";
        if (item.style == UI_SWATCH)
            text = (unsigned)(item.action - UI_YELLOW) == screen->progress.color ? "X" : "";
        if (item.style == UI_AGAIN)
            text = "R";
        draw_label(cx, cy, w - 4, h * 3 / 4, text, foreground);
        if (screen->menu.panel == UI_ORBS && i >= 1 && i <= 4)
            draw_label(x + 8, cy, 14, 12, (const char *[]){"+", ">", "S", "*"}[i - 1], GOLD);
    }
}

static void draw_background(BoardScreen *screen, int w, int h)
{
    static const unsigned skies[] = {214, 163, 167, 165, 167, 164, 148, 185, 195,
                                     164, 195, 163, 148, 165, 185, 163, 195, 164};
    unsigned level = screen->progress.level - 1;
    const LfAsset *sky = lf_asset_find(screen->assets, 65536 + skies[level % 18]);
    if (sky && sky->kind == LF_TEXTURE) {
        unsigned tw = lf_u32(sky->data), th = lf_u32(sky->data + 4);
        unsigned step = (tw << 16) / w;
        for (int y = 0; y < h; y++) {
            const uint8_t *row = sky->data + 8 + 4 * tw * (y * th / h);
            unsigned pos = 0;
            for (int x = 0; x < w; x++, pos += step) {
                const uint8_t *rgb = row + 4 * (pos >> 16);
                pixels[y * w + x] = 0xff000000u | (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
            }
        }
    } else
        fill_box(0, 0, w, h, INK);
}

bool board_render(BoardScreen *screen, int w, int h)
{
    LfView view;
    if (!board_view(screen, &view, w, h))
        return false;
    width = w;
    height = h;
    draw_background(screen, w, h);
    if (!lf_draw_board(&screen->game.board, view, (LfDrawing){screen, draw_edge, draw_orb}))
        return false;
    for (unsigned i = 0; i < screen->game.flying; i++) {
        LfFlight flight = screen->game.flights[i];
        LfPoint p = lf_project(view, (LfPoint){flight.x, flight.y});
        fill_disc(p.x, p.y, 1 + view.scale * (flight.hp > 1 ? .13f : .08f),
                  team_color(screen, flight.player), 0);
    }
    if (screen->drag.count) {
        LfSite a = screen->game.board.sites[screen->drag.path[screen->drag.count - 1]];
        draw_line(lf_project(view, (LfPoint){a.x, a.y}), screen->pointer, 1, PAPER);
    }
    draw_controls(screen);
    return true;
}
