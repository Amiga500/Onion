/**
 * @file test_sdcarddoctor_fat.c
 * @brief SD Card Doctor: how the Live FAT Check's output, the dirty bit and
 *        the kernel's mount notice are read (src/sdcarddoctor/fat_classify.h).
 *
 * The fsck.fat -n output is a real one, from a mounted card on the device.
 */
#include <signal.h>
#include <stdlib.h>

#include "../src/sdcarddoctor/fat_classify.h"
#include "../src/sdcarddoctor/test_file.h"
#include "../src/sdcarddoctor/scan_verdict.h"
#include "onion_test.h"

/* fsck.fat -n on the mounted card, exit code 1 */
static const char *REAL_OUTPUT =
    "fsck.fat 4.2+git (2021-01-31)\n"
    "Reclaimed 3 unused clusters (98304 bytes).\n"
    "Dirty bit is set. Fs was not properly unmounted and some data may be corrupt.\n"
    " Automatically removing dirty bit.\n"
    "Free cluster summary wrong (3312757 vs. really 3312760)\n"
    "  Auto-correcting.\n"
    "\n"
    "Leaving filesystem unchanged.\n"
    "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";

static const char *DIRTY_ONLY =
    "fsck.fat 4.2+git (2021-01-31)\n"
    "Dirty bit is set. Fs was not properly unmounted and some data may be corrupt.\n"
    " Automatically removing dirty bit.\n"
    "\n"
    "Leaving filesystem unchanged.\n"
    "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";

static const char *CLEAN_OUTPUT =
    "fsck.fat 4.2+git (2021-01-31)\n"
    "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";

/* Lines one at a time, as the app gets them from the checker's pipe. */
static FcFindings feed_all(const char *out)
{
    FcFindings f;
    char line[512];
    memset(&f, 0, sizeof(f));
    while (*out) {
        const char *nl = strchr(out, '\n');
        size_t n = nl ? (size_t)(nl - out) : strlen(out);
        memcpy(line, out, n);
        line[n] = 0;
        fc_feed(&f, line);
        if (!nl)
            break;
        out = nl + 1;
    }
    return f;
}

static FcResult result_of(const char *out, int exit_code, FcTri unclean)
{
    FcFindings f = feed_all(out);
    return fc_result(&f, false, exit_code, false, false, false, unclean);
}

static const char *title_of(FcResult r, FcTri unclean)
{
    const char *l1, *l2, *l3;
    fc_result_text(r, unclean, &l1, &l2, &l3);
    return l1;
}

TEST(real_output_is_only_minor)
{
    FcFindings f = feed_all(REAL_OUTPUT);
    ASSERT_TRUE(f.minor);
    ASSERT_TRUE(f.mount);
    ASSERT_FALSE(f.other);
    ASSERT_FALSE(f.damage);
    ASSERT_EQ(result_of(REAL_OUTPUT, 1, FC_NO), FC_RES_MINOR);
    ASSERT_EQ(result_of(REAL_OUTPUT, 1, FC_UNKNOWN), FC_RES_MINOR);
    ASSERT_STREQ(title_of(FC_RES_MINOR, FC_NO), "ONLY MINOR FILESYSTEM ISSUES REPORTED");
}

TEST(real_output_with_unclean_boot_is_still_minor)
{
    ASSERT_EQ(result_of(REAL_OUTPUT, 1, FC_YES), FC_RES_MINOR);
}

TEST(dirty_bit_lines_and_unclean_boot)
{
    ASSERT_EQ(result_of(DIRTY_ONLY, 1, FC_YES), FC_RES_UNCLEAN);
    ASSERT_EQ(result_of(DIRTY_ONLY, 0, FC_YES), FC_RES_UNCLEAN);
    ASSERT_STREQ(title_of(FC_RES_UNCLEAN, FC_YES), "UNCLEAN SHUTDOWN DETECTED");
}

