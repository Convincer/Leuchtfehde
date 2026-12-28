#include "graphics/view.h"
#include <math.h>
#include "content/assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static int real_pack(const char *path)
{
    FILE *f = fopen(path, "rb");
    CHECK(f && !fseek(f, 0, SEEK_END));
    long length = ftell(f);
    CHECK(length > 0);
    rewind(f);
    uint8_t *bytes = malloc((size_t)length);
    CHECK(bytes && fread(bytes, 1, (size_t)length, f) == (size_t)length);
    fclose(f);
    LfAsset index[716];
    LfAssets set;
    CHECK(lf_assets_open(&set, bytes, length, index, 716));
    unsigned counts[10] = {0}, nodes = 0, edges = 0, starts = 0;
    bool seen[51] = {0};
    for (size_t i = 0; i < set.count; ++i) {
        counts[index[i].kind]++;
        if (index[i].kind != LF_LEVEL) continue;
        LfLevel l;
        CHECK(lf_level(&index[i], &l) && l.id <= 50 && !seen[l.id]);
        seen[l.id] = true;
        LfBoard b;
        CHECK(lf_board_load(&b, set, l.id));
        for (int w = 405; w <= 540; w += 135) {
            LfView v;
            CHECK(lf_fit(&v, &b, w, 720, 0));
            for (unsigned j = 0; j < b.count; ++j) {
                LfSite s = b.sites[j];
                LfPoint p = lf_project(v, (LfPoint){s.x, s.y});
                LfPoint q = lf_unproject(v, p);
                CHECK(p.x > 0 && p.x < w && p.y > 0 && p.y < 720);
                CHECK(fabsf(q.x-s.x) < .00001f && fabsf(q.y-s.y) < .00001f);
                if (l.id == 1)
                    printf("%dx720 node %u player %u units %u links %u at %.3f %.3f scale %.3f\n",
                           w, s.id, s.player, s.units, s.count, p.x, p.y, v.scale);
            }
        }
        nodes += l.node_count;
        edges += l.edge_count;
        starts += l.start_count;
    }
    CHECK(counts[LF_LEVEL] == 50 && nodes > 0 && edges > 0);
    for (unsigned id = 1; id <= 50; ++id) CHECK(seen[id]);
    printf("%zu assets, %u nodes, %u neighbour IDs, %u additional starts\n",
           set.count, nodes, edges, starts);
    free(bytes);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2) return real_pack(argv[1]);
    /* A one-byte name forces unaligned fields. Node ID 7 is not its ordinal. */
    uint8_t bytes[25+88] = {
        'L','F','A','1', 1,0,0,0, 0x78,0x56,0x34,0x92, LF_LEVEL,0,0,0,
        1,0,0,0, 88,0,0,0, 'x',
        [25]=5, [25+22]=0xc0, [25+23]=0x3f,
        [25+24]=1, [25+28]=1, [25+32]=1, [25+36]=1,
        [25+40]=7, [25+72]=1, [25+76]=7, [25+80]=7, [25+84]=2
    };
    LfAsset index[2];
    LfAssets set;
    for (size_t n = 0; n < sizeof bytes; ++n)
        CHECK(!lf_assets_open(&set, bytes, n, index, 2));
    CHECK(!lf_assets_open(&set, bytes, sizeof bytes, index, 0));
    CHECK(lf_assets_open(&set, bytes, sizeof bytes, index, 2));
    LfLevel l;
    LfNode node;
    CHECK(lf_level(lf_asset_find(set, 0x92345678u), &l));
    CHECK(l.camera_size == 1.5f && l.has_starts && lf_u32(l.starts+4) == 2);
    CHECK(lf_node(&l, 0, &node) && node.id == 7 && lf_u32(node.neighbours) == 7);
    CHECK(!lf_node(&l, 1, &node));
    const size_t corrupt[] = {3, 7, 19, 23, 25+27, 25+71, 25+76, 25+80};
    for (size_t i = 0; i < sizeof corrupt / sizeof *corrupt; ++i) {
        bytes[corrupt[i]] ^= 255;
        CHECK(!lf_assets_open(&set, bytes, sizeof bytes, index, 2));
        bytes[corrupt[i]] ^= 255;
    }
    uint8_t label[56] = {
        'L','F','A','1', 2,0,0,0, 1,0,0,0, LF_LABEL,0,0,0,
        [20]=12, [24]=2, [36]=2, [40]=LF_EXTERNAL, [48]=4, [52]=LF_FONT
    };
    CHECK(lf_assets_open(&set, label, sizeof label, index, 2));
    label[40] = LF_TEXT;
    CHECK(!lf_assets_open(&set, label, sizeof label, index, 2));
    label[24] = 3;
    CHECK(!lf_assets_open(&set, label, sizeof label, index, 2));
    return 0;
}
