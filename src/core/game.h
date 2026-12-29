#ifndef LF_GAME_H
#define LF_GAME_H
#include "core/board.h"

enum { LF_READY, LF_PLAYING, LF_PAUSED, LF_ENDED };
enum { LF_PRODUCTION = 1, LF_SPEED, LF_SHIELDS, LF_UNSTABLE };
enum { LF_CAP = 10, LF_MIN_SPEED = 3, LF_DEFAULT_SPEED = 6, LF_MAX_SPEED = 12 };
/* Player zero reserves the order's from field for these controls. */
enum { LF_TOGGLE = 1, LF_RESTART, LF_SET_SPEED, LF_SET_BONUSES };
enum { LF_NONE = LF_MAX_NODES, LF_FLIGHTS = 1024, LF_ORDERS = 4096 };
#define LF_STEP_NS UINT64_C(10000000)

typedef struct {
    unsigned target;
    uint64_t spawn, send, shield; /* Scaled microsecond deadlines. */
    unsigned shields;
} LfStation;

typedef struct {
    unsigned player, target;
    float x, y;
    unsigned hp;
    bool fast;
} LfFlight;

typedef struct {
    uint64_t tick;
    unsigned player, from, to; /* Board indices, LF_NONE cancels. */
} LfOrder;

typedef struct {
    LfOrder orders[LF_ORDERS];
    unsigned count, cursor;
} LfTape;

typedef struct {
    uint64_t next_us;
    unsigned sites[LF_MAX_NODES], count, skipped;
    bool first, changed;
} LfPlanner;

typedef struct {
    LfPlanner players[LF_MAX_PLAYER + 1];
    unsigned distance[LF_MAX_NODES], difficulty;
    uint32_t random, retries; /* Initialize before playback, including saved retries. */
    bool limited;             /* Cap retry-based difficulty reduction at one tier. */
} LfAi;

typedef struct {
    LfBoard board, initial;
    LfAi ai;
    LfStation stations[LF_MAX_NODES];
    LfFlight flights[LF_FLIGHTS];
    unsigned flying, state;
    bool won, bonuses;
    unsigned speed; /* Quarter multiples of real time. */
    uint64_t tick, result_tick, elapsed_us;
} LfGame;

typedef struct {
    unsigned path[LF_MAX_NODES], count;
} LfDrag;

void lf_game_init(LfGame *game, const LfBoard *board);
void lf_game_start(LfGame *game, const LfBoard *board, unsigned speed, bool bonuses,
                   uint32_t retries, bool limited);
bool lf_overflow(const LfSite *site);
/* Called after a flight reaches a site, or on destruction in mid-air. */
typedef void (*LfImpact)(void *, const LfGame *, const LfFlight *, unsigned previous, bool arrived);

/* Orders apply after their named tick. Start playback with cursor zero. */
bool lf_observe(LfGame *game, LfTape *tape, uint64_t active_ns, LfImpact impact, void *context);
bool lf_advance(LfGame *game, LfTape *tape, uint64_t active_ns);
bool lf_record(LfGame *game, LfTape *tape, LfOrder order);
/* Apply a validated destination or LF_NONE for a player or AI station. */
void lf_set_target(LfGame *game, unsigned from, unsigned to);
void lf_drag_visit(LfDrag *drag, const LfGame *game, float x, float y, bool down);
bool lf_release(LfDrag *drag, LfGame *game, LfTape *tape, float x, float y);
/* Check production, launch and shield deadlines once, without catching up missed intervals. */
void lf_station_update(LfGame *game, unsigned index);
#endif
