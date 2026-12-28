#include "artwork.h"
#include <math.h>

static const SDL_Color white = {255, 255, 255, 255};
static const SDL_Color colors[] = {{255, 255, 255, 255}, {255, 207, 0, 255},  {0, 90, 255, 255},
                                   {255, 22, 0, 255},    {255, 24, 207, 255}, {135, 255, 0, 255},
                                   {1, 239, 214, 255}};

static SDL_Color alpha(SDL_Color color, Uint8 opacity)
{
    color.a = opacity;
    return color;
}

static bool tint_texture(SDL_Texture *texture, SDL_Color color)
{
    return SDL_SetTextureColorMod(texture, color.r, color.g, color.b) &&
           SDL_SetTextureAlphaMod(texture, color.a);
}

static bool draw_sprite(BoardScreen *screen, SDL_Texture *texture, LfPoint p, float width,
                        SDL_Color color, float degrees)
{
    float h = width * texture->h / texture->w;
    SDL_FRect dst = {p.x - width / 2, p.y - h / 2, width, h};
    if (!tint_texture(texture, color))
        return false;
    if (!degrees)
        return SDL_RenderTexture(screen->renderer, texture, NULL, &dst);
    return SDL_RenderTextureRotated(screen->renderer, texture, NULL, &dst, degrees, NULL,
                                    SDL_FLIP_NONE);
}

static LfPoint center(const LfSite *site, LfView view)
{
    return lf_project(view, (LfPoint){site->x, site->y});
}

/* Express the strip and the arrows in coordinates along/across the edge. */
static bool draw_link_strip(BoardScreen *screen, LfPoint a, LfPoint b, float scale, bool arrows,
                            SDL_Color color)
{
    float dx = b.x - a.x, dy = b.y - a.y, length = hypotf(dx, dy);
    if (length < 1)
        return true;
    dx /= length;
    dy /= length;
    float margin = scale * (arrows ? .38f : .40f);
    float span = length - 2 * margin;
    if (span <= 0)
        return true;
    int n = arrows ? SDL_max(1, (int)roundf(span / (scale * .54f))) : 1;
    float step = span / n, r = scale * (arrows ? .108f : .068f);
    static const int indices[] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5};
    for (int k = 0; k < n; ++k) {
        float left = margin + k * step, right = left + step;
        float tip = arrows ? step * .19f : 0;
        float x[] = {left + tip, left, right - 2 * tip, right - tip, right - 2 * tip, left};
        float y[] = {0, -r, -r, 0, r, r};
        SDL_Vertex vertices[6];
        for (unsigned i = 0; i < 6; ++i) {
            vertices[i] = (SDL_Vertex){
                .position = {a.x + x[i] * dx - y[i] * dy, a.y + x[i] * dy + y[i] * dx},
                .color = {color.r / 255.f, color.g / 255.f, color.b / 255.f, color.a / 255.f}};
        }
        if (!SDL_RenderGeometry(screen->renderer, NULL, vertices, 6, indices, 12))
            return false;
    }
    return true;
}

static bool link_line(void *ctx, unsigned i, unsigned j, LfPoint a, LfPoint b, float scale)
{
    BoardScreen *screen = ctx;
    const LfGame *game = &screen->game;
    bool forward = game->stations[i].target == j && game->board.sites[i].player == 1;
    bool reverse = game->stations[j].target == i && game->board.sites[j].player == 1;
    bool selected = false;
    for (unsigned k = 1; k < screen->drag.count; ++k) {
        unsigned drag_from = screen->drag.path[k - 1], drag_to = screen->drag.path[k];
        if ((drag_from == i && drag_to == j) || (drag_from == j && drag_to == i)) {
            forward = drag_from == i;
            reverse = !forward;
            selected = true;
        }
    }
    if (!forward && !reverse)
        return draw_link_strip(screen, a, b, scale, false, (SDL_Color){139, 87, 179, 128});
    SDL_Color gold = alpha(screen->progress.color ? colors[board_palette_index(screen, 1)]
                                                  : (SDL_Color){255, 157, 30, 255},
                           selected ? 240 : 105);
    if (forward && reverse) {
        LfPoint mid = {(a.x + b.x) / 2, (a.y + b.y) / 2};
        return draw_link_strip(screen, a, mid, scale, true, gold) &&
               draw_link_strip(screen, b, mid, scale, true, gold);
    }
    return draw_link_strip(screen, forward ? a : b, forward ? b : a, scale, true, gold);
}

