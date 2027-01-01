/**
 * @file test_tweaks_effects.c
 * @brief Tweaks > Look > Effects and sounds, Screen saver: effects.json
 *
 * Runs tweaks/effects.h against a temporary config folder: read as Open
 * MainUI 2.0.0 reads it, one key written at a time and the others kept, a
 * file that is not a JSON object never overwritten.
 *
 * Build and run: make -f Makefile.unit test_tweaks_effects
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DIR "/tmp/onion_test_tweaks_effects"
#define GAMELISTS_CONFIG_DIR TEST_DIR

#include "../src/tweaks/effects.h"

static int values[EFFECTS_COUNT];
static char folder[256];

static void start(const char *text)
{
    (void)!system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR);
    if (text != NULL) {
        FILE *fp = fopen(EFFECTS_PATH, "w");
        fputs(text, fp);
        fclose(fp);
    }
}

static void load(const char *text)
{
    start(text);
    effects_load(values, folder, sizeof(folder));
}

static bool file_is(const char *text)
{
    cJSON *now = previewlook_load_file(EFFECTS_PATH), *want = cJSON_Parse(text);
    bool same = now != NULL && want != NULL && cJSON_Compare(now, want, true);
    cJSON_Delete(now);
    cJSON_Delete(want);
    return same;
}

static void assert_defaults(void)
{
    for (int i = 0; i < EFFECTS_COUNT; i++)
        ASSERT_EQ(values[i], effects_options[i].usual);
    ASSERT_STREQ(folder, "/mnt/SDCARD/Screenshots");
}

TEST(the_defaults_of_open_mainui)
{
    load("{\"moving_background\": true, \"section_music\": true, \"sound_effects\": true,"
         "\"screen_saver\": {\"enabled\": false, \"seconds\": 60, \"show\": \"background\","
         "\"folder\": \"/mnt/SDCARD/Screenshots\", \"interval\": 10, \"fade\": 1, \"speed\": 60, \"clock\": false}}");
    assert_defaults();
    load(NULL);
    assert_defaults();
    load("damaged");
    assert_defaults();
    load("{\"moving_background\": 0, \"screen_saver\": 5}");
    assert_defaults();
    load("{\"screen_saver\": {\"enabled\": \"on\", \"seconds\": \"9\", \"show\": \"stars\", \"folder\": \"\", \"clock\": 1}}");
    assert_defaults();
}

TEST(what_is_in_the_file)
{
    load("{\"moving_background\": false, \"section_music\": false, \"sound_effects\": false,"
         "\"screen_saver\": {\"enabled\": true, \"seconds\": 90, \"show\": \"bounce\","
         "\"folder\": \"/mnt/SDCARD/Media/Pictures/\", \"interval\": 1, \"fade\": 99, \"speed\": 1e12, \"clock\": true}}");
    ASSERT_EQ(values[EFFECTS_BACKGROUND], 0);
    ASSERT_EQ(values[EFFECTS_MUSIC], 0);
    ASSERT_EQ(values[EFFECTS_SOUNDS], 0);
    ASSERT_EQ(values[EFFECTS_SAVER_ON], 1);
    ASSERT_EQ(values[EFFECTS_CLOCK], 1);
    ASSERT_EQ(values[EFFECTS_SHOW], EFFECTS_SHOW_BOUNCE);
    ASSERT_EQ(values[EFFECTS_SECONDS], 90);
    /* Out of the limits: the defaults, as Open MainUI takes them. */
    ASSERT_EQ(values[EFFECTS_INTERVAL], 10);
    ASSERT_EQ(values[EFFECTS_FADE], 1);
    ASSERT_EQ(values[EFFECTS_SPEED], 60);
    ASSERT_STREQ(folder, "/mnt/SDCARD/Media/Pictures");
}

TEST(the_clock_as_an_object)
{
    load("{\"screen_saver\": {\"clock\": {\"enabled\": true, \"position\": \"top-left\", \"style\": \"shadow\", \"opacity\": 150}}}");
    ASSERT_EQ(values[EFFECTS_CLOCK], 1);
    ASSERT_EQ(values[EFFECTS_CLOCK_PLACE], 3);
    ASSERT_EQ(values[EFFECTS_CLOCK_STYLE], 1);
    ASSERT_EQ(values[EFFECTS_CLOCK_OPACITY], 60); // 150: the default
    /* Off and on again: its place and what is not known here are kept. */
    start("{\"screen_saver\": {\"clock\": {\"enabled\": true, \"position\": \"top\", \"new\": 1}}}");
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 0), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"clock\": {\"position\": \"top\", \"new\": 1}}}"));
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 1), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"clock\": {\"enabled\": true, \"position\": \"top\", \"new\": 1}}}"));
    /* From a plain true and back to it. */
    start("{\"screen_saver\": {\"clock\": true, \"seconds\": 90}}");
    ASSERT_EQ(effects_set(EFFECTS_CLOCK_PLACE, 7), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"clock\": {\"enabled\": true, \"position\": \"random\"}, \"seconds\": 90}}"));
    ASSERT_EQ(effects_set(EFFECTS_CLOCK_PLACE, 0), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"clock\": true, \"seconds\": 90}}"));
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 0), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"seconds\": 90}}"));
    /* A damaged file is left as it is. */
    start("{\"clock\": tru");
    ASSERT_EQ(effects_set(EFFECTS_CLOCK_PLACE, 1), PREVIEWLOOK_DAMAGED);
}

