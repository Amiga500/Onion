#ifndef ACTIVITY_WEEK_H__
#define ACTIVITY_WEEK_H__

// The days and the weeks of the plays. A week is seven days, the last of
// them today: "This week" is never one day old on a Monday.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define AW_NO_DAY -1
#define AW_ALL -1 // every play, whatever its day
#define AW_FIRST 14610 // 1 January 2010: a console without a clock starts before it

// The day of a moment here, as a number: the next day has the next one
static int aw_day(time_t t)
{
    struct tm d;
    if (t <= 0 || localtime_r(&t, &d) == NULL)
        return AW_NO_DAY;
    d.tm_hour = 12;
    d.tm_min = d.tm_sec = d.tm_isdst = 0;
    const int day = (int)(timegm(&d) / 86400);
    return day < AW_FIRST ? AW_NO_DAY : day;
}

// Today, or with the clock at an old date the newest day of a play
static int aw_today(time_t now, int newest)
{
    const int day = aw_day(now);
    return day == AW_NO_DAY ? newest : day;
}

// The week of a day: 0 this one, 1 the one before; AW_ALL without a day, and
// for one that has not come yet (the clock was wrong, then or now)
static int aw_week(int day, int today)
{
    return day == AW_NO_DAY || today == AW_NO_DAY || day > today ? AW_ALL : (today - day) / 7;
}

// The page it opens on: this week, or all time when this week has nothing to
// show or most of the time played has no day (a clock set only later: the
// games of before are in no week, and look lost)
static int aw_first(bool week_shown, long with_day, long without)
{
    return week_shown && without <= with_day ? 0 : AW_ALL;
}

// Its place in the week's bars, 0 to 6
static int aw_place(int day, int today)
{
    return 6 - (today - day) % 7;
}

static char aw_letter(int day) // 1 January 1970 was a Thursday
{
    return "TFSSMTW"[day % 7];
}

// Its month, the next one a number more, and the month's letter
static int aw_month(int day)
{
    const time_t t = (time_t)day * 86400;
    struct tm d;
    gmtime_r(&t, &d);
    return d.tm_year * 12 + d.tm_mon;
}

static char aw_month_letter(int month)
{
    return "JFMAMJJASOND"[month % 12];
}

static const char *aw_title(int week, int today, char *out, size_t size)
{
    if (week == AW_ALL)
        snprintf(out, size, "All time");
    else if (week == 0)
        snprintf(out, size, "This week");
    else if (week == 1)
        snprintf(out, size, "Last week");
    else {
        const time_t last = (time_t)(today - week * 7) * 86400, first = last - 6 * 86400;
        struct tm a, b;
        char day[12];
        gmtime_r(&first, &a);
        gmtime_r(&last, &b);
        strftime(day, sizeof(day), a.tm_mon == b.tm_mon ? "%d" : "%d %b", &a);
        size_t n = snprintf(out, size, "%s to ", day[0] == '0' ? day + 1 : day);
        strftime(day, sizeof(day), "%d %b", &b);
        if (n < size)
            snprintf(out + n, size - n, "%s", day[0] == '0' ? day + 1 : day);
    }
    return out;
}

// "2 h 05", "41 min"
static const char *aw_time(int seconds, char *out, size_t size)
{
    const int m = seconds / 60;
    if (seconds <= 0)
        snprintf(out, size, "0 min");
    else if (m < 1)
        snprintf(out, size, "1 min");
    else if (m < 60)
        snprintf(out, size, "%d min", m);
    else
        snprintf(out, size, "%d h %02d", m / 60, m % 60);
    return out;
}

// Against the week before; "" when there is nothing to say. true: more
static bool aw_change(int now, int before, bool this_week, char *out, size_t size)
{
    char t[24];
    const int d = now > before ? now - before : before - now;
    out[0] = 0;
    if (before < 60 || now < 60)
        return false;
    if (d < 60)
        snprintf(out, size, "As %s", this_week ? "last week" : "before");
    else
        snprintf(out, size, "%s %s than %s", aw_time(d, t, sizeof(t)), now > before ? "more" : "less", this_week ? "last week" : "before");
    return d >= 60 && now > before;
}

#endif // ACTIVITY_WEEK_H__
