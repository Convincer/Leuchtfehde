#include "screen.h"

unsigned sound_load(const char *path)
{
    size_t size;
    char *data = SDL_LoadFile(path, &size);
    unsigned mode = data && size == 1 ? (unsigned)(data[0] - '0') : LF_SOUND_ALL;
    SDL_free(data);
    return mode < LF_SOUND_COUNT ? mode : LF_SOUND_ALL;
}

bool sound_save(const char *path, unsigned mode)
{
    char digit = (char)('0' + mode);
    return mode < LF_SOUND_COUNT && SDL_SaveFile(path, &digit, 1);
}

void sound_close(Sound *sound)
{
    for (unsigned i = 0; i < 6; ++i) {
        SDL_DestroyAudioStream(sound->clips[i].stream);
        SDL_free(sound->clips[i].bytes);
    }
    if (sound->device)
        SDL_CloseAudioDevice(sound->device);
    *sound = (Sound){0};
}

void sound_play(void *context, LfClip id, uint64_t tick)
{
    (void)tick;
    Sound *sound = context;
    Clip *clip = &sound->clips[id - LF_DEFEAT];
    if (!clip->stream || sound->mode == LF_SOUND_OFF)
        return;
    SDL_ClearAudioStream(clip->stream);
    SDL_PutAudioStreamData(clip->stream, clip->bytes, (int)clip->size);
    SDL_FlushAudioStream(clip->stream);
}

void sound_update(Sound *sound, unsigned mode, unsigned speed, unsigned state, bool active)
{
    if (!sound->device)
        return;
    if (active != sound->active) {
        if (active)
            SDL_ResumeAudioDevice(sound->device);
        else
            SDL_PauseAudioDevice(sound->device);
        sound->active = active;
    }
    if (mode == LF_SOUND_OFF && sound->mode != mode)
        for (unsigned i = 0; i < 5; ++i)
            SDL_ClearAudioStream(sound->clips[i].stream);
    sound->mode = mode;
    Clip *music = &sound->clips[LF_MUSIC - LF_DEFEAT];
    /* M815: master -6 dB outside play, background -5 dB at results. */
    float master = state == LF_PLAYING ? 1.f : .501187f;
    float background = state == LF_ENDED ? .562341f : 1.f;
    SDL_SetAudioDeviceGain(sound->device, mode == LF_SOUND_OFF ? 0 : master);
    SDL_SetAudioStreamGain(music->stream, mode == LF_SOUND_ALL ? .8f * background : 0);
    SDL_SetAudioStreamFrequencyRatio(music->stream, lf_pitch(speed));
    /* Queue the next iteration before the previous tail drains. */
    if (active && SDL_GetAudioStreamQueued(music->stream) < 48000 * 4)
        SDL_PutAudioStreamData(music->stream, music->bytes, (int)music->size);
}

bool sound_open(Sound *sound)
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return false;
    sound->device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!sound->device)
        return false;
    SDL_PauseAudioDevice(sound->device);
    for (unsigned i = 0; i < 6; ++i) {
        char path[40];
        static const char *names[] = {"defeat", "click", "victory", "gain", "loss", "pulse"};
        snprintf(path, sizeof path, "assets/%s.wav", names[i]);
        SDL_AudioSpec spec;
        Clip *clip = &sound->clips[i];
        if (!SDL_LoadWAV(path, &spec, &clip->bytes, &clip->size) || !clip->size ||
            clip->size > SDL_MAX_SINT32 || !(clip->stream = SDL_CreateAudioStream(&spec, NULL)) ||
            !SDL_BindAudioStream(sound->device, clip->stream)) {
            sound_close(sound);
            return false;
        }
    }
    SDL_SetAudioStreamGain(sound->clips[LF_CLICK - LF_DEFEAT].stream, .35f);
    return true;
}
