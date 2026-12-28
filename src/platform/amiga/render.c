#include "platform/board_screen.h"
#include <math.h>

#define LF_PI 3.14159265358979323846f

uint32_t *pixels;
unsigned char glyphs[256][8];
static int width, height;
static const uint32_t palette[] = {0xe9ebff, 0xffcf00, 0x369aff, 0xff493d,
                                   0xff43c9, 0x87ff21, 0x01efd6};
enum { INK = 0x17142e, PAPER = 0xeef4ff, GOLD = 0xffcf00 };

/* Sample the same RGBA artwork as the desktop backend. Fixed point stepping
   keeps scaling cheap on a 68020; transparent pixels never touch the RTG buffer. */
static uint32_t blend(uint32_t dst, uint32_t src, unsigned a)
{
    unsigned inv = 255 - a;
    unsigned r = (((dst >> 16) & 255) * inv + ((src >> 16) & 255) * a + 127) / 255;
    unsigned g = (((dst >> 8) & 255) * inv + ((src >> 8) & 255) * a + 127) / 255;
    unsigned b = ((dst & 255) * inv + (src & 255) * a + 127) / 255;
    return 0xff000000u | (r << 16) | (g << 8) | b;
}

static void sprite(BoardScreen *screen, unsigned id, LfPoint p, float size,
                   uint32_t color, unsigned opacity, float degrees)
{
    const LfAsset *ref = lf_asset_find(screen->assets, 3 * 65536 + id);
    const LfAsset *image = ref ? lf_asset_find(screen->assets, lf_u32(ref->data)) : NULL;
    if (!image || image->kind != LF_TEXTURE || size < 1)
        return;
    int tw = lf_u32(image->data), th = lf_u32(image->data + 4);
    int dw = (int)size, dh = (int)(size * th / tw);
    if (dh < 1)
        return;
    float angle = degrees * LF_PI / 180;
    int cs = (int)(cosf(angle) * 65536), sn = (int)(sinf(angle) * 65536);
    int radius = degrees ? (dw + dh + 1) / 2 : 0;
    int left = (int)p.x - (degrees ? radius : dw / 2);
    int top = (int)p.y - (degrees ? radius : dh / 2);
    int right = SDL_min(width, left + (degrees ? radius * 2 : dw));
    int bottom = SDL_min(height, top + (degrees ? radius * 2 : dh));
    int step_x = (tw << 16) / dw, step_y = (th << 16) / dh;
    for (int y = top < 0 ? 0 : top; y < bottom; y++) {
        for (int x = left < 0 ? 0 : left; x < right; x++) {
            int sx, sy;
            if (degrees) {
                int dx = x - (int)p.x, dy = y - (int)p.y;
                sx = ((dx * cs + dy * sn) / dw * tw + (tw << 15)) >> 16;
                sy = ((-dx * sn + dy * cs) / dh * th + (th << 15)) >> 16;
            } else {
                sx = ((x - left) * step_x) >> 16;
                sy = ((y - top) * step_y) >> 16;
            }
            if (sx < 0 || sx >= tw || sy < 0 || sy >= th)
                continue;
            const uint8_t *rgba = image->data + 8 + 4 * (sy * tw + sx);
            unsigned a = rgba[3] * opacity / 255;
            if (!a)
                continue;
            uint32_t rgb = ((rgba[0] * ((color >> 16) & 255) / 255) << 16) |
                           ((rgba[1] * ((color >> 8) & 255) / 255) << 8) |
                           (rgba[2] * (color & 255) / 255);
            uint32_t *dst = pixels + y * width + x;
            *dst = a == 255 ? rgb | 0xff000000u : blend(*dst, rgb, a);
        }
    }
}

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
    if (w < 1 || h < 1 || !*text)
        return;
    int lines = 1, longest = 0, n = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p == '\n') {
            if (n > longest)
                longest = n;
            n = 0;
            lines++;
        } else if ((*p & 192) != 128)
            n++;
    }
    if (n > longest)
        longest = n;
    if (!longest)
        return;
    int line_h = h / lines;
    int scale = SDL_clamp(SDL_min(w / (8 * longest), line_h / 10), 1, 3);
    int advance = SDL_min(8 * scale, w / longest);
    if (advance < 1)
        advance = 1;
    const unsigned char *p = (const unsigned char *)text;
    for (int line = 0; line < lines; line++) {
        const unsigned char *start = p;
        n = 0;
        while (*p && *p != '\n') {
            if ((*p & 192) != 128)
                n++;
            p++;
        }
        int left = cx - n * advance / 2;
        int top = cy - lines * line_h / 2 + line * line_h + (line_h - 8 * scale) / 2;
        int i = 0;
        while (start < p) {
            unsigned c = *start++;
            if (c == 195 && start < p)
                c = (*start++) + 64;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++)
                    if (glyphs[c][y] & (128 >> x))
                        fill_box(left + i * advance + x * advance / 8, top + y * scale,
                                 SDL_min(scale, advance), scale, color);
            i++;
        }
        if (*p)
            p++;
    }
}

