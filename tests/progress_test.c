#include "content/save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Line %d: %s\n",__LINE__,#x); return 1; } } while (0)

static LfGame g;
static LfTape tape;

static int graph(const LfBoard *b, bool dual)
{
    bool seen[LF_MAX_NODES] = {0};
    unsigned owners[LF_MAX_PLAYER+1] = {0};
    for (unsigned i = 0; i < b->count; ++i) {
        const LfSite *s = &b->sites[i];
        CHECK(s->player <= LF_MAX_PLAYER);
        ++owners[s->player];
        if (s->player == 1) seen[i] = true;
        CHECK(s->disabled == !s->count);
        CHECK(s->first+s->count <= LF_MAX_ARCS);
        for (unsigned k = 0; k < s->count; ++k) {
            unsigned j = b->neighbours[s->first+k];
            CHECK(j < b->count && j != i);
            const LfSite *t = &b->sites[j];
            unsigned n = 0;
            while (n < t->count && b->neighbours[t->first+n] != i) ++n;
            CHECK(n < t->count);
        }
    }
    CHECK(owners[1] == 1 && owners[2] == 1);
    CHECK(lf_has_dual(b) == dual);
    for (unsigned pass = 0; pass < b->count; ++pass)
        for (unsigned i = 0; i < b->count; ++i) {
            const LfSite *s = &b->sites[i];
            if (seen[i]) for (unsigned k = 0; k < s->count; ++k)
                seen[b->neighbours[s->first+k]] = true;
        }
    for (unsigned i = 0; i < b->count; ++i) CHECK(seen[i] != b->sites[i].disabled);
    return 0;
}

static int packed(const char *path)
{
    FILE *f = fopen(path,"rb");
    CHECK(f && !fseek(f,0,SEEK_END));
    long len = ftell(f);
    CHECK(len > 0 && !fseek(f,0,SEEK_SET));
    uint8_t *bytes = malloc(len);
    CHECK(bytes && fread(bytes,1,len,f) == (size_t)len && !fclose(f));
    LfAssets assets;
    LfAsset index[716];
    CHECK(lf_assets_open(&assets,bytes,len,index,716));
    LfProgress p = lf_new_progress(136);
    unsigned dual = 0;
    for (unsigned id = 1; id <= 50; ++id) {
        CHECK(!lf_select(&p,&g,assets,id+1,false,10));
        CHECK(lf_select(&p,&g,assets,id,false,10));
        if (id >= 3 && id <= 5) {
            const unsigned nodes[] = {4, 7, 7};
            const unsigned links[] = {4, 6, 13};
            unsigned arcs = 0;
            CHECK(g.initial.count == nodes[id-3]);
            for (unsigned i = 0; i < g.initial.count; ++i)
                arcs += g.initial.sites[i].count;
            CHECK(arcs == 2*links[id-3] && g.initial.difficulty == 0);
        }
        bool can = lf_has_dual(&g.initial);
        CHECK(lf_select(&p,&g,assets,id,true,10) == can);
        if (can) ++dual;
        CHECK(g.initial.id == id && p.dual == can);
        for (unsigned i = 0; i < g.initial.count; ++i)
            if (g.initial.additional[i])
                CHECK(g.initial.sites[i].player == (can ? g.initial.additional[i] : 0));
        if (id == 1) {
            CHECK(!can && lf_record(&g,&tape,(LfOrder){0,1,1,0}));
            CHECK(lf_advance(&g,&tape,500*LF_STEP_NS) && g.won);
        } else {
            g.state = LF_ENDED;
            g.won = true;
        }
        lf_checkpoint(&p,&g,10);
        lf_checkpoint(&p,&g,10);
        CHECK(p.unlocked == id+1);
        uint8_t save[LF_SAVE_SIZE];
        CHECK(lf_encode(save,&p));
        p = lf_new_progress(0);
        CHECK(lf_decode(&p,save,sizeof save));
        CHECK(lf_select(&p,&g,assets,id,can,10) && g.state == LF_READY);
    }
    CHECK(lf_select(&p,&g,assets,51,true,10));
    printf("50 packed levels, %u dual, unlocked generated level 51\n",dual);
    free(bytes);
    return 0;
}

