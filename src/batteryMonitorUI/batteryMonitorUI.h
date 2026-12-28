#ifndef BATTERY_MONITOR_UI_H
#define BATTERY_MONITOR_UI_H
#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_ttf.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <math.h>
#include <signal.h>
#include <sqlite3/sqlite3.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "system/display.h"
#include "system/keymap_sw.h"
#include "system/system.h"
#include "utils/file.h"
#include "utils/keystate.h"
#include "utils/log.h"
#include "utils/str.h"
#include "utils/surfaceSetAlpha.h"


// Look for new battery log entries and a new voltage at batmon's own pace
// (CHECK_BATTERY_TIMEOUT_S), and wait a moment after a change before reading
#define DB_CHECK_INTERVAL_MS 15000
#define DB_SETTLE_MS 1000

// After a wake from sleep (SIGCONT, or a gap of more than WAKE_GAP_MS between loop passes),
// check every DB_FAST_CHECK_INTERVAL_MS for WAKE_FAST_CHECK_MS: batmon reads the battery
// within its 15 s cycle after the wake. The gap is only a fallback for a missed SIGCONT: a slow
// pass (the log database, cpuclock, the battery test loading both cores) takes seconds, and the
// 2 s used before aborted the battery test with "Interrupted by sleep".
#define WAKE_GAP_MS 30000
#define WAKE_FAST_CHECK_MS 30000
#define DB_FAST_CHECK_INTERVAL_MS 1000

// Button polling: every INPUT_POLL_IDLE_MS while idle, every INPUT_POLL_ACTIVE_MS for
// INPUT_ACTIVE_MS after the last button event
#define INPUT_POLL_IDLE_MS 50
#define INPUT_POLL_ACTIVE_MS 16
#define INPUT_ACTIVE_MS 1000

// Sessions picked with L1/R1: at most this many marked; the start of the chosen
// one is kept this far inside the view
#define MAX_SESSION_MARKS 256
#define SESSION_MARK_MARGIN 20
#define SESSION_MARK_MIN_LENGTH 300 // s: shorter ones are charger flickers, not sessions
// A session's sleep is shown from this long in total
#define SLEEP_MIN_SHOWN 300
// A clock gap between two entries counts as sleep from this long and this share of the
// older entry's awake time (batmon's count runs a few percent slow, as each loop pass
// takes a little over a second); SLEEP_RATE_MIN: no longer shown (the session line keeps the time and the drop)
#define SLEEP_GAP_MIN 120
// %: a charge's level rising more than this between two log entries means the console was off
// meanwhile (batmon logs nothing then), so without clock times the charge's length is incomplete
#define CHARGE_OFF_JUMP_MIN 3
// A clock that jumped during a charge (set from the network after the battery ran flat and the
// clock fell back): a gap of at least CLOCK_JUMP_GAP_MIN s between two entries below
// CLOCK_JUMP_LEVEL_MAX % in which the level rose under CLOCK_JUMP_RISE_MAX % per hour. A real
// charge, awake or asleep, adds far more; so the charge is then timed by awake time.
#define CLOCK_JUMP_GAP_MIN 1800
#define CLOCK_JUMP_LEVEL_MAX 95
#define CLOCK_JUMP_RISE_MAX 2
#define SLEEP_GAP_MIN_PCT 10
#define SLEEP_RATE_MIN 1800
// A gap longer than this is the clock moving, not a sleep: batmon logs start_time from any clock
// past 2020, so an entry begun before the time sync carries the fallback clock (~4 years behind).
// Counted, the newest entry gave the current session about 35000 h of OFF/SLEEP.
#define SLEEP_GAP_MAX (30LL * 24 * 3600)

#define TITLE_FONT_SIZE 20
// The text, at the smallest size of all RedOnion apps (canvas_ui.h's
// CUI_MIN_SIZE): it was 15, and 12 in the notes and buttons, hard to read
// on the device's screen (Amiga500).
#define TEXT_FONT_SIZE 16
#define UI_FONT "/customer/app/Exo-2-Bold-Italic.ttf"
// A multiple of 4 is recommended
#define GRAPH_MAX_FULL_PAGES 8

#define GRAPH_DISPLAY_SIZE_X 583
#define GRAPH_DISPLAY_SIZE_Y 324
#define GRAPH_DISPLAY_START_Y 79
#define GRAPH_DISPLAY_DURATION 16200
// What a view of 4 hours takes of graphic[] (14400 s; of 8 and 16 hours, 2 and
// 4 times as much). It was a whole GRAPH_DISPLAY_SIZE_X: 4 and a half.
#define GRAPH_VIEW_UNITS 518
#define GRAPH_PAGE_SCROLL_SMOOTHNESS 12
#define GRAPH_MIN_SESSION_FOR_ESTIMATION 1200
#define GRAPH_MAX_PLAUSIBLE_ESTIMATION 54000
#define GRAPH_ESTIMATED_LINE_GAP 20

#endif //BATTERY_MONITOR_UI_H
