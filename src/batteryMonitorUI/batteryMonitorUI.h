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

#define GRAPH_LINE_WIDTH 1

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

// LEFT from the history (see estimate_left_seconds): a drop of more than this many
// percent at once is a gauge jump; levels average neighbours within the window; the
// session's own load is fully trusted once it has drained this many percent
#define LEFT_MAX_STEP 5
#define LEFT_CURVE_WINDOW 2
#define LEFT_FULL_TRUST_PCT 60

// Sessions picked with L1/R1: at most this many marked; the chosen one shown by tinting
// the area under its curve with this colour (strength out of 256), its start
// kept this far inside the view
#define MAX_SESSION_MARKS 256
#define SESSION_MARK_COLOR ACCENT_R(ACCENT_LIGHT), ACCENT_G(ACCENT_LIGHT), ACCENT_B(ACCENT_LIGHT) // the accent, light (theme/accent.h)
#define SESSION_MARK_MARGIN 20
#define SESSION_MARK_TINT 80
// the caption under the title for the chosen one: a lighter Onion purple, readable on
// the blue background
#define SESSION_CAPTION_COLOR 235, 150, 170
// the graph while charging (was a pink red, 255, 170, 170; red reads as a low-battery
// warning, green as charging)
#define CHARGE_COLOR 125, 219, 143
// a selected charge: tinted in CHARGE_COLOR at this strength (out of 256, 30 %), and its
// caption in CHARGE_COLOR
#define CHARGE_MARK_TINT 77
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

// "V2" after the title in the background (Arkhip at 20 matches its letters)
#define TITLE_FONT_SIZE 20
// The text, at the smallest size of all RedOnion apps (canvas_ui.h's
// CUI_MIN_SIZE): it was 15, and 12 in the notes and buttons, hard to read
// on the device's screen (Amiga500).
#define TEXT_FONT_SIZE 16
#define UI_FONT "/customer/app/Exo-2-Bold-Italic.ttf"
#define TITLE_V2_X 452
#define TITLE_V2_Y 11

// The zoom buttons moved to L2/R2: a "2" after the L and R of the zoom icons
#define ZOOM_R_LETTER_W 14 // the R's columns at the left of right_arrow.png
// The "2" in the title font is as tall as the icons' L and R (rows 6-20 of the icon;
// the font's glyph box starts 3 px above its letters)
#define ZOOM_DIGIT_DY 3

// Space between pixels, higher is more transparent
#define GRAPH_BACKGROUND_OPACITY 4

// The history under the curve: its colour blended in at this strength (out of 256, 30 %)
#define GRAPH_FILL_ALPHA 77

// A multiple of 4 is recommended
#define GRAPH_MAX_FULL_PAGES 8

#define GRAPH_DISPLAY_SIZE_X 583
#define GRAPH_DISPLAY_SIZE_Y 324
#define GRAPH_DISPLAY_START_X 29
#define GRAPH_DISPLAY_START_Y 79
#define GRAPH_DISPLAY_DURATION 16200
#define GRAPH_PAGE_SCROLL_SMOOTHNESS 12
#define GRAPH_MIN_SESSION_FOR_ESTIMATION 1200
#define GRAPH_MAX_PLAUSIBLE_ESTIMATION 54000
#define GRAPH_ESTIMATED_LINE_GAP 20

#define LABEL_Y 410

#define LABEL1_X 150
#define LABEL2_X 278
#define LABEL3_X 407
#define LABEL4_X 538

#define SUB_TITLE_X 255
#define SUB_TITLE_Y 52 // test branch: under the 48 px header
#define SUB_TITLE_MAX_W 620   // the session line under the title, on a 640 px screen
#define SUB_TITLE_SHOW_DATE 0 // 1: the session line also shows when the session began

// The two lines under the graph, 20 px apart at 16 px (15 apart at 14 px,
// they touched at 16). "SESSION :", "CURRENT :", "LEFT :" and "BEST :"
// were in background.png, at 14 px: now drawn, at the text size.
#define LABEL_SESSION_X 100
#define LABEL_SESSION_Y 433
#define LABEL_CURRENT_X 108
#define LABEL_CURRENT_Y 453
#define LABEL_LEFT_X 630
#define LABEL_LEFT_Y 433
#define LABEL_BEST_X 630
#define LABEL_BEST_Y 453
#define LABEL_NAMES_X 14         // "SESSION :", "CURRENT :"
#define LABEL_NAMES_RIGHT_X 580  // "LEFT :", "BEST :", right-aligned before their values

// The voltage after CURRENT, and AVG/MIN ending just left of "LEFT :"/"BEST :"
#define LABEL_GAP 10
#define LABEL_STATS_RIGHT_X 515

#define LABEL_SIZE_X 65
#define LABEL_SIZE_Y 20

// The level axis (100, 80 ... 20), also out of background.png: right-
// aligned against the graph's frame (x 27), on its grid lines; "100", too
// wide for that at 16 px, over the frame's top left corner.
#define AXIS_LABEL_RIGHT_X 25
#define AXIS_100_BASELINE_Y 74

#define RIGHT_ARROW_X 591
#define RIGHT_ARROW_Y 10

#define LEFT_ARROW_X 500 // test branch: both zoom keys on the right of the header
#define LEFT_ARROW_Y 10

#define ARROW_LENGHT 48
#define ARROW_WIDTH 28

#endif //BATTERY_MONITOR_UI_H
