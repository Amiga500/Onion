/**
 * @file test_pm_only.c
 * @brief Package Manager: the packages an update with the changed files only
 * copies again (pm_only.h), with the real applyAllChanges() (apply.h), its
 * drawing and its commands stood in for.
 *
 * Build and run: make -f Makefile.unit test_pm_only
 */

#include "onion_test.h"

#include <libgen.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/packageManager/pacman_state.h"
#include "../src/packageManager/pm_copy_failed.h"
#include "../src/packageManager/pm_only.h"

#define FILE_T "/tmp/onion_test_pm_only"

typedef struct {
    int x, y, w, h;
} SDL_Rect;
typedef struct {
    int n;
} SDL_Surface;
static SDL_Surface *screen, *video;
static void *font35;
static int color_white;
static char layer_dirs[][64] = {PACKAGE_DIR "Emu", PACKAGE_DIR "App", PACKAGE_DIR "RApp", ""};

#define IMG_Load(p) ((SDL_Surface *)NULL)
#define pm_waitingTakesAccent(a, b) false
#define accent_themeActive_now() false
#define accent_recolourSurface(s) ((void)(s))
#define SDL_BlitSurface(a, b, c, d) ((void)(d))
#define SDL_FreeSurface(s) ((void)(s))
#define SDL_Flip(s) ((void)(s))
#define page_show(a, b) ((void)(b))
#define TTF_RenderUTF8_Blended(f, t, c) ((SDL_Surface *)NULL)
#define printf_debug(...) ((void)0)
#define pm_exitCode(x) (x)
#define pm_log(...) snprintf(last_log, sizeof(last_log), __VA_ARGS__), logged(last_log)

static char last_log[2048], done[4096], unchanged_line[256];
static const char *incomplete = "";

static void logged(const char *line)
{
    if (strstr(line, "not changed"))
        snprintf(unchanged_line, sizeof(unchanged_line), "%s", line);
}
static void note(const char *what, const char *name)
{
    size_t n = strlen(done);
    snprintf(done + n, sizeof(done) - n, "%s %s|", what, name);
}
static const char *not_copied = "";
static PmCopyFailed failed;
static int process_run_wait(char *const argv[])
{
    /* sh, pacman_install.sh, the folder, the name as it is */
    note("copy", argv[4] == NULL ? argv[3] : "?");
    return strcmp(argv[3], not_copied) == 0 ? 1 : 0;
}
static bool exists(const char *path) { return path[0] != '\0'; }
static int callPackageInstaller(const char *data, const char *name, bool install)
{
    (void)data;
    note(install ? "install" : "uninstall", name);
    return 0;
}
static void appUninstall(char *path, int len)
{
    (void)len;
    note("REMOVE", path);
}
static bool isPackageComplete(const char *data, const char *name)
{
    (void)data;
    return strcmp(name, incomplete) != 0;
}
static void applyPackageIcon(const char *data, const char *name)
{
    (void)data;
    note("icon", name);
}

#ifdef PM_APPLY /* not given to the dependency listing (-MM) */
#define sync() ((void)0)
#include PM_APPLY
#undef sync
#else
static void applyAllChanges(bool auto_update, const char *only, PmCopyFailed *copy_failed)
{
    (void)auto_update, (void)only, (void)copy_failed;
}
#endif

static void card(void)
{
    memset(packages, 0, sizeof(packages));
    memset(package_count, 0, sizeof(package_count));
    strcpy(packages[0][0].name, "DraStic");
    packages[0][0].installed = true;
    strcpy(packages[0][1].name, "Not installed");
    package_count[0] = 2;
    strcpy(packages[1][0].name, "Kids Mode");
    packages[1][0].installed = true;
    strcpy(packages[1][1].name, "Mixtape");
    packages[1][1].installed = true;
    package_count[1] = 2;
    done[0] = unchanged_line[0] = '\0';
    incomplete = not_copied = "";
    memset(&failed, 0, sizeof(failed));
}

TEST(only_the_listed_packages_are_copied)
{
    card();
    applyAllChanges(true, "App/Kids Mode\nEmu/Not installed\n", &failed);
    ASSERT_STREQ(done, "icon DraStic|copy Kids Mode|install Kids Mode|icon Mixtape|");
    ASSERT_STREQ(unchanged_line, "2 package(s) not changed, not copied again");
}

