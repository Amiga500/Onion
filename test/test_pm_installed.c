/**
 * @file test_pm_installed.c
 * @brief Package Manager: which apps are installed, and the summary's scroll
 *
 * checkAppInstalled() and appUninstall() (fileActions.h) and summaryScrollBy() (summary.h), cut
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

// The real uninstall.sh of PCSX standalone, then the files that are also in
// the package, as applyChanges() does
#define PCSX "/RApp/PCSX-ReARMed"
static void pcsx_setup(void)
{
    sh("rm -rf " DIR_T " && mkdir -p " DIR_T "/pkg" PCSX "/.pcsx/memcards " DIR_T "/pkg" PCSX "/lib " DIR_T "/sd/Roms/PS");
    sh("cd " DIR_T "/pkg" PCSX " && for f in pcsx config.json lib/a.so .pcsx/pcsx.cfg .pcsx/memcards/card1.mcd "
       ".pcsx/memcards/card2.mcd; do echo new > $f; done; cp -r " DIR_T "/pkg/RApp " DIR_T "/sd/");
}
static void pcsx_remove(void)
{
    sh("sed 's#/mnt/SDCARD#" DIR_T "/sd#g' '../static/packages/RApp/Sony - PlayStation (PCSX standalone)" PCSX
       "/uninstall.sh' > " DIR_T "/un.sh && cd " DIR_T "/pkg" PCSX " && sh " DIR_T "/un.sh");
    appUninstall(DIR_T "/pkg", strlen(DIR_T "/pkg"));
}

TEST(removing_pcsx_keeps_its_saves)
{
    pcsx_setup();
    ASSERT_TRUE(installed(true));
    sh("cd " DIR_T "/sd" PCSX "/.pcsx && echo mine > memcards/card1.mcd && mkdir sstates cheats && echo mine > sstates/a.000");
    pcsx_remove();
    ASSERT_EQ(system("cd " DIR_T "/sd" PCSX "/.pcsx && [ $(cat memcards/card1.mcd) = mine ] && [ $(cat sstates/a.000) = mine ]"), 0);
    // the rest goes, and what stays does not make it installed
    ASSERT_EQ(system("[ $(find " DIR_T "/sd" PCSX " -type f | wc -l) = 3 ] && [ $(ls -A " DIR_T "/sd" PCSX "/.pcsx | wc -l) = 2 ]"), 0);
    ASSERT_FALSE(installed(false));
    ASSERT_FALSE(installed(true));
    sh("rm -rf " DIR_T);
}

TEST(removing_pcsx_without_saves_leaves_nothing)
{
    pcsx_setup();
    sh("rm -r " DIR_T "/sd" PCSX "/.pcsx/memcards");
    ASSERT_TRUE(installed(false));
    pcsx_remove();
    ASSERT_FALSE(exists(DIR_T "/sd" PCSX));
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
    RUN_TEST(removing_pcsx_keeps_its_saves);
    RUN_TEST(removing_pcsx_without_saves_leaves_nothing);
    RUN_TEST(a_short_summary_does_not_scroll);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