TEST(dirty_bit_lines_without_unclean_boot)
{
    const char *l1, *l2, *l3;
    ASSERT_EQ(result_of(DIRTY_ONLY, 1, FC_NO), FC_RES_MOUNT_ONLY);
    ASSERT_STREQ(title_of(FC_RES_MOUNT_ONLY, FC_NO), "ONLY MOUNT-STATUS DIFFERENCES FOUND");
    /* unknown is not "yes", and the screen does not call it clean */
    ASSERT_EQ(result_of(DIRTY_ONLY, 1, FC_UNKNOWN), FC_RES_MOUNT_ONLY);
    fc_result_text(FC_RES_MOUNT_ONLY, FC_NO, &l1, &l2, &l3);
    ASSERT_TRUE(l3 == NULL);
    fc_result_text(FC_RES_MOUNT_ONLY, FC_UNKNOWN, &l1, &l2, &l3);
    ASSERT_TRUE(l3 != NULL);
    ASSERT_STREQ(l3, "PREVIOUS SHUTDOWN STATE UNKNOWN.");
}

TEST(clean_output_is_no_errors)
{
    ASSERT_EQ(result_of(CLEAN_OUTPUT, 0, FC_NO), FC_RES_CLEAN);
    ASSERT_EQ(result_of(CLEAN_OUTPUT, 0, FC_UNKNOWN), FC_RES_CLEAN);
    ASSERT_STREQ(title_of(FC_RES_CLEAN, FC_NO), "NO ERRORS REPORTED");
    /* exit code 1 with nothing recognised is not a clean result */
    ASSERT_EQ(result_of(CLEAN_OUTPUT, 1, FC_NO), FC_RES_INCONCLUSIVE);
}

TEST(unknown_line_is_inconclusive)
{
    const char *out =
        "fsck.fat 4.2+git (2021-01-31)\n"
        "Something this app has never seen.\n"
        "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";
    char with_minor[1024];
    ASSERT_EQ(result_of(out, 1, FC_NO), FC_RES_INCONCLUSIVE);
    ASSERT_EQ(result_of(out, 0, FC_NO), FC_RES_INCONCLUSIVE);
    ASSERT_STREQ(title_of(FC_RES_INCONCLUSIVE, FC_NO), "MOUNTED-CARD RESULT IS INCONCLUSIVE");
    /* an unknown line next to minor findings: not "only minor" */
    snprintf(with_minor, sizeof(with_minor), "%sSomething this app has never seen.\n", REAL_OUTPUT);
    ASSERT_EQ(result_of(with_minor, 1, FC_NO), FC_RES_INCONCLUSIVE);
}

TEST(cross_linked_line_is_errors)
{
    const char *out =
        "fsck.fat 4.2+git (2021-01-31)\n"
        "/Roms/GBA/a.gba and /Roms/GBA/b.gba share clusters: cross-linked\n"
        "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";
    char with_all[1024];
    ASSERT_EQ(result_of(out, 1, FC_NO), FC_RES_ERRORS);
    ASSERT_STREQ(title_of(FC_RES_ERRORS, FC_NO), "FILESYSTEM ERRORS REPORTED");
    /* errors beat minor findings, an unclean boot and unknown lines */
    snprintf(with_all, sizeof(with_all), "%sWhat is this?\n%s", REAL_OUTPUT, out);
    ASSERT_EQ(result_of(with_all, 1, FC_YES), FC_RES_ERRORS);
}

