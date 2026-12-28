#include "platform/board_screen.h"

static bool record_control(BoardScreen *screen, unsigned command, unsigned value)
{
    LfOrder order = {.tick = screen->game.tick, .player = 0, .from = command, .to = value};
    return lf_record(&screen->game, &screen->tape, order);
}

static void open_match(BoardScreen *screen, bool retry)
{
    LfMenu *menu = &screen->menu;
    LfBoard board;
    if (retry)
        board = screen->game.initial;
    else
        lf_random_board(&board, menu->options, ++screen->match_seed);
    unsigned speed = screen->game.speed;
    lf_game_start(&screen->game, &board, speed, menu->options.extras, 0, false);
    screen->tape.count = screen->tape.cursor = screen->drag.count = 0;
    menu->random_match = true;
    menu->panel = UI_NONE;
    board_enter(screen);
    menu->preview = !retry;
}

static void change_options(BoardScreen *screen, LfAction action)
{
    LfMatch options = screen->menu.options;
    LfMatch *m = &options;
    switch (action) {
    case UI_FEWER: --m->stars; break;
    case UI_MORE: ++m->stars; break;
    case UI_LESS_AI: --m->opponents; break;
    case UI_MORE_AI:
        ++m->opponents;
        if (m->stars <= m->opponents)
            m->stars = m->opponents + 1;
        break;
    case UI_SKILL: m->skill = (m->skill + 1) % 3; break;
    case UI_EXTRAS: m->extras = !m->extras; break;
    default: return;
    }
    if (!lf_match_valid(options))
        return;
    screen->menu.options = options;
    board_save_options(screen);
    open_match(screen, false);
}

static void activate_action(BoardScreen *screen, LfAction action)
{
    LfGame *game = &screen->game;
    LfMenu *menu = &screen->menu;
    LfProgress progress = screen->progress;
    if (action >= UI_YELLOW && action <= UI_CYAN) {
        screen->progress.color = (uint8_t)(action - UI_YELLOW);
        return;
    }
    switch (action) {
    case UI_RANDOM:
        board_save(screen);
        open_match(screen, false);
        return;
    case UI_REROLL:
        open_match(screen, false);
        return;
    case UI_FEWER:
    case UI_MORE:
    case UI_LESS_AI:
    case UI_MORE_AI:
    case UI_SKILL:
    case UI_EXTRAS:
        change_options(screen, action);
        return;
    case UI_HOME:
        board_select(screen, progress.level, progress.dual);
        menu->panel = UI_MENU;
        return;
    case UI_CAMPAIGN:
        menu->panel = UI_NONE;
        return;
    case UI_DUAL:
        board_select(screen, progress.level, !progress.dual);
        return;
    case UI_START:
        menu->preview = false;
        screen->entered = game->tick * LF_STEP_NS;
        return;
    case UI_MENU:
    case UI_ORBS:
    case UI_HELP:
    case UI_SETTINGS:
        if (game->state == LF_PLAYING && !record_control(screen, LF_TOGGLE, 0))
            return;
        menu->panel = action == UI_MENU && game->state == LF_PAUSED ? UI_NONE : action;
        return;
    case UI_CLOSE:
        menu->panel = menu->panel != UI_MENU && game->state != LF_PAUSED ? UI_MENU : UI_NONE;
        return;
    case UI_SOUND:
        menu->sound = (menu->sound + 1) % LF_SOUND_COUNT;
        sound_update(&screen->sound, menu->sound, game->speed, game->state, screen->sound.active);
        if (screen->persistent)
            screen->sound_error = !sound_save(SOUND_FILE, menu->sound);
        return;
    case UI_LANGUAGE:
        menu->german = !menu->german;
        if (screen->persistent)
            screen->language_error = !SDL_SaveFile(LANGUAGE_FILE, menu->german ? "de" : "en", 2);
        return;
    case UI_MODE:
        menu->panel = UI_MODE;
        return;
    case UI_CONFIRM:
        board_select(screen, progress.level, !progress.dual);
        break;
    case UI_FIRST:
        board_select(screen, 1, progress.dual);
        break;
    case UI_LAST:
        board_select(screen, progress.unlocked, progress.dual);
        break;
    case UI_NEXT:
        board_select(screen, progress.level + 1, progress.dual);
        break;
    case UI_PREV:
        board_select(screen, progress.level - 1, progress.dual);
        break;
    case UI_RESUME:
    case UI_RETRY:
        if (menu->random_match && action == UI_RETRY) {
            open_match(screen, true);
            return;
        }
        if (!record_control(screen, action == UI_RETRY ? LF_RESTART : LF_TOGGLE, 0))
            return;
        if (action == UI_RETRY)
            board_enter(screen);
        break;
    case UI_PLUS:
        record_control(screen, LF_SET_SPEED, game->speed + 1);
        return;
    case UI_MINUS:
        record_control(screen, LF_SET_SPEED, game->speed - 1);
        return;
    case UI_BONUS:
        if (menu->random_match) {
            if (menu->preview)
                change_options(screen, UI_EXTRAS);
            return;
        }
        record_control(screen, LF_SET_BONUSES, !game->bonuses);
        return;
    default:
        return;
    }
    menu->panel = UI_NONE;
}

