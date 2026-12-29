#include "platform/board_screen.h"
#include "core/app.h"
#include "platform/debug.h"
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <libraries/gadtools.h>
#include <graphics/text.h>
#include <intuition/screens.h>

static BoardScreen screen;
static struct Window *window;
static struct Menu *menus;
#ifdef __amigaos4__
#define CurrentDir SetCurrentDir
static const char stack[] __attribute__((used)) = "$STACK:131072";
#else
unsigned long __stack = 131072;
static struct Library *cybergraphics;
struct Library *GadToolsBase;
#endif

static bool install_menu(void)
{
    static struct NewMenu items[] = {
        {NM_TITLE, (STRPTR)"Leuchtfehde", NULL, 0, 0, NULL},
        {NM_ITEM, (STRPTR)"Beenden", (STRPTR)"Q", 0, 0, NULL},
        {NM_END, NULL, NULL, 0, 0, NULL}
    };
#ifndef __amigaos4__
    GadToolsBase = OpenLibrary((STRPTR)"gadtools.library", 39);
    if (!GadToolsBase)
        return false;
#endif
    APTR visual = GetVisualInfoA(window->WScreen, NULL);
    if (!visual)
        return false;
    struct TagItem layout[] = {{GTMN_NewLookMenus, TRUE}, {TAG_DONE, 0}};
    menus = CreateMenusA(items, NULL);
    bool ready = menus && LayoutMenusA(menus, visual, layout) && SetMenuStrip(window, menus);
    FreeVisualInfo(visual);
    return ready;
}

bool SDL_CreateDirectory(const char *path)
{
    BPTR dir = Lock((STRPTR)path, ACCESS_READ);
    if (!dir)
        dir = CreateDir((STRPTR)path);
    if (!dir)
        return false;
    UnLock(dir);
    return true;
}

static uint64_t ticks(void *ctx)
{
    (void)ctx;
    struct DateStamp t;
    DateStamp(&t);
    return (((uint64_t)t.ds_Days * 1440 + t.ds_Minute) * 60 * TICKS_PER_SECOND + t.ds_Tick) *
           (1000000000UL / TICKS_PER_SECOND);
}

static void message(void *ctx, const char *msg)
{
    (void)ctx;
    (void)msg;
    LF_DEBUG_LOG("%s\n", msg);
}

static bool poll_event(void *ctx, LfEvent *event)
{
    (void)ctx;
    struct IntuiMessage *message_data;
    while ((message_data = (struct IntuiMessage *)GetMsg(window->UserPort))) {
        ULONG type = message_data->Class;
        UWORD key = message_data->Code;
        int x = message_data->MouseX - window->BorderLeft,
            y = message_data->MouseY - window->BorderTop;
        ReplyMsg((struct Message *)message_data);
        switch (type) {
        case IDCMP_MENUPICK:
            if (key != FULLMENUNUM(0, 0, NOSUB))
                continue;
            /* fall through */
        case IDCMP_CLOSEWINDOW:
            event->type = LF_QUIT;
            return true;
        case IDCMP_ACTIVEWINDOW:
        case IDCMP_INACTIVEWINDOW:
            *event = (LfEvent){LF_FOCUS, .enabled = type == IDCMP_ACTIVEWINDOW};
            return true;
        case IDCMP_MOUSEMOVE:
        case IDCMP_MOUSEBUTTONS:
            if (type == IDCMP_MOUSEBUTTONS && key != SELECTDOWN && key != SELECTUP)
                continue;
            *event = (LfEvent){type == IDCMP_MOUSEMOVE ? LF_POINTER_MOVE
                               : key == SELECTDOWN     ? LF_POINTER_DOWN
                                                       : LF_POINTER_UP,
                               .point = {x, y}};
            return true;
        case IDCMP_RAWKEY:
            switch (key) {
            case 0x45:
                event->type = LF_QUIT;
                break;
            case 0x40:
                event->type = LF_PAUSE_KEY;
                break;
            case 0x13:
                event->type = LF_RESTART_KEY;
                break;
            case 0x35:
                event->type = LF_BONUS_KEY;
                break;
            case 0x37:
                event->type = LF_MODE_KEY;
                break;
            case 0x4e:
                event->type = LF_NEXT_KEY;
                break;
            case 0x4f:
                event->type = LF_PREVIOUS_KEY;
                break;
            case 0x5e:
            case 0x0c:
                event->type = LF_FASTER_KEY;
                break;
            case 0x4a:
            case 0x0b:
                event->type = LF_SLOWER_KEY;
                break;
            default:
                continue;
            }
            return true;
        }
    }
    return false;
}