static bool draw_shields(BoardScreen *screen, LfPoint p, float scale, SDL_Color color,
                         unsigned count, unsigned active, float radius)
{
    bool neutral = count == 5;
    for (unsigned k = 0; k < count; ++k) {
        float angle = 90 - (k + .5f) * 360 / count;
        float rad = angle * LF_PI / 180;
        LfPoint q = {p.x + radius * scale * cosf(rad), p.y + radius * scale * sinf(rad)};
        if (!draw_sprite(screen, neutral ? screen->neutral : screen->tick, q,
                         scale * (neutral ? .34f : .27f), alpha(color, k < active ? 255 : 85),
                         angle - 90))
            return false;
    }
    return true;
}

static bool draw_site(void *ctx, LfPoint p, float scale, const LfSite *site)
{
    BoardScreen *screen = ctx;
    if (site->disabled)
        return true;
    unsigned index = (unsigned)(site - screen->game.board.sites);
    unsigned shield_count = screen->game.stations[index].shields;
    unsigned bonus = screen->game.bonuses && site->bonus <= LF_UNSTABLE ? site->bonus : 0;
    SDL_Color color = colors[board_palette_index(screen, site->player)];
    /* Let the captured orb cover the roots of the outgoing burst. */
    if (!site->player) {
        if (!draw_shields(screen, p, scale, color, 5, shield_count, .40f))
            return false;
    } else {
        static const SDL_Color inside[] = {{0},
                                           {83, 50, 12, 255},
                                           {0, 13, 98, 255},
                                           {97, 3, 14, 255},
                                           {86, 0, 79, 255},
                                           {13, 64, 16, 255},
                                           {3, 67, 74, 255}};
        if (!draw_sprite(screen, screen->circle, p, .80f * scale,
                         inside[board_palette_index(screen, site->player)], 0))
            return false;
        unsigned level = (unsigned)roundf(screen->liquid[index] * LIQUID_LEVELS / LF_CAP);
        if (level && !screen->menu.preview) {
            unsigned phase = (unsigned)((screen->fx.now / 60000000 + index * 7) % LIQUID_PHASES);
            unsigned row = SDL_min(level, (unsigned)LIQUID_LEVELS) - 1;
            SDL_FRect src = {phase * LIQUID_SIDE, row * LIQUID_SIDE, LIQUID_SIDE, LIQUID_SIDE};
            float d = scale * .795f;
            SDL_FRect dst = {p.x - d / 2, p.y - d / 2, d, d};
            SDL_Color fill = color;
            fill.r = (Uint8)SDL_min(255, color.r + 32);
            fill.g = (Uint8)SDL_min(255, color.g + 22);
            if (!tint_texture(screen->wave, fill) ||
                !SDL_RenderTexture(screen->renderer, screen->wave, &src, &dst))
                return false;
        }
        if (!draw_sprite(screen, screen->glow, p, .73f * scale, alpha(color, 200), 0) ||
            !draw_sprite(screen, screen->ring, p, .855f * scale, color, 0))
            return false;
        unsigned limit = bonus == LF_SPEED || bonus == LF_UNSTABLE ? 3 : 8;
        if (bonus != LF_PRODUCTION &&
            !draw_shields(screen, p, scale, color, limit, shield_count, .56f))
            return false;
        if (bonus == LF_SHIELDS && !draw_shields(screen, p, scale, color, 8,
                                                 shield_count > 8 ? shield_count - 8 : 0, .71f))
            return false;
        if (screen->menu.preview && site->player == 1) {
            float elapsed =
                screen->fx.now >= screen->entered ? (screen->fx.now - screen->entered) * 1e-9f : 0;
            float t = .5f - .5f * cosf(2 * LF_PI * elapsed / 1.5f);
            if (!draw_sprite(screen, screen->focus, p, (1.20f + .77f * t) * scale,
                             alpha(color, (Uint8)(60 + 165 * t)), 0))
                return false;
        }
    }
    if (bonus) {
        if (!draw_sprite(screen, screen->symbol[bonus - 1], p, .82f * scale,
                         site->player ? (SDL_Color){27, 9, 47, 255} : white, 0) ||
            !draw_sprite(screen, screen->bonus[bonus - 1], p, .82f * scale, color, 0))
            return false;
    }
    return true;
}

