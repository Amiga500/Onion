#ifndef THEME_SOUND_LOAD_H__
#define THEME_SOUND_LOAD_H__

// A theme's sound, or the usual one when the theme has none or SDL cannot
// read it (24 and 32-bit, float, MP3 in a WAV). The file is closed here:
// Mix_LoadWAV of the card's SDL_mixer (1.2.12) closes it twice when it cannot
// be read, and Tweaks ended at the first keys (Guigacmt).
//
// A WAV whose header says 0 Hz (up to 200 in an 8-bit mono one) is not given
// to it: SDL doubles the rate until it is near 48000 and writes past its list
// of 10 filters. The same with a rate of millions, which it halves, and with
// no channels or tens of them. Within these limits it needs 8 at most.
//
// Needs SDL_mixer.h included before it.
static Mix_Chunk *sound_load(const char *path, const char *usual)
{
    const char *paths[] = {path, usual};
    Mix_Chunk *sound = NULL;
    for (int i = 0; i < 2 && sound == NULL; i++) {
        SDL_RWops *file = SDL_RWFromFile(paths[i], "rb");
        if (file == NULL)
            continue;
        SDL_AudioSpec spec = {0};
        Uint8 *data = NULL;
        Uint32 length = 0;
        const bool wav = SDL_LoadWAV_RW(file, 0, &spec, &data, &length) != NULL;
        if (wav)
            SDL_FreeWAV(data);
        const bool sane = spec.freq >= 1000 && spec.freq <= 384000 &&
                          spec.channels >= 1 && spec.channels <= 6;
        if ((!wav || sane) && SDL_RWseek(file, 0, SEEK_SET) == 0)
            sound = Mix_LoadWAV_RW(file, 0);
        SDL_RWclose(file);
    }
    return sound;
}

#endif // THEME_SOUND_LOAD_H__
