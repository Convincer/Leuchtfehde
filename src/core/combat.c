#include "core/combat.h"
#include "core/ai.h"
#include <math.h>

static unsigned active_bonus(const LfGame *game, const LfSite *site)
{
    return game->bonuses && site->bonus <= LF_UNSTABLE ? site->bonus : 0;
}

/* Speed is measured in quarters. Deadlines also scale inversely with speed,
   even though the simulation clock already runs faster (M972/973/899). */
static uint64_t deadline_us(const LfGame *game, unsigned ms)
{
    return game->elapsed_us + ms * 4000u / game->speed;
}

static uint64_t next_spawn_us(const LfGame *game, const LfSite *site)
{
    return deadline_us(game, active_bonus(game, site) == LF_PRODUCTION ? 1000 : 3000);
}

void lf_reset_station(LfGame *game, unsigned i)
{
    game->stations[i] = (LfStation){.target = LF_NONE,
                                    .spawn = next_spawn_us(game, &game->board.sites[i]),
                                    .send = deadline_us(game, 450),
                                    .shield = deadline_us(game, 5000)};
}

static unsigned flight_strength(unsigned units)
{
    if (units > LF_CAP + 10)
        return 10;
    if (units > LF_CAP)
        return 5;
    return 1;
}

static void launch_flight(LfGame *game, const LfSite *site, unsigned to, unsigned hp, bool fast)
{
    game->flights[game->flying++] = (LfFlight){site->player, to, site->x, site->y, hp, fast};
}

void lf_station_update(LfGame *game, unsigned i)
{
    LfSite *site = &game->board.sites[i];
    LfStation *station = &game->stations[i];
    if (!site->player || game->state != LF_PLAYING)
        return;
    if (game->elapsed_us > station->spawn) {
        if (site->units < UINT32_MAX)
            ++site->units;
        station->spawn = next_spawn_us(game, site);
    }
    if (game->elapsed_us > station->send) {
        if (station->target != LF_NONE && site->units && game->flying < LF_FLIGHTS) {
            unsigned hp = flight_strength(site->units);
            launch_flight(game, site, station->target, hp, active_bonus(game, site) == LF_SPEED);
            site->units -= hp;
        }
        station->send = deadline_us(game, 450);
    }
    if (game->elapsed_us > station->shield) {
        static const unsigned shield_limit[] = {
            [0] = 8, [LF_PRODUCTION] = 0, [LF_SPEED] = 3, [LF_SHIELDS] = 16, [LF_UNSTABLE] = 3};
        if (station->shields < shield_limit[active_bonus(game, site)])
            ++station->shields;
        station->shield = deadline_us(game, 5000);
    }
}

static void launch_burst(LfGame *game, const LfSite *site)
{
    for (unsigned k = 0; k < site->count && game->flying < LF_FLIGHTS; ++k) {
        unsigned j = game->board.neighbours[site->first + k];
        unsigned owner = game->board.sites[j].player;
        if (owner != site->player)
            launch_flight(game, site, j, 3, false);
    }
}

static void check_victory(LfGame *game)
{
    bool human = false, enemy = false;
    for (unsigned i = 0; i < game->board.count; ++i) {
        unsigned owner = game->board.sites[i].player;
        human |= owner == 1;
        enemy |= owner > 1;
    }
    if (!human || !enemy) {
        game->state = LF_ENDED;
        game->result_tick = game->tick;
        game->won = human;
    }
}

static void resolve_arrival(LfGame *game, LfFlight flight)
{
    LfSite *site = &game->board.sites[flight.target];
    LfStation *station = &game->stations[flight.target];
    if (site->player == flight.player) {
        site->units = UINT32_MAX - site->units < flight.hp ? UINT32_MAX : site->units + flight.hp;
        return;
    }
    unsigned absorbed = flight.hp < station->shields ? flight.hp : station->shields;
    station->shields -= absorbed;
    flight.hp -= absorbed;
    if (flight.hp <= site->units) {
        site->units -= flight.hp;
    } else {
        unsigned previous = site->player;
        site->player = flight.player;
        lf_ai_capture(game, flight.target, previous);
        site->units = flight.hp - site->units;
        lf_reset_station(game, flight.target);
        if (active_bonus(game, site) == LF_SHIELDS)
            station->shields = 5;
        if (active_bonus(game, site) == LF_UNSTABLE)
            launch_burst(game, site);
        check_victory(game);
    }
}

/* Resolve damage only after all pairs have been checked. Each collision
   uses the strength at the start of this tick. */
static void move_and_collect_damage(LfGame *game, unsigned damage[LF_FLIGHTS])
{
    for (unsigned i = 0; i < game->flying; ++i) {
        LfFlight *flight = &game->flights[i];
        const LfSite *site = &game->board.sites[flight->target];
        float dx = site->x - flight->x, dy = site->y - flight->y;
        float distance = sqrtf(dx * dx + dy * dy);
        float step = (flight->fast ? 5.5f : 1.5f) * .0025f * game->speed;
        float fraction = distance > step ? step / distance : 1;
        flight->x += dx * fraction;
        flight->y += dy * fraction;
        for (unsigned j = 0; j < i; ++j) {
            LfFlight *other = &game->flights[j];
            if (!other->player || other->player == flight->player)
                continue;
            dx = other->x - flight->x;
            dy = other->y - flight->y;
            if (dx * dx + dy * dy <= .16f * .16f) {
                damage[i] += other->hp;
                damage[j] += flight->hp;
            }
        }
    }
}

void lf_update_flights(LfGame *game, LfImpact impact, void *context)
{
    unsigned damage[LF_FLIGHTS] = {0};
    unsigned initial_count = game->flying;
    move_and_collect_damage(game, damage);

    unsigned survivors = 0;
    for (unsigned i = 0; i < game->flying; ++i) {
        LfFlight flight = game->flights[i];
        /* Unstable bursts created during arrivals move next tick. */
        if (i >= initial_count) {
            game->flights[survivors++] = flight;
            continue;
        }
        if (damage[i] >= flight.hp) {
            if (impact)
                impact(context, game, &flight, 0, false);
            continue;
        }
        flight.hp -= damage[i];
        const LfSite *site = &game->board.sites[flight.target];
        float dx = site->x - flight.x, dy = site->y - flight.y;
        if (game->state == LF_PLAYING && dx * dx + dy * dy <= .42f * .42f) {
            unsigned previous = site->player;
            resolve_arrival(game, flight);
            if (impact)
                impact(context, game, &flight, previous, true);
        } else
            game->flights[survivors++] = flight;
    }
    game->flying = survivors;
}
