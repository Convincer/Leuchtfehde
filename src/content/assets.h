#ifndef LF_ASSETS_H
#define LF_ASSETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum LfKind {
    LF_LEVEL = 1,
    LF_TEXTURE,
    LF_SPRITE,
    LF_FONT,
    LF_TEXT,
    LF_AUDIO,
    LF_LABEL,
    LF_BINDING,
    LF_EXTERNAL,
    LF_OPAQUE_RUNS
};

typedef struct {
    uint32_t id, kind, name_size, size;
    const uint8_t *name, *data;
} LfAsset;

typedef struct {
    const LfAsset *items;
    size_t count;
} LfAssets;

/* Buffer and index must outlive all views. Names and strings are counted. */
bool lf_assets_open(LfAssets *out, const uint8_t *bytes, size_t size, LfAsset *index,
                    size_t capacity);
const LfAsset *lf_asset_find(LfAssets assets, uint32_t id);

/* Read four bytes at a validated field offset (see docs/assets.md). */
uint32_t lf_u32(const uint8_t *p);
float lf_f32(const uint8_t *p);

typedef struct {
    uint32_t id, difficulty, node_count, edge_count, start_count;
    float camera_x, camera_y, camera_z, camera_size;
    bool has_starts;
    const uint8_t *nodes, *edges, *starts;
} LfLevel;

typedef struct {
    uint32_t id, units, player, bonus, count;
    float x, y;
    bool disabled;
    const uint8_t *neighbours;
} LfNode;

/* Only pass assets and views from a successful open. */
bool lf_level(const LfAsset *asset, LfLevel *out);
bool lf_node(const LfLevel *level, uint32_t ordinal, LfNode *out);

#endif
