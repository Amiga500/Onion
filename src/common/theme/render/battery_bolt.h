#ifndef THEME_RENDER_BATTERY_BOLT_H__
#define THEME_RENDER_BATTERY_BOLT_H__

// The bolt of the menu's charging battery (Silky RedOnion's
// ic-power-charge-100%.png), for the apps that draw theirs: how much of the
// pixel x, y of the 16x34 battery it covers, 0 to 1. grow makes it wider and
// longer, for its dark edge. No libm: DisplayCal has none.
static inline float battery_bolt(int x, int y, float grow)
{
    const float t = y + 0.5f;
    if (t < 7 - grow || t > 27.5f + grow)
        return 0;
    float left = (t < 18.7f ? 10.2f - (t - 7) * 0.66f : 7.3f - (t - 18.7f) * 0.15f) - grow;
    float right = (t < 15 ? 10.4f - (t - 7) * 0.14f : 13.5f - (t - 15) * 0.6f) + grow;
    if (left < x)
        left = x;
    if (right > x + 1)
        right = x + 1;
    return right > left ? right - left : 0;
}

#endif // THEME_RENDER_BATTERY_BOLT_H__