static bool draw_background(BoardScreen *screen, int w, int h)
{
    /* Closest available palette for each recorded stage. */
    static const unsigned palette[] = {4, 7, 5, 3, 5, 0, 2, 6, 1, 0, 1, 7, 2, 3, 6, 7, 1, 0};
    unsigned id = screen->progress.level - 1;
    SDL_Texture *bg = screen->background[id < SDL_arraysize(palette) ? palette[id] : id % 8];
    float width = SDL_max((float)w, h * bg->w / bg->h);
    float zoom = 1 + .38f * (1 - screen->fx.extra / 6);
    if (!draw_sprite(screen, bg, (LfPoint){w * .5f, h * .5f}, width * zoom, white, 0))
        return false;
    for (unsigned i = 0; i < 9; ++i) {
        /* Stagger three-second lifetimes. Avoid moving the entire field
           along one diagonal or wrapping particles across the window. */
        uint64_t ms = screen->fx.now / 1000000 + i * 333;
        float t = (ms % 3000) / 3000.f;
        unsigned seed = (unsigned)(ms / 3000) * 73 + i * 157;
        float x = (seed % 257) / 257.f - .5f, y = (seed % 103) / 103.f - .5f;
        LfPoint p = {w * (.5f + zoom * (x + .10f * t * cosf(i * 2.4f))),
                     h * (.5f + zoom * (y + .06f * t * sinf(i * 2.4f)))};
        SDL_Color c = {126, 42, 183, (Uint8)(88 * sinf(LF_PI * t))};
        if (!draw_sprite(screen, screen->circle, p, h * zoom * (.004f + .005f * (i % 5)), c, 0))
            return false;
    }
    return true;
}

/* Thin tapered tails disappear before the round tips. The reference
   shows ten separate drops, including on the zoomed-out board. */
