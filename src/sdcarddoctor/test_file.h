/*
 * SD Card Doctor - the speed test's temporary file. No SDL, no device:
 * tested on the host by test/test_sdcarddoctor_fat.c.
 */
#ifndef SDCARDDOCTOR_TEST_FILE_H
#define SDCARDDOCTOR_TEST_FILE_H
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define TEST_PREFIX ".sdcarddoctor-test-"

/* A name the speed test makes, and only that:
 * .sdcarddoctor-test-<pid>-<ticks>-<attempt>.tmp (three numbers). The app
 * removes such files from the card's root when it starts: one left by a
 * test that was killed or cut by a power loss is not its own any more,
 * and Safe repair could only move it (32 MB) to the quarantine. */
static inline bool sd_test_name_ours(const char *name) {
    const char *p;
    int i;
    if (!name || strncmp(name,TEST_PREFIX,strlen(TEST_PREFIX))) return false;
    p=name+strlen(TEST_PREFIX);
    for (i=0;i<3;i++) {
        if (!isdigit((unsigned char)*p)) return false;
        while (isdigit((unsigned char)*p)) ++p;
        if (*p!=(i<2?'-':'.')) return false;
        ++p;
    }
    return !strcmp(p,"tmp");
}
/* The speed result after a failed write: "FILE CLEANED" only when the
 * test file was really removed (a card gone read-only keeps it). */
static inline void sd_speed_end_message(char *out,size_t size,const char *what,bool removed) {
    snprintf(out,size,"%s - %s",what,removed?"FILE CLEANED":"FILE NOT REMOVED");
}
#endif