TEST(every_choice_is_read_back)
{
    for (int option = 0; option < EFFECTS_COUNT; option++) {
        const EffectsOption *o = &effects_options[option];
        for (int from = 0; from < o->count; from++)
            for (int to = 0; to < o->count; to++) {
                start(NULL);
                ASSERT_EQ(effects_set(option, o->steps[from]), PREVIEWLOOK_SAVED);
                ASSERT_EQ(effects_set(option, o->steps[to]), PREVIEWLOOK_SAVED);
                effects_load(values, folder, sizeof(folder));
                for (int i = 0; i < EFFECTS_COUNT; i++)
                    ASSERT_EQ(values[i], i == option ? o->steps[to] : effects_options[i].usual);
            }
    }
}

TEST(written_with_the_right_kinds)
{
    start(NULL);
    effects_set(EFFECTS_BACKGROUND, 0);
    effects_set(EFFECTS_SAVER_ON, 1);
    effects_set(EFFECTS_SHOW, EFFECTS_SHOW_BOOT);
    ASSERT_TRUE(file_is("{\"moving_background\": false, \"screen_saver\": {\"enabled\": true,"
                        "\"show\": \"bootscreen\"}}"));
    effects_set(EFFECTS_SHOW, EFFECTS_SHOW_PICTURES);
    effects_set(EFFECTS_SECONDS, 120);
    effects_setFolder(effects_folders[1]);
    ASSERT_TRUE(file_is("{\"moving_background\": false, \"screen_saver\": {\"enabled\": true,"
                        "\"show\": \"pictures\", \"seconds\": 120, \"folder\": \"/mnt/SDCARD/Media/Pictures\"}}"));
}

TEST(a_default_takes_its_key_out)
{
    start("{\"sound_effects\": false, \"screen_saver\": {\"clock\": true, \"folder\": \"/x\"}}");
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 0), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"sound_effects\": false, \"screen_saver\": {\"folder\": \"/x\"}}"));
    ASSERT_EQ(effects_setFolder(effects_folders[0]), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"sound_effects\": false}"));
    ASSERT_EQ(effects_set(EFFECTS_SOUNDS, 1), PREVIEWLOOK_SAVED);
    ASSERT_NE(access(EFFECTS_PATH, F_OK), 0);
}

TEST(other_keys_are_kept)
{
    start("{\"startup_sound\": false, \"screen_saver\": {\"stars\": [1, 2], \"seconds\": 90}}");
    ASSERT_EQ(effects_set(EFFECTS_MUSIC, 0), PREVIEWLOOK_SAVED);
    ASSERT_EQ(effects_set(EFFECTS_SAVER_ON, 1), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"startup_sound\": false, \"section_music\": false,"
                        "\"screen_saver\": {\"stars\": [1, 2], \"seconds\": 90, \"enabled\": true}}"));
    start("{\"screen_saver\": 5}"); // not what it should be: made new
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 1), PREVIEWLOOK_SAVED);
    ASSERT_TRUE(file_is("{\"screen_saver\": {\"clock\": true}}"));
}

TEST(a_damaged_file_is_left_alone)
{
    start("{\"clock\": tru");
    ASSERT_EQ(effects_set(EFFECTS_CLOCK, 1), PREVIEWLOOK_DAMAGED);
    ASSERT_EQ(effects_set(EFFECTS_BACKGROUND, 1), PREVIEWLOOK_DAMAGED);
    ASSERT_EQ(effects_setFolder("/x"), PREVIEWLOOK_DAMAGED);
    char text[32] = "";
    FILE *fp = fopen(EFFECTS_PATH, "r");
    ASSERT_TRUE(fgets(text, sizeof(text), fp) != NULL);
    fclose(fp);
    ASSERT_STREQ(text, "{\"clock\": tru");
}

