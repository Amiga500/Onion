/**
 * @file test_tweaks_quick_menu.c
 * @brief Tweaks > Home > Tabs and menus > Quick Menu: quick-menu.json
 *
 * Runs tweaks/quick_menu.h against a temporary config folder: read as Open
 * MainUI 1.2.2 rc4 reads it, the keys written by hand kept, a file that is
 * not a JSON object never overwritten.
 *
 * Build and run: make -f Makefile.unit test_tweaks_quick_menu
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DIR "/tmp/onion_test_tweaks_quick_menu"
#define GAMELISTS_CONFIG_DIR TEST_DIR

#include "../src/tweaks/quick_menu.h"

static void start(const char *text)
{
    (void)!system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR);
    if (text != NULL) {
        FILE *fp = fopen(QUICKMENU_PATH, "w");
        fputs(text, fp);
        fclose(fp);
    }
}

static cJSON *file_now(void)
{
    return previewlook_load_file(QUICKMENU_PATH);
}

TEST(read_as_open_mainui)
{
    start(NULL);
    ASSERT_TRUE(quickmenu_enabled());
    start("{\"enabled\": true}");
    ASSERT_TRUE(quickmenu_enabled());
    start("{\"enabled\": 0}");
    ASSERT_TRUE(quickmenu_enabled());
    start("{\"items\": [\"search\"]}");
    ASSERT_TRUE(quickmenu_enabled());
    start("damaged");
    ASSERT_TRUE(quickmenu_enabled());
    start("{\"enabled\": false}");
    ASSERT_FALSE(quickmenu_enabled());
    start("{\"items\": []}");
    ASSERT_FALSE(quickmenu_enabled());
}

TEST(off_and_on_without_a_file)
{
    start(NULL);
    ASSERT_EQ(quickmenu_setEnabled(false), PREVIEWLOOK_SAVED);
    ASSERT_FALSE(quickmenu_enabled());
    ASSERT_EQ(quickmenu_setEnabled(true), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(quickmenu_enabled());
    /* nothing left in it: no file, as before */
    ASSERT_NE(access(QUICKMENU_PATH, F_OK), 0);
}

TEST(keys_written_by_hand_stay)
{
    start("{\"items\": [\"search\", \"wifi\"], \"more\": false, \"custom\": {\"a\": 1}}");
    ASSERT_EQ(quickmenu_setEnabled(false), PREVIEWLOOK_SAVED);
    cJSON *root = file_now();
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "enabled")));
    ASSERT_EQ(cJSON_GetArraySize(cJSON_GetObjectItem(root, "items")), 2);
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "more")));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "custom"));
    cJSON_Delete(root);
    ASSERT_EQ(quickmenu_setEnabled(true), PREVIEWLOOK_SAVED);
    root = file_now();
    ASSERT_NULL(cJSON_GetObjectItem(root, "enabled"));
    ASSERT_EQ(cJSON_GetArraySize(cJSON_GetObjectItem(root, "items")), 2);
    cJSON_Delete(root);
}

TEST(on_with_an_empty_list_of_entries)
{
    start("{\"items\": [], \"more\": false}");
    ASSERT_EQ(quickmenu_setEnabled(true), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(quickmenu_enabled());
    cJSON *root = file_now();
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "more")));
    cJSON_Delete(root);
}

TEST(a_damaged_file_is_left_alone)
{
    start("{ \"items\": [");
    ASSERT_EQ(quickmenu_setEnabled(false), PREVIEWLOOK_DAMAGED);
    char text[64] = "";
    FILE *fp = fopen(QUICKMENU_PATH, "r");
    ASSERT_TRUE(fp != NULL);
    ASSERT_TRUE(fgets(text, sizeof(text), fp) != NULL);
    fclose(fp);
    ASSERT_STREQ(text, "{ \"items\": [");
}

int main(void)
{
    RUN_TEST(read_as_open_mainui);
    RUN_TEST(off_and_on_without_a_file);
    RUN_TEST(keys_written_by_hand_stay);
    RUN_TEST(on_with_an_empty_list_of_entries);
    RUN_TEST(a_damaged_file_is_left_alone);
    (void)!system("rm -rf " TEST_DIR);
    TEST_REPORT();
    return test_failures;
}