TEST(one_with_a_file_missing_is_copied_too)
{
    card();
    incomplete = "Mixtape";
    applyAllChanges(true, "App/Kids Mode\n", &failed);
    ASSERT_STREQ(done, "icon DraStic|copy Kids Mode|install Kids Mode|copy Mixtape|install Mixtape|");
}

TEST(without_the_list_all_of_them)
{
    card();
    applyAllChanges(true, NULL, &failed);
    ASSERT_STREQ(done, "copy DraStic|install DraStic|copy Kids Mode|install Kids Mode|copy Mixtape|install Mixtape|");
    ASSERT_STREQ(unchanged_line, "0 package(s) not changed, not copied again");
}

TEST(an_empty_list_copies_none)
{
    card();
    applyAllChanges(true, "", &failed);
    ASSERT_STREQ(done, "icon DraStic|icon Kids Mode|icon Mixtape|");
}

/* Package Manager opened by the user: the list has no say */
TEST(the_users_choices_are_not_touched)
{
    card();
    packages[0][0].complete = packages[1][0].complete = packages[1][1].complete = true;
    packages[0][1].changed = true; /* to install */
    packages[1][1].changed = true; /* to remove */
    applyAllChanges(false, "App/Kids Mode\n", &failed);
    ASSERT_STREQ(done, "copy Not installed|install Not installed|uninstall Mixtape|REMOVE " PACKAGE_DIR "App/Mixtape|");
}

/* The card is full: the package is named at the end, the others go on */
TEST(a_package_not_copied_whole_is_noted)
{
    card();
    packages[0][0].complete = packages[1][0].complete = packages[1][1].complete = true;
    packages[0][1].changed = true;
    not_copied = "Not installed";
    applyAllChanges(false, NULL, &failed);
    ASSERT_EQ(failed.count, 1);
    ASSERT_STREQ(failed.names[0], "Not installed");
    card();
    applyAllChanges(true, NULL, &failed);
    ASSERT_EQ(failed.count, 0);
}

TEST(whole_names_of_the_right_kind)
{
    const char *list = "App/Kids Mode\r\nEmu/Sega - CD (PicoDrive)\nRApp/Last";
    ASSERT_TRUE(pm_onlyListed(list, "App", "Kids Mode"));
    ASSERT_TRUE(pm_onlyListed(list, "App", "kids mode")); /* FAT */
    ASSERT_TRUE(pm_onlyListed(list, "Emu", "Sega - CD (PicoDrive)"));
    ASSERT_TRUE(pm_onlyListed(list, "RApp", "Last"));
    ASSERT_FALSE(pm_onlyListed(list, "App", "Last"));
    ASSERT_FALSE(pm_onlyListed(list, "Emu", "Kids Mode"));
    ASSERT_FALSE(pm_onlyListed(list, "App", "Kids"));
    ASSERT_FALSE(pm_onlyListed(list, "App", "Kids Mode 2"));
    ASSERT_FALSE(pm_onlyListed("", "App", "Kids Mode"));
}

TEST(a_list_that_cannot_be_read_is_none)
{
    remove(FILE_T);
    ASSERT_TRUE(pm_onlyRead(FILE_T) == NULL);
    FILE *fp = fopen(FILE_T, "w");
    fputs("App/Kids Mode\n", fp);
    fclose(fp);
    char *list = pm_onlyRead(FILE_T);
    ASSERT_TRUE(list != NULL);
    ASSERT_STREQ(list, "App/Kids Mode\n");
    free(list);
    fp = fopen(FILE_T, "w"); /* not a list: too large */
    for (int i = 0; i < 70000; i++)
        fputc('a', fp);
    fclose(fp);
    ASSERT_TRUE(pm_onlyRead(FILE_T) == NULL);
    remove(FILE_T);
}

int main(void)
{
    RUN_TEST(only_the_listed_packages_are_copied);
    RUN_TEST(one_with_a_file_missing_is_copied_too);
    RUN_TEST(without_the_list_all_of_them);
    RUN_TEST(an_empty_list_copies_none);
    RUN_TEST(the_users_choices_are_not_touched);
    RUN_TEST(a_package_not_copied_whole_is_noted);
    RUN_TEST(whole_names_of_the_right_kind);
    RUN_TEST(a_list_that_cannot_be_read_is_none);
    TEST_REPORT();
    return test_failures;
}
