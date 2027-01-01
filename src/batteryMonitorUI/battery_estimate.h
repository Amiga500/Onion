/*
 * Battery Monitor - LEFT, the play time left, from the battery log. No SDL,
 * no SQLite: tested on the host by test/test_battery_monitor_axp.c.
 */
#ifndef BATTERYMONITORUI_BATTERY_ESTIMATE_H
#define BATTERYMONITORUI_BATTERY_ESTIMATE_H
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// LEFT from the history (see estimate_left_seconds): a drop of more than this many
// percent at once is a gauge jump; levels average neighbours within the window; the
// session's own load is fully trusted once it has drained this many percent
#define LEFT_MAX_STEP 5
#define LEFT_CURVE_WINDOW 2
#define LEFT_FULL_TRUST_PCT 60

typedef struct {
    int level;    // percent (500 or more while charging on the Mini)
    int duration; // seconds awake at this level; batmon updates the newest row every 10 min
    bool charging;
} log_row;

// A charge made while the console was off or asleep: batmon logs nothing then, so all there
// is of it is a level this many percent higher than the one before, both on battery. On its
// own the level rises by 1 or 2 (seen: twice in 1000 entries of a Mini Plus).
#define LOG_CHARGE_UNSEEN_MIN 15

static bool log_charge_unseen(int older_level, bool older_charging, int newer_level, bool newer_charging)
{
    return !older_charging && !newer_charging && older_level >= 0 && newer_level <= 100 &&
           newer_level - older_level >= LOG_CHARGE_UNSEEN_MIN;
}

// Adds an entry to the log, with one of no length for a charge not seen before it. rows
// needs room for two more. Returns the new count.
static int log_add(log_row *rows, int n, log_row row)
{
    if (n > 0 && log_charge_unseen(rows[n - 1].level, rows[n - 1].charging, row.level, row.charging))
        rows[n++] = (log_row){.level = row.level, .charging = true};
    rows[n++] = row;
    return n;
}

// LEFT: seconds of play left in the current session, or -1 when it can't be told
// (charging, no history). Backtested on a real log (2026-11-02): mean error ~4 min
// when predicting the time down to 10 %, against 23-29 min for the old straight line
// through the session.
//
// 1. The battery's discharge curve from the history: how long each 1 % lasted, per
//    level. A row at level a followed by level b < a spreads its time over a..b+1. A
//    drop of more than LEFT_MAX_STEP % at once is a gauge jump, not a drain, and is
//    skipped. Each level averages its neighbours within LEFT_CURVE_WINDOW.
// 2. The current session's load: its real time for the levels it went through against
//    the curve's time for them. The factor is trusted in proportion to the percent
//    drained so far, fully from LEFT_FULL_TRUST_PCT on.
// 3. LEFT = the curve's time from the current level down to 0, times that factor, less
//    the time already spent at the current level.
static int estimate_left_seconds(const log_row *rows, int n)
{
    if (n == 0 || rows[n - 1].charging)
        return -1;

    // the current session: the rows after the last charging entry
    int s = n - 1;
    while (s > 0 && !rows[s - 1].charging)
        s--;

    // 1. per-level seconds from the stretches on battery before this session (it is
    //    measured against them in step 2); with no history, from this session itself
    static double sum[101];
    static int cnt[101];
    double all_sum = 0;
    int all_cnt = 0;
    for (int limit = s; all_cnt == 0 && limit <= n; limit = (limit < n) ? n : n + 1) {
        memset(sum, 0, sizeof(sum));
        memset(cnt, 0, sizeof(cnt));
        for (int i = 0; i + 1 < limit; i++) {
            if (rows[i].charging || rows[i + 1].charging)
                continue;
            int a = rows[i].level, b = rows[i + 1].level;
            // b < 0: a damaged log (batmon writes -1 at most), not a level
            if (a > 100 || b < 0 || b >= a || a - b > LEFT_MAX_STEP)
                continue;
            double per = (double)rows[i].duration / (a - b);
            for (int L = b + 1; L <= a; L++) {
                sum[L] += per;
                cnt[L]++;
            }
        }
        for (int L = 0; L <= 100; L++) {
            all_sum += sum[L];
            all_cnt += cnt[L];
        }
    }
    if (all_cnt == 0)
        return -1;
    double curve[101];
    for (int L = 0; L <= 100; L++) {
        double ps = 0;
        int pc = 0;
        for (int k = L - LEFT_CURVE_WINDOW; k <= L + LEFT_CURVE_WINDOW; k++) {
            if (k >= 0 && k <= 100) {
                ps += sum[k];
                pc += cnt[k];
            }
        }
        curve[L] = pc ? ps / pc : all_sum / all_cnt;
    }

    int level = rows[n - 1].level;
    if (level > 100)
        level = 100;
    if (level <= 0)
        return 0;

    // 2. the session's load against the curve, from its finished rows
    int start = rows[s].level > 100 ? 100 : rows[s].level;
    double factor = 1.0;
    int drained = start - level;
    if (drained > 0) {
        double real = 0, expected = 0;
        for (int i = s; i < n - 1; i++)
            real += rows[i].duration;
        for (int L = level + 1; L <= start; L++)
            expected += curve[L];
        if (real > 0 && expected > 0) {
            double r = real / expected;
            if (r < 0.33)
                r = 0.33;
            if (r > 3.0)
                r = 3.0;
            double w = drained >= LEFT_FULL_TRUST_PCT ? 1.0 : (double)drained / LEFT_FULL_TRUST_PCT;
            factor = 1.0 + w * (r - 1.0);
        }
    }

    // 3. down to 0 %, less the time already at this level (but not below the levels under it)
    double below = 0;
    for (int L = 1; L < level; L++)
        below += curve[L];
    double here = curve[level] * factor - rows[n - 1].duration;
    if (here < 0)
        here = 0;
    return (int)(below * factor + here);
}

// CURRENT, from the newest log row: a level above 100 is batmon's "charging" on the Mini (500), not a
// percentage (it showed "500%"), and a damaged log's huge value went past the 10-byte buffer.
static void battery_level_text(int level, char *out, size_t size)
{
    if (level > 100)
        snprintf(out, size, "Charging");
    else if (level < 0)
        snprintf(out, size, "-");
    else
        snprintf(out, size, "%d%%", level);
}

#endif