TEST(real_damage_messages_are_errors)
{
    /* What the fsck.fat 4.2 in .tmp_update/bin prints for structural
     * damage with -n (its own strings): cross-linked files come as three
     * lines ("a", "  and", "b", "  share clusters."). Each one alone must
     * give FILESYSTEM ERRORS, not an inconclusive result. */
    static const char *damage[] = {
        "/Roms/GBA/a.gba\n  and\n/Roms/GBA/b.gba\n  share clusters.\n",
        "/Roms/GBA/a.gba\n  Circular cluster chain. Truncating to 12 clusters.\n",
        "Cluster 77 out of range (8000000 > 7821409). Setting to EOF.\n",
        "/Roms/GBA/a.gba\n  Start cluster beyond limit (8000000 > 7821409). Truncating file.\n",
        "/Roms/GBA/a.gba\n  Bad start cluster 1. Truncating file.\n",
        "/Roms/GBA\n  Has a large number of bad entries. (40/64)\n",
        "Both FATs appear to be corrupt. Giving up. Run fsck.fat with non-zero -F option.\n",
        "/Roms/GBA/a.gba\n  Cluster 5 (6) is unreadable. Skipping it.\n",
    };
    for (size_t i = 0; i < sizeof(damage) / sizeof(damage[0]); i++) {
        char out[512];
        snprintf(out, sizeof(out), "fsck.fat 4.2+git (2021-01-31)\n%s"
                 "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n", damage[i]);
        ASSERT_EQ(result_of(out, 1, FC_NO), FC_RES_ERRORS);
    }
}

TEST(lost_child_status_is_not_a_clean_exit)
{
    /* waitpid() failing with ECHILD leaves no status: the check must not
     * read as exit code 0 (a clean or mount-only result). */
    ASSERT_EQ(fc_exit_code(true, false, 0), -1);
    ASSERT_EQ(fc_exit_code(false, false, 0), -1);
    ASSERT_EQ(fc_exit_code(true, true, 0), 0);
    ASSERT_EQ(fc_exit_code(true, true, 1 << 8), 1);
    ASSERT_EQ(fc_exit_code(true, true, SIGKILL), -1);
    ASSERT_EQ(result_of(DIRTY_ONLY, fc_exit_code(true, false, 0), FC_NO), FC_RES_UNAVAILABLE);
}

TEST(leftover_write_test_files_are_recognised)
{
    /* What the speed test creates: .sdcarddoctor-test-<pid>-<ticks>-<n>.tmp */
    ASSERT_TRUE(sd_test_name_ours(".sdcarddoctor-test-1234-567890-0.tmp"));
    ASSERT_TRUE(sd_test_name_ours(".sdcarddoctor-test-1-2-31.tmp"));
    /* anything else is left alone */
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-.tmp"));
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-1234-567890.tmp"));
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-1234-567890-0.tmp.bak"));
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-12a4-567890-0.tmp"));
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-1234-567890-0-1.tmp"));
    ASSERT_FALSE(sd_test_name_ours("sdcarddoctor-test-1234-567890-0.tmp"));
    ASSERT_FALSE(sd_test_name_ours(".sdcarddoctor-test-1234-567890-0"));
    ASSERT_FALSE(sd_test_name_ours("Roms"));
    ASSERT_FALSE(sd_test_name_ours(""));
}

TEST(failed_test_file_removal_is_not_called_cleaned)
{
    char msg[64];
    sd_speed_end_message(msg, sizeof(msg), "WRITE FAILED", true);
    ASSERT_STREQ(msg, "WRITE FAILED - FILE CLEANED");
    /* the card went read-only: the file is still there */
    sd_speed_end_message(msg, sizeof(msg), "WRITE FAILED", false);
    ASSERT_STREQ(msg, "WRITE FAILED - FILE NOT REMOVED");
    sd_speed_end_message(msg, sizeof(msg), "FLUSH FAILED", false);
    ASSERT_STREQ(msg, "FLUSH FAILED - FILE NOT REMOVED");
}

TEST(scan_with_unread_folders_does_not_say_no_errors)
{
    const char *l1, *l2;
    sd_scan_findings(0, 0, &l1, &l2);
    ASSERT_STREQ(l1, "NO READ ERRORS");
    ASSERT_STREQ(l2, "OBSERVED");
    /* folders deeper than the scan goes, or paths too long: not read */
    sd_scan_findings(0, 3, &l1, &l2);
    ASSERT_STREQ(l1, "SOME FOLDERS");
    ASSERT_STREQ(l2, "NOT READ");
    /* an error is still the first thing said */
    sd_scan_findings(2, 3, &l1, &l2);
    ASSERT_STREQ(l1, "FIRST ERROR FILE");
}

