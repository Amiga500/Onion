#ifndef THEME_ACCENT_GEN_H__
#define THEME_ACCENT_GEN_H__

// The custom accent colour's pictures (Tweaks > Look and feel > Accent
// colour > Custom, 4.6.2), made on the console by src/accentgen from
// res/accent/editor/recipe.txt, with the steps tools/accent/gen_accent.py
// makes the other colours' pictures with. The same arithmetic, in double
// as Python's floats, rounding half to even as Python's round(): the
// pictures come out the same as the generator's, which the unit test
// checks against the 14 colours it made (Dark's cards, from two layers,
// 1 off at most). Build with -ffp-contract=off: a fused multiply-add
// rounds differently.
//
// The pixels are RGBA, 4 bytes each.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Python's x % 1.0 (the result takes the divisor's sign)
static inline double agen_mod1(double x)
{
    double m = fmod(x, 1.0);
    if (m != 0 && m < 0)
        m += 1.0;
    return m == 0 ? 0.0 : m;
}

// colorsys.rgb_to_hsv
static inline void agen_hsv(double r, double g, double b, double hsv[3])
{
    double maxc = r > g ? (r > b ? r : b) : (g > b ? g : b);
    double minc = r < g ? (r < b ? r : b) : (g < b ? g : b);
    double rangec = maxc - minc;
    hsv[2] = maxc;
    if (minc == maxc) {
        hsv[0] = hsv[1] = 0.0;
        return;
    }
    hsv[1] = rangec / maxc;
    double rc = (maxc - r) / rangec, gc = (maxc - g) / rangec, bc = (maxc - b) / rangec;
    double h;
    if (r == maxc)
        h = bc - gc;
    else if (g == maxc)
        h = 2.0 + rc - bc;
    else
        h = 4.0 + gc - rc;
    hsv[0] = agen_mod1(h / 6.0);
}

// colorsys.hsv_to_rgb
static inline void agen_rgb(double h, double s, double v, double rgb[3])
{
    if (s == 0.0) {
        rgb[0] = rgb[1] = rgb[2] = v;
        return;
    }
    int i = (int)(h * 6.0);
    double f = (h * 6.0) - i;
    double p = v * (1.0 - s), q = v * (1.0 - s * f), t = v * (1.0 - s * (1.0 - f));
    switch (i % 6) {
    case 0: rgb[0] = v, rgb[1] = t, rgb[2] = p; break;
    case 1: rgb[0] = q, rgb[1] = v, rgb[2] = p; break;
    case 2: rgb[0] = p, rgb[1] = v, rgb[2] = t; break;
    case 3: rgb[0] = p, rgb[1] = q, rgb[2] = v; break;
    case 4: rgb[0] = t, rgb[1] = p, rgb[2] = v; break;
    default: rgb[0] = v, rgb[1] = p, rgb[2] = q; break;
    }
}

// Python's round() of a value in 0..255 (half to even), kept in range
static inline uint8_t agen_round(double x)
{
    double r = rint(x);
    return r < 0 ? 0 : r > 255 ? 255 : (uint8_t)r;
}

// A colour 0xRRGGBB as HSV: the target of the recolouring
static inline void agen_target(uint32_t rgb, double t[3])
{
    agen_hsv(((rgb >> 16) & 0xFF) / 255.0, ((rgb >> 8) & 0xFF) / 255.0, (rgb & 0xFF) / 255.0, t);
}

// gen_accent.py weight(): how much a pixel is the theme's red
static inline double agen_weight(const double hsv[3], const double red[3])
{
    if (hsv[1] < 0.12 || hsv[2] < 0.06)
        return 0.0;
    double ws = (hsv[1] - 0.12) / 0.18;
    if (ws > 1.0)
        ws = 1.0;
    double d = agen_mod1(fabs(hsv[0] - red[0]));
    if (1.0 - d < d)
        d = 1.0 - d;
    double wh;
    if (d <= 0.07)
        wh = 1.0;
    else {
        wh = 1.0 - (d - 0.07) / 0.05;
        if (wh < 0.0)
            wh = 0.0;
    }
    return ws * wh;
}

// gen_accent.py icon_weight(), for the app icons: nothing on the yellow side
// of the red, so skin, wood and orange stay as they are
static inline double agen_iconWeight(const double hsv[3], const double red[3])
{
    double ahead = agen_mod1(hsv[0] - red[0]);
    if (ahead < 0.5 && ahead > 0.07)
        return 0.0;
    return agen_weight(hsv, red);
}

typedef double (*AgenRule)(const double hsv[3], const double red[3]);