static void handle_key_or_window_event(BoardScreen *screen, LfEvent event)
{
    LfGame *game = &screen->game;
    LfMenu *menu = &screen->menu;
    screen->drag.count = 0;
    menu->pressed = UI_NONE;
    if (event.type == LF_FOCUS || event.type == LF_PAUSE) {
        if (game->state == LF_PLAYING && event.enabled != (event.type == LF_FOCUS))
            activate_action(screen, UI_MENU);
        return;
    }
    if (menu->panel)
        return;
    if (menu->random_match && (event.type == LF_PREVIOUS_KEY || event.type == LF_NEXT_KEY ||
                               event.type == LF_MODE_KEY))
        return;
    switch (event.type) {
    case LF_PREVIOUS_KEY:
        activate_action(screen, UI_PREV);
        break;
    case LF_NEXT_KEY:
        activate_action(screen, UI_NEXT);
        break;
    case LF_MODE_KEY:
        if (screen->persistent && game->state != LF_PLAYING && lf_has_dual(&game->initial))
            activate_action(screen, UI_MODE);
        break;
    case LF_PAUSE_KEY:
        activate_action(screen, menu->preview             ? UI_START
                                : game->state == LF_READY ? UI_MENU
                                                          : UI_RESUME);
        break;
    case LF_RESTART_KEY:
        activate_action(screen, menu->random_match && menu->preview ? UI_REROLL : UI_RETRY);
        break;
    case LF_BONUS_KEY:
        activate_action(screen, UI_BONUS);
        break;
    case LF_FASTER_KEY:
        activate_action(screen, UI_PLUS);
        break;
    case LF_SLOWER_KEY:
        activate_action(screen, UI_MINUS);
        break;
    default:
        break;
    }
}

static void update_speed_slider(BoardScreen *screen, LfEvent event, const LfLayout *layout)
{
    LfGame *game = &screen->game;
    LfMenu *menu = &screen->menu;
    menu->pressed = event.type == LF_POINTER_UP ? UI_NONE : UI_SPEED;
    screen->drag.count = 0;
    for (unsigned i = 0; i < layout->count; ++i) {
        LfItem slider = layout->items[i];
        if (slider.action != UI_SPEED)
            continue;
        float fraction = SDL_clamp((event.point.x - slider.x) / slider.w, .1f, .9f);
        unsigned speed = LF_MIN_SPEED +
                         (unsigned)((fraction - .1f) * 1.25f * (LF_MAX_SPEED - LF_MIN_SPEED) + .5f);
        if (speed != game->speed)
            record_control(screen, LF_SET_SPEED, speed);
    }
}

static bool pointer_on_board(BoardScreen *screen, LfEvent event, int width, int height,
                             LfPoint *point)
{
    LfView view;
    if (!board_view(screen, &view, width, height))
        return false;
    screen->pointer = (LfPoint){event.point.x, event.point.y};
    *point = lf_unproject(view, screen->pointer);
    return true;
}

static void handle_pointer(BoardScreen *screen, LfEvent event, int width, int height)
{
    LfGame *game = &screen->game;
    LfMenu *menu = &screen->menu;
    LfLayout layout = board_layout(screen, width, height);
    LfAction action = lf_hit(&layout, event.point.x, event.point.y);
    if (menu->pressed == UI_SPEED || (action == UI_SPEED && event.type == LF_POINTER_DOWN)) {
        update_speed_slider(screen, event, &layout);
        return;
    }
    /* A click leaves the preview. Dragging from an owned site also issues
       the order in preview coordinates, before the camera starts moving. */
    if (menu->random_match && menu->preview && !action) {
        menu->pressed = UI_NONE;
        return;
    }
    if (menu->preview && !layout.modal && !action && !screen->drag.count &&
        event.point.y > .1f * height) {
        if (event.type == LF_POINTER_DOWN) {
            LfPoint point;
            if (!pointer_on_board(screen, event, width, height, &point))
                return;
            lf_drag_visit(&screen->drag, game, point.x, point.y, true);
            if (screen->drag.count) {
                menu->pressed = UI_NONE;
                return;
            }
        }
        action = UI_START;
    }
    if (event.type == LF_POINTER_DOWN) {
        screen->drag.count = 0;
        menu->pressed = action;
    }
    if (menu->pressed || layout.modal || action) {
        if (event.type == LF_POINTER_UP) {
            if (action && menu->pressed == action) {
                activate_action(screen, action);
                if (screen->fx.play)
                    screen->fx.play(screen->fx.context, LF_CLICK, game->tick);
            }
            menu->pressed = UI_NONE;
            screen->drag.count = 0;
        }
        return;
    }
    LfPoint point;
    if (!pointer_on_board(screen, event, width, height, &point))
        return;
    if (event.type == LF_POINTER_UP) {
        bool preview = menu->preview && screen->drag.count;
        lf_release(&screen->drag, game, &screen->tape, point.x, point.y);
        if (preview)
            activate_action(screen, UI_START);
    } else
        lf_drag_visit(&screen->drag, game, point.x, point.y, event.type == LF_POINTER_DOWN);
}

void board_input(void *ctx, LfEvent event, int width, int height, uint64_t ns)
{
    BoardScreen *screen = ctx;
    /* Advance orders to the event time, keeping the last drawn camera for hit testing. */
    if (!lf_observe(&screen->game, &screen->tape, ns, lf_impact, &screen->fx))
        return;
    if (event.type >= LF_POINTER_DOWN && event.type <= LF_POINTER_UP)
        handle_pointer(screen, event, width, height);
    else
        handle_key_or_window_event(screen, event);
}
