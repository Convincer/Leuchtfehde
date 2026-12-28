#include "content/assets.h"

#include <float.h>
#include <math.h>
#include <string.h>

_Static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
               "LFA1 needs binary32");

uint32_t lf_u32(const uint8_t *data)
{
    return data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

float lf_f32(const uint8_t *data)
{
    uint32_t bits = lf_u32(data);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

const LfAsset *lf_asset_find(LfAssets assets, uint32_t id)
{
    size_t lo = 0, hi = assets.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const LfAsset *item = &assets.items[mid];
        if (item->id == id)
            return item;
        if (item->id < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}

bool lf_level(const LfAsset *asset, LfLevel *out)
{
    if (!asset || asset->kind != LF_LEVEL || asset->size < 40)
        return false;
    const uint8_t *data = asset->data;
    uint32_t node_count = lf_u32(data + 24), edge_count = lf_u32(data + 28),
             start_count = lf_u32(data + 32);
    if (!node_count || node_count > 1024 ||
        40 + 36ULL * node_count + 4ULL * edge_count + 8ULL * start_count != asset->size)
        return false;
    const uint8_t *edges = data + 40 + 36 * node_count;
    *out = (LfLevel){
        lf_u32(data),          lf_u32(data + 4),       node_count,        edge_count,
        start_count,           lf_f32(data + 8),       lf_f32(data + 12), lf_f32(data + 16),
        lf_f32(data + 20),     lf_u32(data + 36) != 0, data + 40,         edges,
        edges + 4 * edge_count};
    return true;
}

bool lf_node(const LfLevel *level, uint32_t ordinal, LfNode *out)
{
    if (ordinal >= level->node_count)
        return false;
    const uint8_t *data = level->nodes + 36 * ordinal;
    uint32_t first = lf_u32(data + 28), count = lf_u32(data + 32);
    if (first > level->edge_count || count > level->edge_count - first)
        return false;
    *out = (LfNode){
        lf_u32(data),     lf_u32(data + 12), lf_u32(data + 16),      lf_u32(data + 24),       count,
        lf_f32(data + 4), lf_f32(data + 8),  lf_u32(data + 20) != 0, level->edges + 4 * first};
    return true;
}

static bool contains_node(const LfLevel *level, uint32_t limit, uint32_t id)
{
    for (uint32_t i = 0; i < limit; ++i)
        if (lf_u32(level->nodes + 36 * i) == id)
            return true;
    return false;
}

static bool valid_level(const LfAsset *asset)
{
    LfLevel level;
    if (!lf_level(asset, &level) || !level.id || !isfinite(level.camera_x) ||
        !isfinite(level.camera_y) || !isfinite(level.camera_z) || !isfinite(level.camera_size) ||
        level.camera_size <= 0 || lf_u32(asset->data + 36) > 1 ||
        (!level.has_starts && level.start_count))
        return false;
    uint32_t first = 0;
    for (uint32_t i = 0; i < level.node_count; ++i) {
        LfNode node;
        if (!lf_node(&level, i, &node) || contains_node(&level, i, node.id) || !isfinite(node.x) ||
            !isfinite(node.y) || lf_u32(level.nodes + 36 * i + 20) > 1 ||
            node.neighbours != level.edges + 4 * first)
            return false;
        first += node.count;
    }
    for (uint32_t i = 0; i < level.edge_count; ++i)
        if (!contains_node(&level, level.node_count, lf_u32(level.edges + 4 * i)))
            return false;
    for (uint32_t i = 0; i < level.start_count; ++i)
        if (!contains_node(&level, level.node_count, lf_u32(level.starts + 8 * i)))
            return false;
    return first == level.edge_count;
}

static bool valid_sprite(LfAssets set, const uint8_t *data)
{
    const LfAsset *texture = lf_asset_find(set, lf_u32(data));
    if (!texture || (texture->kind != LF_TEXTURE && texture->kind != LF_OPAQUE_RUNS) ||
        texture->size < 8)
        return false;
    for (int i = 4; i < 48; i += 4)
        if (!isfinite(lf_f32(data + i)))
            return false;
    float x = lf_f32(data + 4), y = lf_f32(data + 8), w = lf_f32(data + 12), h = lf_f32(data + 16);
    return x >= 0 && y >= 0 && w > 0 && h > 0 && lf_f32(data + 28) > 0 &&
           (double)x + w <= lf_u32(texture->data) && (double)y + h <= lf_u32(texture->data + 4);
}

static bool valid_asset(LfAssets set, const LfAsset *asset)
{
    const uint8_t *data = asset->data;
    uint32_t size = asset->size;
    const LfAsset *target;
    switch (asset->kind) {
    case LF_LEVEL:
        return valid_level(asset);
    case LF_OPAQUE_RUNS: {
        if (size <= 8 || size % 4 || !lf_u32(data) || !lf_u32(data + 4))
            return false;
        uint64_t count = 0;
        for (size_t i = 8; i < size; i += 4) {
            if (!data[i])
                return false;
            count += data[i];
        }
        return count <= INT32_MAX / 4 && count == (uint64_t)lf_u32(data) * lf_u32(data + 4);
    }
    case LF_TEXTURE:
        return size > 8 && (size - 8) % 4 == 0 &&
               (uint64_t)lf_u32(data) * lf_u32(data + 4) == (size - 8) / 4;
    case LF_SPRITE:
        return size == 48 && valid_sprite(set, data);
    case LF_FONT:
        return size >= 12 && !memcmp(data, "\0\1\0\0", 4);
    case LF_AUDIO:
        return size >= 72 && lf_u32(data) && lf_u32(data + 4) && isfinite(lf_f32(data + 8)) &&
               lf_f32(data + 8) > 0 && !memcmp(data + 12, "FSB5", 4) && lf_u32(data + 16) == 1 &&
               lf_u32(data + 20) == 1 && lf_u32(data + 36) == 15 &&
               72ULL + lf_u32(data + 24) + lf_u32(data + 28) + lf_u32(data + 32) == size;
    case LF_TEXT:
        return true;
    case LF_EXTERNAL:
        return size == 4 && lf_u32(data) == LF_FONT;
    case LF_LABEL:
        if (size < 12)
            return false;
        target = lf_asset_find(set, lf_u32(data));
        return !lf_u32(data) ||
               (target && (target->kind == LF_FONT || target->kind == LF_EXTERNAL));
    case LF_BINDING:
        if (size != 8 || (lf_u32(data) != LF_SPRITE && lf_u32(data) != LF_AUDIO))
            return false;
        target = lf_asset_find(set, lf_u32(data + 4));
        return !lf_u32(data + 4) || (target && target->kind == lf_u32(data));
    default:
        return false;
    }
}

bool lf_assets_open(LfAssets *out, const uint8_t *cursor, size_t size, LfAsset *index,
                    size_t capacity)
{
    *out = (LfAssets){0};
    if (!cursor || !index || size < 8 || memcmp(cursor, "LFA1", 4))
        return false;
    uint32_t count = lf_u32(cursor + 4);
    if (!count || count > capacity)
        return false;
    cursor += 8;
    size -= 8;
    uint32_t previous_id = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (size < 16)
            return false;
        uint32_t id = lf_u32(cursor), name_size = lf_u32(cursor + 8),
                 data_size = lf_u32(cursor + 12);
        if (id <= previous_id || name_size > size - 16 || data_size > size - 16 - name_size)
            return false;
        index[i] = (LfAsset){id,        lf_u32(cursor + 4), name_size,
                             data_size, cursor + 16,        cursor + 16 + name_size};
        previous_id = id;
        cursor = index[i].data + data_size;
        size -= 16;
        size -= name_size;
        size -= data_size;
    }
    if (size)
        return false;
    LfAssets set = {index, count};
    for (uint32_t i = 0; i < count; ++i)
        if (!valid_asset(set, &index[i]))
            return false;
    *out = set;
    return true;
}
