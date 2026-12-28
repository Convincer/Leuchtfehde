#include "audio/effects.h"
#include <math.h>

/* Playlist M7/M9: truncate fifths of the interval from 1x to 3x. */
float lf_pitch(unsigned speed)
{
    return speed <= 4 ? 1.f : 1.f + .1f * ((speed - 4) * 5 / 8);
}

void lf_transition(LfEffects *fx, uint64_t ns, unsigned state, unsigned panel)
{
    float dt = ns >= fx->now ? (ns - fx->now) * 1e-9f : 0;
    fx->now = ns;
    if (state != fx->state || panel != fx->panel) {
        fx->fade = 0;
        fx->panel = panel;
        fx->state = state;
    } else {
        fx->fade += dt * 5;
        if (fx->fade > 1)
            fx->fade = 1;
    }
    float target = state == LF_PAUSED || state == LF_ENDED ? 6.f : 0.f;
    if (target != fx->zoom_target) {
        fx->zoom_start = fx->extra;
        fx->zoom_target = target;
        fx->zoom_time = 0;
        /* The last impact can be several ticks before this render. */
        dt = state == LF_ENDED && fx->result_tick && ns / LF_STEP_NS >= fx->result_tick
                 ? (ns - fx->result_tick * LF_STEP_NS) * 1e-9f
                 : 0;
    }
    /* Continuous fit to the recorded camera at 6.83 and 11.67 seconds.
       The orthographic size changes faster on the way out. */
    fx->zoom_time += dt;
    float t = fx->zoom_time;
    float rate = target > fx->zoom_start ? 33.f : 28.f;
    float remaining = t >= .5f ? 0.f : expf(-t * t * (rate + 25 * t));
    fx->extra = target + (fx->zoom_start - target) * remaining;
}

/* Scale gameplay effects with the simulation. Continue animating in real
   time after the last capture, when the simulation clock is stopped. */
float lf_effect_age(const LfGame *game, uint64_t time_us)
{
    float age = (game->elapsed_us - time_us) / (250000.f * LF_DEFAULT_SPEED);
    if (game->state == LF_ENDED)
        age += (game->tick - game->result_tick) * .01f;
    return age;
}

void lf_impact(void *context, const LfGame *game, const LfFlight *flight, unsigned previous,
               bool arrived)
{
    LfEffects *fx = context;
    unsigned site = flight->target;
    unsigned owner = game->board.sites[site].player;
    if (!arrived || previous != flight->player) {
        LfSpark *spark = &fx->sparks[fx->next_spark];
        *spark = (LfSpark){game->elapsed_us, flight->x, flight->y, flight->player};
        fx->next_spark = (fx->next_spark + 1) % LF_IMPACTS;
    }
    if (!arrived || previous == owner)
        return;
    fx->burst[site].tick = game->tick;
    fx->burst[site].time_us = game->elapsed_us;
    fx->burst[site].player = owner;
    fx->burst[site].previous = previous;
    if (game->state == LF_ENDED)
        fx->result_tick = game->result_tick;
    if (!fx->play)
        return;
    if (owner == 1 || previous == 1)
        fx->play(fx->context, owner == 1 ? LF_GAIN : LF_LOSS, game->tick);
    if (game->state == LF_ENDED)
        fx->play(fx->context, game->won ? LF_VICTORY : LF_DEFEAT, game->tick);
}
