#include "core/game.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static LfGame g;
static LfTape tape;
static LfBoard b = {
    .count = 3,
    .sites = {
        {.x=0, .player=1, .count=1},
        {.x=2, .player=1, .first=1, .count=2},
        {.x=4, .player=2, .first=3, .count=1}
    },
    .neighbours = {1,0,2,1}
};

static void reset(void)
{
    lf_game_init(&g, &b);
    tape.count = tape.cursor = 0;
}

static void commands(void)
{
    reset();
    LfDrag d = {0};
    lf_drag_visit(&d, &g, 4, 0, true);
    assert(!lf_release(&d, &g, &tape, 2, 0));
    lf_drag_visit(&d, &g, 0, 0, true);
    assert(!lf_release(&d, &g, &tape, 4, 0));
    lf_drag_visit(&d, &g, 0, 0, true);
    lf_drag_visit(&d, &g, 2, 0, false);
    lf_drag_visit(&d, &g, 0, 0, false);
    assert(d.count == 1 && g.state == LF_READY);
    lf_drag_visit(&d, &g, 2, 0, false);
    assert(lf_release(&d, &g, &tape, 4, 0));
    assert(g.state == LF_PLAYING && tape.count == 2);
    assert(g.stations[0].target == 1 && g.stations[1].target == 2);
    lf_drag_visit(&d, &g, 0, 0, true);
    assert(lf_release(&d, &g, &tape, 0, 0));
    assert(g.stations[0].target == LF_NONE);
}

static void reverse_orders(void)
{
    reset();
    LfDrag d = {0};
    lf_drag_visit(&d, &g, 0, 0, true);
    assert(lf_release(&d, &g, &tape, 2, 0));
    g.board.sites[0].units = 1;
    g.elapsed_us = g.stations[0].send + 1;
    lf_station_update(&g, 0);
    assert(g.flying == 1 && g.flights[0].target == 1);

    lf_drag_visit(&d, &g, 2, 0, true);
    assert(lf_release(&d, &g, &tape, 0, 0));
    assert(g.stations[0].target == LF_NONE && g.stations[1].target == 0);
    assert(g.flying == 1 && g.flights[0].target == 1);

    assert(g.stations[2].target == 1);
    assert(lf_record(&g, &tape, (LfOrder){g.tick, 1, 1, 2}));
    assert(g.stations[1].target == 2 && g.stations[2].target == 1);
}

static void drag_radius(void)
{
    reset();
    LfDrag d = {0};
    lf_drag_visit(&d, &g, 0, .7f, true);
    lf_drag_visit(&d, &g, 2, -.7f, false);
    assert(d.count == 2);
    assert(lf_release(&d, &g, &tape, 4.5f, .5f));
    assert(g.stations[0].target == 1 && g.stations[1].target == 2);

    lf_drag_visit(&d, &g, 0, 0, true);
    lf_drag_visit(&d, &g, 2, 0, false);
    assert(!lf_release(&d, &g, &tape, 2, .8f));
    assert(tape.count == 2);
}

static void timers(void)
{
    reset();
    LfStation *a = &g.stations[0];
    g.state = LF_PLAYING;
    *a = (LfStation){1, 100, 100, 100, 0};
    g.elapsed_us = 100;
    lf_station_update(&g, 0);
    assert(!g.flying && !g.board.sites[0].units && a->spawn == 100 && a->send == 100);
    g.elapsed_us = 101;
    lf_station_update(&g, 0);
    assert(g.flying == 1 && !g.board.sites[0].units && a->spawn == 2000101 && a->send == 300101);
    g.elapsed_us = 15000000;
    lf_station_update(&g, 0);
    assert(g.flying == 2 && !g.board.sites[0].units && a->spawn == 17000000 && a->send == 15300000);
}

static void combat(void)
{
    reset();
    g.state = LF_PLAYING;
    g.flights[0] = (LfFlight){1,2,2.9f,0,1,false};
    g.flights[1] = (LfFlight){2,1,3.1f,0,1,false};
    g.flying = 2;
    assert(lf_advance(&g,&tape,LF_STEP_NS) && !g.flying);
    g.flights[0] = (LfFlight){1,1,2,0,1,false};
    g.flights[1] = (LfFlight){2,0,0,0,1,false};
    g.flying = 2;
    assert(lf_advance(&g,&tape,2*LF_STEP_NS));
    assert(g.board.sites[1].units == 1 && g.board.sites[0].player == 2);
    g.flights[0] = (LfFlight){2,1,2,0,1,false};
    g.flying = 1;
    assert(lf_advance(&g,&tape,3*LF_STEP_NS));
    assert(!g.board.sites[1].units && g.board.sites[1].player == 1);
    g.flying = 1;
    assert(lf_advance(&g,&tape,4*LF_STEP_NS));
    assert(g.state == LF_ENDED && !g.won && g.board.sites[1].units == 1);
}