// gen_accent.py recolour_pixel(): the red moved to the target colour
static inline void agen_recolourPixelBy(uint8_t *px, const double target[3], AgenRule rule)
{
    double red[3];
    agen_target(0x9E2C45, red);
    double hsv[3];
    agen_hsv(px[0] / 255.0, px[1] / 255.0, px[2] / 255.0, hsv);
    double w = rule(hsv, red);
    if (w <= 0)
        return;
    double ns = hsv[1] * target[1] / red[1];
    double nv = hsv[2] * target[2] / red[2];
    double n[3];
    agen_rgb(target[0], ns < 1.0 ? ns : 1.0, nv < 1.0 ? nv : 1.0, n);
    for (int i = 0; i < 3; i++)
        px[i] = agen_round(px[i] + (n[i] * 255 - px[i]) * w);
}

static inline void agen_recolourPixel(uint8_t *px, const double target[3])
{
    agen_recolourPixelBy(px, target, agen_weight);
}

// The palette line of a colour: its light and dark shades are the theme's
// (#D65670 for text on the panels, #782036 behind a selected slider) moved
// the same way (gen_accent.py palette()).
static inline void agen_palette(uint32_t accent, uint32_t out[3])
{
    double t[3];
    agen_target(accent, t);
    const uint32_t red[3] = {0x9E2C45, 0xD65670, 0x782036};
    out[0] = accent & 0xFFFFFF;
    for (int i = 1; i < 3; i++) {
        uint8_t px[3] = {(uint8_t)(red[i] >> 16), (uint8_t)(red[i] >> 8), (uint8_t)red[i]};
        agen_recolourPixel(px, t);
        out[i] = (uint32_t)px[0] << 16 | (uint32_t)px[1] << 8 | px[2];
    }
}

// The result of agen_recolourPixel depends on the colour alone (the alpha
// is left as it is), and a picture has few colours: each is worked out
// once and kept (4096 places, a colour in another's place worked out
// again). On a PC the 188 pictures of accentgen: recolour 64 -> 12 ms.
static inline void agen_recolourBy(uint8_t *px, size_t n, const double target[3], AgenRule rule)
{
    uint32_t key[4096], val[4096];
    memset(key, 0xFF, sizeof(key)); // a colour is 24 bits: never 0xFFFFFFFF
    for (size_t i = 0; i < n; i++, px += 4) {
        uint32_t rgb = (uint32_t)px[0] << 16 | (uint32_t)px[1] << 8 | px[2];
        uint32_t h = (rgb * 2654435761u) >> 20;
        if (key[h] != rgb) {
            uint8_t c[4] = {px[0], px[1], px[2], 255};
            agen_recolourPixelBy(c, target, rule);
            key[h] = rgb;
            val[h] = (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
        }
        px[0] = (uint8_t)(val[h] >> 16);
        px[1] = (uint8_t)(val[h] >> 8);
        px[2] = (uint8_t)val[h];
    }
}

static inline void agen_recolour(uint8_t *px, size_t n, const double target[3])
{
    agen_recolourBy(px, n, target, agen_weight);
}

// gen_accent.py tint(): the grey pixels (no channel over limit) mixed with
// the accent
static inline void agen_tint(uint8_t *px, size_t n, const uint8_t acc[3], double p, int limit)
{
    for (size_t i = 0; i < n; i++, px += 4) {
        int mx = px[0] > px[1] ? (px[0] > px[2] ? px[0] : px[2]) : (px[1] > px[2] ? px[1] : px[2]);
        int mn = px[0] < px[1] ? (px[0] < px[2] ? px[0] : px[2]) : (px[1] < px[2] ? px[1] : px[2]);
        if (px[3] && mx - mn <= 12 && mx <= limit)
            for (int c = 0; c < 3; c++)
                px[c] = agen_round(px[c] * (1 - p) + acc[c] * p);
    }
}

// gen_accent.py focus() for a selected card: its grey card lit from the top
static inline void agen_focus(uint8_t *px, int w, int h)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++, px += 4) {
            int mx = px[0] > px[1] ? (px[0] > px[2] ? px[0] : px[2]) : (px[1] > px[2] ? px[1] : px[2]);
            int mn = px[0] < px[1] ? (px[0] < px[2] ? px[0] : px[2]) : (px[1] < px[2] ? px[1] : px[2]);
            if (px[3] && mx - mn > 40)
                continue; // the icon
            if (px[3] > 200 && mx - mn <= 12 && mx <= 130) {
                double t = 1 - y / (h * 0.85);
                double k = 19 + 22 * (t > 0.0 ? t : 0.0);
                for (int c = 0; c < 3; c++) {
                    double v = rint(px[c] + k);
                    px[c] = v > 255 ? 255 : (uint8_t)v;
                }
            }
        }
}

