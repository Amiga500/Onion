/**
 * @file test_pm_installed.c
 * @brief Package Manager: which apps are installed, and the summary's scroll
 *
 * checkAppInstalled() (fileActions.h) and summaryScrollBy() (summary.h), cut
 * from the sources, on a small card in /tmp.
 *
 * Build and run: make -f Makefile.unit test_pm_installed
 */

#include "onion_test.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "utils/file.h"

typedef struct {
    int h;
} SDL_Surface;
static SDL_Surface summary;
static SDL_Surface *surfaceSummary = &summary;
static int summaryScrollY = 0;
#define PM_SUMMARY_H 300

#ifdef PM_FNS /* not given to the dependency listing (-MM) */
#include PM_FNS
#endif

#define DIR_T "/tmp/onion_test_pm_installed"

static void sh(const char *cmd)
{
    if (system(cmd) != 0)
        fprintf(stderr, "failed: %s\n", cmd);
}

static void setup(void)
{
    sh("rm -rf " DIR_T " && mkdir -p " DIR_T "/pkg/App/Gallery " DIR_T "/pkg/Media/Pictures " DIR_T "/pkg/Icons/x "
       DIR_T "/sd/App/Gallery " DIR_T "/sd/Media/Pictures");
    sh("cd " DIR_T " && : > pkg/App/Gallery/launch.sh && : > pkg/Media/Pictures/sample.png && : > pkg/Icons/x/a.png");
}

static bool installed(bool complete)
{
    return checkAppInstalled(DIR_T "/pkg", strlen(DIR_T "/pkg"), 0, complete);
}

TEST(a_deleted_sample_does_not_uninstall_the_app)
{
    setup();
    ASSERT_FALSE(installed(false));
    sh(": > " DIR_T "/sd/App/Gallery/launch.sh");
    ASSERT_TRUE(installed(false));
    ASSERT_TRUE(installed(true));
    sh("rm " DIR_T "/sd/App/Gallery/launch.sh; : > " DIR_T "/sd/Media/Pictures/sample.png");
    ASSERT_FALSE(installed(false));
    sh("rm -rf " DIR_T);
}

TEST(a_short_summary_does_not_scroll)
{
    summary.h = 120;
    ASSERT_FALSE(summaryScrollBy(20));
    ASSERT_EQ(summaryScrollY, 0);
    ASSERT_FALSE(summaryScrollBy(-20));
    ASSERT_EQ(summaryScrollY, 0);
    summary.h = 330;
    ASSERT_TRUE(summaryScrollBy(20));
    ASSERT_TRUE(summaryScrollBy(20));
    ASSERT_EQ(summaryScrollY, 30);
    ASSERT_FALSE(summaryScrollBy(20));
    ASSERT_TRUE(summaryScrollBy(-20));
    ASSERT_TRUE(summaryScrollBy(-20));
    ASSERT_EQ(summaryScrollY, 0);
}

int main(void)
{
    printf("\n=== Package Manager: installed apps Tests ===\n\n");
    RUN_TEST(a_deleted_sample_does_not_uninstall_the_app);
    RUN_TEST(a_short_summary_does_not_scroll);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
