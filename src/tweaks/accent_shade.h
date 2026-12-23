#ifndef TWEAKS_ACCENT_SHADE_H__
#define TWEAKS_ACCENT_SHADE_H__

#include <SDL/SDL.h>
#include <stdlib.h>

// Tweaks > Look and feel > Accent color with a theme other than Silky
// RedOnion: the colour's name is written in the colour (zazzagone), the
// only place it shows there. Of its three shades (res/accent/palette.txt:
// accent, light, dark) the one closest in brightness to the text the row
// has with this theme, which the theme made to be read on its row.
static inline int accentShade_luma(SDL_Color c)
{
    return (c.r * 299 + c.g * 587 + c.b * 114) / 1000;
}

static inline SDL_Color accentShade_readable(const SDL_Color shades[3], SDL_Color text)
{
    int want = accentShade_luma(text);
    int best = 0;
    for (int i = 1; i < 3; i++)
        if (abs(accentShade_luma(shades[i]) - want) < abs(accentShade_luma(shades[best]) - want))
            best = i;
    return shades[best];
}

#endif // TWEAKS_ACCENT_SHADE_H__
