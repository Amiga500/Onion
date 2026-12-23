/**
 * @file test_tweaks_home_preview.c
 * @brief Tweaks > Look: the home screen in small (look_preview.h)
 *
 * Each picture taken from where accent_color.sh copies it: the style's
 * for the colour, then the colour's, then the theme's (red's own
 * pictures are the theme's); a new preview for each colour and style;
 * and every picture it draws present for every colour and style in
 * res/accent, so no style shows the theme's red card by mistake.
 *
 * Build and run: make -f Makefile.unit test_tweaks_home_preview
 */

#define LOOK_PREVIEW_PURE
#include "../src/tweaks/look_preview.h"
#include "onion_test.h"
#include <dirent.h>
#include <sys/stat.h>

TEST(style_then_colour_then_theme)
{
    char p[3][LOOK_PATH_MAX];
    ASSERT_EQ(look_previewCandidates(p, "/T", "/R", "blue", 1, "skin/bg-title.png"), 3);
    ASSERT_STREQ(p[0], "/R/blue/tinted/skin/bg-title.png");
    ASSERT_STREQ(p[1], "/R/blue/skin/bg-title.png");
    ASSERT_STREQ(p[2], "/T/skin/bg-title.png");
}

TEST(classic_red_is_the_theme)
{
    char p[3][LOOK_PATH_MAX];
    ASSERT_EQ(look_previewCandidates(p, "/T", "/R", "red", 0, "skin/ic-game-f.png"), 1);
    ASSERT_STREQ(p[0], "/T/skin/ic-game-f.png");
    ASSERT_EQ(look_previewCandidates(p, "/T", "/R", "red", 6, "skin/ic-game-f.png"), 2);
    ASSERT_STREQ(p[0], "/R/red/soft/skin/ic-game-f.png");
    ASSERT_EQ(look_previewCandidates(p, "/T", "/R", "blue", 0, "skin/ic-game-f.png"), 2);
    ASSERT_STREQ(p[0], "/R/blue/skin/ic-game-f.png");
}

TEST(a_new_preview_for_each_choice)
{
    for (int a = 0; a < 15; a++)
        for (int s = 0; s < 7; s++)
            for (int b = 0; b < 15; b++)
                for (int t = 0; t < 7; t++)
                    if (a != b || s != t)
                        ASSERT_NE(look_previewKey(a, s), look_previewKey(b, t));
}

static bool is_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* The cards and bars of every style, for every colour of res/accent */
TEST(every_style_has_its_pictures)
{
    const char *res = "../static/build/.tmp_update/res/accent";
    const char *rels[] = {"skin/background.png", "skin/bg-title.png", "skin/tips-bar-bg.png",
                          "skin/ic-favorite-n.png", "skin/ic-game-f.png", "skin/ic-app-n.png",
                          "skin/ic-setting-n.png", NULL};
    DIR *d = opendir(res);
    ASSERT_NOT_NULL(d);
    int colours = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        char dir[LOOK_PATH_MAX];
        snprintf(dir, sizeof(dir), "%s/%s/tinted", res, e->d_name);
        struct stat st;
        if (e->d_name[0] == '.' || stat(dir, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        colours++;
        for (int s = 1; s <= 6; s++)
            for (int r = 0; rels[r]; r++) {
                char p[3][LOOK_PATH_MAX];
                look_previewCandidates(p, "/no-theme", res, e->d_name, s, rels[r]);
                if (!is_file(p[0]))
                    printf("    missing: %s\n", p[0]);
                ASSERT_TRUE(is_file(p[0]));
            }
    }
    closedir(d);
    ASSERT_TRUE(colours >= 10);
}

int main(void)
{
    printf("\n=== look_preview.h Unit Tests ===\n\n");
    RUN_TEST(style_then_colour_then_theme);
    RUN_TEST(classic_red_is_the_theme);
    RUN_TEST(a_new_preview_for_each_choice);
    RUN_TEST(every_style_has_its_pictures);
    TEST_REPORT();
    return test_failures;
}
