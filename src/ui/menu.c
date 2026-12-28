#include "ui/menu.h"
#include "audio/effects.h"
#include <stdio.h>
#include <string.h>

/* Keep the default framing unless an orb would overlap the HUD. */
static float row_height(int width, int height)
{
    float row = width / 9.5f;
    if (row > height / 8.f)
        row = height / 8.f;
    return row > 76 ? 76 : row;
}

bool lf_ui_view(LfView *view, const LfBoard *board, int width, int height)
{
    if (!lf_fit(view, board, width, height, 0))
        return false;
    float row = row_height(width, height);
    for (unsigned i = 0; i < board->count; ++i) {
        float y = lf_project(*view, (LfPoint){0, board->sites[i].y}).y;
        if (y - view->scale < row || y + view->scale > height - 2 * row) {
            if (!lf_fit(view, board, width, (int)(height - 3 * row), 0))
                return false;
            view->screen.y += row;
            break;
        }
    }
    return true;
}

LfAction lf_hit(const LfLayout *layout, float x, float y)
{
    for (unsigned i = 0; i < layout->count; ++i) {
        const LfItem *item = &layout->items[i];
        if (x >= item->x && x < item->x + item->w && y >= item->y && y < item->y + item->h)
            return item->action;
    }
    return UI_NONE;
}

typedef struct {
    LfLayout *layout;
    LfAssets assets;
    bool german;
    float left, top, cell;
} MenuGrid;

static const char *translate(const LfMenu *menu, const char *english, const char *german)
{
    return menu->german ? german : english;
}

static LfItem *add_item(const MenuGrid *grid, float column, float row, float span, LfAction action,
                        const char *text, unsigned label)
{
    float cell = grid->cell;
    float x = grid->left + column * cell;
    float y = grid->top + row * cell;
    LfItem *item = &grid->layout->items[grid->layout->count++];
    *item = (LfItem){.x = x + .05f * cell,
                     .y = y + .06f * cell,
                     .w = span * cell - .1f * cell,
                     .h = .88f * cell,
                     .action = action};

    /* The pack contains English labels only. */
    const LfAsset *asset =
        label && !grid->german ? lf_asset_find(grid->assets, 6 * 65536 + label) : NULL;
    if (asset && asset->kind == LF_LABEL && asset->size > 12 &&
        asset->size - 12 < sizeof item->text)
        memcpy(item->text, asset->data + 12, asset->size - 12);
    else
        snprintf(item->text, sizeof item->text, "%s", text);
    return item;
}

static LfItem *add_row(const MenuGrid *grid, float row, LfAction action, const char *text,
                       unsigned label)
{
    return add_item(grid, 0, row, 8, action, text, label);
}

static void add_hud_item(LfLayout *layout, float x, float y, float width, float height,
                         LfAction action, int style, const char *text)
{
    LfItem *item = &layout->items[layout->count++];
    *item = (LfItem){.x = x - width / 2,
                     .y = y - height / 2,
                     .w = width,
                     .h = height,
                     .action = action,
                     .style = style};
    snprintf(item->text, sizeof item->text, "%s", text);
}

static void layout_mode(const MenuGrid *grid, const LfMenu *menu)
{
    LfItem *prompt = add_row(
        grid, 1, UI_NONE,
        translate(menu, "Change mode and restart?", "Modus wechseln und neu starten?"), 1386);
    prompt->h += 2 * grid->cell;
    add_item(grid, 0, 4, 4, UI_CONFIRM, translate(menu, "Yes", "Ja"), 1463);
    add_item(grid, 4, 4, 4, UI_CLOSE, translate(menu, "No", "Nein"), 1329);
}

