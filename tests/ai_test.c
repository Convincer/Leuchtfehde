#include "core/ai.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static LfGame g;
static LfTape tape;
static const LfBoard fork_board = {
    .difficulty=4, .count=6, .sites={
        {.player=2,.count=4}, {.player=2,.first=4,.count=2},
        {.player=2,.first=6,.count=2}, {.player=1,.first=8,.count=2},
        {.first=10,.count=1}, {.first=11,.count=1}},
    .neighbours={3,4,5,2, 3,2, 1,0, 0,1, 0,0}
};

static void start(unsigned seed)
{
    lf_game_init(&g,&fork_board);
    tape.count = tape.cursor = 0;
    g.ai.random = seed;
    assert(lf_record(&g,&tape,(LfOrder){0,1,3,1}));
}

static void decisions(void)
{
    start(136);
    LfPlanner *p = &g.ai.players[2];
    assert(p->next_us == 1885721 && !p->skipped && !p->first);
    assert(g.stations[0].target == 5 && g.stations[1].target == 3);
    assert(g.ai.distance[0] == 0 && g.ai.distance[1] == 0);
    assert(g.ai.distance[2] == 1 && g.stations[2].target == 1);
    uint32_t random = g.ai.random;
    lf_game_init(&g,&fork_board);
    tape.cursor = 0;
    assert(lf_advance(&g,&tape,0) && g.ai.random == random);
    assert(g.stations[0].target == 5 && g.stations[2].target == 1);
    g.elapsed_us = p->next_us;
    lf_ai_update(&g);
    assert(g.ai.random == random);
    ++g.elapsed_us;
    lf_ai_update(&g);
    assert(p->skipped == 1 && g.ai.random != random);
    g.flights[0] = (LfFlight){1,1,0,0,1,false};
    g.flying = 1;
    assert(lf_advance(&g,&tape,LF_STEP_NS));
    assert(g.board.sites[1].player == 1 && p->count == 2 && p->changed);
    assert(g.ai.distance[1] == LF_NONE && g.ai.distance[2] == 0);
    assert(g.stations[1].target == LF_NONE);
    g.elapsed_us = p->next_us+1;
    lf_ai_update(&g);
    assert(!p->changed && !p->skipped && g.stations[2].target == 1);
    g.board.sites[1].player = 2;
    lf_ai_capture(&g,1,1);
    assert(p->sites[2] == 1 && p->count == 3 && g.ai.distance[2] == 1);
    start(2);
    assert(g.stations[0].target == 4);
}

static void propagation(void)
{
    /* Site 2 sees both the frontier and a more distant friend. */
    LfBoard b = {.difficulty=3,.count=4,.sites={
        {.player=2,.count=3}, {.player=2,.first=3,.count=2},
        {.player=2,.first=5,.count=2}, {.player=1,.first=7,.count=1}},
        .neighbours={3,1,2, 0,2, 0,1, 0}};
    lf_game_init(&g,&b);
    lf_ai_start(&g);
    assert(g.ai.distance[2] == 2 && g.stations[2].target == 0);
    assert(g.ai.players[2].next_us == 4385721);
    b.neighbours[5] = 1;
    b.neighbours[6] = 0;
    lf_game_init(&g,&b);
    lf_ai_start(&g);
    assert(g.ai.distance[2] == 1 && g.stations[2].target == 0);
}

static void losses(void)
{
    LfBoard b = {.difficulty=2,.count=2,.sites={
        {.player=1,.count=1}, {.player=2,.units=5,.first=1,.count=1}},
        .neighbours={1,0}};
    lf_game_init(&g,&b);
    tape.count = tape.cursor = 0;
    for (unsigned i = 0; i < 7; ++i) {
        assert(g.ai.retries == i && g.ai.difficulty == 2-i/3);
        assert(lf_record(&g,&tape,(LfOrder){g.tick,1,0,1}));
        assert(lf_advance(&g,&tape,(g.tick+21)*LF_STEP_NS));
        assert(g.state == LF_ENDED && !g.won);
        assert(lf_record(&g,&tape,(LfOrder){g.tick,0,LF_RESTART,0}));
    }
    uint32_t random = g.ai.random;
    lf_game_init(&g,&b);
    tape.cursor = 0;
    assert(lf_advance(&g,&tape,147*LF_STEP_NS));
    assert(g.ai.retries == 7 && !g.ai.difficulty && g.ai.random == random);
    lf_game_init(&g,&b);
    g.ai.limited = true;
    g.ai.retries = UINT32_MAX;
    tape.cursor = 0;
    assert(lf_advance(&g,&tape,21*LF_STEP_NS));
    assert(g.ai.difficulty == 1 && g.ai.retries == UINT32_MAX);
}

static void pack(const char *path)
{
    FILE *f = fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long length = ftell(f);
    rewind(f);
    void *bytes = malloc(length);
    assert(bytes && fread(bytes,1,length,f) == (size_t)length);
    fclose(f);
    LfAssets assets;
    LfAsset index[716];
    LfBoard b;
    assert(lf_assets_open(&assets,bytes,length,index,716));
    assert(lf_board_load(&b,assets,11) && b.difficulty == 1);
    free(bytes);
    lf_game_init(&g,&b);
    tape.count = tape.cursor = 0;
    unsigned src = 0;
    while (src < b.count && b.sites[src].player != 1) ++src;
    assert(src < b.count && b.sites[src].count);
    for (unsigned i = 0; i <= 6; ++i) {
        assert(lf_record(&g,&tape,(LfOrder){0,1,src,b.neighbours[b.sites[src].first]}));
        LfPlanner *p = &g.ai.players[2];
        assert(p->count && g.ai.difficulty == (i < 3));
        unsigned from = p->sites[0];
        printf("retry %u tier %u human %u AI %u -> %u next %llu\n",
               i,g.ai.difficulty,src,from,g.stations[from].target,
               (unsigned long long)p->next_us);
        assert(lf_record(&g,&tape,(LfOrder){0,0,LF_RESTART,0}));
    }
}

int main(int argc, char **argv)
{
    decisions();
    propagation();
    losses();
    if (argc == 2) pack(argv[1]);
    return 0;
}
