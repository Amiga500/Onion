#ifndef KEYMON_SUSPEND_TIMER_H__
#define KEYMON_SUSPEND_TIMER_H__

// Standby on the Mini and Mini Plus: the wait before the power-off counts
// from the start of the standby. It was poll(timeout) again after every
// input event, ignored ones included (a key other than POWER, a release),
// so events less than a minute apart kept a Mini Plus in standby for hours.
// The Flip already counts from the start (500 ms polls for the lid).

// The poll timeout left: -1 with no timeout (stay awake), 0 once elapsed.
static inline int suspendTimer_remaining(int timeout_ms, long elapsed_ms)
{
    if (timeout_ms < 0)
        return -1;
    if (elapsed_ms < 0) // clock gone back: count from now
        elapsed_ms = 0;
    if (elapsed_ms >= timeout_ms)
        return 0;
    return (int)(timeout_ms - elapsed_ms);
}

// A standby that began with stay_awake (RedAmp playing with "Play during
// standby") had no power-off at all, also after the music ended: keymon
// never read the flag again. While it waits for the player, the poll wakes
// every SUSPEND_PLAYER_CHECK_MS to look at the flag; once the player lets
// it go, the usual wait before the power-off starts from then.
#define SUSPEND_PLAYER_CHECK_MS 5000

// The poll's timeout in a standby: the player's check while waiting for
// it, else the time left of the power-off wait.
static inline int suspendTimer_pollMs(int timeout_ms, long elapsed_ms, int waiting_for_player)
{
    if (waiting_for_player)
        return SUSPEND_PLAYER_CHECK_MS;
    return suspendTimer_remaining(timeout_ms, elapsed_ms);
}

// With the sleep timer off nothing ended a standby, and nothing looked at the
// battery: it went flat with the game not saved ("Low battery: save and
// quit"). The poll wakes this often to look at it.
#define SUSPEND_BATTERY_CHECK_MS 300000

// The poll's timeout with that look in it: the sooner of the two.
static inline int suspendTimer_withBatteryMs(int poll_ms, long since_check_ms)
{
    int check_ms = suspendTimer_remaining(SUSPEND_BATTERY_CHECK_MS, since_check_ms);
    return poll_ms < 0 || check_ms < poll_ms ? check_ms : poll_ms;
}

#endif // KEYMON_SUSPEND_TIMER_H__
