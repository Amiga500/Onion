#ifndef KEYMON_KEY_BOOST_H__
#define KEYMON_KEY_BOOST_H__

// At a key press the CPU goes to its highest clock at once, until half a
// second after the last key. The kernel's ondemand governor looks at the load
// only every 100 ms: after a pause a key was answered at 400 MHz, in 21 ms
// instead of 9 to 13 (File Explorer on a Mini Plus). With the charger out the
// console drew as much as before, within the 1 % the readings vary by.
//
// Only the lowest clock allowed is raised, and only with ondemand: a clock
// set by cpuclock or by a core is left alone. The battery saver changes the
// brightness and Wi-Fi, not the clock.

#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef KEY_BOOST_CPU
#define KEY_BOOST_CPU "/sys/devices/system/cpu/cpu0/cpufreq/"
#endif
// The lowest clock to go back to: for a keymon started again after a crash
#ifndef KEY_BOOST_STATE
#define KEY_BOOST_STATE "/tmp/.key_boost"
#endif
#define KEY_BOOST_MS 500

typedef struct {
    bool on;
    uint32_t last_key_ms;
    char min[16]; // the lowest clock before
} KeyBoost;

// The first word of a file. false: there is none.
static bool keyBoost_read(const char *path, char out[16])
{
    char line[16];
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    ssize_t n = read(fd, line, sizeof(line) - 1);
    close(fd);
    line[n > 0 ? n : 0] = '\0';
    line[strcspn(line, " \n")] = '\0';
    strcpy(out, line);
    return line[0] != '\0';
}

static bool keyBoost_write(const char *path, const char *value, int flags)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC | flags, 0644);
    if (fd < 0)
        return false;
    bool ok = write(fd, value, strlen(value)) == (ssize_t)strlen(value);
    close(fd);
    return ok;
}

// A key was pressed or is held
static void keyBoost_key(KeyBoost *boost, uint32_t now_ms)
{
    char governor[16], min[16], max[16];
    boost->last_key_ms = now_ms;
    if (boost->on)
        return;
    if (!keyBoost_read(KEY_BOOST_CPU "scaling_governor", governor) || strcmp(governor, "ondemand") != 0 ||
        !keyBoost_read(KEY_BOOST_CPU "scaling_min_freq", min) || !keyBoost_read(KEY_BOOST_CPU "scaling_max_freq", max) ||
        atoi(min) <= 0 || atoi(min) >= atoi(max))
        return;
    if (strcmp(min, boost->min) != 0) {
        // First, so that a crash from here on finds it
        if (!keyBoost_write(KEY_BOOST_STATE, min, O_CREAT | O_TRUNC))
            return;
        strcpy(boost->min, min);
    }
    boost->on = keyBoost_write(KEY_BOOST_CPU "scaling_min_freq", max, 0);
}

static void keyBoost_end(KeyBoost *boost)
{
    if (boost->on)
        keyBoost_write(KEY_BOOST_CPU "scaling_min_freq", boost->min, 0);
    boost->on = false;
}

// Milliseconds to the end, 0 when it is due, -1 when it is not on
static int keyBoost_waitMs(const KeyBoost *boost, uint32_t now_ms)
{
    if (!boost->on)
        return -1;
    uint32_t elapsed = now_ms - boost->last_key_ms;
    return elapsed >= KEY_BOOST_MS ? 0 : (int)(KEY_BOOST_MS - elapsed);
}

// At keymon's start: undo what one that crashed left on
static void keyBoost_recover(void)
{
    char min[16];
    if (keyBoost_read(KEY_BOOST_STATE, min) && atoi(min) > 0)
        keyBoost_write(KEY_BOOST_CPU "scaling_min_freq", min, 0);
}

#endif // KEYMON_KEY_BOOST_H__