TEST(auto_correcting_alone_is_not_minor)
{
    const char *alone =
        "fsck.fat 4.2+git (2021-01-31)\n"
        "  Auto-correcting.\n"
        "/dev/mmcblk0p1: 253517 files, 4508647/7821407 clusters\n";
    /* a blank or routine line in between: no longer "the line above" */
    const char *apart =
        "Free cluster summary wrong (3312757 vs. really 3312760)\n"
        "Leaving filesystem unchanged.\n"
        "  Auto-correcting.\n";
    FcFindings f = feed_all(alone);
    ASSERT_FALSE(f.minor);
    ASSERT_TRUE(f.other);
    ASSERT_EQ(result_of(alone, 1, FC_NO), FC_RES_INCONCLUSIVE);
    ASSERT_EQ(result_of(apart, 1, FC_NO), FC_RES_INCONCLUSIVE);
    ASSERT_EQ(fc_line_kind("Auto-correcting.", FC_LINE_MINOR), FC_LINE_MINOR);
    ASSERT_EQ(fc_line_kind("Auto-correcting.", FC_LINE_MOUNT), FC_LINE_MOUNT);
    ASSERT_EQ(fc_line_kind("Auto-correcting.", FC_LINE_ROUTINE), FC_LINE_OTHER);
    ASSERT_EQ(fc_line_kind("Auto-correcting.", FC_LINE_DAMAGE), FC_LINE_OTHER);
    ASSERT_EQ(fc_line_kind("Auto-correcting.", FC_LINE_BLANK), FC_LINE_OTHER);
}

TEST(minor_lines_recognised)
{
    ASSERT_EQ(fc_line_kind("Reclaimed 3 unused clusters (98304 bytes).", FC_LINE_BLANK), FC_LINE_MINOR);
    ASSERT_EQ(fc_line_kind("Reclaimed 1 unused cluster (32768 bytes).", FC_LINE_BLANK), FC_LINE_MINOR);
    ASSERT_EQ(fc_line_kind("Free cluster summary wrong (3312757 vs. really 3312760)", FC_LINE_BLANK), FC_LINE_MINOR);
    ASSERT_EQ(fc_line_kind("Free cluster summary uninitialized (should be 3312760)", FC_LINE_BLANK), FC_LINE_MINOR);
    /* not the same messages */
    ASSERT_EQ(fc_line_kind("Reclaimed unused clusters", FC_LINE_BLANK), FC_LINE_OTHER);
    ASSERT_EQ(fc_line_kind("Reclaimed 3 files", FC_LINE_BLANK), FC_LINE_OTHER);
    ASSERT_EQ(fc_line_kind("Free cluster summary", FC_LINE_BLANK), FC_LINE_OTHER);
    ASSERT_EQ(fc_line_kind("Dirty bit is set. Fs was not properly unmounted and some data may be corrupt.", FC_LINE_BLANK), FC_LINE_MOUNT);
    ASSERT_EQ(fc_line_kind("Leaving filesystem unchanged.", FC_LINE_BLANK), FC_LINE_ROUTINE);
}

