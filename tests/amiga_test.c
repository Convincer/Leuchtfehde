#include "platform/board_screen.h"
#include <assert.h>

bool SDL_CreateDirectory(const char *path) { (void)path; return true; }
void sound_play(void *ctx,LfClip id,uint64_t tick) { (void)ctx; (void)id; (void)tick; }
void sound_update(Sound *s,unsigned mode,unsigned speed,unsigned state,bool active)
{
    (void)s; (void)mode; (void)speed; (void)state; (void)active;
}

int main(void)
{
    static BoardScreen s;
    size_t n;
    s.bytes=SDL_LoadFile("assets/leuchtfehde.lfa",&n);
    assert(s.bytes && lf_assets_open(&s.assets,s.bytes,n,s.index,716));
    assert(board_finish(&s));
    memset(glyphs,0x55,sizeof glyphs);
    assert(board_step(&s,1000000000));
    for (int h=360;h<=720;h+=120) {
        int w=h*3/4;
        pixels=malloc(w*h*sizeof *pixels);
        assert(pixels);
        LfAction panels[]={UI_NONE,UI_MENU,UI_SETTINGS,UI_HELP,UI_ORBS,UI_MODE};
        for (unsigned i=0;i<sizeof panels/sizeof *panels;i++) {
            s.menu.panel=panels[i];
            assert(board_render(&s,w,h));
            assert(pixels[0]!=0);
        }
        s.menu.panel=UI_NONE;
        board_input(&s,(LfEvent){.type=LF_PAUSE_KEY},w,h,1000000000);
        assert(s.menu.panel==UI_MENU);
        s.menu.panel=UI_NONE;
        free(pixels);
    }
    assert(sound_save("mode.test",LF_SOUND_EFFECTS));
    assert(sound_load("mode.test")==LF_SOUND_EFFECTS);
    remove("mode.test");
    free(s.bytes);
    puts("Amiga renderer, menu input, assets and preferences OK");
}
