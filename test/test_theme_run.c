/**
 * @file test_theme_run.c
 * @brief Tests for src/themeSwitcher/themeRun.h (production header)
 *
 * The scripts that install a theme get its folder as an argument, whatever is
 * in its name: $ and ` were not kept by the shell of system().
 *
 * Build and run: make -f Makefile.unit test_theme_run
 */

#include "../src/themeSwitcher/themeRun.h"
#include "onion_test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char dir[] = "/tmp/onion_theme_run_XXXXXX";
static char script[300], program[300], got_file[300], made[300];

static const char *received(void)
{
    static char line[600];
    line[0] = '\0';
    FILE *fp = fopen(got_file, "r");
    if (fp != NULL) {
        if (fgets(line, sizeof(line), fp) == NULL)
            line[0] = '\0';
        fclose(fp);
    }
    unlink(got_file);
    return line;
}

static void write_script(const char *path, int mode)
{
    FILE *fp = fopen(path, "w");
    fprintf(fp, "#!/bin/sh\nprintf '%%s' \"$1\" > '%s'\nexit 3\n", got_file);
    fclose(fp);
    chmod(path, mode);
}

TEST(names_reach_the_script_as_they_are)
{
    char names[6][400];
    snprintf(names[0], 400, "/Themes/Plain by Me/");
    snprintf(names[1], 400, "/Themes/X$(touch %s)/", made);
    snprintf(names[2], 400, "/Themes/X`touch %s`/", made);
    snprintf(names[3], 400, "/Themes/Ca$h Money/");
    snprintf(names[4], 400, "/Themes/It's; touch %s/", made);
    snprintf(names[5], 400, "/Themes/a\"; touch %s; \"/", made);
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(theme_runScript(script, names[i]), 3);
        ASSERT_STREQ(received(), names[i]);
        ASSERT_EQ(theme_runProgram(program, names[i]), 3);
        ASSERT_STREQ(received(), names[i]);
        ASSERT_TRUE(access(made, F_OK) != 0);
    }
}

TEST(missing_script_or_program)
{
    ASSERT_TRUE(theme_runScript("/nowhere/x.sh", "/Themes/A/") != 0);
    ASSERT_TRUE(theme_runProgram("/nowhere/x", "/Themes/A/") != 0);
}

// installTheme.h builds no command line with the theme's name any more
TEST(no_command_line_with_a_name)
{
    FILE *fp = fopen("../src/themeSwitcher/installTheme.h", "r");
    ASSERT_TRUE(fp != NULL);
    char line[1024];
    int built = 0;
    while (fgets(line, sizeof(line), fp) != NULL)
        if (strstr(line, "system(") != NULL && strstr(line, "system(\"/") == NULL &&
            strstr(line, "system(SCRIPT_DIR \"/themes_extract_previews.sh\")") == NULL)
            built++;
    fclose(fp);
    ASSERT_EQ(built, 0);
}

int main(void)
{
    if (mkdtemp(dir) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    snprintf(script, sizeof(script), "%s/script.sh", dir);
    snprintf(program, sizeof(program), "%s/program", dir);
    snprintf(got_file, sizeof(got_file), "%s/got", dir);
    snprintf(made, sizeof(made), "%s/made", dir);
    write_script(script, 0644);
    write_script(program, 0755);

    RUN_TEST(names_reach_the_script_as_they_are);
    RUN_TEST(missing_script_or_program);
    RUN_TEST(no_command_line_with_a_name);

    unlink(script);
    unlink(program);
    unlink(made);
    rmdir(dir);
    TEST_REPORT();
    return test_failures;
}