// gen_accent.py accent_gradient(): Gradient's background, 640x480, the
// accent at the top fading into black, stored upside down as every theme's
// background is (theme/background.h turns it when it loads it)
#define AGEN_GRADIENT_W 640
#define AGEN_GRADIENT_H 480
static inline void agen_gradient(uint8_t *px, const uint8_t acc[3])
{
    const int base[3] = {8, 8, 10};
    for (int y = 0; y < AGEN_GRADIENT_H; y++) {
        double k = 0.42 * (1 - (AGEN_GRADIENT_H - 1 - y) / 479.0) + 0.04;
        uint8_t row[3];
        for (int c = 0; c < 3; c++)
            row[c] = (uint8_t)(int)(base[c] + (acc[c] - base[c]) * k);
        for (int x = 0; x < AGEN_GRADIENT_W; x++, px += 4) {
            px[0] = row[0], px[1] = row[1], px[2] = row[2], px[3] = 255;
        }
    }
}

// Dark's cards: drawn in black (a) and in white (w), the accent between
static inline void agen_lin(uint8_t *out, const uint8_t *a, const uint8_t *w, size_t n, const uint8_t acc[3])
{
    for (size_t i = 0; i < n; i++, out += 4, a += 4, w += 4) {
        for (int c = 0; c < 3; c++)
            out[c] = agen_round(a[c] + (w[c] - a[c]) * acc[c] / 255.0);
        out[3] = a[3];
    }
}

// One line of the recipe
typedef enum { AGEN_RECOLOUR, AGEN_RECOLOUR_ICON, AGEN_RECOLOUR_TINT, AGEN_TINT, AGEN_RECOLOUR_FOCUS, AGEN_GRADIENT, AGEN_LIN, AGEN_COPY } AgenOp;

typedef struct {
    AgenOp op;
    char out[256];
    char src[256];
    char src2[256];
    double p;
    int limit;
} AgenLine;

// False for a comment, an empty line or one not understood. Paths are
// relative: "out" under the colour's folder, the sources with their
// "theme:", "red:" or "editor:" prefix, never with "..".
static inline int agen_parseLine(const char *line, AgenLine *l)
{
    char op[32], a[256], b[256], c[256], d[256];
    if (line[0] == '#')
        return 0;
    int n = sscanf(line, "%31s %255s %255s %255s %255s", op, a, b, c, d);
    if (n < 2)
        return 0;
    memset(l, 0, sizeof(*l));
    strcpy(l->out, a);
    if (n >= 3)
        strcpy(l->src, b);
    if (strcmp(op, "recolour") == 0 && n == 3)
        l->op = AGEN_RECOLOUR;
    else if (strcmp(op, "recolour_icon") == 0 && n == 3)
        l->op = AGEN_RECOLOUR_ICON;
    else if (strcmp(op, "recolour_focus") == 0 && n == 3)
        l->op = AGEN_RECOLOUR_FOCUS;
    else if (strcmp(op, "copy") == 0 && n == 3)
        l->op = AGEN_COPY;
    else if (strcmp(op, "gradient") == 0 && n == 2)
        l->op = AGEN_GRADIENT;
    else if (strcmp(op, "lin") == 0 && n == 4) {
        l->op = AGEN_LIN;
        strcpy(l->src2, c);
    }
    else if ((strcmp(op, "tint") == 0 || strcmp(op, "recolour_tint") == 0) && n == 5) {
        l->op = op[0] == 't' ? AGEN_TINT : AGEN_RECOLOUR_TINT;
        if (sscanf(c, "%lf", &l->p) != 1 || sscanf(d, "%d", &l->limit) != 1)
            return 0;
    }
    else
        return 0;
    const char *paths[] = {l->out, l->src, l->src2};
    for (int i = 0; i < 3; i++)
        if (strstr(paths[i], "..") != NULL)
            return 0;
    return 1;
}

// The line's step on its source's pixels (src, w x h), the result in src;
// lin takes the second layer as src2. Not for copy and gradient.
static inline void agen_apply(const AgenLine *l, uint8_t *src, const uint8_t *src2, int w, int h, uint32_t accent)
{
    double t[3];
    agen_target(accent, t);
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    size_t n = (size_t)w * h;
    switch (l->op) {
    case AGEN_RECOLOUR:
        agen_recolour(src, n, t);
        break;
    case AGEN_RECOLOUR_ICON:
        agen_recolourBy(src, n, t, agen_iconWeight);
        break;
    case AGEN_RECOLOUR_TINT:
        agen_recolour(src, n, t);
        agen_tint(src, n, acc, l->p, l->limit);
        break;
    case AGEN_TINT:
        agen_tint(src, n, acc, l->p, l->limit);
        break;
    case AGEN_RECOLOUR_FOCUS:
        agen_recolour(src, n, t);
        agen_focus(src, w, h);
        break;
    case AGEN_LIN:
        agen_lin(src, src, src2, n, acc);
        break;
    default:
        break;
    }
}

#endif // THEME_ACCENT_GEN_H__