static void layout_settings(const MenuGrid *grid, const LfMenu *menu, const LfGame *game,
                            const LfProgress *progress)
{
    bool ready = game->state == LF_READY && !menu->random_match;
    char speed[32];
    snprintf(speed, sizeof speed, translate(menu, "Speed %.2fx", "Tempo %.2fx"), game->speed * .25);
    add_row(grid, 0, UI_NONE, translate(menu, "Settings", "Einstellungen"), 0);
    add_row(grid, 1, UI_LANGUAGE, translate(menu, "Language / English", "Sprache / Deutsch"), 0);
    add_item(grid, 0, 2, 1.25f, game->speed > LF_MIN_SPEED ? UI_MINUS : UI_NONE, "-", 0);
    add_item(grid, 1.25f, 2, 5.5f, UI_SPEED, speed, 0)->style = UI_SLIDER;
    add_item(grid, 6.75f, 2, 1.25f, game->speed < LF_MAX_SPEED ? UI_PLUS : UI_NONE, "+", 0);
    add_item(grid, 0, 3, 4, ready && lf_has_dual(&game->initial) ? UI_DUAL : UI_NONE,
             !menu->random_match && progress->dual ? translate(menu, "Dual", "Doppel")
                            : translate(menu, "Single", "Einzel"),
             0);
    add_item(grid, 4, 3, 4, ready ? UI_BONUS : UI_NONE, game->bonuses ? "Extras" : "Normal", 0);
    const LfAction palette[] = {UI_YELLOW, UI_GREEN, UI_CYAN, UI_BLUE, UI_PINK, UI_RED};
    for (int i = 0; i < 6; ++i)
        add_hud_item(grid->layout, grid->left + (i + .5f) * 8 * grid->cell / 6,
                     grid->top + 4.5f * grid->cell, 1.25f * grid->cell, .96f * grid->cell,
                     palette[i], UI_SWATCH, translate(menu, "Color", "Farbe"));
    add_row(grid, 5, UI_SOUND,
            menu->sound == LF_SOUND_OFF ? translate(menu, "Sound OFF", "Ton AUS")
            : menu->sound == LF_SOUND_EFFECTS
                ? translate(menu, "Effects only", "Nur Effekte")
                : translate(menu, "Music and effects", "Musik und Effekte"),
            0);
    add_row(grid, 6, UI_CLOSE, translate(menu, "Close", u8"Schlie\u00DFen"), 1346);
}

static void layout_orbs(const MenuGrid *grid, const LfMenu *menu)
{
    add_row(grid, 0, UI_NONE, translate(menu, "Bonus orbs", "Bonuskugeln"), 0);
    add_row(grid, 1, UI_NONE, translate(menu, "Faster production", "Schnellere Produktion"), 0);
    add_row(grid, 2, UI_NONE, translate(menu, "Faster outgoing drops", "Schnellere Tropfen"), 0);
    add_row(grid, 3, UI_NONE, translate(menu, "Protective shields", u8"Sch\u00FCtzende Schilde"),
            0);
    add_row(grid, 4, UI_NONE, translate(menu, "Fires on its own", u8"Feuert selbstst\u00E4ndig"),
            0);
    add_row(grid, 6, UI_CLOSE, translate(menu, "Close", u8"Schlie\u00DFen"), 1346);
}

static void layout_help(const MenuGrid *grid, const LfMenu *menu)
{
    add_row(grid, 0, UI_NONE, translate(menu, "Help", "Hilfe"), 1543);
    add_row(grid, 1, UI_NONE,
            translate(menu, "Drag your orb to a linked orb", "Ziehe deine Kugel zur Nachbarkugel"),
            0);
    add_row(grid, 2, UI_NONE,
            translate(menu, "Click the source to stop", "Klicke zum Stoppen auf die Quelle"), 0);
    add_row(grid, 3, UI_NONE,
            translate(menu, "Capture every enemy orb", "Erobere alle feindlichen Kugeln"), 0);
    add_row(grid, 5, UI_ORBS, translate(menu, "Bonus orbs", "Bonuskugeln"), 0);
    add_row(grid, 6, UI_CLOSE, translate(menu, "Close", u8"Schlie\u00DFen"), 1346);
}

