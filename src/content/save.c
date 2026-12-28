#include "content/save.h"
#include <string.h>

/* LFP1 uses fixed byte offsets, independent of host alignment and endianness. */
enum {
    OFFSET_LEVEL = 4,
    OFFSET_UNLOCKED = 8,
    OFFSET_SEED = 12,
    OFFSET_RETRIES = 16,
    OFFSET_MINIMUM_LEVEL = 20,
    OFFSET_MINIMUM_DAY = 24,
    OFFSET_SPEED = 28,
    OFFSET_BONUSES = 29,
    OFFSET_DUAL = 30,
    OFFSET_COLOR = 31,
    OFFSET_CHECKSUM = 32
};
_Static_assert(OFFSET_CHECKSUM + 4 == LF_SAVE_SIZE, "LFP1 profile size");

static void write_u32(uint8_t *dest, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        dest[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t checksum(const uint8_t *bytes)
{
    uint32_t hash = UINT32_C(2166136261);
    for (unsigned i = 0; i < OFFSET_CHECKSUM; ++i)
        hash = (hash ^ bytes[i]) * UINT32_C(16777619);
    return hash;
}

static bool valid_progress(const LfProgress *progress)
{
    return progress->level && progress->level <= progress->unlocked &&
           progress->unlocked <= INT32_MAX && progress->minimum_level <= progress->unlocked &&
           (!!progress->minimum_level == !!progress->minimum_day) &&
           progress->speed >= LF_MIN_SPEED && progress->speed <= LF_MAX_SPEED &&
           progress->color < 6;
}

bool lf_encode(uint8_t *bytes, const LfProgress *progress)
{
    if (!valid_progress(progress))
        return false;
    memcpy(bytes, "LFP1", 4);
    write_u32(bytes + OFFSET_LEVEL, progress->level);
    write_u32(bytes + OFFSET_UNLOCKED, progress->unlocked);
    write_u32(bytes + OFFSET_SEED, progress->seed);
    write_u32(bytes + OFFSET_RETRIES, progress->retries);
    write_u32(bytes + OFFSET_MINIMUM_LEVEL, progress->minimum_level);
    write_u32(bytes + OFFSET_MINIMUM_DAY, progress->minimum_day);
    bytes[OFFSET_SPEED] = (uint8_t)progress->speed;
    bytes[OFFSET_BONUSES] = progress->bonuses;
    bytes[OFFSET_DUAL] = progress->dual;
    bytes[OFFSET_COLOR] = progress->color;
    write_u32(bytes + OFFSET_CHECKSUM, checksum(bytes));
    return true;
}

bool lf_decode(LfProgress *out, const uint8_t *bytes, size_t size)
{
    if (size != LF_SAVE_SIZE || memcmp(bytes, "LFP1", 4) ||
        lf_u32(bytes + OFFSET_CHECKSUM) != checksum(bytes) || bytes[OFFSET_BONUSES] > 1 ||
        bytes[OFFSET_DUAL] > 1)
        return false;
    LfProgress progress = {.level = lf_u32(bytes + OFFSET_LEVEL),
                           .unlocked = lf_u32(bytes + OFFSET_UNLOCKED),
                           .seed = lf_u32(bytes + OFFSET_SEED),
                           .retries = lf_u32(bytes + OFFSET_RETRIES),
                           .minimum_level = lf_u32(bytes + OFFSET_MINIMUM_LEVEL),
                           .minimum_day = lf_u32(bytes + OFFSET_MINIMUM_DAY),
                           .speed = bytes[OFFSET_SPEED],
                           .bonuses = bytes[OFFSET_BONUSES],
                           .dual = bytes[OFFSET_DUAL],
                           .color = bytes[OFFSET_COLOR]};
    if (!valid_progress(&progress))
        return false;
    *out = progress;
    return true;
}
