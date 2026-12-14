#ifndef REDAMP_SCROBBLE_H
#define REDAMP_SCROBBLE_H
#include <time.h>
int scrobble_start(const char *data_dir);
void scrobble_submit(const char *path,int duration,time_t started);
void scrobble_shutdown(void);
#endif