static void layout_menu(const MenuGrid *grid, const LfMenu *menu, const LfGame *game,
                        const LfProgress *progress)
{
    char level[64];
    snprintf(level, sizeof level, "# %u / %u", (unsigned)progress->level,
             (unsigned)progress->unlocked);
    bool paused = game->state == LF_PAUSED;
    add_row(grid, 0, UI_NONE, paused ? translate(menu, "Paused", "Pause") : "Leuchtfehde", 0);
    if (menu->random_match) {
        add_row(grid, 1, paused ? UI_RESUME : UI_CAMPAIGN, translate(menu, "Continue", "Fortsetzen"), 0);
        add_row(grid, 2, UI_RETRY, translate(menu, "Retry", "Neustart"), 0);
        add_row(grid, 3, UI_REROLL, translate(menu, "New map", "Neue Karte"), 0);
        add_row(grid, 4, UI_SETTINGS, translate(menu, "Settings", "Einstellungen"), 0);
        add_row(grid, 5, UI_HELP, translate(menu, "Help", "Hilfe"), 0);
        add_row(grid, 6, UI_HOME, translate(menu, "Main menu", u8"Hauptmen\u00FC"), 0);
        return;
    }
    if (paused)
        add_row(grid, 1, UI_NONE, level, 0);
    else {
        snprintf(level, sizeof level, "%s  %u / %u", translate(menu, "Campaign", "Kampagne"),
                 (unsigned)progress->level, (unsigned)progress->unlocked);
        add_row(grid, 1, UI_CAMPAIGN, level, 0);
        add_row(grid, 3, UI_RANDOM, translate(menu, "Random game", "Zufallsspiel"), 0);
    }
    if (paused) {
        add_row(grid, 2, UI_RESUME, translate(menu, "Continue", "Fortsetzen"), 0);
        add_row(grid, 3, UI_RETRY, translate(menu, "Retry", "Neustart"), 1494);
        add_row(grid, 6, UI_RANDOM, translate(menu, "Random game", "Zufallsspiel"), 0);
    } else {
        if (progress->level > 1) {
            add_item(grid, 0, 2, 2, UI_FIRST, "<<", 0);
            add_item(grid, 2, 2, 2, UI_PREV, "<", 0);
        }
        if (progress->level < progress->unlocked) {
            add_item(grid, 4, 2, 2, UI_NEXT, ">", 0);
            add_item(grid, 6, 2, 2, UI_LAST, ">>", 0);
        }
    }
    add_row(grid, 4, UI_SETTINGS, translate(menu, "Settings", "Einstellungen"), 0);
    add_row(grid, 5, UI_HELP, translate(menu, "Help", "Hilfe"), 1543);
    if (!paused)
        add_row(grid, 6, UI_CLOSE, translate(menu, "Close", u8"Schlie\u00DFen"), 1346);
}

static void layout_match(MenuGrid grid, const LfMenu *menu, const LfGame *game, int height,
                         bool save_error)
{
    LfMatch m = menu->options;
    float bottom = height - (save_error ? 2 : 1) * grid.cell;
    if (game->state == LF_ENDED) {
        if (game->tick - game->result_tick < (game->won ? 100u : 167u))
            return;
        grid.top = bottom - grid.cell;
        add_item(&grid, 0, 0, 4, UI_RETRY, translate(menu, "Retry", "Nochmal"), 0);
        add_item(&grid, 4, 0, 4, UI_REROLL, translate(menu, "New map", "Neue Karte"), 0);
        add_row(&grid, 1, UI_HOME, translate(menu, "Main menu", u8"Hauptmen\u00FC"), 0);
        return;
    }
    grid.top = 0;
    char label[32];
    snprintf(label, sizeof label, "%s %u", translate(menu, "Stars", "Sterne"), m.stars);
    add_item(&grid, 0, 0, 1, m.stars > LF_MIN_STARS && m.stars > m.opponents + 1 ?
             UI_FEWER : UI_NONE, "-", 0);
    add_item(&grid, 1, 0, 2, UI_NONE, label, 0);
    add_item(&grid, 3, 0, 1, m.stars < LF_MAX_STARS ? UI_MORE : UI_NONE, "+", 0);
    snprintf(label, sizeof label, "%s %u", translate(menu, "Rivals", "Gegner"), m.opponents);
    add_item(&grid, 4, 0, 1, m.opponents > 1 ? UI_LESS_AI : UI_NONE, "-", 0);
    add_item(&grid, 5, 0, 2, UI_NONE, label, 0);
    add_item(&grid, 7, 0, 1, m.opponents < LF_MAX_PLAYER - 1 ? UI_MORE_AI : UI_NONE, "+", 0);
    const char *skills[] = {"AI Easy", "AI Medium", "AI Hard"};
    const char *stufen[] = {"KI Leicht", "KI Mittel", "KI Schwer"};
    add_item(&grid, 0, 1, 4, UI_SKILL, translate(menu, skills[m.skill], stufen[m.skill]), 0);
    add_item(&grid, 4, 1, 4, UI_EXTRAS, m.extras ? translate(menu, "Extras ON", "Extras AN")
                                                 : translate(menu, "Extras OFF", "Extras AUS"), 0);
    grid.top = bottom;
    add_item(&grid, 0, 0, 2, UI_HOME, translate(menu, "Back", u8"Zur\u00FCck"), 0);
    add_item(&grid, 2, 0, 3, UI_REROLL, translate(menu, "New map", "Neue Karte"), 0);
    add_item(&grid, 5, 0, 3, UI_START, translate(menu, "Start game", "Spiel starten"), 0);
}

