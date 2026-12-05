#ifndef THEME_RENDER_PROGRESS_DOT_H__
#define THEME_RENDER_PROGRESS_DOT_H__

// The progress dialog's three dots (dialog.h) were the theme's
// progress-dot picture on the dialog's fixed dark panel (46,46,49): dark
// dots there with 3DS mini, GBMini, NanoSwitch, Analogue Blanche; none
// with ONION PS and System 9 (transparent pictures). They are drawn: 8 px
// discs in the accent colour, as Silky RedOnion's picture is, or near
// white when the accent would not stand out on the panel.

static inline int progress_luma(int r, int g, int b)
{
    return (r * 299 + g * 587 + b * 114) / 1000;
}

// 1: the accent is light enough to stand out on the dark panel (Silky
// RedOnion's red: 57 lighter); 0: use near white
static inline int progress_dotUsesAccent(int r, int g, int b)
{
    return progress_luma(r, g, b) - progress_luma(46, 46, 49) >= 40;
}

#endif // THEME_RENDER_PROGRESS_DOT_H__