static void present(int width, int height)
{
#ifdef __amigaos4__
    WritePixelArray((UBYTE *)pixels, 0, 0, width * 4, PIXF_A8R8G8B8, window->RPort,
                    window->BorderLeft, window->BorderTop, width, height);
#else
    /* cybergraphics.library WritePixelArray, RECTFMT_ARGB. */
    register struct Library *base __asm("a6") = cybergraphics;
    register void *src __asm("a0") = pixels;
    register struct RastPort *dst __asm("a1") = window->RPort;
    register ULONG sx __asm("d0") = 0, sy __asm("d1") = 0, stride __asm("d2") = width * 4;
    register ULONG x __asm("d3") = window->BorderLeft, y __asm("d4") = window->BorderTop;
    register ULONG w __asm("d5") = width, h __asm("d6") = height, fmt __asm("d7") = 2;
    __asm volatile("jsr a6@(-126:W)"
                   : "+r"(sx), "+r"(sy), "+r"(src), "+r"(dst)
                   : "r"(base), "r"(stride), "r"(x), "r"(y), "r"(w), "r"(h), "r"(fmt)
                   : "cc", "memory", "fp0", "fp1");
#endif
}

static bool load_font(void)
{
    struct TextAttr attr = {(STRPTR) "topaz.font", 8, FS_NORMAL, FPF_ROMFONT};
    struct TextFont *font = OpenFont(&attr);
    if (!font)
        return false;
    for (unsigned c = 32; c <= 255; c++) {
        unsigned i = (c >= font->tf_LoChar && c <= font->tf_HiChar ? c : '?') - font->tf_LoChar;
        ULONG loc = ((ULONG *)font->tf_CharLoc)[i];
        for (int y = 0; y < 8; y++) {
            UBYTE *row = (UBYTE *)font->tf_CharData + y * font->tf_Modulo;
            for (unsigned x = 0; x < 8 && x < (loc & 65535); x++) {
                unsigned bit = (loc >> 16) + x;
                if (row[bit / 8] & (128 >> (bit % 8)))
                    glyphs[c][y] |= 128 >> x;
            }
        }
    }
    CloseFont(font);
    return true;
}

static bool startup_frame(const uint8_t *title, int width, int height, unsigned percent)
{
    LfEvent event;
    while (poll_event(NULL, &event))
        if (event.type == LF_QUIT)
            return false;
    amiga_draw_title(title, width, height, percent);
    present(width, height);
    return true;
}

static const char *load_game(int width, int height, bool *quit)
{
    const char *error = NULL;
    uint8_t *title = NULL;
    FILE *pack = NULL;
    uint64_t start = ticks(NULL);
    size_t title_size;
    *quit = false;
    if (!startup_frame(NULL, width, height, 0))
        goto cancelled;
    title = SDL_LoadFile("assets/title.rgb", &title_size);
    if (!title || title_size != LF_TITLE_BYTES) {
        error = "Cannot read assets/title.rgb";
        goto done;
    }
    if (!startup_frame(title, width, height, 5))
        goto cancelled;
    pack = fopen("assets/leuchtfehde.lfa", "rb");
    long length = pack ? SDL_GetIOSize(pack) : -1;
    if (length <= 0 || !(screen.bytes = malloc((size_t)length))) {
        error = "Cannot read assets/leuchtfehde.lfa";
        goto done;
    }
    /* Report actual bytes read, keeping window events responsive between
       chunks without worker tasks or sharing C runtime state on OS3. */
    size_t loaded = 0;
    while (loaded < (size_t)length) {
        size_t chunk = SDL_min((size_t)length - loaded, 262144u);
        if (fread((uint8_t *)screen.bytes + loaded, 1, chunk, pack) != chunk) {
            error = "Cannot read assets/leuchtfehde.lfa";
            goto done;
        }
        loaded += chunk;
        if (!startup_frame(title, width, height, 5 + (uint64_t)loaded * 70 / length))
            goto cancelled;
    }
    if (!lf_assets_open(&screen.assets, screen.bytes, length, screen.index, 716)) {
        error = "Invalid assets/leuchtfehde.lfa";
        goto done;
    }
    if (!startup_frame(title, width, height, 80))
        goto cancelled;
    screen.persistent = true;
    if (!board_finish(&screen)) {
        error = "Cannot open local profile or levels";
        goto done;
    }
    if (!startup_frame(title, width, height, 90))
        goto cancelled;
    sound_open(&screen.sound);
    if (!startup_frame(title, width, height, 100))
        goto cancelled;
    /* Keep fast loads visible, as on desktop. Never add a delay to slow loads. */
    while (ticks(NULL) - start < 1100000000ULL) {
        LfEvent event;
        while (poll_event(NULL, &event))
            if (event.type == LF_QUIT)
                goto cancelled;
        Delay(1);
    }
    goto done;
cancelled:
    *quit = true;
done:
    if (pack)
        fclose(pack);
    free(title);
    return error;
}