TEST(other_result_cases_kept)
{
    FcFindings f = feed_all(REAL_OUTPUT);
    FcFindings none;
    memset(&none, 0, sizeof(none));
    ASSERT_EQ(fc_result(&f, true, 1, false, false, false, FC_YES), FC_RES_CANCELED);
    ASSERT_EQ(fc_result(&f, false, 2, false, false, false, FC_YES), FC_RES_INCOMPLETE);
    ASSERT_EQ(fc_result(&f, false, 127, false, false, false, FC_YES), FC_RES_UNAVAILABLE);
    ASSERT_EQ(fc_result(&f, false, -1, false, false, false, FC_YES), FC_RES_UNAVAILABLE);
    ASSERT_EQ(fc_result(&f, false, 1, false, false, true, FC_YES), FC_RES_BOOT_BACKUP);
    /* cut output: the rest could hold anything */
    ASSERT_EQ(fc_result(&f, false, 1, true, false, false, FC_NO), FC_RES_INCONCLUSIVE);
    /* the boot backup differing at the dirty bit only is a mount-status line */
    ASSERT_EQ(fc_result(&none, false, 1, false, true, false, FC_NO), FC_RES_MOUNT_ONLY);
    ASSERT_EQ(fc_result(&none, false, 1, false, true, false, FC_YES), FC_RES_UNCLEAN);
    ASSERT_STREQ(title_of(FC_RES_CANCELED, FC_NO), "CHECK CANCELED");
    ASSERT_STREQ(title_of(FC_RES_INCOMPLETE, FC_NO), "CHECK COULD NOT COMPLETE");
    ASSERT_STREQ(title_of(FC_RES_UNAVAILABLE, FC_NO), "CHECK UNAVAILABLE OR INCOMPLETE");
    ASSERT_STREQ(title_of(FC_RES_BOOT_BACKUP, FC_NO), "BOOT SECTOR BACKUP DIFFERS");
}

TEST(result_lines_fit_the_screen)
{
    int r, t;
    for (r = FC_RES_CANCELED; r <= FC_RES_CLEAN; r++)
        for (t = FC_UNKNOWN; t <= FC_YES; t++) {
            const char *l1, *l2, *l3;
            fc_result_text((FcResult)r, (FcTri)t, &l1, &l2, &l3);
            ASSERT_TRUE(strlen(l1) <= FC_TEXT_COLUMNS);
            ASSERT_TRUE(strlen(l2) <= FC_TEXT_COLUMNS);
            ASSERT_TRUE(!l3 || strlen(l3) <= FC_TEXT_COLUMNS);
        }
}

TEST(dmesg_matches_the_mounted_partition_only)
{
    const char *line0 = "<6>[    3.412345] FAT-fs (mmcblk0p1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.";
    const char *line1 = "<6>[    3.412345] FAT-fs (mmcblk1p1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.";
    const char *line10 = "FAT-fs (mmcblk0p10): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.";
    const char *other = "FAT-fs (mmcblk0p1): error, invalid access to FAT (entry 0x0)";
    const char *log =
        "<6>[    0.000000] Booting Linux on physical CPU 0x0\n"
        "<6>[    3.100000] mmcblk0: mmc0:aaaa SD32G 29.7 GiB\n"
        "<6>[    3.412345] FAT-fs (mmcblk1p1): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.\n"
        "<6>[    9.000000] random: crng init done\n";
    char both[1024];
    ASSERT_TRUE(fc_dmesg_line_unclean(line0, "mmcblk0p1"));
    ASSERT_FALSE(fc_dmesg_line_unclean(line1, "mmcblk0p1"));
    ASSERT_TRUE(fc_dmesg_line_unclean(line1, "mmcblk1p1"));
    ASSERT_FALSE(fc_dmesg_line_unclean(line10, "mmcblk0p1"));
    ASSERT_FALSE(fc_dmesg_line_unclean(other, "mmcblk0p1"));
    ASSERT_FALSE(fc_dmesg_line_unclean(line0, ""));
    ASSERT_FALSE(fc_dmesg_line_unclean(line0, NULL));
    ASSERT_FALSE(fc_dmesg_unclean(log, "mmcblk0p1"));
    ASSERT_TRUE(fc_dmesg_unclean(log, "mmcblk1p1"));
    ASSERT_FALSE(fc_dmesg_unclean("", "mmcblk0p1"));
    snprintf(both, sizeof(both), "%s%s", log, line0); /* last line, no newline */
    ASSERT_TRUE(fc_dmesg_unclean(both, "mmcblk0p1"));
    ASSERT_STREQ(fc_devname("/dev/mmcblk0p1"), "mmcblk0p1");
    ASSERT_STREQ(fc_devname("mmcblk0p1"), "mmcblk0p1");
    ASSERT_STREQ(fc_devname(""), "");
    ASSERT_TRUE(fc_dmesg_line_unclean(line0, fc_devname("/dev/mmcblk0p1")));
}

