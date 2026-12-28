#include "platform/board_screen.h"
#include <proto/exec.h>
#include <exec/io.h>
#ifdef __amigaos4__
#include <devices/ahi.h>
#else
/* AHI V4 device ABI for classic NDKs without the third-party headers. */
#define AHIST_M16S 1
struct AHIRequest {
    struct IOStdReq ahir_Std;
    UWORD ahir_Version, pad;
    ULONG reserved[2], ahir_Type, ahir_Frequency;
    LONG ahir_Volume, ahir_Position;
    struct AHIRequest *ahir_Link;
};
#endif

typedef struct {
    struct AHIRequest *request;
    void *data;
    size_t bytes;
    bool opened, playing;
} Voice;

static struct MsgPort *port;
static Voice voices[6];

static void stop_voice(Voice *voice)
{
    if (!voice->playing)
        return;
    struct IORequest *io = (struct IORequest *)voice->request;
    if (!CheckIO(io))
        AbortIO(io);
    WaitIO(io);
    voice->playing = false;
}

void sound_close(Sound *sound)
{
    for (unsigned i = 0; i < 6; i++) {
        Voice *voice = &voices[i];
        stop_voice(voice);
        if (voice->opened)
            CloseDevice((struct IORequest *)voice->request);
#ifdef __amigaos4__
        if (voice->request)
            FreeSysObject(ASOT_IOREQUEST, voice->request);
#else
        if (voice->request)
            DeleteIORequest((struct IORequest *)voice->request);
#endif
        free(voice->data);
        *voice = (Voice){0};
    }
#ifdef __amigaos4__
    if (port)
        FreeSysObject(ASOT_PORT, port);
#else
    if (port)
        DeleteMsgPort(port);
#endif
    port = NULL;
    *sound = (Sound){0};
}

bool sound_open(Sound *sound)
{
    static const char *names[] = {"defeat", "click", "victory", "gain", "loss", "pulse"};
#ifdef __amigaos4__
    port = AllocSysObjectTags(ASOT_PORT, TAG_DONE);
#else
    port = CreateMsgPort();
#endif
    if (!port)
        return false;
    for (unsigned i = 0; i < 6; i++) {
        Voice *voice = &voices[i];
#ifdef __amigaos4__
        voice->request = AllocSysObjectTags(ASOT_IOREQUEST, ASOIOR_Size, sizeof *voice->request,
                                            ASOIOR_ReplyPort, port, TAG_DONE);
#else
        voice->request = (struct AHIRequest *)CreateIORequest(port, sizeof *voice->request);
#endif
        if (!voice->request)
            break;
        voice->request->ahir_Version = 4;
        if (OpenDevice((STRPTR) "ahi.device", 0, (struct IORequest *)voice->request, 0))
            break;
        voice->opened = true;
        char path[40];
        snprintf(path, sizeof path, "assets/%s.pcm", names[i]);
        voice->data = SDL_LoadFile(path, &voice->bytes);
        if (!voice->data || voice->bytes % 2)
            break;
        if (i == 5)
            return true;
    }
    sound_close(sound);
    return false;
}

static void start_voice(unsigned i, ULONG rate)
{
    Voice *voice = &voices[i];
    stop_voice(voice);
    struct AHIRequest *request = voice->request;
    request->ahir_Std.io_Command = CMD_WRITE;
    request->ahir_Std.io_Data = voice->data;
    request->ahir_Std.io_Length = voice->bytes;
    request->ahir_Std.io_Offset = 0;
    request->ahir_Type = AHIST_M16S;
    request->ahir_Frequency = rate;
    request->ahir_Position = 32768;
    request->ahir_Volume = i == 1 ? 18000 : i == 5 ? 28000 : 48000;
    request->ahir_Link = NULL;
    SendIO((struct IORequest *)request);
    voice->playing = true;
}

void sound_play(void *ctx, LfClip id, uint64_t tick)
{
    Sound *sound = ctx;
    (void)tick;
    if (port && sound->active && sound->mode != LF_SOUND_OFF && id >= LF_DEFEAT && id < LF_MUSIC)
        start_voice(id - LF_DEFEAT, 24000);
}

void sound_update(Sound *sound, unsigned mode, unsigned speed, unsigned state, bool active)
{
    (void)state;
    sound->mode = mode;
    sound->active = active;
    if (!port)
        return;
    for (unsigned i = 0; i < 6; i++) {
        Voice *voice = &voices[i];
        if (!active || mode == LF_SOUND_OFF || (i == 5 && mode != LF_SOUND_ALL) ||
            (voice->playing && CheckIO((struct IORequest *)voice->request)))
            stop_voice(voice);
    }
    if (active && mode == LF_SOUND_ALL && !voices[5].playing)
        start_voice(5, (ULONG)(24000 * lf_pitch(speed)));
}
