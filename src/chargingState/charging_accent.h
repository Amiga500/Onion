#ifndef CHARGING_ACCENT_H__
#define CHARGING_ACCENT_H__

// The charging animation in the accent colour chosen in Tweaks (Veuks,
// 4.6.0-b2). Silky RedOnion's frames are red, and making them in every
// colour would add 24 full screens per colour to the package
// (tools/accent/gen_accent.py leaves them out), so chargingState recolours
// them itself, each the first time it is shown (accent_recolourSurface).
// Only the theme's own frames, while the theme follows the accent
// (theme_follows: accentTheme, Silky RedOnion) and a colour other than red
// is chosen (custom): the program's default frames (res) and frames put
// in the theme overrides stay as they are.

#include <stdbool.h>
#include <string.h>

static inline bool charging_framesTakeAccent(const char *image_dir,
                                             const char *theme_path,
                                             bool theme_follows, bool custom)
{
    if (!theme_follows || !custom || image_dir == NULL || theme_path == NULL)
        return false;
    size_t n = strlen(theme_path);
    // getImageDir: the theme's frames are in <theme_path>skin/extra
    return n > 0 && strncmp(image_dir, theme_path, n) == 0;
}

#endif // CHARGING_ACCENT_H__
