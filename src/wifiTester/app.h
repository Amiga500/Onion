#pragma once
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define VERSION "0.5.0"
#define APPDIR "/mnt/SDCARD/App/WiFiTester"
#define LOGDIR "/mnt/SDCARD/.tmp_update/logs"
#define COUNT(x) ((int)(sizeof(x) / sizeof(*(x))))
#define fmt(x, ...) snprintf(x, sizeof(x), __VA_ARGS__)
#define put(x, y) copystr(x, sizeof(x), y)
static inline void copystr(char *d, size_t size, const char *s) {
  size_t n = strnlen(s, size - 1);
  memmove(d, s, n);
  d[n] = 0;
}
static inline int64_t millis(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
typedef struct {
  char name[132], mac[20], security[20];
  int freq, dbm;
} AP;
typedef struct {
  char name[64], url[512];
} Server;
enum Field {
  STATE,
  SSID,
  BSSID,
  IP,
  GATEWAY,
  DNS,
  LOOKUP,
  SIGNAL,
  POWER,
  FREQ,
  RATE,
  SECURITY,
  DROPS,
  LOCAL,
  REMOTE,
  SCAN,
  STAMP,
  NFIELDS
};
// The tabs, in the order shown.
enum { OVERVIEW, SPEED, NEARBY, DETAILS, NTABS };
// Enough for a whole test: 120 s at most, a point every 200 ms.
#define MAX_POINTS 620
typedef struct {
  char f[NFIELDS][192];
  AP aps[128];
  int count;
  char phase[40], speed[112], tested[64], error[320];
  int tested_mb;
  struct {
    double current, average, peak, elapsed;
    size_t bytes;
    struct {
      float seconds, mbps;
    } points[MAX_POINTS];
    int used;
  } meter;
} Report;
typedef struct {
  Report r;
  Server servers[24];
  int nservers, server, mb, page, scroll;
  // queued: the test starts as soon as the console's address is known.
  // unfinished: checks stopped by a test, started again when it ends.
  bool queued, unfinished, start, select;
  int64_t ended; // when a test ended by itself
  char note[160];
  char link[80]; // what link_now() said when the checks started
} App;
void load_settings(App *);
void change_server(App *, int);
void change_size(App *, int);
void save_log(App *, const char *);
extern volatile sig_atomic_t stop_download;
void send_report(Report *);
void refresh(Report *);
void link_now(char *, size_t);
int signal_of(const char *);
int signal_now(void);
const char *no_link(const Report *, const char **);
void download(Report *, const Server *, int);
int channel(int);
void decode_ssid(char *);
void clean_text(char *);
bool screen_init(void);
void draw(const App *);
void present(void);
bool battery_again(void);
void screen_close(void);
extern uint32_t canvas_px[640 * 480];
void parse_scan(Report *, char *);
void parse_ping(char *, const char *);
void route(Report *, const char *);
