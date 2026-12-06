#ifndef RENDER_PATH_COLOUR_H__
#define RENDER_PATH_COLOUR_H__

// The earlier levels of the header's path ("Tweaks >" before the page's
// title) and their chevrons: the theme's title colour, 65% of it over the
// bar's own colour. A fixed grey looked foreign on a theme with a strong
// tint (zazzagone, a light green bar with dark green titles); this keeps
// the theme's hue, lighter than the title so the page still stands out,
// and readable wherever the title is. One channel at a time.
#define HEADER_PATH_TITLE_PERCENT 65

static inline unsigned char header_pathChannel(unsigned char title, unsigned char bar)
{
    return (unsigned char)((title * HEADER_PATH_TITLE_PERCENT +
                            bar * (100 - HEADER_PATH_TITLE_PERCENT) + 50) / 100);
}

#endif // RENDER_PATH_COLOUR_H__
