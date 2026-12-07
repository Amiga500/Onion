/*
 * SD Card Doctor - the scan result's FINDINGS lines. No SDL, no device:
 * tested on the host by test/test_sdcarddoctor_fat.c.
 */
#ifndef SDCARDDOCTOR_SCAN_VERDICT_H
#define SDCARDDOCTOR_SCAN_VERDICT_H
#include <stdint.h>
/* bad: files that gave read errors (the first one is named under l1).
 * unread: folders the scan could not enter, deeper than it goes or with a
 * path too long: then it has not read every file and must not say so. */
static inline void sd_scan_findings(uint64_t bad,uint64_t unread,const char **l1,const char **l2) {
    if (bad) {*l1="FIRST ERROR FILE";*l2=NULL;}
    else if (unread) {*l1="SOME FOLDERS";*l2="NOT READ";}
    else {*l1="NO READ ERRORS";*l2="OBSERVED";}
}
#endif
