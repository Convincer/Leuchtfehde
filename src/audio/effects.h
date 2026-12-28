#ifndef LF_EFFECTS_H
#define LF_EFFECTS_H
#include "core/game.h"

typedef enum { LF_DEFEAT = 115, LF_CLICK, LF_VICTORY, LF_GAIN, LF_LOSS, LF_MUSIC } LfClip;
enum { LF_SOUND_ALL, LF_SOUND_EFFECTS, LF_SOUND_OFF, LF_SOUND_COUNT };
enum { LF_IMPACTS = 64 };
typedef struct {
    uint64_t time_us;
    float x, y;
    unsigned player;
} LfSpark;

typedef struct {
    void *context;
    void (*play)(void *, LfClip, uint64_t tick);
    float extra, zoom_start, zoom_target, zoom_time, fade;
    unsigned panel, state;
    uint64_t now;
    struct {
        uint64_t tick, time_us;
        unsigned player, previous;
    } burst[LF_MAX_NODES];
    LfSpark sparks[LF_IMPACTS];
    unsigned next_spark;
    uint64_t result_tick;
} LfEffects;

float lf_pitch(unsigned speed);
void lf_transition(LfEffects *, uint64_t ns, unsigned state, unsigned panel);
void lf_impact(void *, const LfGame *, const LfFlight *, unsigned previous, bool arrived);
float lf_effect_age(const LfGame *, uint64_t time_us);
#endif
