#ifndef LF_RANDOM_H
#define LF_RANDOM_H
#include <stdint.h>

/* Saved levels and replays depend on this sequence. The generator and
   each game's AI keep separate state and must preserve their draw order. */
static inline unsigned lf_random_below(uint32_t *state, unsigned bound)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return (unsigned)(((uint64_t)*state * bound) >> 32);
}
#endif
