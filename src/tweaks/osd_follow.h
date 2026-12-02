#ifndef TWEAKS_OSD_FOLLOW_H__
#define TWEAKS_OSD_FOLLOW_H__

#include <stdbool.h>
#include <stdint.h>

// Tweaks' bar previews (style, width, Volume bar color) and keymon's bar
// are drawn by two programs. A volume key during a preview: keymon saved
// what was behind its panel with Tweaks' preview in it, and put that back
// when it went, so a panel at the old level stayed on screen (Amiga500).
// Tweaks follows keymon's volume and brightness (its shared memory): on a
// change it stops its own preview at once, and once keymon's bar is gone
// it redraws its whole screen over what keymon put back.

// keymon's bar lasts 2 s after the last key, then up to 100 ms more while
// it waits for the program to draw there again (OSD_PANEL_SETTLE_MS)
#define OSD_FOLLOW_REDRAW_MS 2300

typedef enum {
    OSD_FOLLOW_NONE,
    OSD_FOLLOW_CHANGED, // keymon changed a value now: stop the preview
    OSD_FOLLOW_REDRAW   // keymon's bar is gone: redraw the screen
} OsdFollowAction;

typedef struct {
    int volume, brightness;
    bool known;   // the values were read once
    bool pending; // a redraw is due after the last change
    uint32_t at;  // the last change
} OsdFollow;

static inline OsdFollowAction osdFollow_update(OsdFollow *f, int volume, int brightness, uint32_t now)
{
    bool changed = f->known && (volume != f->volume || brightness != f->brightness);
    f->known = true;
    f->volume = volume;
    f->brightness = brightness;
    if (changed) {
        f->pending = true;
        f->at = now;
        return OSD_FOLLOW_CHANGED;
    }
    if (f->pending && (uint32_t)(now - f->at) >= OSD_FOLLOW_REDRAW_MS) {
        f->pending = false;
        return OSD_FOLLOW_REDRAW;
    }
    return OSD_FOLLOW_NONE;
}

#endif // TWEAKS_OSD_FOLLOW_H__