static bool command(unsigned action, unsigned value)
{
    return lf_record(&g,&tape,(LfOrder){g.tick,0,action,value});
}

static void variants(void)
{
    const unsigned counts[] = {9,10,11,20,21};
    const unsigned hp[] = {1,1,5,5,10};
    for (unsigned i = 0; i < 5; ++i) {
        reset();
        LfSite *s = &g.board.sites[0];
        s->units = counts[i];
        assert(lf_overflow(s) == (i >= 1));
        s->bonus = LF_SPEED;
        assert(command(LF_SET_BONUSES,i != 0));
        assert(lf_record(&g,&tape,(LfOrder){0,1,0,1}));
        assert(lf_advance(&g,&tape,21*LF_STEP_NS));
        assert(g.flying == 1 && g.flights[0].hp == hp[i]);
        assert(s->units == counts[i]-hp[i]);
        assert(g.flights[0].fast == (i != 0));
        assert(g.flights[0].x == (i ? 5.5f : 1.5f)*.0025f*6);
    }
    reset();
    g.state = LF_PLAYING;
    g.flights[0] = (LfFlight){1,2,3,0,10,false};
    g.flights[1] = (LfFlight){2,1,3,0,5,false};
    g.flights[2] = (LfFlight){2,1,3,0,1,false};
    g.flying = 3;
    assert(lf_advance(&g,&tape,LF_STEP_NS));
    assert(g.flying == 1 && g.flights[0].hp == 4);
}

static void bonuses(void)
{
    static const unsigned maximum[] = {8,0,3,16,3};
    for (unsigned i = 0; i < 5; ++i) {
        reset();
        g.bonuses = true;
        g.state = LF_PLAYING;
        g.board.sites[0].bonus = i;
        for (unsigned k = 0; k < 17; ++k) {
            g.elapsed_us = g.stations[0].shield+1;
            lf_station_update(&g,0);
        }
        assert(g.stations[0].shields == maximum[i]);
        assert(g.board.sites[0].units == 17);
    }
    reset();
    g.bonuses = true;
    g.state = LF_PLAYING;
    LfSite *s = &g.board.sites[1];
    LfStation *a = &g.stations[1];
    s->bonus = LF_SHIELDS;
    s->units = 3;
    a->shields = 1;
    a->shield = 15000;
    assert(lf_advance(&g,&tape,LF_STEP_NS) && a->shields == 1);
    /* Regenerate before arrival. Five damage ties the new defense. */
    g.flights[0] = (LfFlight){2,1,2,0,5,false};
    g.flying = 1;
    assert(lf_advance(&g,&tape,2*LF_STEP_NS));
    assert(!a->shields && !s->units && s->player == 1);
    g.flying = 1;
    assert(lf_advance(&g,&tape,3*LF_STEP_NS));
    assert(a->shields == 5 && s->units == 5 && s->player == 2);
    s->bonus = LF_UNSTABLE;
    g.flights[0] = (LfFlight){1,1,2,0,10,false};
    g.flights[1] = (LfFlight){1,1,2,0,1,false};
    g.flying = 2;
    assert(lf_advance(&g,&tape,4*LF_STEP_NS));
    assert(s->player == 1 && s->units == 1 && g.flying == 1);
    assert(g.flights[0].target == 2 && g.flights[0].hp == 3 && g.flights[0].x == 2);
}

