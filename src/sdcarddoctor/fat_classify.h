/*
 * SD Card Doctor - how fsck.fat -n output, the FAT32 dirty bit and the
 * kernel's mount notice are read. No SDL, no device: tested on the host by
 * test/test_sdcarddoctor_fat.c.
 */
#ifndef SDCARDDOCTOR_FAT_CLASSIFY_H
#define SDCARDDOCTOR_FAT_CLASSIFY_H
#include <ctype.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* Was the card already dirty when this boot mounted it? Never guessed. */
typedef enum { FC_UNKNOWN=0, FC_NO, FC_YES } FcTri;

static inline const char *fc_ifind(const char *hay,const char *needle) {
    size_t n=strlen(needle);
    for (;*hay;hay++) {
        size_t i=0;
        while (i<n && hay[i] && tolower((unsigned char)hay[i])==tolower((unsigned char)needle[i])) i++;
        if (i==n) return hay;
    }
    return NULL;
}
/* "/dev/mmcblk0p1" -> "mmcblk0p1" */
static inline const char *fc_devname(const char *device) {
    const char *slash=device?strrchr(device,'/'):NULL;
    return slash?slash+1:device?device:"";
}
/* Linux fs/fat/inode.c prints, for a volume already dirty when mounted:
 * "FAT-fs (mmcblk0p1): Volume was not properly unmounted. Some data may be
 * corrupt. Please run fsck." The closing bracket keeps mmcblk0p1 apart from
 * mmcblk0p10, and another card's notice apart from this one's. */
static inline bool fc_dmesg_line_unclean(const char *line,const char *devname) {
    char tag[80];
    size_t n=devname?strlen(devname):0;
    if (!line || !n || n>sizeof(tag)-10) return false;
    memcpy(tag,"FAT-fs (",8);memcpy(tag+8,devname,n);memcpy(tag+8+n,")",2);
    return strstr(line,tag)!=NULL &&
           fc_ifind(line,"Volume was not properly unmounted")!=NULL;
}
/* A whole kernel log (NUL terminated): any such notice for this device. */
static inline bool fc_dmesg_unclean(const char *log,const char *devname) {
    char line[512];
    while (log && *log) {
        const char *nl=strchr(log,'\n');
        size_t n=nl?(size_t)(nl-log):strlen(log);
        size_t take=n<sizeof(line)-1?n:sizeof(line)-1;
        memcpy(line,log,take);line[take]=0;
        if (fc_dmesg_line_unclean(line,devname)) return true;
        if (!nl) break;
        log=nl+1;
    }
    return false;
}
/* /tmp/sd_dirty_at_boot, written by RedOnion early at boot: "1" or "0".
 * NULL (no file) and anything else: unknown. */
static inline FcTri fc_marker_parse(const char *content) {
    const char *p=content;
    FcTri state;
    if (!p) return FC_UNKNOWN;
    while (*p && isspace((unsigned char)*p)) ++p;
    if (*p=='1') state=FC_YES;
    else if (*p=='0') state=FC_NO;
    else return FC_UNKNOWN;
    for (++p;*p;++p) if (!isspace((unsigned char)*p)) return FC_UNKNOWN;
    return state;
}
/* The kernel's notice is proof. Its absence is not (the log may have lost
 * its start): then only the boot marker can say "no". */
static inline FcTri fc_unclean_state(bool dmesg_match,FcTri marker) {
    return dmesg_match?FC_YES:marker;
}
static inline const char *fc_tri_name(FcTri t) {
    return t==FC_YES?"yes":t==FC_NO?"no":"unknown";
}

/* CHECK FAT STATUS: boot sector byte 65 bit 0, read with the card mounted.
 * Linux sets it on a clean card while mounted and clears it at a clean
 * unmount; on a card already dirty it leaves it set for good. */