TEST(boot_marker)
{
    ASSERT_EQ(fc_marker_parse("1"), FC_YES);
    ASSERT_EQ(fc_marker_parse("1\n"), FC_YES);
    ASSERT_EQ(fc_marker_parse("0"), FC_NO);
    ASSERT_EQ(fc_marker_parse("0\n"), FC_NO);
    ASSERT_EQ(fc_marker_parse("yes"), FC_UNKNOWN);
    ASSERT_EQ(fc_marker_parse("10"), FC_UNKNOWN);
    ASSERT_EQ(fc_marker_parse("1 0"), FC_UNKNOWN);
    ASSERT_EQ(fc_marker_parse(""), FC_UNKNOWN);
    ASSERT_EQ(fc_marker_parse("\n"), FC_UNKNOWN);
    ASSERT_EQ(fc_marker_parse(NULL), FC_UNKNOWN); /* no file */
}

TEST(unclean_state_never_assumes_clean)
{
    /* the kernel's notice wins over the marker */
    ASSERT_EQ(fc_unclean_state(true, FC_UNKNOWN), FC_YES);
    ASSERT_EQ(fc_unclean_state(true, FC_NO), FC_YES);
    ASSERT_EQ(fc_unclean_state(false, FC_YES), FC_YES);
    ASSERT_EQ(fc_unclean_state(false, FC_NO), FC_NO);
    /* no notice in the log and no marker: unknown, not "no" */
    ASSERT_EQ(fc_unclean_state(false, FC_UNKNOWN), FC_UNKNOWN);
}

/* value column of the status page: 18 columns, two rows, whole words */
static int wrapped_rows(const char *s)
{
    int rows = 1, len = 0;
    while (*s) {
        int w = (int)strcspn(s, " ");
        if (w > 18)
            return 99;
        if (len && len + 1 + w > 18) {
            rows++;
            len = 0;
        }
        len += (len ? 1 : 0) + w;
        s += w;
        while (*s == ' ')
            s++;
    }
    return rows;
}

TEST(fat_status_table)
{
    int s;
    ASSERT_EQ(fc_fat_status(true, FC_YES), FC_ST_NOT_CLEAN);
    ASSERT_EQ(fc_fat_status(true, FC_NO), FC_ST_IN_USE);
    ASSERT_EQ(fc_fat_status(true, FC_UNKNOWN), FC_ST_UNKNOWN);
    ASSERT_EQ(fc_fat_status(false, FC_YES), FC_ST_NO_FLAG);
    ASSERT_EQ(fc_fat_status(false, FC_NO), FC_ST_NO_FLAG);
    ASSERT_EQ(fc_fat_status(false, FC_UNKNOWN), FC_ST_NO_FLAG);
    ASSERT_STREQ(fc_fat_status_label(FC_ST_NOT_CLEAN), "NOT UNMOUNTED CLEANLY");
    ASSERT_STREQ(fc_fat_status_label(FC_ST_IN_USE), "CARD IN USE");
    ASSERT_STREQ(fc_fat_status_label(FC_ST_NO_FLAG), "NO DIRTY FLAG");
    ASSERT_STREQ(fc_fat_status_label(FC_ST_UNKNOWN), "UNKNOWN");
    ASSERT_TRUE(strstr(fc_fat_status_hint(FC_ST_NOT_CLEAN), "OR NOT REPAIRED SINCE") != NULL);
    /* CARD IN USE says nothing about the previous shutdown */
    ASSERT_TRUE(strstr(fc_fat_status_hint(FC_ST_IN_USE), "CLEAN") == NULL);
    for (s = FC_ST_UNKNOWN; s <= FC_ST_NOT_CLEAN; s++)
        ASSERT_TRUE(wrapped_rows(fc_fat_status_label((FcStatus)s)) <= 2);
}