void amiga_draw_title(const uint8_t *rgb, int w, int h, unsigned percent)
{
    if (w <= 0 || h <= 0)
        return;
    width = w;
    height = h;
    fill_box(0, 0, w, h, 0x060a1a);
    int image_w = SDL_min(w, h * 450 / 720), image_h = image_w * 720 / 450;
    if (image_w < 1 || image_h < 1)
        return;
    int left = (w - image_w) / 2, top = (h - image_h) / 2;
    if (rgb) {
        /* Cover the window without stretching the artwork. Only the backdrop
           is cropped; the title and loading controls retain their safe layout. */
        unsigned step = SDL_min((LF_TITLE_WIDTH << 16) / w, (LF_TITLE_HEIGHT << 16) / h);
        unsigned offset_x = ((LF_TITLE_WIDTH << 16) - w * step) / 2;
        unsigned offset_y = ((LF_TITLE_HEIGHT << 16) - h * step) / 2;
        for (int y = 0; y < h; y++) {
            const uint8_t *row = rgb + 3 * LF_TITLE_WIDTH * ((offset_y + y * step) >> 16);
            for (int x = 0; x < w; x++) {
                const uint8_t *p = row + 3 * ((offset_x + x * step) >> 16);
                pixels[y * w + x] =
                    0xff000000u | (p[0] << 16) | (p[1] << 8) | p[2];
            }
        }
    }
    draw_label(w / 2, top + image_h * 434 / 720, image_w * 382 / 450,
               image_h * 62 / 720, "LEUCHTFEHDE", 0xf2f8ff);
    int bar_x = left + image_w * 85 / 450, bar_y = top + image_h * 552 / 720;
    int bar_w = image_w * 280 / 450, bar_h = image_h * 5 / 720;
    if (bar_h < 2)
        bar_h = 2;
    percent = SDL_min(percent, 100u);
    fill_box(bar_x, bar_y, bar_w, bar_h, 0x273755);
    fill_box(bar_x, bar_y, bar_w * percent / 100, bar_h, 0x48d3ff);
    char label[16];
    snprintf(label, sizeof label, "%u %%", percent);
    draw_label(w / 2, top + image_h * 582 / 720, image_w * 140 / 450,
               image_h * 28 / 720, label, 0xbee1ff);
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
    float dx = b.x - a.x, dy = b.y - a.y, length = hypotf(dx, dy);
    if (length > scale * .8f) {
        dx /= length;
        dy /= length;
        LfPoint start = {a.x + dx * scale * .40f, a.y + dy * scale * .40f};
        LfPoint end = {b.x - dx * scale * .40f, b.y - dy * scale * .40f};
        draw_line(start, end, scale * .045f, 0x645078);
        if (forward || backward) {
            int n = (int)(length / (scale * .54f));
            if (n < 1)
                n = 1;
            for (int k = 0; k < n; k++) {
                float t = (k + .5f) / n;
                float sign = forward && backward ? (t < .5f ? 1 : -1) : forward ? 1 : -1;
                LfPoint tip = {start.x + (end.x - start.x) * t,
                               start.y + (end.y - start.y) * t};
                float d = scale * .12f;
                LfPoint l = {tip.x - sign * dx * d - dy * d, tip.y - sign * dy * d + dx * d};
                LfPoint r = {tip.x - sign * dx * d + dy * d, tip.y - sign * dy * d - dx * d};
                draw_line(l, tip, scale * .025f, team_color(screen, 1));
                draw_line(r, tip, scale * .025f, team_color(screen, 1));
            }
        }
    }
    return true;
}