typedef enum { FC_ST_UNKNOWN=0, FC_ST_NO_FLAG, FC_ST_IN_USE, FC_ST_NOT_CLEAN } FcStatus;
static inline FcStatus fc_fat_status(bool dirty_bit,FcTri unclean) {
    if (!dirty_bit) return FC_ST_NO_FLAG;
    return unclean==FC_YES?FC_ST_NOT_CLEAN:unclean==FC_NO?FC_ST_IN_USE:FC_ST_UNKNOWN;
}
static inline const char *fc_fat_status_label(FcStatus s) {
    return s==FC_ST_NOT_CLEAN?"NOT UNMOUNTED CLEANLY":s==FC_ST_IN_USE?"CARD IN USE":
           s==FC_ST_NO_FLAG?"NO DIRTY FLAG":"UNKNOWN";
}
/* One line under the page. CARD IN USE says nothing on the last shutdown. */
static inline const char *fc_fat_status_hint(FcStatus s) {
    return s==FC_ST_NOT_CLEAN?"NOT SHUT DOWN CLEANLY, OR NOT REPAIRED SINCE - REPAIR ON A COMPUTER":
           s==FC_ST_IN_USE?"THE DIRTY FLAG IS SET WHILE THE CARD IS MOUNTED":
           s==FC_ST_NO_FLAG?"FAT[1] FLAGS ARE STORED METADATA, NOT LIVE HEALTH STATUS":
           "NO KERNEL NOTICE OR BOOT MARKER: LAST SHUTDOWN STATE UNKNOWN";
}

/* Where CHECK FAT STATUS draws its five pairs (label, then value). They
 * are 51 px apart; a value on two rows (NOT UNMOUNTED CLEANLY) is 54 px
 * tall, and its second row touched the next label (Andy, on the Plus): the
 * pairs under it then start 15 px lower and are 48 px apart, the last one
 * still inside the panel (its value row at y+18, the panel ends at 405). */
static inline void fc_status_pairs_y(bool first_wraps,int y[5]) {
    int i;
    y[0]=158;
    for (i=1;i<5;i++) y[i]=first_wraps?158+66+(i-1)*48:158+i*51;
}

/* The memory fsck.fat -n needs, in bytes: the larger of two FAT copies or
 * one FAT plus a 4-byte owner per cluster, then its files and directories
 * and a spare 12 MiB. Measured on a Mini Plus (239 GB card, 7.8 million
 * clusters, 253,537 files): 83 MB in RAM and 14 MB in swap, 97 MB in all,
 * where the old 16 MiB for files and directories said 88 (4.6.0-b3). The
 * number of files is not known before it runs: 48 MiB for them. */
#define FC_FSCK_FILES_MIB 48u
#define FC_FSCK_SPARE_MIB 12u
static inline unsigned long long fc_fsck_required(unsigned long long fat_bytes,
                                                  unsigned long long clusters) {
    unsigned long long two=fat_bytes*2u,owner=fat_bytes+4u*clusters;
    return (two>owner?two:owner)+(FC_FSCK_FILES_MIB+FC_FSCK_SPARE_MIB)*1048576ull;
}
/* What it can have, in bytes: the RAM free for it, and three quarters of
 * the free swap (Onion's 128 MB swap file). The check ran to its end on
 * that card using swap, while RAM alone (74 MB) refused it, on the cards
 * that most need it. No swap: RAM alone, as before. */
static inline unsigned long long fc_fsck_available(unsigned long long ram_kb,
                                                   unsigned long long swap_free_kb) {
    return (ram_kb+swap_free_kb/4u*3u)*1024ull;
}

/* In the checker's child, before exec: if memory still runs out (the
 * guard above is an estimate, the swap is shared), the kernel ends fsck.fat
 * first, not MainUI, keymon or the app. path: /proc/self/oom_score_adj. */
static inline bool fc_mark_oom_first(const char *path) {
    int fd=open(path,O_WRONLY|O_CLOEXEC);
    bool ok;
    if (fd<0) return false;
    ok=write(fd,"1000",4)==4;
    close(fd);
    return ok;
}

/* fsck.fat -n output, one line at a time. */
typedef enum { FC_LINE_BLANK=0, FC_LINE_ROUTINE, FC_LINE_MOUNT, FC_LINE_MINOR,
               FC_LINE_DAMAGE, FC_LINE_OTHER } FcLine;
typedef struct {
    bool mount, minor, damage, other;
    FcLine last; /* what an "Auto-correcting." line would belong to */
} FcFindings;
/* "Reclaimed 3 unused clusters (98304 bytes)." */
static inline bool fc_is_reclaimed(const char *p) {
    if (strncmp(p,"Reclaimed ",10) || !isdigit((unsigned char)p[10])) return false;
    for (p+=10;isdigit((unsigned char)*p);++p) {}
    return !strncmp(p," unused cluster",15) && strchr(p,'(')!=NULL;
}
/* fsck.fat's exit code from waitpid(): -1 unless it ended normally and its
 * status was really read (waitpid() failing with ECHILD leaves none, and
 * a zero status would pass for a clean check). */