static void layout_hud(LfLayout *layout, const LfMenu *menu, const LfGame *game,
                       const LfProgress *progress, int width, int height, bool save_error)
{
    bool ready = game->state == LF_READY, ended = game->state == LF_ENDED;
    char level[64];
    /* Coordinates relative to the 676 x 1080 portrait recording.
       Keep the buttons centered and reachable on wider displays. */
    float scale = (width < height * .626f ? width : height * .626f) / 676;
    float cx = width * .5f, top = .05f * height;
    if (menu->random_match)
        snprintf(level, sizeof level, "%s", translate(menu, "Random game", "Zufallsspiel"));
    else
        snprintf(level, sizeof level, "#%u", (unsigned)progress->level);
    if (ended) {
        /* Keep the control out of the hit map during the zoom and burst. */
        bool next = game->won && progress->level < progress->unlocked;
        if (game->tick - game->result_tick >= (game->won ? 100u : 167u))
            add_hud_item(layout, cx, .825f * height, 94 * scale, 94 * scale,
                         next ? UI_NEXT : UI_RETRY, next ? UI_FORWARD : UI_AGAIN,
                         next ? ">" : "Retry");
    } else if (ready && menu->preview) {
        add_hud_item(layout, cx - 109 * scale, top, 64 * scale, 64 * scale,
                     progress->level > 1 ? UI_PREV : UI_NONE, UI_BACK, "<");
        add_hud_item(layout, cx, top, 138 * scale, 64 * scale, UI_MENU, UI_BADGE, level);
        add_hud_item(layout, cx + 109 * scale, top, 64 * scale, 64 * scale,
                     progress->level < progress->unlocked ? UI_NEXT : UI_NONE, UI_FORWARD, ">");
        add_hud_item(
            layout, cx, .795f * height, 610 * scale, 76 * scale, UI_START, UI_TEXT,
            translate(menu, "Click or press Space to start", "Start per Klick oder Leertaste"));
    } else {
        add_hud_item(layout, cx, top, 300 * scale, 42 * scale, UI_NONE, UI_TEXT, level);
        add_hud_item(layout, cx, height * (save_error ? .78f : .93f), 118 * scale, 108 * scale,
                     UI_MENU, UI_DOTS, "Menu");
    }
}

LfLayout lf_layout(const LfMenu *menu, const LfGame *game, const LfProgress *progress,
                   LfAssets assets, int width, int height, bool save_error)
{
    LfLayout layout = {0};
    layout.modal = menu->panel || game->state == LF_PAUSED;
    float cell = row_height(width, height);
    MenuGrid grid = {&layout, assets, menu->german, (width - 8 * cell) / 2, (height - 7 * cell) / 2,
                     cell};
    if (save_error && layout.modal)
        grid.top -= cell / 2;

    switch (menu->panel) {
    case UI_MODE:
        layout_mode(&grid, menu);
        break;
    case UI_SETTINGS:
        layout_settings(&grid, menu, game, progress);
        break;
    case UI_ORBS:
        layout_orbs(&grid, menu);
        break;
    case UI_HELP:
        layout_help(&grid, menu);
        break;
    default:
        if (layout.modal)
            layout_menu(&grid, menu, game, progress);
        else if (menu->random_match && (menu->preview || game->state == LF_ENDED))
            layout_match(grid, menu, game, height, save_error);
        else
            layout_hud(&layout, menu, game, progress, width, height, save_error);
        break;
    }
    if (save_error) {
        grid.top = height - cell;
        add_row(&grid, 0, UI_NONE, translate(menu, "Save failed", "Speichern fehlgeschlagen"), 0);
    }
    return layout;
}
