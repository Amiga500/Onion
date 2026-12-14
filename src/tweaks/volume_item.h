#ifndef TWEAKS_VOLUME_ITEM_H__
#define TWEAKS_VOLUME_ITEM_H__

// Tweaks > Advanced > Volume: the volume without the volume buttons, for a
// device whose buttons broke (asked on Reddit, 5/12). Before it the only
// way was editing "vol" in two JSON files on a computer. The value is the
// one the buttons set (0-20, keymon's steps), applied at once, and saved
// at once through settings_saveSystemProperty: keymon reloads it at its
// next key, so a volume key afterwards goes on from it.

#include <stdbool.h>

#define TWEAKS_VOLUME_MAX 20

// What the hardware gets: nothing while muted, as keymon does
static inline int tweaks_volumeToApply(int volume, bool mute)
{
    if (mute)
        return 0;
    if (volume < 0)
        return 0;
    return volume > TWEAKS_VOLUME_MAX ? TWEAKS_VOLUME_MAX : volume;
}

#endif // TWEAKS_VOLUME_ITEM_H__
