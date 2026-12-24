#ifndef ADC_H__
#define ADC_H__

#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sqlite3/sqlite3.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <unistd.h>

#ifdef PLATFORM_MIYOOMINI
#include "shmvar/shmvar.h"
#endif

#include "system/battery.h"
#include "system/display.h"
#include "system/system.h"
#include "utils/config.h"
#include "utils/file.h"
#include "utils/flags.h"
#include "utils/log.h"

#include "batmonDB.h"

#define CHECK_BATTERY_TIMEOUT_S 15 // s - check battery percentage every 15s

// Battery logs
#define FILO_MIN_SIZE 1000
#define MAX_DURATION_BEFORE_UPDATE 600
// s of a game - its play time is noted, for a power loss (playActivity checkpoint)
#define PLAY_CHECKPOINT_S 300
#define GAME_RUNNING_FILE "/mnt/SDCARD/.tmp_update/cmd_to_run.sh"

// for reading battery
#define SARADC_IOC_MAGIC 'a'
#define IOCTL_SAR_INIT _IO(SARADC_IOC_MAGIC, 0)
#define IOCTL_SAR_SET_CHANNEL_READ_VALUE _IO(SARADC_IOC_MAGIC, 1)

typedef struct {
    int channel_value;
    int adc_value;
} SAR_ADC_CONFIG_READ;

static bool adcthread_active = false;
static pthread_t adc_pt;
static volatile sig_atomic_t quit = 0;
static int sar_fd = -1;
static volatile sig_atomic_t adc_value_g;
static volatile sig_atomic_t is_suspended = 0;
// Set by SIGCONT (keymon stops batmon for a standby): the main loop starts
// the Mini's average and its "lowest since the charge" again, since a
// charge may have started and ended meanwhile.
static volatile sig_atomic_t resumed_from_standby = 0;

static void sigHandler(int sig);
void cleanup(void);

void update_current_duration(void);
void log_new_percentage(int new_bat_value, int is_charging);
int get_current_session_time(void);
int set_best_session_time(int best_session);
void saveFakeAxpResult(int current_percentage);
bool isCharging(void);
int updateADCValue(int);
int getBatPercMMP(void);
int batteryPercentage(int);
static void *batteryWarning_thread(void *param);
void batteryWarning_show(void);
void batteryWarning_hide(void);
bool warningDisabled(void);

#endif // ADC_H__