static void controls(void)
{
    reset();
    g.initial.sites[0].bonus = LF_PRODUCTION;
    g.initial.sites[0].units = 6;
    g.initial.sites[1].player = 0;
    g.initial.sites[1].units = 4;
    assert(command(LF_RESTART,0) && command(LF_SET_BONUSES,1));
    assert(!command(LF_SET_SPEED,2) && !command(LF_SET_SPEED,13));
    assert(command(LF_SET_SPEED,3) && command(LF_SET_SPEED,6));
    assert(lf_record(&g,&tape,(LfOrder){0,1,0,1}));
    assert(lf_advance(&g,&tape,44*LF_STEP_NS));
    LfStation a = g.stations[0];
    assert(a.spawn == 666666 && a.send == 930000 && a.shield == 3333333);
    assert(g.flying == 2 && g.board.sites[0].units == 4);
    float x = g.flights[0].x;
    assert(command(LF_TOGGLE,0) && g.state == LF_PAUSED);
    assert(!lf_record(&g,&tape,(LfOrder){44,1,0,LF_NONE}));
    assert(lf_advance(&g,&tape,444*LF_STEP_NS));
    assert(g.elapsed_us == 660000 && g.flights[0].x == x);
    assert(g.stations[0].spawn == a.spawn && g.stations[0].send == a.send &&
           g.stations[0].shield == a.shield);
    assert(command(LF_SET_SPEED,12) && command(LF_TOGGLE,0));
    assert(lf_advance(&g,&tape,445*LF_STEP_NS));
    assert(g.elapsed_us == 690000 && g.stations[0].spawn == 1023333);
    assert(g.board.sites[0].units == 5);
    assert(command(LF_TOGGLE,0) && command(LF_RESTART,0));
    assert(g.state == LF_READY && !g.flying && !g.elapsed_us && g.speed == 12);
    assert(g.bonuses && g.board.sites[0].units == 6 && g.stations[1].shields == 4);
    a = g.stations[0];
    assert(a.target == LF_NONE && a.spawn == 333333 && a.send == 150000 &&
           a.shield == 1666666 && !a.shields);
    LfBoard initial = g.initial;
    lf_game_init(&g,&initial);
    tape.cursor = 0;
    assert(lf_advance(&g,&tape,445*LF_STEP_NS) && tape.cursor == tape.count);
    assert(g.state == LF_READY && !g.elapsed_us && !g.flying && g.speed == 12);
}

static void replay(LfBoard board)
{
    unsigned from = board.sites[0].player == 1 ? 0 : 1, to = 1-from;
    lf_game_init(&g,&board);
    tape.count = tape.cursor = 0;
    assert(lf_advance(&g,&tape,200*LF_STEP_NS));
    assert(g.state == LF_READY && g.board.sites[from].units == 5);
    LfDrag d = {0};
    LfSite a = board.sites[from], z = board.sites[to];
    lf_drag_visit(&d,&g,a.x,a.y,true);
    assert(lf_advance(&g,&tape,250*LF_STEP_NS));
    assert(lf_release(&d,&g,&tape,z.x,z.y));
    assert(lf_advance(&g,&tape,270*LF_STEP_NS) && !g.flying);
    assert(lf_advance(&g,&tape,271*LF_STEP_NS) && g.flying == 1);
    assert(g.board.sites[from].units == 4);
    assert(lf_advance(&g,&tape,500*LF_STEP_NS) && g.won);
    uint64_t end = g.result_tick;
    assert(end == (board.id == 1 ? 453 : 451));
    printf("Victory at tick %llu, source %u, target %u, flying %u\n",
           (unsigned long long)end, (unsigned)g.board.sites[from].units,
           (unsigned)g.board.sites[to].units, g.flying);
    for (unsigned hz = 30; hz <= 144; hz += 114) {
        lf_game_init(&g,&board);
        tape.cursor = 0;
        for (unsigned i = 0; i <= 5*hz; ++i)
            assert(lf_advance(&g,&tape,UINT64_C(1000000000)*i/hz));
        assert(g.result_tick == end && g.won && g.state == LF_ENDED);
        assert(g.board.sites[to].player == 1 && g.board.sites[to].units == 1);
        assert(g.flying == 4 && g.board.sites[from].units == 0);
    }
}

int main(int argc, char **argv)
{
    commands();
    reverse_orders();
    drag_radius();
    variants();
    bonuses();
    controls();
    timers();
    combat();
    LfBoard board = {.count=2, .sites={
        {.player=1,.units=5,.count=1}, {.player=2,.x=4,.first=1,.count=1}},
        .neighbours={1,0}};
    replay(board);
    if (argc == 2) {
        FILE *file = fopen(argv[1],"rb");
        assert(file && !fseek(file,0,SEEK_END));
        long size = ftell(file);
        assert(size > 0);
        rewind(file);
        void *bytes = malloc(size);
        assert(bytes && fread(bytes,1,size,file) == (size_t)size);
        fclose(file);
        LfAssets assets;
        LfAsset index[716];
        assert(lf_assets_open(&assets,bytes,size,index,716));
        assert(lf_board_load(&board,assets,1));
        free(bytes);
        replay(board);
    }
    return 0;
}