static const char *run_game(void)
{
    struct Screen *workbench = LockPubScreen(NULL);
    if (!workbench)
        return "Cannot lock Workbench";
    int height = SDL_min(720, workbench->Height - workbench->BarHeight - 48);
    int width = SDL_min(540, height * 3 / 4);
    if (GetBitMapAttr(workbench->RastPort.BitMap, BMA_DEPTH) >= 15 && height >= 360 &&
        width + 20 <= workbench->Width)
        window = OpenWindowTags(NULL, WA_PubScreen, (ULONG)workbench, WA_Title,
                                (ULONG) "Leuchtfehde", WA_Left, (workbench->Width - width) / 2,
                                WA_Top, workbench->BarHeight + 1 +
                                            (workbench->Height - workbench->BarHeight - 1 - height) / 2,
                                WA_InnerWidth, width,
                                WA_InnerHeight, height, WA_Flags,
                                WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET | WFLG_ACTIVATE |
                                    WFLG_REPORTMOUSE | WFLG_SMART_REFRESH,
                                WA_NewLookMenus, TRUE,
                                WA_IDCMP,
                                IDCMP_CLOSEWINDOW | IDCMP_ACTIVEWINDOW | IDCMP_INACTIVEWINDOW |
                                    IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_RAWKEY |
                                    IDCMP_MENUPICK,
                                TAG_DONE);
    if (window) {
        /* Intuition has now supplied the actual borders and title-bar height.
           Center the complete outer window in the usable Workbench area. */
        int top = workbench->BarHeight + 1;
        int x = (workbench->Width - window->Width) / 2;
        int y = top + (workbench->Height - top - window->Height) / 2;
        MoveWindow(window, x - window->LeftEdge, y - window->TopEdge);
    }
    UnlockPubScreen(NULL, workbench);
    if (!window)
        return "Need a high colour RTG Workbench (640x480 or larger)";
    if (!install_menu())
        return "Cannot create Workbench menu";
    pixels = malloc(width * height * 4);
    if (!pixels || !load_font())
        return "Cannot allocate display or open Topaz 8";
    bool quit;
    const char *error = load_game(width, height, &quit);
    if (error || quit)
        return error;
    LfPlatform platform = {NULL, ticks, poll_event, message};
    LfApp app;
    lf_start(&app, &platform);
    app.width = width;
    app.height = height;
    app.focused = (window->Flags & WFLG_WINDOWACTIVE) != 0;
    app.context = &screen;
    app.input = board_input;
    while (app.running) {
        lf_frame(&app, &platform);
        if (!app.running)
            break;
        if (!board_step(&screen, app.active_ns))
            return "Invalid order";
        sound_update(&screen.sound, screen.menu.sound, screen.game.speed, screen.game.state,
                     app.focused);
        board_save(&screen);
        if (!board_render(&screen, width, height))
            return "Cannot render board";
        present(width, height);
        if (!app.focused)
            WaitPort(window->UserPort);
        else
            WaitTOF();
    }
    board_save(&screen);
    return NULL;
}

int main(void)
{
    BPTR dir = Lock((STRPTR) "PROGDIR:", ACCESS_READ);
    BPTR old = dir ? CurrentDir(dir) : 0;
    const char *error = NULL;
#ifndef __amigaos4__
    cybergraphics = OpenLibrary((STRPTR) "cybergraphics.library", 40);
    if (!cybergraphics)
        error = "Need cybergraphics.library V40 (RTG)";
#endif
    if (!error)
        error = run_game();
    sound_close(&screen.sound);
    if (menus) {
        ClearMenuStrip(window);
        FreeMenus(menus);
    }
    if (window)
        CloseWindow(window);
    free(pixels);
    free(screen.bytes);
#ifndef __amigaos4__
    if (GadToolsBase)
        CloseLibrary(GadToolsBase);
    if (cybergraphics)
        CloseLibrary(cybergraphics);
#endif
    if (dir) {
        CurrentDir(old);
        UnLock(dir);
    }
    if (error) {
        struct EasyStruct dialog = {.es_StructSize = sizeof dialog,
                                    .es_Title = (STRPTR) "Leuchtfehde",
                                    .es_TextFormat = (STRPTR)error,
                                    .es_GadgetFormat = (STRPTR) "OK"};
        EasyRequestArgs(NULL, &dialog, NULL, NULL);
    }
    return error ? 10 : 0;
}
