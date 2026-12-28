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
    size_t title_size;
    uint8_t *title = SDL_LoadFile("assets/title.rgb", &title_size);
    assert(title && title_size == LF_TITLE_BYTES);
    static uint8_t flat_title[LF_TITLE_BYTES];
    memset(flat_title, 0x7f, sizeof flat_title);
    s.bytes=SDL_LoadFile("assets/leuchtfehde.lfa",&n);
    assert(s.bytes && lf_assets_open(&s.assets,s.bytes,n,s.index,716));
    const unsigned art[] = {216, 160, 155, 211, 172, 184, 142, 179, 198, 181,
                            215, 144, 202, 190, 182, 192, 177};
    for (unsigned i = 0; i < sizeof art / sizeof *art; i++) {
        const LfAsset *ref = lf_asset_find(s.assets, 3 * 65536 + art[i]);
        assert(ref && ref->kind == LF_SPRITE);
        const LfAsset *image = lf_asset_find(s.assets, lf_u32(ref->data));
        assert(image && image->kind == LF_TEXTURE);
    }
    assert(board_finish(&s));
    memset(glyphs,0x55,sizeof glyphs);
    assert(board_step(&s,1000000000));
    for (int h=360;h<=720;h+=120) {
        int w=h*3/4;
        uint32_t *buffer=malloc((w*h+2)*sizeof *pixels);
        assert(buffer);
        buffer[0] = buffer[w*h+1] = 0x12345678;
        pixels = buffer + 1;
        /* Startup works without a game pack and reports the completed work. */
        amiga_draw_title(NULL, w, h, 0);
        amiga_draw_title(flat_title, w, h, 0);
        /* A uniform backdrop must cover both window edges without sidebars. */
        for (int x = 0; x < w; x++)
            assert(pixels[(h/3)*w + x] == 0xff7f7f7fu);
        int image_w = SDL_min(w, h * 450 / 720), image_h = image_w * 720 / 450;
        int bar_x = (w - image_w) / 2 + image_w * 85 / 450;
        int bar_y = (h - image_h) / 2 + image_h * 552 / 720;
        int bar_w = image_w * 280 / 450;
        for (unsigned percent = 0; percent <= 100; percent += 50) {
            amiga_draw_title(title, w, h, percent);
            assert(pixels[bar_y*w + bar_x + bar_w/4] ==
                   (percent ? 0xff48d3ffu : 0xff273755u));
            assert(pixels[bar_y*w + bar_x + bar_w*3/4] ==
                   (percent == 100 ? 0xff48d3ffu : 0xff273755u));
            assert(buffer[0] == 0x12345678 && buffer[w*h+1] == 0x12345678);
        }
        LfAction panels[]={UI_NONE,UI_MENU,UI_SETTINGS,UI_HELP,UI_ORBS,UI_MODE};
        for (unsigned i=0;i<sizeof panels/sizeof *panels;i++) {
            s.menu.panel=panels[i];
            assert(board_render(&s,w,h));
            assert(pixels[0]!=0);
            assert(buffer[0] == 0x12345678 && buffer[w*h+1] == 0x12345678);
        }
        /* Filled orbs, all bonus frames, shield rings and rotated drops. */
        s.progress.unlocked = 18;
        assert(lf_select(&s.progress, &s.game, s.assets, 18, false, 1));
        board_enter(&s);
        s.fx.extra = 0;
        assert(s.game.board.count >= 4);
        s.menu.panel = UI_NONE;
        s.menu.preview = false;
        s.game.bonuses = true;
        for (unsigned i = 0; i < s.game.board.count; i++) {
            s.game.board.sites[i].bonus = i % 4 + 1;
            s.game.board.sites[i].player = i % 3;
            s.game.stations[i].shields = 16;
            s.liquid[i] = LF_CAP * .65f;
        }
        s.game.flying = 1;
        s.game.flights[0] = (LfFlight){.x = s.game.board.sites[0].x,
            .y = s.game.board.sites[0].y, .target = 1, .player = 1, .hp = 10};
        s.fx.now = 1500000000;
        assert(board_render(&s,w,h));
        assert(buffer[0] == 0x12345678 && buffer[w*h+1] == 0x12345678);
        if (h == 720 && getenv("LF_RENDER_PREVIEW")) {
            FILE *preview = fopen("preview.ppm", "wb");
            assert(preview);
            fprintf(preview, "P6\n%d %d\n255\n", w, h);
            for (int i = 0; i < w*h; i++) {
                fputc(pixels[i] >> 16 & 255, preview);
                fputc(pixels[i] >> 8 & 255, preview);
                fputc(pixels[i] & 255, preview);
            }
            fclose(preview);
        }
        s.game.flying = 0;
        board_select(&s, 1, false);
        s.menu.panel=UI_NONE;
        board_input(&s,(LfEvent){.type=LF_PAUSE_KEY},w,h,1000000000);
        assert(s.menu.panel==UI_MENU);
        s.menu.panel=UI_NONE;
        free(buffer);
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
    free(title);
    puts("Amiga renderer, menu input, assets, profile recovery and preferences OK");
}