static inline int fc_exit_code(bool exited,bool status_known,int wait_status) {
    if (!exited || !status_known) return -1;
    return WIFEXITED(wait_status)?WEXITSTATUS(wait_status):-1;
}
/* Classify without equating an exit code of 1 to corruption. Unrecognized
 * lines are FC_LINE_OTHER, never silently called healthy. */
static inline FcLine fc_line_kind(const char *p,FcLine last) {
    if (!*p) return FC_LINE_BLANK;
    if (fc_ifind(p,"Dirty bit is set") || fc_ifind(p,"removing dirty bit")) return FC_LINE_MOUNT;
    if (fc_is_reclaimed(p) || !strncmp(p,"Free cluster summary wrong (",28) ||
        !strncmp(p,"Free cluster summary uninitialized (",36)) return FC_LINE_MINOR;
    /* The checker's "what I would do" line belongs to the finding above it;
     * alone it is not a known finding. */
    if (!strcmp(p,"Auto-correcting.") || !strcmp(p,"Auto-setting."))
        return (last==FC_LINE_MOUNT || last==FC_LINE_MINOR)?last:FC_LINE_OTHER;
    if (!strncmp(p,"fsck.fat ",9) || !strncmp(p,"fsck.vfat ",10) ||
        !strncmp(p,"dosfsck ",8) ||
        !strcmp(p,"Leaving filesystem unchanged.") ||
        !strcmp(p,"Checking for unused clusters.") ||
        !strcmp(p,"Checking free cluster summary.") ||
        !strcmp(p,"Checking we can access the last sector of the filesystem") ||
        !strcmp(p,"Not automatically fixing this.") ||
        !strcmp(p,"There are differences between boot sector and its backup.") ||
        !strncmp(p,"This is mostly harmless. Differences:",34) ||
        (strstr(p," files, ") && strstr(p," clusters"))) return FC_LINE_ROUTINE;
    /* Explicitly reported read and cluster-chain problems are worth flagging,
     * but mounted checks still require offline confirmation. */
    if (fc_ifind(p,"cross-linked") || fc_ifind(p,"bad cluster") ||
        fc_ifind(p,"FATs differ") || fc_ifind(p,"unconnected cluster") ||
        fc_ifind(p,"read error") || fc_ifind(p,"cannot read") ||
        fc_ifind(p,"invalid cluster") || fc_ifind(p,"file size is") ||
        fc_ifind(p,"contains a free cluster") ||
        /* fsck.fat 4.2's own wording (cross-linked files end with
         * "share clusters."), from the binary in .tmp_update/bin */
        fc_ifind(p,"share clusters") || fc_ifind(p,"Circular cluster chain") ||
        fc_ifind(p,"out of range") || fc_ifind(p,"Start cluster beyond limit") ||
        fc_ifind(p,"Bad start cluster") || fc_ifind(p,"large number of bad entries") ||
        fc_ifind(p,"FATs appear to be corrupt") || fc_ifind(p,"is unreadable")) return FC_LINE_DAMAGE;
    return FC_LINE_OTHER;
}
/* Leading and trailing blanks do not count. */
static inline FcLine fc_feed(FcFindings *f,const char *raw) {
    char line[384];
    size_t n;
    FcLine kind;
    while (*raw && isspace((unsigned char)*raw)) ++raw;
    n=strlen(raw);
    while (n && isspace((unsigned char)raw[n-1])) --n;
    if (n>=sizeof(line)) {f->other=true;f->last=FC_LINE_OTHER;return FC_LINE_OTHER;}
    memcpy(line,raw,n);line[n]=0;
    kind=fc_line_kind(line,f->last);
    if (kind==FC_LINE_MOUNT) f->mount=true;
    else if (kind==FC_LINE_MINOR) f->minor=true;
    else if (kind==FC_LINE_DAMAGE) f->damage=true;
    else if (kind==FC_LINE_OTHER) f->other=true;
    f->last=kind;
    return kind;
}
/* A line the caller knows as routine (the boot backup's offset list). */
static inline void fc_feed_routine(FcFindings *f) { f->last=FC_LINE_ROUTINE; }

