/*
 * Battery Monitor - when the PMIC's coulomb counter may be set to 100 %
 * ("Set counter to 100%"). No SDL, no I2C: tested on the host by
 * test/test_battery_monitor_axp.c.
 */
#ifndef BATTERYMONITORUI_AXP_LOGIC_H
#define BATTERYMONITORUI_AXP_LOGIC_H
#include <stdbool.h>

#define AXP_SYNC_OK 0
#define AXP_SYNC_NO_PMIC 1
#define AXP_SYNC_NO_CAP 2
#define AXP_SYNC_CHARGING 3
#define AXP_SYNC_NOT_FULL 4

// Charge target voltage of each code (AXP221 datasheet v1.2, section 10.2.27; measured on a Mini Plus: after
// a charge with code 2 the resting battery read 4.20 V), and the rough share of a full charge the two offered codes stop at
// (a Li-ion cell charged to 4.10 V holds about 90%).
static inline int chgv_code_to_mv(int code)
{
    static const int mv[4] = {4100, 4220, 4200, 4240};
    return mv[code & 3];
}

// The voltage, read with the console's own load on it, a full battery is at least at: 100 mV under the
// charge limit set in REG 33H (a cell charged to 4.10 V rests near 4.08 V, one charged to 4.20 V near
// 4.18 V). A fixed 4.00 V let a cell at 80-85 % pass with the 4.20 V limit: the gauge then read high and
// the low battery warning came late. Limit not read (-1): the 4.20 V one, the stricter.
static inline int axp_sync_min_mv(int chgv_code)
{
    return (chgv_code >= 0 ? chgv_code_to_mv(chgv_code) : 4200) - 100;
}

// Whether the counter may be set to 100 % now (AXP_SYNC_OK), or why not.
static inline int axp_sync_check(bool available, bool cap_set, bool charging, int voltage_mv, int chgv_code)
{
    if (!available)
        return AXP_SYNC_NO_PMIC;
    if (!cap_set)
        return AXP_SYNC_NO_CAP;
    if (charging)
        return AXP_SYNC_CHARGING;
    if (voltage_mv < axp_sync_min_mv(chgv_code))
        return AXP_SYNC_NOT_FULL;
    return AXP_SYNC_OK;
}
// Whether a poll of the PMIC can be used: the gauge (B8H, B9H), the voltage (78H) and the charging
// state (01H) all read. A failed 01H read used to count as "not charging" (the counter sync, the
// capacity save and the battery test then went on with the charger in), and a failed 78H read as 0 V.
static inline bool axp_poll_usable(int b8, int b9, int v12, int st01)
{
    return b8 >= 0 && b9 >= 0 && v12 >= 0 && st01 >= 0;
}
// The capacity the menu proposes when the PMIC holds none: the battery each console is sold with.
static inline int axp_default_capacity(int device_model)
{
    return device_model == 285 ? 2500 : 3000; // Mini Flip, Mini Plus
}
#endif