static void shields(BoardScreen *screen, LfPoint p, float scale, uint32_t color,
                    unsigned count, unsigned active, float radius)
{
    for (unsigned k = 0; k < count; k++) {
        float angle = 90 - (k + .5f) * 360 / count;
        float rad = angle * LF_PI / 180;
        LfPoint q = {p.x + radius * scale * cosf(rad), p.y + radius * scale * sinf(rad)};
        sprite(screen, count == 5 ? 184 : 172, q, scale * (count == 5 ? .34f : .27f),
               color, k < active ? 255 : 85, angle - 90);
    }
}

static bool draw_orb(void *ctx, LfPoint p, float scale, const LfSite *site)
{
    if (site->disabled)
        return true;
    BoardScreen *screen = ctx;
    unsigned i = site - screen->game.board.sites;
    unsigned active = screen->game.stations[i].shields;
    unsigned bonus = screen->game.bonuses && site->bonus <= LF_UNSTABLE ? site->bonus : 0;
    uint32_t color = team_color(screen, site->player);
    if (!site->player)
        shields(screen, p, scale, PAPER, 5, active, .40f);
    else {
        static const uint32_t inside[] = {0, 0x53320c, 0x000d62, 0x61030e,
                                          0x56004f, 0x0d4010, 0x03434a};
        sprite(screen, 216, p, .80f * scale,
               inside[board_palette_index(screen, site->player)], 255, 0);
        /* A shallow moving meniscus retains the liquid character without a
           large animated atlas or full-screen effects on classic machines. */
        if (!screen->menu.preview) {
            int r = (int)(scale * .395f);
            int level = (int)((2 * r + 1) * screen->liquid[i] / LF_CAP);
            if (r > 0 && level > 0) {
                int surface = (int)p.y + r + 1 - level;
                for (int dx = -r; dx <= r; dx++) {
                    int extent = (int)sqrtf((float)(r * r - dx * dx));
                    int wave = (int)(1.5f * sinf(dx * .22f + screen->fx.now / 120000000.0 + i));
                    int top = surface + wave;
                    if (top < (int)p.y - extent)
                        top = (int)p.y - extent;
                    int bottom = (int)p.y + extent;
                    if (top <= bottom)
                        fill_box((int)p.x + dx, top, 1, bottom - top + 1, color);
                }
            }
        }
        sprite(screen, 155, p, .73f * scale, color, 200, 0);
        sprite(screen, 160, p, .855f * scale, color, 255, 0);
        unsigned limit = bonus == LF_SPEED || bonus == LF_UNSTABLE ? 3 : 8;
        if (bonus != LF_PRODUCTION)
            shields(screen, p, scale, color, limit, active, .56f);
        if (bonus == LF_SHIELDS)
            shields(screen, p, scale, color, 8, active > 8 ? active - 8 : 0, .71f);
        if (screen->menu.preview && site->player == 1)
            sprite(screen, 205, p, 1.35f * scale, color, 150, 0);
    }
    if (bonus) {
        static const unsigned frames[] = {142, 179, 198, 181}, fills[] = {215, 144, 202, 190};
        sprite(screen, fills[bonus - 1], p, .82f * scale, site->player ? 0x1b092f : PAPER, 255, 0);
        sprite(screen, frames[bonus - 1], p, .82f * scale, color, 255, 0);
    }
    return true;
}

