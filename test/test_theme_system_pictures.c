/**
 * @file test_theme_system_pictures.c
 * @brief The pictures the menu reads from its own skin folder only
 *        (src/themeSwitcher/themeSystemPictures.h), on real folders: the
 *        user's before the theme's, the menu's own put back without either.
 *
 * Build and run: make -f Makefile.unit test_theme_system_pictures
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BASE "/tmp/onion_test_system_pictures"
#define THEME_OVERRIDES BASE "/Saves/theme"
#define SYSTEM_SKIN_DIR BASE "/menu"
#define THEME BASE "/Themes/Neon/"

#include "../src/themeSwitcher/themeSystemPictures.h"

static void put(const char *path, const char *text)
{
    FILE *fp = fopen(path, "w");
    if (fp != NULL) {
        fputs(text, fp);
        fclose(fp);
    }
}

static const char *shown(void)
{
    static char text[32];
    text[0] = '\0';
    FILE *fp = fopen(SYSTEM_SKIN_DIR "/progress-dot.png", "r");
    if (fp != NULL) {
        if (fgets(text, sizeof(text), fp) == NULL)
            text[0] = '\0';
        fclose(fp);
    }
    return text;
}

TEST(user_then_theme_then_menu)
{
    if (system("rm -rf " BASE " && mkdir -p " THEME_OVERRIDES "/skin " SYSTEM_SKIN_DIR " " THEME "skin") != 0)
        return;
    put(SYSTEM_SKIN_DIR "/progress-dot.png", "menu");
    put(THEME "skin/progress-dot.png", "theme");
    put(THEME_OVERRIDES "/skin/progress-dot.png", "user");

    installNonDynamicElement(THEME, "progress-dot");
    ASSERT_STREQ(shown(), "user");

    ASSERT_EQ(remove(THEME_OVERRIDES "/skin/progress-dot.png"), 0);
    installNonDynamicElement(THEME, "progress-dot");
    ASSERT_STREQ(shown(), "theme");

    ASSERT_EQ(remove(THEME "skin/progress-dot.png"), 0);
    installNonDynamicElement(THEME, "progress-dot");
    ASSERT_STREQ(shown(), "menu");
}

int main(void)
{
    RUN_TEST(user_then_theme_then_menu);
    system("rm -rf " BASE);
    TEST_REPORT();
    return test_failures;
}
