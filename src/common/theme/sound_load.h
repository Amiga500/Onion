#ifndef THEME_SOUND_LOAD_H__
#define THEME_SOUND_LOAD_H__

// A theme's sound, or the usual one when the theme has none or SDL cannot
// read it (24 and 32-bit, float, MP3 in a WAV). The file is closed here:
// Mix_LoadWAV of the card's SDL_mixer (1.2.12) closes it twice when it cannot
// be read, and Tweaks ended at the first keys (Guigacmt).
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
        sound = Mix_LoadWAV_RW(file, 0);
        SDL_RWclose(file);
    }
    return sound;
}

#endif // THEME_SOUND_LOAD_H__