static void draw_controls(BoardScreen *screen)
{
    LfLayout layout = board_layout(screen, width, height);
    if (layout.modal)
        for (int i = 0; i < width * height; i++)
            pixels[i] = blend(pixels[i], 0x0d0623, 210);
    if (screen->game.state == LF_ENDED && !layout.modal)
        draw_label(width / 2, height / 6, width, 32,
                   screen->game.won ? (screen->menu.german ? "Sieg" : "Victory")
                                    : (screen->menu.german ? "Niederlage" : "Defeat"),
                   PAPER);
    for (unsigned i = 0; i < layout.count; i++) {
        LfItem item = layout.items[i];
        int x = item.x, y = item.y, w = item.w, h = item.h, cx = x + w / 2, cy = y + h / 2;
        uint32_t foreground = PAPER;
        LfPoint center = {cx, cy};
        if (item.style == UI_SWATCH) {
            unsigned index = item.action - UI_YELLOW;
            if (index == screen->progress.color)
                sprite(screen, 216, center, .94f * h, PAPER, 255, 0);
            sprite(screen, 216, center, .75f * h, palette[index + 1], 255, 0);
            continue;
        }
        if (item.style == UI_BACK || item.style == UI_FORWARD) {
            sprite(screen, 216, center, h, PAPER, 255, 0);
            sprite(screen, 182, center, .30f * h, INK, 255, item.style == UI_FORWARD ? 180 : 0);
            continue;
        }
        if (item.style == UI_AGAIN) {
            sprite(screen, 177, center, h, PAPER, 255, 0);
            continue;
        }
        if (item.style == UI_BADGE) {
            sprite(screen, 192, center, w, PAPER, 255, 0);
            draw_label(cx, cy, w, h * 2 / 3, item.text, INK);
            continue;
        }
        if (item.style == UI_DOTS) {
            for (int k = 0; k < 3; k++)
                sprite(screen, 216, (LfPoint){cx + (k - 1) * .155f * h,
                       cy + (k == 1 ? -.135f : .135f) * h}, .16f * h, PAPER, 180, 0);
            continue;
        }
        if (item.style == UI_SLIDER) {
            int dx = (w * 8 / 10) * (screen->game.speed - LF_MIN_SPEED) / (LF_MAX_SPEED - LF_MIN_SPEED);
            fill_box(x + w / 10, y + h * 3 / 4, w * 8 / 10, 2, PAPER);
            sprite(screen, 216, (LfPoint){x + w / 10 + dx, y + .77f * h}, .42f * h, PAPER, 255, 0);
            draw_label(cx, y + h / 4, w, h / 2, item.text, PAPER);
            continue;
        }
        if (item.action && (layout.modal || screen->menu.random_match)) {
            uint32_t background = item.action == screen->menu.pressed ? GOLD : PAPER;
            if (item.style == UI_SWATCH)
                background = palette[1 + item.action - UI_YELLOW];
            int r = SDL_min(h, w) / 2;
            fill_box(x + r, y, w - 2 * r, h, background);
            fill_box(x, y + r, w, h - 2 * r, background);
            for (int j = 0; j < 4; j++)
                fill_disc(j & 1 ? x + w - r - 1 : x + r, j & 2 ? y + h - r - 1 : y + r, r,
                          background, 0);
            foreground = INK;
        }
        const char *text = item.text;
        draw_label(cx, cy, w - 4, h * 3 / 4, text, foreground);
        if (screen->menu.panel == UI_ORBS && i >= 1 && i <= 4)
            sprite(screen, (const unsigned[]){215, 144, 202, 190}[i - 1],
                   (LfPoint){x + h * .6f, cy}, h * 1.35f, team_color(screen, 1), 255, 0);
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
        unsigned step = SDL_min((tw << 16) / w, (th << 16) / h);
        unsigned offset_x = ((tw << 16) - w * step) / 2;
        unsigned offset_y = ((th << 16) - h * step) / 2;
        for (int y = 0; y < h; y++) {
            const uint8_t *row = sky->data + 8 + 4 * tw * ((offset_y + y * step) >> 16);
            unsigned pos = offset_x;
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
        const LfSite *target = &screen->game.board.sites[flight.target];
        float angle = atan2f(target->x - flight.x, target->y - flight.y) * 180 / LF_PI;
        sprite(screen, 211, p, view.scale * (flight.hp >= 10 ? .42f : flight.hp > 1 ? .32f : .21f),
               team_color(screen, flight.player), 255, angle);
    }
    if (screen->drag.count) {
        LfSite a = screen->game.board.sites[screen->drag.path[screen->drag.count - 1]];
        draw_line(lf_project(view, (LfPoint){a.x, a.y}), screen->pointer, 1, PAPER);
    }
    draw_controls(screen);
    return true;
}
