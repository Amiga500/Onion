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

static int state_of(const char *text)
{
    start(text);
    return quickmenu_get();
}

TEST(read_as_open_mainui)
{
    ASSERT_EQ(state_of(NULL), QUICKMENU_ON);
    ASSERT_EQ(state_of("{\"enabled\": true, \"hint\": true}"), QUICKMENU_ON);
    ASSERT_EQ(state_of("{\"enabled\": 0, \"hint\": 0}"), QUICKMENU_ON);
    ASSERT_EQ(state_of("{\"items\": [\"search\"]}"), QUICKMENU_ON);
    ASSERT_EQ(state_of("damaged"), QUICKMENU_ON);
    ASSERT_EQ(state_of("{\"hint\": false}"), QUICKMENU_NO_HINT);
    ASSERT_EQ(state_of("{\"enabled\": false}"), QUICKMENU_OFF);
    ASSERT_EQ(state_of("{\"enabled\": false, \"hint\": false}"), QUICKMENU_OFF);
    ASSERT_EQ(state_of("{\"items\": []}"), QUICKMENU_OFF);
}

TEST(every_choice_from_every_other)
{
    for (int from = QUICKMENU_ON; from <= QUICKMENU_OFF; from++) {
        for (int to = QUICKMENU_ON; to <= QUICKMENU_OFF; to++) {
            start(NULL);
            ASSERT_EQ(quickmenu_set(from), PREVIEWLOOK_SAVED);
            ASSERT_EQ(quickmenu_get(), from);
            ASSERT_EQ(quickmenu_set(to), PREVIEWLOOK_SAVED);
            ASSERT_EQ(quickmenu_get(), to);
            /* nothing left in it: no file, as before */
            if (to == QUICKMENU_ON)
                ASSERT_NE(access(QUICKMENU_PATH, F_OK), 0);
        }
    }
}

TEST(keys_written_by_hand_stay)
{
    for (int state = QUICKMENU_OFF; state >= QUICKMENU_ON; state--) {
        start("{\"items\": [\"search\", \"wifi\"], \"more\": false, \"custom\": {\"a\": 1}}");
        ASSERT_EQ(quickmenu_set(state), PREVIEWLOOK_SAVED);
        ASSERT_EQ(quickmenu_get(), state);
        cJSON *root = file_now();
        ASSERT_EQ(cJSON_GetArraySize(cJSON_GetObjectItem(root, "items")), 2);
        ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "more")));
        ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "custom"));
        cJSON_Delete(root);
    }
}

TEST(on_with_an_empty_list_of_entries)
{
    for (int state = QUICKMENU_ON; state <= QUICKMENU_NO_HINT; state++) {
        start("{\"items\": [], \"more\": false}");
        ASSERT_EQ(quickmenu_set(state), PREVIEWLOOK_SAVED);
        ASSERT_EQ(quickmenu_get(), state);
        cJSON *root = file_now();
        ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "more")));
        cJSON_Delete(root);
    }
}

TEST(a_damaged_file_is_left_alone)
{
    start("{ \"items\": [");
    ASSERT_EQ(quickmenu_set(QUICKMENU_OFF), PREVIEWLOOK_DAMAGED);
    char text[64] = "";
    FILE *fp = fopen(QUICKMENU_PATH, "r");
    ASSERT_TRUE(fp != NULL);
    ASSERT_TRUE(fgets(text, sizeof(text), fp) != NULL);
    fclose(fp);
    ASSERT_STREQ(text, "{ \"items\": [");
}

TEST(what_start_opens)
{
    start(NULL);
    ASSERT_EQ(quickmenu_getDirect(), 0);
    for (int i = 1; i < QUICKMENU_DIRECTS; i++) {
        ASSERT_EQ(quickmenu_setDirect(i), PREVIEWLOOK_SAVED);
        ASSERT_EQ(quickmenu_getDirect(), i);
        cJSON *root = file_now();
        ASSERT_STREQ(cJSON_GetStringValue(cJSON_GetObjectItem(root, "direct")), quickmenu_directs[i]);
        cJSON_Delete(root);
    }
    /* on, off and the hint leave it, and it leaves them */
    ASSERT_EQ(quickmenu_set(QUICKMENU_NO_HINT), PREVIEWLOOK_SAVED);
    ASSERT_EQ(quickmenu_getDirect(), QUICKMENU_DIRECTS - 1);
    ASSERT_EQ(quickmenu_setDirect(0), PREVIEWLOOK_SAVED);
    ASSERT_EQ(quickmenu_getDirect(), 0);
    ASSERT_EQ(quickmenu_get(), QUICKMENU_NO_HINT);
    ASSERT_EQ(quickmenu_set(QUICKMENU_ON), PREVIEWLOOK_SAVED);
    ASSERT_NE(access(QUICKMENU_PATH, F_OK), 0);
    /* another entry written by hand: shown as such, and kept */
    start("{\"direct\": \"packages\"}");
    ASSERT_EQ(quickmenu_getDirect(), QUICKMENU_DIRECT_OTHER);
    ASSERT_EQ(quickmenu_setDirect(QUICKMENU_DIRECT_OTHER), PREVIEWLOOK_SAVED);
    ASSERT_EQ(quickmenu_getDirect(), QUICKMENU_DIRECT_OTHER);
    start("{\"direct\": 3}");
    ASSERT_EQ(quickmenu_getDirect(), 0);
    start("{ \"direct\": [");
    ASSERT_EQ(quickmenu_setDirect(1), PREVIEWLOOK_DAMAGED);

    // as Open MainUI 2.0.0 rc2: "enabled": false turns "direct" off too
    ASSERT_TRUE(quickmenu_directUsed(QUICKMENU_ON));
    ASSERT_TRUE(quickmenu_directUsed(QUICKMENU_NO_HINT));
    ASSERT_FALSE(quickmenu_directUsed(QUICKMENU_OFF));
}

int main(void)
{
    RUN_TEST(read_as_open_mainui);
    RUN_TEST(every_choice_from_every_other);
    RUN_TEST(keys_written_by_hand_stay);
    RUN_TEST(on_with_an_empty_list_of_entries);
    RUN_TEST(a_damaged_file_is_left_alone);
    RUN_TEST(what_start_opens);
    (void)!system("rm -rf " TEST_DIR);
    TEST_REPORT();
    return test_failures;
}
