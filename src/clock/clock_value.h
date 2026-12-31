#ifndef CLOCK_VALUE_H__
#define CLOCK_VALUE_H__

// Clock's five values and what a key does to them. No dependencies: tested
// in test_clock_value.c.

#include <stdbool.h>
#include <time.h>

// The console counts the seconds in 32 bits, up to January 2038: its `date`
// refuses a later year ("invalid date") and the clock stayed as it was
#define MAX_YEAR 2037
#define MIN_YEAR 1970

// Shown in place of 1970, when the console lost its clock
#define DEFAULT_YEAR 2022

enum { F_DAY, F_MONTH, F_YEAR, F_HOUR, F_MIN, F_COUNT };

static inline int clock_daysInMonth(int month, int year)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : days[month - 1];
}

/* Wraps the selected value around its range; the day follows the month. */
static inline void clock_step(int *value, int field, int delta)
{
    int lo[] = {1, 1, MIN_YEAR, 0, 0};
    int hi[] = {clock_daysInMonth(value[F_MONTH], value[F_YEAR]), 12, MAX_YEAR, 23, 59};
    int v = value[field] + delta;
    if (v > hi[field])
        v = lo[field];
    if (v < lo[field])
        v = hi[field];
    value[field] = v;
    int max_day = clock_daysInMonth(value[F_MONTH], value[F_YEAR]);
    if (value[F_DAY] > max_day)
        value[F_DAY] = max_day;
}

/* The console's time in the values. True: the clock was lost, the year shown
 * is another. */
static inline bool clock_now(int *value, const struct tm *now)
{
    value[F_DAY] = now->tm_mday;
    value[F_MONTH] = now->tm_mon + 1;
    value[F_YEAR] = now->tm_year + 1900;
    value[F_HOUR] = now->tm_hour;
    value[F_MIN] = now->tm_min;
    if (value[F_YEAR] > MIN_YEAR)
        return false;
    value[F_YEAR] = DEFAULT_YEAR;
    return true;
}

#endif // CLOCK_VALUE_H__
