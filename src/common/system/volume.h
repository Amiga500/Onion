#ifndef VOLUME_H__
#define VOLUME_H__

#include <fcntl.h>
#include <math.h>
#include <sys/ioctl.h>

#include "system/device_model.h"
#include "utils/file.h"
#include "utils/log.h"

#define MAX_VOLUME 20
#ifndef VOLUME_LOUD_FILE
#define VOLUME_LOUD_FILE "/mnt/SDCARD/.tmp_update/config/.volumeLoud"
#endif
#define MIN_RAW_VALUE -60
#define MAX_RAW_VALUE 30

#define MI_AO_SETVOLUME 0x4008690b
#define MI_AO_GETVOLUME 0xc008690c
#define MI_AO_SETMUTE 0x4008690d

// Set volume output between 0 and 60, use `add` for boosting
int setVolumeRaw(int value, int add)
{
    int fd;

    if ((fd = open("/dev/mi_ao", O_RDWR)) < 0)
        return 0;

    int buf2[] = {0, 0};
    uint64_t buf1[] = {sizeof(buf2), (uintptr_t)buf2};
    ioctl(fd, MI_AO_GETVOLUME, buf1);
    int prev_value = buf2[1];

    if (add)
        value = prev_value + add;
    else
        value += MIN_RAW_VALUE;

    if (value > MAX_RAW_VALUE)
        value = MAX_RAW_VALUE;
    else if (value < MIN_RAW_VALUE)
        value = MIN_RAW_VALUE;

    if (value == prev_value) {
        close(fd);
        return prev_value;
    }

    buf2[1] = value;
    ioctl(fd, MI_AO_SETVOLUME, buf1);
    printf_debug("raw volume: %d\n", buf2[1]);

    if (prev_value <= MIN_RAW_VALUE && value > MIN_RAW_VALUE) {
        buf2[1] = 0;
        ioctl(fd, MI_AO_SETMUTE, buf1);
        print_debug("mute: OFF");
    }
    else if (prev_value > MIN_RAW_VALUE && value <= MIN_RAW_VALUE) {
        buf2[1] = 1;
        ioctl(fd, MI_AO_SETMUTE, buf1);
        print_debug("mute: ON");
    }

    close(fd);
    return value;
}

// Volume steps go from 0 to 20.
static inline int volume_clamp(int volume)
{
    if (volume > 20)
        return 20;
    if (volume < 0)
        return 0;
    return volume;
}

// Volume step (0 - 20) to the raw value added to MIN_RAW_VALUE (see the
// volume curve below).
static inline int volume_toRaw(int volume)
{
    volume = volume_clamp(volume);
    if (volume == 0)
        return 0;
    // The curve below reaches +3 dB, which crackled at the loudest steps on
    // two Mini Flip (PR #293) and not on another. There it has the same shape
    // and stops at -3 dB, as the stock firmware does, unless this file is in
    // the config folder.
    if (DEVICE_ID == MIYOO285 && !exists(VOLUME_LOUD_FILE))
        return round(57 * log10(1 + volume) / log10(1 + MAX_VOLUME));
    return round(48 * log10(1 + volume));
}

// Increments between 0 and 20
int setVolume(int volume)
{
    volume = volume_clamp(volume);
    int volume_raw = volume_toRaw(volume);

    printf_debug("set volume: %d -> %d\n", volume, volume_raw);

    setVolumeRaw(volume_raw, 0);
    return volume;
}

/*
VOLUME CURVE (later corrected to rise to 63)

         60 :                    .                    .                    .       ..............
            .                                                             .............
            .                                                    ............
            .                                             ..........
            .                                      ...::....
            .                                 ....... .
            .                            .......
         40 :                    .  ..::...           .                    .                    .
            .                    .:...
    RAW     .                 .:...
   VALUE    .              .:..
            .           .::.
            .         .::
            .       .:.
         20 :      ::.           .                    .                    .                    .
            .     :.
            .   .:
            .  .:
            .  :
            ..:.
            ...
          0 :....................:....................:....................:....................:.
            0                    5                   10                   15                   20

                                                   VOLUME
*/

#endif // VOLUME_H__
