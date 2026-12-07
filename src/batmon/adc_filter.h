#ifndef BATMON_ADC_FILTER_H
#define BATMON_ADC_FILTER_H
#include <stdbool.h>

// The lowest plausible reading: 1.52 V (batmon's adcToVoltage()). The
// cell is empty at 3.0 V (448); a 0, or anything under this, is a failed
// read, not a battery.
#define ADC_MIN_PLAUSIBLE 300

// A sample of /dev/sar is used only when its value is plausible: 0 when
// /dev/sar was never read (read as 0 %, and kept until the next charge),
// or a bad read. The ioctl's result is not looked at: no code has ever
// checked it, and a driver that returned an error on a good read would
// leave the level standing still, with no low battery warning. After a
// failed read the value is the previous one, a good one.
static inline bool adc_reading_ok(int value)
{
    return value >= ADC_MIN_PLAUSIBLE;
}

// The level from the samples: their median, so one bad read or spike
// does not move it (the mean of [520, 520, 520, 520, 300] was 476: 3.28 V,
// 9 %, kept until the next charge); the mean of the two middle ones for an
// even count (two samples after a standby). -1 with none.
#define ADC_MAX_SAMPLES 16
static inline int adc_smoothed(const int *values, int count)
{
    if (count <= 0)
        return -1;
    if (count > ADC_MAX_SAMPLES)
        count = ADC_MAX_SAMPLES;
    int v[ADC_MAX_SAMPLES];
    for (int i = 0; i < count; i++) {
        int x = values[i], j = i;
        for (; j > 0 && v[j - 1] > x; j--)
            v[j] = v[j - 1];
        v[j] = x;
    }
    if (count % 2)
        return v[count / 2];
    return (v[count / 2 - 1] + v[count / 2]) / 2;
}
#endif
