#ifndef PM_ACCENT_H__
#define PM_ACCENT_H__

// The screen shown while the changes are applied (waitingBG.png, the
// RedOnion logo) in the accent colour chosen in Tweaks (Veuks, 4.6.0-b2).
// The rest of the Package Manager is drawn in it already (canvas_ui.h).
// Only the theme's own picture (App/PackageManager/res, copied there from
// the theme's "system" folder by system_skin.sh), while the theme follows
// the accent (accentTheme: Silky RedOnion); accent_recolourSurface does
// nothing with red. The installer's copy in .tmp_update/res stays.

#include <stdbool.h>

static inline bool pm_waitingTakesAccent(bool from_theme, bool theme_follows)
{
    return from_theme && theme_follows;
}

#endif // PM_ACCENT_H__