/* main() is not reachable from here: its source is read instead. */
static char *app_source(void)
{
    FILE *f = fopen("../src/sdcarddoctor/sdcarddoctor.c", "rb");
    char *buf = NULL;
    long size;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (buf = malloc((size_t)size + 1)) != NULL) {
        size_t got = fread(buf, 1, (size_t)size, f);
        buf[got] = 0;
    }
    fclose(f);
    return buf;
}

TEST(open_arguments)
{
    char *src = app_source();
    const char *check, *status, *a_key;
    ASSERT_TRUE(src != NULL);
    if (!src)
        return;
    status = strstr(src, "strcmp(argv[1],\"--fat-status\")==0");
    check = strstr(src, "strcmp(argv[1],\"--fat-check\")==0) {\n        page=PAGE_FAT_CHECK_WARN;main_selected=4;repair_selected=1;");
    ASSERT_TRUE(status != NULL);
    /* --fat-check opens the question, it does not start the check */
    ASSERT_TRUE(check != NULL);
    /* the check starts from the question's A only */
    a_key = strstr(src, "    case PAGE_FAT_CHECK_WARN:\n        begin_fatcheck();break;");
    ASSERT_TRUE(a_key != NULL);
    ASSERT_TRUE(strstr(src, "begin_fatcheck()") != NULL);
    {
        int calls = 0;
        const char *p = src;
        while ((p = strstr(p, "begin_fatcheck();")) != NULL) {
            calls++;
            p++;
        }
        ASSERT_EQ(calls, 1);
    }
    /* B on the question: back to the repair menu */
    ASSERT_TRUE(strstr(src, "case PAGE_CARD_ID:case PAGE_FAT_CHECK_WARN:case PAGE_FAT_CHECK_RESULT:page=PAGE_REPAIR_MENU;break;") != NULL);
    /* the state is read without a scan, on both ways in */
    ASSERT_TRUE(strstr(src, "{inspect_fat32();inspect_unclean_boot();page=PAGE_FAT_STATUS;}") != NULL);
    ASSERT_TRUE(strstr(src, "memset(&fatcheck,0,sizeof(fatcheck));\n    inspect_unclean_boot();") != NULL);
    ASSERT_TRUE(strstr(src, "\"FAT[1] CLEAN BIT\"") != NULL);
    ASSERT_TRUE(strstr(src, "FAT CLEAN FLAG") == NULL);
    ASSERT_TRUE(strstr(src, "v0.6.3") == NULL);
    free(src);
}

/* A value on two rows (NOT UNMOUNTED CLEANLY) touched the next label on the
 * Plus: 18 px label + two 18 px rows must fit before the next pair, and the
 * last pair's value must end inside the panel (bottom 405). */
TEST(status_pairs_leave_room_for_two_rows)
{
    int y[5], i;
    fc_status_pairs_y(true, y);
    ASSERT_TRUE(y[1] - y[0] >= 18 * 3 + 10);
    for (i = 2; i < 5; i++)
        ASSERT_TRUE(y[i] - y[i - 1] >= 18 * 2 + 10);
    ASSERT_TRUE(y[4] + 18 + 16 <= 405);
    ASSERT_TRUE(strlen(fc_fat_status_label(FC_ST_NOT_CLEAN)) > 18);
    // one row each: the old places
    fc_status_pairs_y(false, y);
    for (i = 0; i < 5; i++)
        ASSERT_EQ(y[i], 158 + i * 51);
}

