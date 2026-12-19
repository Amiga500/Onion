#ifndef THEME_ACCENT_BALANCE_H__
#define THEME_ACCENT_BALANCE_H__

// The custom accent colour made readable (Tweaks > Look and feel > Accent
// colour > Custom > Balance, 4.6.2). A colour is readable as the 15 of the
// palette are (tools/accent/gen_accent.py): white text on it at 4.5:1 or
// more (the selected row, the A/B/X letters), and its light shade (the
// theme's #D65670 moved the same way, text on the dark panels) at 4.4:1
// or more on #1C1A1F, the panel it was measured on; 4.4 and not 4.5 so
// the theme's own red (4.46:1) is readable too. Contrast as WCAG 2.
//
// Balance keeps the hue and takes, of the readable colours with that hue,
// the closest to the one picked (OKLab), with saturation and brightness in
// steps of 1/255: a colour too light gets darker, one too dark for its
// light shade brighter.

#include <math.h>
#include <stdint.h>

#include "theme/accent_gen.h"

#define AGEN_MIN_TEXT 4.5
#define AGEN_MIN_LIGHT 4.4
#define AGEN_PANEL 0x1C1A1F

// sRGB channel to linear light
static inline double agen_linear(uint8_t c)
{
    static double lut[256];
    static int ready = 0;
    if (!ready) {
        for (int i = 0; i < 256; i++) {
            double x = i / 255.0;
            lut[i] = x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
        }
        ready = 1;
    }
    return lut[c];
}

static inline double agen_luminance(uint32_t rgb)
{
    return 0.2126 * agen_linear((uint8_t)(rgb >> 16)) + 0.7152 * agen_linear((uint8_t)(rgb >> 8)) +
           0.0722 * agen_linear((uint8_t)rgb);
}

static inline double agen_contrast(uint32_t a, uint32_t b)
{
    double la = agen_luminance(a), lb = agen_luminance(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

// White on the colour, and its light shade on the panel
static inline void agen_readability(uint32_t accent, double *on_white, double *light_on_panel)
{
    uint32_t pal[3];
    agen_palette(accent, pal);
    *on_white = agen_contrast(0xFFFFFF, accent);
    *light_on_panel = agen_contrast(pal[1], AGEN_PANEL);
}

static inline int agen_readable(uint32_t accent)
{
    double w, l;
    agen_readability(accent, &w, &l);
    return w >= AGEN_MIN_TEXT && l >= AGEN_MIN_LIGHT;
}

static inline void agen_oklab(uint32_t rgb, double lab[3])
{
    double r = agen_linear((uint8_t)(rgb >> 16)), g = agen_linear((uint8_t)(rgb >> 8)), b = agen_linear((uint8_t)rgb);
    double l = cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    double m = cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    double s = cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    lab[0] = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    lab[1] = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    lab[2] = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
}

static inline uint32_t agen_fromHsv(double h, double s, double v)
{
    double c[3];
    agen_rgb(h, s, v, c);
    return (uint32_t)agen_round(c[0] * 255) << 16 | (uint32_t)agen_round(c[1] * 255) << 8 | agen_round(c[2] * 255);
}

// The readable colour closest to accent with its hue: accent itself when
// it is readable. 0 in *found (when given) if no colour of that hue is.
static inline uint32_t agen_balance(uint32_t accent, int *found)
{
    accent &= 0xFFFFFF;
    if (found)
        *found = 1;
    if (agen_readable(accent))
        return accent;
    double hsv[3], want[3];
    agen_target(accent, hsv);
    agen_oklab(accent, want);
    uint32_t best = accent;
    double best_d = -1;
    for (int si = 0; si <= 255; si++)
        for (int vi = 0; vi <= 255; vi++) {
            uint32_t c = agen_fromHsv(hsv[0], si / 255.0, vi / 255.0);
            double lab[3];
            agen_oklab(c, lab);
            double d = (lab[0] - want[0]) * (lab[0] - want[0]) + (lab[1] - want[1]) * (lab[1] - want[1]) +
                       (lab[2] - want[2]) * (lab[2] - want[2]);
            if ((best_d < 0 || d < best_d) && agen_readable(c)) {
                best = c;
                best_d = d;
            }
        }
    if (best_d < 0 && found)
        *found = 0;
    return best;
}

#endif // THEME_ACCENT_BALANCE_H__