typedef enum { FC_RES_CANCELED=0, FC_RES_INCOMPLETE, FC_RES_UNAVAILABLE, FC_RES_ERRORS,
               FC_RES_BOOT_BACKUP, FC_RES_INCONCLUSIVE, FC_RES_MINOR, FC_RES_UNCLEAN,
               FC_RES_MOUNT_ONLY, FC_RES_CLEAN } FcResult;
/* Errors beat everything; an unknown line or a cut output beats the milder
 * verdicts; minor beats unclean (it says more). Exit code 1 alone is not an
 * error, and with nothing recognised it is not a clean result either. */
static inline FcResult fc_result(const FcFindings *f,bool canceled,int exit_code,
                                 bool truncated,bool backup_mount_only,
                                 bool backup_other,FcTri unclean) {
    if (canceled) return FC_RES_CANCELED;
    if (exit_code==2) return FC_RES_INCOMPLETE;
    if (exit_code!=0 && exit_code!=1) return FC_RES_UNAVAILABLE;
    if (f->damage) return FC_RES_ERRORS;
    if (backup_other) return FC_RES_BOOT_BACKUP;
    if (f->other || truncated) return FC_RES_INCONCLUSIVE;
    if (f->minor) return FC_RES_MINOR;
    if (f->mount || backup_mount_only)
        return unclean==FC_YES?FC_RES_UNCLEAN:FC_RES_MOUNT_ONLY;
    return exit_code==0?FC_RES_CLEAN:FC_RES_INCONCLUSIVE;
}
/* True for the results shown as a warning. */
static inline bool fc_result_warns(FcResult r) {
    return r!=FC_RES_CANCELED && r!=FC_RES_MOUNT_ONLY && r!=FC_RES_CLEAN;
}
/* The result screen's lines: a title and one or two rows, each within
 * FC_TEXT_COLUMNS (the screen's width in the bitmap font). */
#define FC_TEXT_COLUMNS 62
static inline void fc_result_text(FcResult r,FcTri unclean,const char **line1,
                                  const char **line2,const char **line3) {
    *line3=NULL;
    switch (r) {
    case FC_RES_CANCELED:
        *line1="CHECK CANCELED";*line2="NO REPAIR WRITES WERE MADE.";break;
    case FC_RES_INCOMPLETE:
        *line1="CHECK COULD NOT COMPLETE";*line2="CHECK FILESYSTEM OFFLINE ON A COMPUTER.";break;
    case FC_RES_UNAVAILABLE:
        *line1="CHECK UNAVAILABLE OR INCOMPLETE";*line2="SEE CHECKER DETAILS BELOW.";break;
    case FC_RES_ERRORS:
        *line1="FILESYSTEM ERRORS REPORTED";
        *line2="POTENTIAL STRUCTURAL OR I/O ERRORS. BACK UP AND CHECK OFFLINE.";break;
    case FC_RES_BOOT_BACKUP:
        *line1="BOOT SECTOR BACKUP DIFFERS";*line2="MAY BE HARMLESS; CONFIRM WHILE UNMOUNTED.";break;
    case FC_RES_MINOR:
        *line1="ONLY MINOR FILESYSTEM ISSUES REPORTED";
        *line2="UNUSED CLUSTERS OR A WRONG FREE-SPACE COUNT.";
        *line3="BACK UP IMPORTANT FILES AND CHECK THE CARD ON A COMPUTER.";break;
    case FC_RES_UNCLEAN:
        *line1="UNCLEAN SHUTDOWN DETECTED";
        *line2="THE CARD WAS NOT SHUT DOWN CLEANLY, OR NOT REPAIRED SINCE.";
        *line3="NO OTHER ISSUES REPORTED.";break;
    case FC_RES_MOUNT_ONLY:
        *line1="ONLY MOUNT-STATUS DIFFERENCES FOUND";
        *line2="NORMAL MOUNTED FILESYSTEM BEHAVIOR.";
        if (unclean==FC_UNKNOWN) *line3="PREVIOUS SHUTDOWN STATE UNKNOWN.";
        break;
    case FC_RES_CLEAN:
        *line1="NO ERRORS REPORTED";
        *line2="NO FILESYSTEM PROBLEMS REPORTED BY THE CHECKER.";break;
    default:
        *line1="MOUNTED-CARD RESULT IS INCONCLUSIVE";
        *line2="UNRECOGNIZED FINDINGS REQUIRE OFFLINE VERIFICATION.";break;
    }
}
#endif