TEST(a_value_between_the_steps_has_its_place)
{
    int out[EFFECTS_CHOICES_MAX];
    ASSERT_EQ(effects_choices(EFFECTS_SECONDS, 60, out), 7);
    ASSERT_EQ(effects_choices(EFFECTS_SECONDS, 90, out), 8);
    ASSERT_EQ(out[2], 60);
    ASSERT_EQ(out[3], 90);
    ASSERT_EQ(out[4], 120);
    ASSERT_EQ(effects_choices(EFFECTS_SECONDS, 5, out), 8);
    ASSERT_EQ(out[0], 5);
    ASSERT_EQ(effects_choices(EFFECTS_SECONDS, 3600, out), 8);
    ASSERT_EQ(out[7], 3600);
    for (int option = 0; option < EFFECTS_COUNT; option++)
        for (int v = effects_options[option].low; v <= effects_options[option].high; v++) {
            int count = effects_choices(option, v, out), found = 0;
            ASSERT_GE(EFFECTS_CHOICES_MAX, count);
            for (int i = 0; i < count; i++) {
                found += out[i] == v;
                ASSERT_TRUE(i == 0 || out[i] > out[i - 1]);
            }
            ASSERT_EQ(found, 1);
        }
}

static const char *label(int option, int value)
{
    static char out[64];
    effects_label(option, value, out, sizeof(out));
    return out;
}

TEST(labels)
{
    ASSERT_STREQ(label(EFFECTS_SECONDS, 60), "1 minute (default)");
    ASSERT_STREQ(label(EFFECTS_SECONDS, 15), "15 seconds");
    ASSERT_STREQ(label(EFFECTS_SECONDS, 90), "90 seconds");
    ASSERT_STREQ(label(EFFECTS_SECONDS, 600), "10 minutes");
    ASSERT_STREQ(label(EFFECTS_INTERVAL, 10), "10 seconds (default)");
    ASSERT_STREQ(label(EFFECTS_FADE, 0), "Off");
    ASSERT_STREQ(label(EFFECTS_FADE, 1), "1 second (default)");
    ASSERT_STREQ(label(EFFECTS_SPEED, 60), "Normal (default)");
    ASSERT_STREQ(label(EFFECTS_SPEED, 120), "Fast");
    ASSERT_STREQ(label(EFFECTS_SPEED, 75), "75 pixels/s");
    ASSERT_STREQ(label(EFFECTS_SHOW, EFFECTS_SHOW_BACKGROUND), "Background (default)");
    ASSERT_STREQ(label(EFFECTS_SHOW, EFFECTS_SHOW_BOUNCE), "Moving cover");
    ASSERT_STREQ(label(EFFECTS_SHOW, EFFECTS_SHOW_BOOT), "Boot screen");
}

TEST(rows_in_use_and_the_sleep_timer)
{
    int now[EFFECTS_COUNT] = {0};
    now[EFFECTS_SHOW] = EFFECTS_SHOW_PICTURES;
    ASSERT_TRUE(effects_inUse(EFFECTS_FADE, now));
    ASSERT_TRUE(effects_inUse(EFFECTS_INTERVAL, now));
    ASSERT_FALSE(effects_inUse(EFFECTS_SPEED, now));
    now[EFFECTS_SHOW] = EFFECTS_SHOW_BACKGROUND;
    ASSERT_FALSE(effects_inUse(EFFECTS_FADE, now));
    now[EFFECTS_SHOW] = EFFECTS_SHOW_BOUNCE;
    ASSERT_FALSE(effects_inUse(EFFECTS_INTERVAL, now));
    ASSERT_TRUE(effects_inUse(EFFECTS_SPEED, now));
    ASSERT_TRUE(effects_inUse(EFFECTS_CLOCK, now));
    /* The clock's own with the clock only, the opacity with its box only. */
    ASSERT_FALSE(effects_inUse(EFFECTS_CLOCK_PLACE, now));
    now[EFFECTS_CLOCK] = 1;
    ASSERT_TRUE(effects_inUse(EFFECTS_CLOCK_PLACE, now));
    ASSERT_TRUE(effects_inUse(EFFECTS_CLOCK_OPACITY, now));
    now[EFFECTS_CLOCK_STYLE] = 1;
    ASSERT_FALSE(effects_inUse(EFFECTS_CLOCK_OPACITY, now));
    ASSERT_TRUE(effects_neverSeen(300, 5));
    ASSERT_FALSE(effects_neverSeen(180, 5));
    ASSERT_FALSE(effects_neverSeen(3600, 0));
}

int main(void)
{
    RUN_TEST(the_defaults_of_open_mainui);
    RUN_TEST(what_is_in_the_file);
    RUN_TEST(the_clock_as_an_object);
    RUN_TEST(every_choice_is_read_back);
    RUN_TEST(written_with_the_right_kinds);
    RUN_TEST(a_default_takes_its_key_out);
    RUN_TEST(other_keys_are_kept);
    RUN_TEST(a_damaged_file_is_left_alone);
    RUN_TEST(a_value_between_the_steps_has_its_place);
    RUN_TEST(labels);
    RUN_TEST(rows_in_use_and_the_sleep_timer);
    (void)!system("rm -rf " TEST_DIR);
    TEST_REPORT();
    return test_failures;
}