static int matches(void)
{
    LfBoard board;
    for (unsigned stars = 5; stars <= 50; ++stars)
        for (unsigned rivals = 1; rivals <= 5; ++rivals)
            for (unsigned seed = 0; seed < 6; ++seed) {
                LfMatch options = {stars, rivals, seed % 3, seed & 1};
                CHECK(lf_match_valid(options) == (stars > rivals));
                if (stars <= rivals)
                    continue;
                lf_random_board(&board, options, seed);
                CHECK(board.count == stars && board.difficulty == options.skill * 2);
                CHECK(!graph(&board, false));
                unsigned owners[LF_MAX_PLAYER + 1] = {0}, extras = 0;
                for (unsigned i = 0; i < stars; ++i) {
                    LfSite s = board.sites[i];
                    CHECK(!s.disabled && s.player <= rivals + 1);
                    ++owners[s.player];
                    CHECK(!s.player || (s.units == 5 && !s.bonus));
                    extras += !!s.bonus;
                }
                for (unsigned i = 1; i <= rivals + 1; ++i)
                    CHECK(owners[i] == 1);
                CHECK(!!extras == (options.extras && stars > rivals + 1));
            }
    return 0;
}

int main(int argc, char **argv)
{
    CHECK(!matches());
    LfAssets empty = {0};
    LfProgress p = lf_new_progress(0x12345678);
    CHECK(!lf_select(&p,&g,empty,0,false,10));
    CHECK(!lf_select(&p,&g,empty,1,false,10));
    p.unlocked = 1050;
    unsigned sizes[31] = {0};
    for (unsigned id = 51; id <= 1050; ++id) {
        CHECK(lf_select(&p,&g,empty,id,false,10));
        CHECK(g.initial.count <= 30 && graph(&g.initial, true) == 0);
        ++sizes[g.initial.count];
        unsigned d = g.initial.difficulty;
        CHECK(id <= 75 ? d >= 1 && d <= 3 : id <= 100 ? d >= 2 && d <= 3 : d >= 3 && d <= 4);
        CHECK(lf_select(&p,&g,empty,id,true,10));
        for (unsigned i = 0; i < g.initial.count; ++i)
            if (g.initial.additional[i]) CHECK(g.initial.sites[i].player == g.initial.additional[i]);
    }
    CHECK(sizes[7] && sizes[9] && sizes[14] && sizes[15] && sizes[29] && sizes[30]);
    g.state = LF_ENDED;
    lf_checkpoint(&p,&g,10);
    CHECK(p.unlocked == 1050);
    CHECK(lf_record(&g,&tape,(LfOrder){0,0,LF_RESTART,0}));
    g.speed = 8;
    g.bonuses = true;
    lf_checkpoint(&p,&g,10);
    CHECK(p.retries == 1);
    LfBoard before = g.initial;
    uint8_t raw[LF_SAVE_SIZE+1], *b = raw+1;
    p.color=5;
    CHECK(lf_encode(b,&p) && b[12] == 0x78 && b[15] == 0x12);
    p = lf_new_progress(0);
    for (unsigned i = 0; i < LF_SAVE_SIZE; ++i) {
        CHECK(!lf_decode(&p,b,i));
        b[i] ^= 1;
        CHECK(!lf_decode(&p,b,LF_SAVE_SIZE) && p.level == 1);
        b[i] ^= 1;
    }
    CHECK(!lf_decode(&p,b,LF_SAVE_SIZE+1));
    CHECK(lf_decode(&p,b,LF_SAVE_SIZE) && p.dual && p.level == 1050 && p.color==5);
    CHECK(lf_select(&p,&g,empty,p.level,p.dual,10));
    CHECK(g.ai.retries == 1 && g.speed == 8 && g.bonuses);
    CHECK(!memcmp(before.neighbours,g.initial.neighbours,sizeof before.neighbours));
    CHECK(before.sites[0].x == g.initial.sites[0].x);
    p.retries = 12;
    CHECK(lf_select(&p,&g,empty,1050,true,10) && !g.ai.difficulty);
    g.state = LF_PLAYING;
    lf_checkpoint(&p,&g,10);
    CHECK(lf_select(&p,&g,empty,1049,false,10) && g.ai.limited && !g.ai.retries);
    g.state = LF_ENDED;
    g.won = true;
    lf_checkpoint(&p,&g,10);
    CHECK(p.unlocked == 1050);
    CHECK(lf_select(&p,&g,empty,1049,false,11) && !g.ai.limited);
    p.unlocked = INT32_MAX;
    CHECK(lf_select(&p,&g,empty,INT32_MAX,false,11));
    g.state = LF_ENDED;
    g.won = true;
    lf_checkpoint(&p,&g,11);
    CHECK(p.unlocked == INT32_MAX);
    p.level = 0;
    CHECK(!lf_encode(b,&p));
    tape = (LfTape){0};
    return argc == 2 ? packed(argv[1]) : 0;
}
