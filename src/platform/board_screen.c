#include "platform/board_screen.h"
#include <math.h>

void board_enter(BoardScreen *screen)
{
    screen->menu.preview = screen->menu.random_match || screen->progress.level > 1;
    screen->entered = screen->fx.now;
    screen->liquid_us = 0;
    for (unsigned i = 0; i < screen->game.board.count; ++i)
        screen->liquid[i] = SDL_min(screen->game.board.sites[i].units, (unsigned)LF_CAP);
    screen->fx = (LfEffects){.play = screen->fx.play,
                             .context = screen->fx.context,
                             .now = screen->fx.now,
                             .extra = 6,
                             .zoom_start = 6};
}

bool board_step(BoardScreen *screen, uint64_t ns)
{
    if (!lf_observe(&screen->game, &screen->tape, ns, lf_impact, &screen->fx))
        return false;
    if (screen->game.state != LF_READY)
        screen->menu.preview = false;
    /* Smooth the visible fill only. Combat still uses integral amounts. */
    float elapsed_seconds = (screen->game.elapsed_us - screen->liquid_us) * 1e-6f;
    screen->liquid_us = screen->game.elapsed_us;
    float follow = 1 - expf(-elapsed_seconds * 13.f);
    for (unsigned i = 0; i < screen->game.board.count; ++i) {
        float target = SDL_min(screen->game.board.sites[i].units, (unsigned)LF_CAP);
        screen->liquid[i] += follow * (target - screen->liquid[i]);
        if (screen->game.state == LF_ENDED)
            screen->liquid[i] = 0;
    }
    lf_transition(&screen->fx, ns, screen->menu.preview ? LF_PAUSED : screen->game.state,
                  screen->menu.panel);
    return true;
}

bool board_view(BoardScreen *screen, LfView *view, int width, int height)
{
    if (!lf_ui_view(view, &screen->game.board, width, height))
        return false;
    view->scale /= 1 + 2 * screen->fx.extra * view->scale / height;
    if (screen->menu.preview) {
        if (screen->menu.random_match)
            view->screen.y = height * .54f;
        float half = width * .46f;
        for (unsigned i = 0; i < screen->game.board.count; ++i) {
            LfSite site = screen->game.board.sites[i];
            float dx = fabsf(site.x - view->center.x) + 1;
            float dy = fabsf(site.y - view->center.y) + 1;
            view->scale = SDL_min(view->scale, SDL_min(half / dx, .25f * height / dy));
        }
    }
    return true;
}

LfLayout board_layout(BoardScreen *screen, int width, int height)
{
    LfLayout layout = lf_layout(
        &screen->menu, &screen->game, &screen->progress, screen->assets, width, height,
        screen->persistent && (!screen->saved || screen->language_error || screen->match_error || screen->sound_error));
    if (layout.modal)
        return layout;
    /* Move hit rectangles and sprites together as the header enters. */
    float elapsed =
        screen->fx.now >= screen->entered ? (screen->fx.now - screen->entered) * 1e-9f : 0;
    for (unsigned i = 0; i < layout.count; ++i) {
        LfItem *item = &layout.items[i];
        if (item->style == UI_BADGE || item->style == UI_BACK ||
            (item->style == UI_FORWARD && screen->menu.preview) || item->text[0] == '#') {
            float delay = item->style == UI_TEXT ? .08f : item->style == UI_BADGE ? .10f : .15f;
            float fraction = SDL_clamp((elapsed - delay) / .22f, 0.f, 1.f);
            item->y -= (item->y + item->h) * (1 - fraction) * (1 - fraction);
        }
    }
    return layout;
}

/* Swapping colors must leave ownership and AI player indices intact. */
unsigned board_palette_index(const BoardScreen *screen, unsigned player)
{
    unsigned chosen = screen->progress.color + 1;
    if (player == 1)
        return chosen;
    return player == chosen ? 1 : player;
}
