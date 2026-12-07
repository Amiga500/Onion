#ifndef GAME_SWITCHER_OVERLAY_ORPHAN_H__
#define GAME_SWITCHER_OVERLAY_ORPHAN_H__

#include <stdbool.h>

// The GameSwitcher opened over a game (--overlay) belongs to the RetroArch
// it paused. When that RetroArch ends under it (a crash, error 139),
// runtime.sh starts a GameSwitcher of its own, and the overlay stayed open
// for ever behind it: two GameSwitchers reading the same keys and drawing
// on the same screen, the old one able to resume the next game, one more
// left over after each crash. It now ends by itself, touching nothing
// (no resume, no exit, .runGameSwitcher left for runtime.sh).
//
// is_overlay:        started with --overlay
// retroarch_pid:     the RetroArch captured at start (<= 0: never found,
//                    nothing to tell)
// retroarch_running: that process still exists
static inline bool gs_overlayOrphaned(bool is_overlay, int retroarch_pid,
                                      bool retroarch_running)
{
    return is_overlay && retroarch_pid > 0 && !retroarch_running;
}

#endif // GAME_SWITCHER_OVERLAY_ORPHAN_H__
