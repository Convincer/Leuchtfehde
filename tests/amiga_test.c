#include "platform/board_screen.h"
#include <assert.h>
#include <sys/stat.h>

bool SDL_CreateDirectory(const char *path)
{
#ifdef _WIN32
    int result = mkdir(path);
#else
    int result = mkdir(path, 0700);
#endif
    return result == 0 || errno == EEXIST;
}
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

    /* Exercise the same profile paths as the native host, in this test drawer. */
    s.persistent = true;
    assert(SDL_CreateDirectory("local"));
    remove("local/profile.lfp");
    assert(board_finish(&s));
    board_save(&s);
    assert(s.saved && file_exists("local/profile.lfp"));
    s.progress.color = 3;
    board_save(&s);
    assert(s.saved);
    assert(sound_save(SOUND_FILE, LF_SOUND_EFFECTS));
    assert(SDL_SaveFile(LANGUAGE_FILE, "de", 2));
    s.menu.options = (LfMatch){30, 3, 2, true};
    board_save_options(&s);
    assert(!s.match_error);
    assert(board_finish(&s));
    assert(s.progress.color == 3 && s.saved);
    assert(s.menu.sound == LF_SOUND_EFFECTS && s.menu.german);
    assert(s.menu.options.stars == 30 && s.menu.options.opponents == 3 &&
           s.menu.options.skill == 2 && s.menu.options.extras);
    assert(SDL_SaveFile("local/profile.lfp", "broken", 6));
    assert(board_finish(&s));
    assert(s.progress.level == 1 && file_exists("local/profile.lfp.bad"));
    board_save(&s);
    assert(s.saved);
    remove("local/profile.lfp");
    remove("local/profile.lfp.bad");
    remove(SOUND_FILE);
    remove(LANGUAGE_FILE);
    remove("local/random.bin");
    free(s.bytes);
    puts("Amiga renderer, menu input, assets, profile recovery and preferences OK");
}