static bool burst(BoardScreen *screen, LfPoint p, float scale, unsigned player, float age,
                   unsigned seed, bool victory)
{
    if (age < 0 || age >= .44f)
        return true;
    SDL_Color color = board_palette_index(screen, player) == 1
                          ? (SDL_Color){255, 165, 0, 255}
                          : colors[board_palette_index(screen, player)];
    for (unsigned k = 0; k < 10; ++k) {
        float a = (k + .27f * seed) * 2 * LF_PI / 10 + .12f * sinf(4.2f * k + seed);
        float speed = .70f + .065f * ((k * 5 + seed) % 9);
        float life = age / ((victory ? .31f : .26f) + .011f * ((k * 7 + seed) % 10));
        if (life >= 1)
            continue;
        float radius = scale * (.17f + age * speed * (victory ? 9.6f : 4.1f));
        float w = scale * (victory ? .48f : .21f) * SDL_clamp((1 - life) * 2.5f, 0.f, 1.f);
        float tail = (radius - .30f * scale) * SDL_clamp((.73f - life) * 4, 0.f, 1.f);
        float dx = cosf(a), dy = sinf(a);
        LfPoint tip = {p.x + radius * dx, p.y + radius * dy};
        float brightness = 1 - .26f * life;
        SDL_Color c = {(Uint8)(color.r * brightness), (Uint8)(color.g * brightness),
                       (Uint8)(color.b * brightness), 255};
        if (tail > w * .5f) {
            SDL_FColor f = {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
            SDL_Vertex triangle[] = {
                {.position = {tip.x - dx * tail, tip.y - dy * tail}, .color = f},
                {.position = {tip.x - dy * w / 2, tip.y + dx * w / 2}, .color = f},
                {.position = {tip.x + dy * w / 2, tip.y - dx * w / 2}, .color = f}};
            if (!SDL_RenderGeometry(screen->renderer, NULL, triangle, 3, NULL, 0))
                return false;
        }
        if (!draw_sprite(screen, screen->circle, tip, w, c, 0))
            return false;
    }
    return true;
}

static bool ripple(BoardScreen *screen, LfPoint p, float scale, unsigned player, float age,
                   bool victory)
{
    if (age < 0 || age >= .84f)
        return true;
    float t = age / .84f;
    float size = scale * (1.9f + (victory ? 9.f : 4.2f) * t);
    SDL_Color c = alpha(colors[board_palette_index(screen, player)], (Uint8)(255 * (1 - t)));
    return draw_sprite(screen, screen->halo, p, size, c, 0);
}

static bool draw_particles(BoardScreen *screen, LfView view)
{
    const LfGame *game = &screen->game;
    bool end = game->state == LF_ENDED;
    for (unsigned i = 0; i < game->board.count; ++i) {
        const LfSite *site = &game->board.sites[i];
        LfPoint p = center(site, view);
        if (screen->fx.burst[i].player) {
            float age = lf_effect_age(game, screen->fx.burst[i].time_us);
            unsigned lost = screen->fx.burst[i].previous;
            if (!ripple(screen, p, view.scale, site->player, age, false))
                return false;
            if (lost && !burst(screen, p, view.scale, lost, age, i, false))
                return false;
        }
        if (end && game->won && site->player == 1) {
            /* Separate the celebration from the capture of the final orb.
               A repeatable stagger keeps the gameplay RNG untouched. */
            float delay = game->board.count == 2
                              ? .77f + .12f * i
                              : .40f + .065f * ((i * 7 + game->board.id * 3) % 11);
            float age = (game->tick - game->result_tick) * .01f - delay;
            if (!burst(screen, p, view.scale, 1, age, i, true) ||
                !ripple(screen, p, view.scale, 1, age - .20f, true))
                return false;
        }
        if (!end && lf_overflow(site)) {
            for (unsigned k = 0; k < 14; ++k) {
                unsigned ms = (unsigned)(game->elapsed_us / 1000 + 71 * k);
                float t = (ms % 990) / 990.f;
                float angle = k * 2.39996f + 1.6f * (ms / 990) + i;
                float r = (.40f + .53f * t) * view.scale;
                LfPoint q = {p.x + r * cosf(angle), p.y + r * sinf(angle)};
                SDL_Color c = board_palette_index(screen, site->player) == 1
                                  ? (SDL_Color){255, 165, 0, 255}
                                  : colors[board_palette_index(screen, site->player)];
                if (!draw_sprite(screen, screen->circle, q, .20f * view.scale * (1 - t), c, 0))
                    return false;
            }
        }
    }
    return true;
}

static bool draw_sparks(BoardScreen *screen, LfView view)
{
    const LfGame *game = &screen->game;
    /* Impacts are recorded on simulation ticks, including short-lived
       flights that disappeared between two rendered frames. */
    for (unsigned i = 0; i < LF_IMPACTS; ++i) {
        const LfSpark *hit = &screen->fx.sparks[i];
        if (!hit->player)
            continue;
        float t = lf_effect_age(game, hit->time_us) / .24f;
        if (t >= 1)
            continue;
        LfPoint p = lf_project(view, (LfPoint){hit->x, hit->y});
        for (unsigned k = 0; k < 4; ++k) {
            float a = i * 1.6f + k * 2.39996f, r = view.scale * t * (.18f + .061f * k);
            LfPoint q = {p.x + r * cosf(a), p.y + r * sinf(a)};
            if (!draw_sprite(screen, screen->unit, q, .16f * view.scale * (1 - t),
                             colors[board_palette_index(screen, hit->player)],
                             90 + a * 180 / LF_PI))
                return false;
        }
    }
    return true;
}

static bool draw_gesture(BoardScreen *screen, LfView view)
{
    const LfGame *game = &screen->game;
    if (screen->menu.panel || game->state >= LF_PAUSED)
        return true;
    if (screen->drag.count) {
        const LfSite *a = &game->board.sites[screen->drag.path[screen->drag.count - 1]];
        if (a->player == 1 && !draw_link_strip(screen, center(a, view), screen->pointer, view.scale,
                                               true, colors[board_palette_index(screen, 1)]))
            return false;
        return draw_sprite(screen, screen->focus, screen->pointer, .7f * view.scale, white, 0);
    }
    if (screen->menu.random_match || screen->menu.preview || screen->progress.level > 3)
        return true;
    /* Demonstrate an available opening or the follow-up from a captured orb. */
    for (unsigned i = 0; i < game->board.count; ++i) {
        const LfSite *a = &game->board.sites[i];
        if (a->player != 1 || game->stations[i].target != LF_NONE ||
            (game->state == LF_PLAYING && game->initial.sites[i].player))
            continue;
        for (unsigned k = 0; k < a->count; ++k) {
            const LfSite *b = &game->board.sites[game->board.neighbours[a->first + k]];
            if (b->player == 1)
                continue;
            LfPoint p = center(a, view), q = center(b, view);
            float age = game->state == LF_READY ? (screen->fx.now >= screen->entered
                                                       ? (screen->fx.now - screen->entered) * 1e-9f
                                                       : 0)
                                                : lf_effect_age(game, screen->fx.burst[i].time_us);
            age = fmodf(age, 2.60f);
            float t = SDL_clamp((age - .60f) / 1.30f, 0.f, 1.f);
            /* The finger accelerates, travels at nearly constant speed,
               then stops. Contact starts before it leaves the source. */
            t = .5f - .5f * cosf(LF_PI * t);
            p.x += t * (q.x - p.x);
            p.y += t * (q.y - p.y);
            float opacity = SDL_clamp((2.12f - age) * 6, 0.f, 1.f) * SDL_min(age * 4, 1.f);
            if (age > .54f && !draw_sprite(screen, screen->focus, p, .74f * view.scale,
                                           alpha(white, (Uint8)(255 * opacity)), 0))
                return false;
            p.x += (.47f + .12f * SDL_max(0.f, 1 - age * 2)) * view.scale;
            p.y += .47f * view.scale;
            return draw_sprite(screen, screen->hand, p, 1.10f * view.scale,
                               alpha(white, (Uint8)(255 * opacity)), -35);
        }
    }
    return true;
}

static bool draw_pill(BoardScreen *screen, LfPoint p, float w, float h, SDL_Color c)
{
    /* Draw only the outer half of each cap so translucent tracks blend once. */
    bool horizontal = w > h;
    float d = SDL_min(w, h), side = (float)screen->circle->w;
    SDL_FRect body = {p.x - w / 2, p.y - h / 2, w, h};
    if (horizontal) {
        body.x += d / 2;
        body.w -= d;
    } else {
        body.y += d / 2;
        body.h -= d;
    }
    if (!tint_texture(screen->circle, c))
        return false;
    for (int i = 0; i < 2; ++i) {
        SDL_FRect src = {0, 0, side, side}, dst = {p.x - w / 2, p.y - h / 2, d, d};
        if (horizontal) {
            src.x = i * side / 2;
            src.w = side / 2;
            dst.x += i * (w - d / 2);
            dst.w = d / 2;
        } else {
            src.y = i * side / 2;
            src.h = side / 2;
            dst.y += i * (h - d / 2);
            dst.h = d / 2;
        }
        if (!SDL_RenderTexture(screen->renderer, screen->circle, &src, &dst))
            return false;
    }
    return SDL_SetRenderDrawColor(screen->renderer, c.r, c.g, c.b, c.a) &&
           SDL_RenderFillRect(screen->renderer, &body);
}

static bool draw_hud_item(BoardScreen *screen, const LfItem *item)
{
    LfPoint center_point = {item->x + item->w / 2, item->y + item->h / 2};
    bool pressed = item->action && item->action == screen->menu.pressed;
    SDL_Color paper = alpha(white, !item->action ? 85 : pressed ? 175 : 255);
    SDL_Color ink = {61, 49, 66, 255};
    float height = item->h;
    switch (item->style) {
    case UI_SWATCH: {
        unsigned index = item->action - UI_YELLOW;
        if (index == screen->progress.color &&
            !draw_sprite(screen, screen->circle, center_point, .94f * height, white, 0))
            return false;
        return draw_sprite(screen, screen->circle, center_point, .75f * height,
                           alpha(colors[index + 1], pressed ? 180 : 255), 0);
    }
    case UI_SLIDER: {
        float t = (float)(screen->game.speed - LF_MIN_SPEED) / (LF_MAX_SPEED - LF_MIN_SPEED);
        center_point.y = item->y + .77f * height;
        if (!draw_pill(screen, center_point, .8f * item->w, .1f * height, alpha(white, 130)))
            return false;
        center_point.x = item->x + (.1f + .8f * t) * item->w;
        return draw_sprite(screen, screen->circle, center_point, .42f * height, paper, 0) &&
               font_draw(screen->renderer, (SDL_FRect){item->x, item->y, item->w, .52f * height},
                         item->text, white);
    }
    case UI_DOTS:
        for (int i = 0; i < 3; ++i) {
            LfPoint q = {center_point.x + (i - 1) * .155f * height,
                         center_point.y + (i == 1 ? -.135f : .135f) * height};
            if (!draw_sprite(screen, screen->circle, q, .16f * height,
                             alpha(white, pressed ? 240 : 155), 0))
                return false;
        }
        return true;
    case UI_BACK:
    case UI_FORWARD:
        return draw_sprite(screen, screen->circle, center_point, height, paper, 0) &&
               draw_sprite(screen, screen->arrow, center_point, height * .30f, alpha(ink, paper.a),
                           item->style == UI_FORWARD ? 180 : 0);
    case UI_AGAIN:
        return draw_sprite(screen, screen->retry, center_point, height, paper, 0);
    case UI_BADGE:
        if (!draw_sprite(screen, screen->badge, center_point, item->w, paper, 0))
            return false;
        return font_draw(
            screen->renderer,
            (SDL_FRect){item->x, center_point.y - .34f * height, item->w, .68f * height},
            item->text, ink);
    default:
        return font_draw(screen->renderer, (SDL_FRect){item->x, item->y, item->w, item->h},
                         item->text,
                         item->text[0] == '#' ? (SDL_Color){200, 187, 235, 220} : white);
    }
}

static bool draw_overlay(BoardScreen *screen, int w, int h)
{
    SDL_Renderer *renderer = screen->renderer;
    LfLayout layout = board_layout(screen, w, h);
    if (layout.modal &&
        (!SDL_SetRenderDrawColor(renderer, 13, 6, 35, (Uint8)(145 + 76 * screen->fx.fade)) ||
         !SDL_RenderFillRect(renderer, NULL)))
        return false;
    for (unsigned i = 0; i < layout.count; ++i) {
        LfItem item = layout.items[i];
        if (item.style != UI_TEXT || (!layout.modal && !(screen->menu.random_match && item.action))) {
            if (!draw_hud_item(screen, &item))
                return false;
            continue;
        }
        SDL_FRect box = {item.x, item.y, item.w, item.h};
        SDL_Color ink = white;
        if (item.action) {
            SDL_Color paper =
                item.action == screen->menu.pressed ? (SDL_Color){255, 207, 0, 255} : white;
            ink = (SDL_Color){48, 27, 64, 255};
            float radius = box.h / 2;
            SDL_FRect body = {box.x + radius, box.y, box.w - box.h, box.h};
            if (!draw_sprite(screen, screen->circle, (LfPoint){box.x + radius, box.y + radius},
                             box.h, paper, 0) ||
                !draw_sprite(screen, screen->circle,
                             (LfPoint){box.x + box.w - radius, box.y + radius}, box.h, paper, 0) ||
                !SDL_SetRenderDrawColor(renderer, paper.r, paper.g, paper.b, 255) ||
                !SDL_RenderFillRect(renderer, &body))
                return false;
            box.x += box.h * .23f;
            box.w -= box.h * .46f;
        } else if (screen->menu.panel == UI_ORBS && i >= 1 && i <= 4) {
            LfPoint p = {item.x + item.h * .6f, item.y + item.h * .5f};
            if (!draw_sprite(screen, screen->symbol[i - 1], p, item.h * 1.35f,
                             colors[board_palette_index(screen, 1)], 0))
                return false;
            box.x += item.h;
            box.w -= item.h;
        }
        box.y += box.h * .14f;
        box.h *= .72f;
        if (!font_draw(renderer, box, item.text, ink))
            return false;
    }
    return true;
}

bool board_render(BoardScreen *screen, int width, int height)
{
    LfView view;
    if (width <= 0 || height <= 0)
        return true;
    LfGame *game = &screen->game;
    if (!board_view(screen, &view, width, height) ||
        !SDL_SetRenderDrawBlendMode(screen->renderer, SDL_BLENDMODE_BLEND) ||
        !SDL_RenderClear(screen->renderer) || !draw_background(screen, width, height) ||
        !draw_particles(screen, view) ||
        !lf_draw_board(&game->board, view, (LfDrawing){screen, link_line, draw_site}))
        return false;
    for (unsigned i = 0; game->state != LF_ENDED && i < game->flying; ++i) {
        LfFlight flight = game->flights[i];
        const LfSite *target = &game->board.sites[flight.target];
        LfPoint p = lf_project(view, (LfPoint){flight.x, flight.y});
        float angle = atan2f(target->x - flight.x, target->y - flight.y) * (180 / LF_PI);
        float size = flight.hp >= 10 ? .42f : flight.hp > 1 ? .32f : .21f;
        if (!draw_sprite(screen, screen->unit, p, view.scale * size,
                         colors[board_palette_index(screen, flight.player)], angle))
            return false;
    }
    return draw_sparks(screen, view) && draw_gesture(screen, view) &&
           draw_overlay(screen, width, height);
}