/* Mini Plus, 239 GB card: 7,821,407 clusters, 61,105 sectors per FAT
 * (512 B). fsck.fat -n ran to its end with 83 MB in RAM and 14 MB in swap;
 * the app had 74 MB of RAM and 128 MB of swap, and refused it. */
TEST(fsck_memory_on_the_mini_plus_card)
{
    unsigned long long fat = 61105ull * 512u, clusters = 7821407ull;
    unsigned long long need = fc_fsck_required(fat, clusters);
    ASSERT_TRUE(need >= (83ull + 14ull) * 1024u * 1024u);
    ASSERT_TRUE(fc_fsck_available(74ull * 1024u, 131016ull) >= need);
    // without swap, RAM alone: still refused there
    ASSERT_TRUE(fc_fsck_available(74ull * 1024u, 0) < need);
    ASSERT_EQ(fc_fsck_available(1000, 0), 1000ull * 1024u);
}

/* If memory still runs out, the kernel ends fsck.fat first: its child
 * writes 1000 to its own oom_score_adj before exec. */
TEST(fsck_is_the_first_to_go_without_memory)
{
    char path[] = "/tmp/sdd_oom_XXXXXX", got[8] = {0}, src[200000];
    int fd = mkstemp(path);
    FILE *f;
    size_t n;
    const char *mark, *exec;
    ASSERT_TRUE(fd >= 0);
    close(fd);
    ASSERT_TRUE(fc_mark_oom_first(path));
    f = fopen(path, "r");
    ASSERT_TRUE(f != NULL);
    n = fread(got, 1, sizeof(got) - 1, f);
    fclose(f);
    unlink(path);
    ASSERT_EQ((int)n, 4);
    ASSERT_STREQ(got, "1000");
    ASSERT_FALSE(fc_mark_oom_first("/nonexistent/oom_score_adj"));
    // the child does it, before it becomes fsck.fat
    f = fopen("../src/sdcarddoctor/sdcarddoctor.c", "r");
    ASSERT_TRUE(f != NULL);
    n = fread(src, 1, sizeof(src) - 1, f);
    fclose(f);
    src[n] = 0;
    mark = strstr(src, "fc_mark_oom_first(\"/proc/self/oom_score_adj\")");
    exec = strstr(src, "execl(binary,binary,\"-n\"");
    ASSERT_TRUE(mark != NULL && exec != NULL && mark < exec);
}

int main(void)
{
    RUN_TEST(real_output_is_only_minor);
    RUN_TEST(real_output_with_unclean_boot_is_still_minor);
    RUN_TEST(dirty_bit_lines_and_unclean_boot);
    RUN_TEST(dirty_bit_lines_without_unclean_boot);
    RUN_TEST(clean_output_is_no_errors);
    RUN_TEST(unknown_line_is_inconclusive);
    RUN_TEST(cross_linked_line_is_errors);
    RUN_TEST(real_damage_messages_are_errors);
    RUN_TEST(lost_child_status_is_not_a_clean_exit);
    RUN_TEST(leftover_write_test_files_are_recognised);
    RUN_TEST(failed_test_file_removal_is_not_called_cleaned);
    RUN_TEST(scan_with_unread_folders_does_not_say_no_errors);
    RUN_TEST(auto_correcting_alone_is_not_minor);
    RUN_TEST(minor_lines_recognised);
    RUN_TEST(other_result_cases_kept);
    RUN_TEST(result_lines_fit_the_screen);
    RUN_TEST(dmesg_matches_the_mounted_partition_only);
    RUN_TEST(boot_marker);
    RUN_TEST(unclean_state_never_assumes_clean);
    RUN_TEST(fat_status_table);
    RUN_TEST(open_arguments);
    RUN_TEST(status_pairs_leave_room_for_two_rows);
    RUN_TEST(fsck_memory_on_the_mini_plus_card);
    RUN_TEST(fsck_is_the_first_to_go_without_memory);
    TEST_REPORT();
    return test_failures;
}
