#ifndef TWEAKS_ACCENT_CUSTOM_H__
#define TWEAKS_ACCENT_CUSTOM_H__

// Tweaks > Look and feel > Custom color... (4.6.2): the colour of the
// Custom accent, chosen with hue, saturation and brightness, and Balance,
// which makes it readable (theme/accent_balance.h). Saved as RRGGBB in
// config/display/accentCustom; Accent color's last value, Custom, is
// config/display/accentColor 99: past palette.txt's lines, which stay free
// for new colours (accent_color.sh makes its pictures).
//
// The steps: hue in 5 degrees, saturation and brightness in 5%. Balance
// gives a colour between the steps: it is kept as it is until a step is
// changed. The hue is kept apart from the colour, so it stays where it was
// set while the saturation is 0 (a grey, whose hue is 0).

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "theme/accent_balance.h"

#define ACCENT_CUSTOM_INDEX 99
#define ACCENT_HUE_STEPS 72 // 5 degrees
#define ACCENT_SV_STEPS 20  // 5%

typedef struct {
    uint32_t rgb;
    double hsv[3];
} AccentCustom;

static inline void accentCustom_set(AccentCustom *c, uint32_t rgb)
{
    double hue = c->hsv[0];
    c->rgb = rgb & 0xFFFFFF;
    agen_target(c->rgb, c->hsv);
    if (c->hsv[1] == 0)
        c->hsv[0] = hue; // a grey: the hue set before stays
}

// "RRGGBB" (a "#" before it and spaces after it allowed)
static inline bool accentCustom_parse(const char *s, uint32_t *rgb)
{
    if (s == NULL)
        return false;
    if (*s == '#')
        s++;
    unsigned int v;
    int n = 0;
    if (sscanf(s, "%6x%n", &v, &n) != 1 || n != 6)
        return false;
    for (const char *p = s + 6; *p; p++)
        if (*p != ' ' && *p != '\n' && *p != '\r' && *p != '\t')
            return false;
    *rgb = v;
    return true;
}

static inline int accentCustom_hueStep(const AccentCustom *c)
{
    return (int)lround(c->hsv[0] * ACCENT_HUE_STEPS) % ACCENT_HUE_STEPS;
}

static inline int accentCustom_satStep(const AccentCustom *c)
{
    return (int)lround(c->hsv[1] * ACCENT_SV_STEPS);
}

static inline int accentCustom_valStep(const AccentCustom *c)
{
    return (int)lround(c->hsv[2] * ACCENT_SV_STEPS);
}

static inline void _accentCustom_fromHsv(AccentCustom *c)
{
    c->rgb = agen_fromHsv(c->hsv[0], c->hsv[1], c->hsv[2]);
}

static inline void accentCustom_setHueStep(AccentCustom *c, int step)
{
    step = ((step % ACCENT_HUE_STEPS) + ACCENT_HUE_STEPS) % ACCENT_HUE_STEPS;
    c->hsv[0] = (double)step / ACCENT_HUE_STEPS;
    _accentCustom_fromHsv(c);
}

static inline void accentCustom_setSatStep(AccentCustom *c, int step)
{
    step = step < 0 ? 0 : step > ACCENT_SV_STEPS ? ACCENT_SV_STEPS : step;
    c->hsv[1] = (double)step / ACCENT_SV_STEPS;
    _accentCustom_fromHsv(c);
}

static inline void accentCustom_setValStep(AccentCustom *c, int step)
{
    step = step < 0 ? 0 : step > ACCENT_SV_STEPS ? ACCENT_SV_STEPS : step;
    c->hsv[2] = (double)step / ACCENT_SV_STEPS;
    _accentCustom_fromHsv(c);
}

// Fine tune's three bars
enum { ACCENT_PART_HUE,
       ACCENT_PART_SAT,
       ACCENT_PART_VAL,
       ACCENT_PARTS };

// One step of a bar: the hue goes round, the others stop at the ends.
// False when nothing changed.
static inline bool accentCustom_step(AccentCustom *c, int part, int dir)
{
    if (part == ACCENT_PART_HUE) {
        accentCustom_setHueStep(c, accentCustom_hueStep(c) + dir);
        return true;
    }
    double before = c->hsv[part];
    if (part == ACCENT_PART_SAT)
        accentCustom_setSatStep(c, accentCustom_satStep(c) + dir);
    else
        accentCustom_setValStep(c, accentCustom_valStep(c) + dir);
    return c->hsv[part] != before;
}

// Where a bar's knob is, 0 to 1
static inline double accentCustom_partPos(const AccentCustom *c, int part)
{
    return c->hsv[part] < 0 ? 0 : c->hsv[part] > 1 ? 1 : c->hsv[part];
}

static inline void accentCustom_partText(const AccentCustom *c, int part, char *out, size_t size)
{
    if (part == ACCENT_PART_HUE)
        snprintf(out, size, "%d\xC2\xB0", (int)lround(c->hsv[0] * 360) % 360);
    else
        snprintf(out, size, "%d%%", (int)lround(c->hsv[part] * 100));
}

// The closest readable colour with the hue set (Balance)
static inline void accentCustom_balance(AccentCustom *c)
{
    double hue = c->hsv[0];
    uint32_t rgb = agen_balance(agen_fromHsv(hue, c->hsv[1], c->hsv[2]), NULL);
    accentCustom_set(c, rgb);
    if (c->hsv[1] > 0 && fabs(c->hsv[0] - hue) < 0.01)
        c->hsv[0] = hue; // the 8-bit colour's hue a little off: the one set stays
}

// The readability row: the contrast of white text on the colour, rounded
// down (4.47 is not "4.5"), and what is wrong with it if anything.
static inline void accentCustom_readability(uint32_t rgb, char *out, size_t size)
{
    double w, l;
    agen_readability(rgb, &w, &l);
    double shown = floor(w * 10) / 10;
    if (w < AGEN_MIN_TEXT)
        snprintf(out, size, "%.1f:1 Too light", shown);
    else if (l < AGEN_MIN_LIGHT)
        snprintf(out, size, "%.1f:1 Too dark", shown);
    else
        snprintf(out, size, "%.1f:1 Good", shown);
}

// True when the theme path (settings.theme, "/mnt/SDCARD/Themes/<name>/",
// the last slash optional) is the theme called name.
static bool accentCustom_themeIs(const char *path, const char *name)
{
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    size_t start = len;
    while (start > 0 && path[start - 1] != '/')
        start--;
    return len - start == strlen(name) && strncmp(path + start, name, len - start) == 0;
}

// True when accent_color.sh is going to make the Custom pictures (about
// 10 s on a Mini+): the first word of their .made, the colour they were
// made for, is missing or another colour. A new RedOnion set (its second
// word) is not looked at: the pictures are then made after an update,
// once, without the notice.
static bool accentCustom_needsMaking(const char *made_path, uint32_t rgb)
{
    char want[8], have[16] = "";
    snprintf(want, sizeof(want), "%06X", (unsigned)(rgb & 0xFFFFFF));
    FILE *fp = fopen(made_path, "r");
    if (fp) {
        if (fscanf(fp, "%15s", have) != 1)
            have[0] = '\0';
        fclose(fp);
    }
    // as accent_color.sh writes it: the saved colour, a "#" dropped, in
    // the case it was typed (Tweaks writes capitals)
    const char *h = have[0] == '#' ? have + 1 : have;
    return strcasecmp(h, want) != 0;
}

#endif // TWEAKS_ACCENT_CUSTOM_H__
