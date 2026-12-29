/**
 * @file test_random_hidden_console.c
 * @brief Random Game from every console leaves the hidden ones out
 *        (src/randomGamePicker/hidden_console.h), on real config files.
 *
 * Build and run: make -f Makefile.unit test_random_hidden_console
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>

#include "../src/randomGamePicker/hidden_console.h"

#define EMU "/tmp/onion_test_random_hidden"

static bool hidden(const char *config)
{
    FILE *fp = fopen(EMU "/config.json", "w");
    if (fp != NULL) {
        fputs(config, fp);
        fclose(fp);
    }
    return console_isHidden(EMU);
}

TEST(hide_as_the_menu_reads_it)
{
    if (system("rm -rf " EMU " && mkdir -p " EMU) != 0)
        return;
    ASSERT_FALSE(console_isHidden(EMU)); /* no config.json */
    ASSERT_TRUE(hidden("{\"label\":\"A\",\"hide\":1}"));
    ASSERT_TRUE(hidden("{\"label\":\"A\",\"hide\":true}"));
    ASSERT_FALSE(hidden("{\"label\":\"A\",\"hide\":0}"));
    ASSERT_FALSE(hidden("{\"label\":\"A\",\"hide\":false}"));
    ASSERT_FALSE(hidden("{\"label\":\"A\"}"));
    ASSERT_FALSE(hidden("{\"label\":"));
}

int main(void)
{
    RUN_TEST(hide_as_the_menu_reads_it);
    system("rm -rf " EMU);
    TEST_REPORT();
    return test_failures;
}
