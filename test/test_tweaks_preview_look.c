/**
 * @file test_tweaks_preview_look.c
 * @brief Tweaks > Game lists > Previews > Cover look: preview.json
 *
 * Runs tweaks/preview_look.h against a temporary config folder:
 *  - values read as Open MainUI 1.2.0 reads them (range, whole numbers,
 *    "#RRGGBB"), its defaults without a file or a valid value;
 *  - a save writes only the keys changed, keeps every other key, and
 *    writes nothing when nothing changed;
 *  - a file that is not a JSON object is never overwritten;
 *  - Restore defaults removes this page's keys and keeps the others;
 *  - a value off Tweaks' steps (radius 5) is shown and kept;
 *  - width (Open MainUI 1.2.1): 160 to 480, Default without a valid one,
 *    written as a number, Default and Restore remove the key;
 *  - selectedontop (Open MainUI 1.2.1): On only for true, On writes true,
 *    Off and Restore remove the key, independent of style and width;
 *  - clipselection (Open MainUI 1.2.1 rc5): Clipped only for true, Clipped
 *    writes true, Default and Restore remove the key; the page has room;
 *  - valign (Open MainUI 1.2.1 rc5): "top" and "bottom", anything else
 *    Center; Center and Restore remove the key;
 *  - enabled (Open MainUI 1.2.1 rc6): Off only for false, Off writes false,
 *    On and Restore remove the key, the other keys kept; first on the page;
 *  - position: Left only for "left", Left writes it, Right and Restore
 *    remove the key, the other keys kept.
 *
 * Build and run: make -f Makefile.unit test_tweaks_preview_look
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DIR "/tmp/onion_test_tweaks_preview_look"
#define GAMELISTS_CONFIG_DIR TEST_DIR

#include "../src/tweaks/preview_look.h"

static void reset_dir(void)
{
    (void)!system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR);
}

static void put(const char *text)
{
    FILE *fp = fopen(PREVIEWLOOK_PATH, "w");
    fputs(text, fp);
    fclose(fp);
}

static char *get(void)
{
    static char text[4096];
    text[0] = '\0';
    FILE *fp = fopen(PREVIEWLOOK_PATH, "r");
    if (fp == NULL)
        return NULL;
    size_t n = fread(text, 1, sizeof(text) - 1, fp);
    text[n] = '\0';
    fclose(fp);
    return text;
}

static cJSON *get_json(void)
{
    char *text = get();
    return text != NULL ? cJSON_Parse(text) : NULL;
}

TEST(missing_file_is_open_mainui_defaults)
{
    reset_dir();
    int v[PREVIEWLOOK_COUNT];
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_STYLE], PREVIEWLOOK_CLASSIC);
    ASSERT_EQ(v[PREVIEWLOOK_RADIUS], 8);
    ASSERT_EQ(v[PREVIEWLOOK_PADDING], 6);
    ASSERT_EQ(v[PREVIEWLOOK_COLOUR], 0x000000);
    ASSERT_EQ(v[PREVIEWLOOK_OPACITY], 25);
    ASSERT_EQ(v[PREVIEWLOOK_WIDTH], PREVIEWLOOK_WIDTH_DEFAULT);
    ASSERT_NULL(get());
}

TEST(values_read_as_open_mainui_reads_them)
{
    reset_dir();
    put("{\"style\":\"rounded\",\"radius\":12,\"padding\":30,\"opacity\":50.5,"
        "\"color\":\"#11aa22\"}");
    int v[PREVIEWLOOK_COUNT];
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_STYLE], PREVIEWLOOK_ROUNDED);
    ASSERT_EQ(v[PREVIEWLOOK_RADIUS], 12);
    ASSERT_EQ(v[PREVIEWLOOK_PADDING], 6);  // out of range
    ASSERT_EQ(v[PREVIEWLOOK_OPACITY], 25); // not a whole number
    ASSERT_EQ(v[PREVIEWLOOK_COLOUR], 0x11AA22);

    put("{\"style\":\"Rounded\",\"radius\":\"12\",\"color\":\"#12345\",\"opacity\":true}");
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_STYLE], PREVIEWLOOK_CLASSIC);
    ASSERT_EQ(v[PREVIEWLOOK_RADIUS], 8);
    ASSERT_EQ(v[PREVIEWLOOK_COLOUR], 0x000000);
    ASSERT_EQ(v[PREVIEWLOOK_OPACITY], 25);
}

TEST(save_writes_only_the_keys_changed)
{
    reset_dir();
    put("{\"style\":\"rounded\",\"radius\":5,\"future\":{\"x\":1},\"padding\":4,\"color\":\"#abcdef\"}");
    int saved[PREVIEWLOOK_COUNT], v[PREVIEWLOOK_COUNT];
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_OPACITY] = 40;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);

    cJSON *root = get_json();
    ASSERT_NOT_NULL(root);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    ASSERT_EQ(cJSON_GetObjectItem(root, "radius")->valueint, 5);
    ASSERT_EQ(cJSON_GetObjectItem(root, "padding")->valueint, 4);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "color")->valuestring, "#abcdef");
    ASSERT_EQ(cJSON_GetObjectItem(root, "opacity")->valueint, 40);
    ASSERT_NOT_NULL(cJSON_GetObjectItem(cJSON_GetObjectItem(root, "future"), "x"));
    cJSON_Delete(root);

    // style and colour as Open MainUI writes them in its docs
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_STYLE] = PREVIEWLOOK_CLASSIC;
    v[PREVIEWLOOK_COLOUR] = 0x808080;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "classic");
    ASSERT_STREQ(cJSON_GetObjectItem(root, "color")->valuestring, "#808080");
    cJSON_Delete(root);
}

TEST(save_without_a_change_writes_nothing)
{
    reset_dir();
    int v[PREVIEWLOOK_COUNT];
    previewlook_load(v);
    ASSERT_EQ(previewlook_save(v, v), PREVIEWLOOK_SAVED);
    ASSERT_NULL(get()); // no file made

    put("{ \"radius\": 5 }");
    previewlook_load(v);
    ASSERT_EQ(previewlook_save(v, v), PREVIEWLOOK_SAVED);
    ASSERT_STREQ(get(), "{ \"radius\": 5 }");
}

TEST(first_change_makes_the_file)
{
    reset_dir();
    int saved[PREVIEWLOOK_COUNT], v[PREVIEWLOOK_COUNT];
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_STYLE] = PREVIEWLOOK_ROUNDED;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_NOT_NULL(root);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    ASSERT_NULL(cJSON_GetObjectItem(root, "radius")); // not changed, not written
    cJSON_Delete(root);
}

TEST(damaged_file_is_left_alone)
{
    reset_dir();
    put("{ radius: 5,");
    int saved[PREVIEWLOOK_COUNT], v[PREVIEWLOOK_COUNT];
    previewlook_load(saved);
    ASSERT_EQ(saved[PREVIEWLOOK_RADIUS], 8);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_RADIUS] = 12;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_DAMAGED);
    ASSERT_STREQ(get(), "{ radius: 5,");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_DAMAGED);
    ASSERT_STREQ(get(), "{ radius: 5,");

    put("[1, 2]");
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_DAMAGED);
    ASSERT_STREQ(get(), "[1, 2]");
}

TEST(restore_removes_this_pages_keys_only)
{
    reset_dir();
    put("{\"style\":\"rounded\",\"radius\":12,\"padding\":2,\"color\":\"#FFFFFF\","
        "\"opacity\":60,\"future\":true}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_NOT_NULL(root);
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "future")));
    ASSERT_EQ(cJSON_GetArraySize(root), 1);
    cJSON_Delete(root);

    put("{\"style\":\"rounded\",\"radius\":12}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    ASSERT_NULL(get()); // nothing left: no file

    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED); // and nothing to do
    ASSERT_NULL(get());
}

TEST(value_off_the_steps_is_kept_between_its_neighbours)
{
    int c[PREVIEWLOOK_CHOICES_MAX];
    int n = previewlook_choices(PREVIEWLOOK_RADIUS, 5, c);
    ASSERT_EQ(n, 14); // 0, 2, ... 24 and 5
    int i = previewlook_index_of(c, n, 5);
    ASSERT_EQ(c[i - 1], 4);
    ASSERT_EQ(c[i + 1], 6);

    n = previewlook_choices(PREVIEWLOOK_RADIUS, 8, c);
    ASSERT_EQ(n, 13);
    ASSERT_EQ(c[0], 0);
    ASSERT_EQ(c[12], 24);

    n = previewlook_choices(PREVIEWLOOK_OPACITY, 33, c);
    ASSERT_EQ(n, 22);
    i = previewlook_index_of(c, n, 33);
    ASSERT_EQ(c[i - 1], 30);
    ASSERT_EQ(c[i + 1], 35);
}

TEST(colour_of_its_own_comes_first)
{
    int c[PREVIEWLOOK_CHOICES_MAX];
    int n = previewlook_choices(PREVIEWLOOK_COLOUR, 0x123456, c);
    ASSERT_EQ(n, 4);
    ASSERT_EQ(c[0], 0x123456);
    ASSERT_EQ(c[1], 0x000000);
    n = previewlook_choices(PREVIEWLOOK_COLOUR, 0xFFFFFF, c);
    ASSERT_EQ(n, 3);
}

TEST(labels)
{
    char out[32];
    previewlook_label(PREVIEWLOOK_STYLE, PREVIEWLOOK_ROUNDED, out, sizeof(out));
    ASSERT_STREQ(out, "Rounded");
    previewlook_label(PREVIEWLOOK_RADIUS, 5, out, sizeof(out));
    ASSERT_STREQ(out, "5 px");
    previewlook_label(PREVIEWLOOK_OPACITY, 25, out, sizeof(out));
    ASSERT_STREQ(out, "25%");
    previewlook_label(PREVIEWLOOK_COLOUR, 0x808080, out, sizeof(out));
    ASSERT_STREQ(out, "Grey");
    previewlook_label(PREVIEWLOOK_COLOUR, 0x11AA22, out, sizeof(out));
    ASSERT_STREQ(out, "#11AA22");
}

TEST(width_read_as_open_mainui_reads_it)
{
    reset_dir();
    int v[PREVIEWLOOK_COUNT];
    const char *valid[][2] = {{"{\"width\":160}", "160"}, {"{\"width\":480}", "480"},
                              {"{\"width\":315}", "315"}, {"{\"width\":320.0}", "320"}};
    for (int i = 0; i < 4; i++) {
        put(valid[i][0]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_WIDTH], atoi(valid[i][1]));
    }
    const char *invalid[] = {"{\"width\":159}", "{\"width\":481}", "{\"width\":320.5}",
                             "{\"width\":\"320\"}", "{\"width\":null}", "{\"width\":true}",
                             "{\"width\":0}", "{\"width\":-1}"};
    for (int i = 0; i < 8; i++) {
        put(invalid[i]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_WIDTH], PREVIEWLOOK_WIDTH_DEFAULT);
    }
}

TEST(width_choices_default_then_160_to_480)
{
    int c[PREVIEWLOOK_CHOICES_MAX];
    int n = previewlook_choices(PREVIEWLOOK_WIDTH, PREVIEWLOOK_WIDTH_DEFAULT, c);
    ASSERT_EQ(n, 34);
    ASSERT_EQ(c[0], PREVIEWLOOK_WIDTH_DEFAULT);
    ASSERT_EQ(c[1], 160);
    ASSERT_EQ(c[33], 480);
    n = previewlook_choices(PREVIEWLOOK_WIDTH, 315, c);
    ASSERT_EQ(n, 35);
    int i = previewlook_index_of(c, n, 315);
    ASSERT_EQ(c[i - 1], 310);
    ASSERT_EQ(c[i + 1], 320);
    char out[32];
    previewlook_label(PREVIEWLOOK_WIDTH, PREVIEWLOOK_WIDTH_DEFAULT, out, sizeof(out));
    ASSERT_STREQ(out, "Default");
    previewlook_label(PREVIEWLOOK_WIDTH, 320, out, sizeof(out));
    ASSERT_STREQ(out, "320 px");
}

TEST(width_written_as_a_number_default_removes_it)
{
    reset_dir();
    put("{\"style\":\"rounded\",\"future\":1}");
    int saved[PREVIEWLOOK_COUNT], v[PREVIEWLOOK_COUNT];
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_WIDTH] = 320;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_TRUE(cJSON_IsNumber(cJSON_GetObjectItem(root, "width")));
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    cJSON_Delete(root);

    // a style change leaves the width alone
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_STYLE] = PREVIEWLOOK_CLASSIC;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    cJSON_Delete(root);

    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_WIDTH] = PREVIEWLOOK_WIDTH_DEFAULT;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "width"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    put("{\"width\":400,\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "width"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);
}

TEST(selected_on_top_read_written_and_restored)
{
    int v[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    reset_dir();
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_ONTOP], 0); // no file: Off

    // only true is On, as Open MainUI reads it (cJSON_IsTrue)
    const char *off[] = {"{\"selectedontop\":false}", "{\"selectedontop\":1}",
                         "{\"selectedontop\":\"true\"}", "{\"selectedontop\":null}"};
    for (size_t i = 0; i < sizeof(off) / sizeof(off[0]); i++) {
        put(off[i]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_ONTOP], 0);
    }
    put("{\"selectedontop\":true}");
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_ONTOP], 1);

    // On writes true and keeps the other keys
    put("{\"style\":\"rounded\",\"width\":320,\"future\":1}");
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_ONTOP] = 1;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "selectedontop")));
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    // a style or width change leaves it alone
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_STYLE] = PREVIEWLOOK_CLASSIC;
    v[PREVIEWLOOK_WIDTH] = PREVIEWLOOK_WIDTH_DEFAULT;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "selectedontop")));
    cJSON_Delete(root);

    // Off removes the key, the others stay
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_ONTOP] = 0;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "selectedontop"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    // Restore defaults removes it too
    put("{\"selectedontop\":true,\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "selectedontop"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);
}

TEST(selection_background_read_written_and_restored)
{
    int v[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    reset_dir();
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_CLIP], 0); // no file: Default

    put("{\"clipselection\":\"true\"}");
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_CLIP], 0);
    put("{\"clipselection\":true}");
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_CLIP], 1);

    int choices[PREVIEWLOOK_CHOICES_MAX];
    ASSERT_EQ(previewlook_choices(PREVIEWLOOK_CLIP, 0, choices), 2);
    char label[32];
    previewlook_label(PREVIEWLOOK_CLIP, 0, label, sizeof(label));
    ASSERT_STREQ(label, "Default");
    previewlook_label(PREVIEWLOOK_CLIP, 1, label, sizeof(label));
    ASSERT_STREQ(label, "Clipped");

    // Clipped writes true, keeps the others; a width change leaves it
    put("{\"selectedontop\":true,\"future\":1}");
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_CLIP] = 1;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_WIDTH] = 320;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "clipselection")));
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "selectedontop")));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    // Default removes the key
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_CLIP] = 0;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "clipselection"));
    cJSON_Delete(root);

    // Restore defaults removes it too
    put("{\"clipselection\":true,\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "clipselection"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);
}

TEST(position_read_written_and_restored)
{
    int v[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    reset_dir();
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_POSITION], 0); // no file: Right
    const char *right[] = {"{\"position\":\"right\"}", "{\"position\":\"Left\"}", "{\"position\":1}",
                           "{\"position\":true}", "{\"position\":null}", "{}"};
    for (size_t i = 0; i < sizeof(right) / sizeof(right[0]); i++) {
        put(right[i]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_POSITION], 0);
    }

    int choices[PREVIEWLOOK_CHOICES_MAX];
    ASSERT_EQ(previewlook_choices(PREVIEWLOOK_POSITION, 0, choices), 2);
    char label[32];
    previewlook_label(PREVIEWLOOK_POSITION, choices[0], label, sizeof(label));
    ASSERT_STREQ(label, "Right");
    previewlook_label(PREVIEWLOOK_POSITION, choices[1], label, sizeof(label));
    ASSERT_STREQ(label, "Left");

    // Left writes "left" and keeps every other key
    put("{\"style\":\"rounded\",\"width\":300,\"valign\":\"top\",\"enabled\":false,\"future\":1}");
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_POSITION] = 1;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_STREQ(cJSON_GetObjectItem(root, "position")->valuestring, "left");
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 300);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "valign")->valuestring, "top");
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "enabled")));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    ASSERT_EQ(cJSON_GetArraySize(root), 6);
    cJSON_Delete(root);
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_POSITION], 1);

    // Right removes the key, the others stay
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_POSITION] = 0;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "position"));
    ASSERT_EQ(cJSON_GetArraySize(root), 5);
    cJSON_Delete(root);

    // Restore defaults removes it too
    put("{\"position\":\"left\",\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "position"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);
}

// Every row of the page fits in its list (list_addItem drops what does not).
TEST(cover_look_page_has_room_for_every_row)
{
    FILE *f = fopen("../src/tweaks/game_lists.h", "r");
    ASSERT_NOT_NULL(f);
    static char buf[1 << 18];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    char *start = strstr(buf, "void menu_coverLook(void *_)");
    ASSERT_NOT_NULL(start);
    char *end = strstr(start, "menu_stack[++menu_level]");
    ASSERT_NOT_NULL(end);
    *end = 0;
    char *cap = strstr(start, "list_createWithTitle(");
    ASSERT_NOT_NULL(cap);
    int capacity = atoi(cap + strlen("list_createWithTitle("));
    int rows = 0;
    for (char *p = start; (p = strstr(p, "coverlook_add(PREVIEWLOOK_")) != NULL; p++)
        rows++;
    for (char *p = start; (p = strstr(p, "list_addItemWithInfoNote(&_menu_cover_look")) != NULL; p++)
        rows++;
    ASSERT_TRUE(rows >= 11);
    ASSERT_NOT_NULL(strstr(start, "coverlook_add(PREVIEWLOOK_POSITION, \"Preview position\""));
    ASSERT_TRUE(rows <= capacity);
    ASSERT_NOT_NULL(strstr(start, "coverlook_add(PREVIEWLOOK_CLIP, \"Selection background\""));
    // right below Preview width
    char *width = strstr(start, "coverlook_add(PREVIEWLOOK_WIDTH");
    char *valign = strstr(start, "coverlook_add(PREVIEWLOOK_VALIGN, \"Vertical alignment\"");
    ASSERT_NOT_NULL(width);
    ASSERT_NOT_NULL(valign);
    ASSERT_TRUE(strstr(width + 1, "coverlook_add(") == valign);
    ASSERT_TRUE(strstr(width + 1, "list_addItemWithInfoNote(") > valign);
    // Preview pane moved to the Previews page
    ASSERT_NULL(strstr(start, "\"Preview pane\""));
}

TEST(preview_pane_read_written_and_restored)
{
    int v[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    reset_dir();
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_ENABLED], 1); // no file: On
    const char *on[] = {"{\"enabled\":true}", "{\"enabled\":0}", "{\"enabled\":\"false\"}", "{}"};
    for (int i = 0; i < 4; i++) {
        put(on[i]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_ENABLED], 1);
    }
    put("{\"enabled\":false}");
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_ENABLED], 0);

    // Off writes false and keeps every other key
    put("{\"style\":\"rounded\",\"width\":300,\"valign\":\"top\",\"clipselection\":true,"
        "\"selectedontop\":true,\"future\":1}");
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_ENABLED] = 0;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "enabled")));
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 300);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "valign")->valuestring, "top");
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "clipselection")));
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "selectedontop")));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    // On removes the key
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_ENABLED] = 1;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "enabled"));
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 300);
    cJSON_Delete(root);

    put("{\"enabled\":false,\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "enabled"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);
}

TEST(vertical_alignment_read_written_and_restored)
{
    int v[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    reset_dir();
    previewlook_load(v);
    ASSERT_EQ(v[PREVIEWLOOK_VALIGN], PREVIEWLOOK_VALIGN_CENTER);
    const char *in[] = {"{\"valign\":\"top\"}", "{\"valign\":\"bottom\"}", "{\"valign\":\"center\"}",
                        "{\"valign\":\"Top\"}", "{\"valign\":1}"};
    const int want[] = {PREVIEWLOOK_VALIGN_TOP, PREVIEWLOOK_VALIGN_BOTTOM, PREVIEWLOOK_VALIGN_CENTER,
                        PREVIEWLOOK_VALIGN_CENTER, PREVIEWLOOK_VALIGN_CENTER};
    for (int i = 0; i < 5; i++) {
        put(in[i]);
        previewlook_load(v);
        ASSERT_EQ(v[PREVIEWLOOK_VALIGN], want[i]);
    }
    int choices[PREVIEWLOOK_CHOICES_MAX];
    ASSERT_EQ(previewlook_choices(PREVIEWLOOK_VALIGN, PREVIEWLOOK_VALIGN_CENTER, choices), 3);
    char label[32];
    previewlook_label(PREVIEWLOOK_VALIGN, choices[0], label, sizeof(label));
    ASSERT_STREQ(label, "Top");
    previewlook_label(PREVIEWLOOK_VALIGN, choices[1], label, sizeof(label));
    ASSERT_STREQ(label, "Center");
    previewlook_label(PREVIEWLOOK_VALIGN, choices[2], label, sizeof(label));
    ASSERT_STREQ(label, "Bottom");

    // Top writes "top", keeps the others; a style change leaves it
    put("{\"width\":300,\"future\":1}");
    previewlook_load(saved);
    memcpy(v, saved, sizeof(v));
    v[PREVIEWLOOK_VALIGN] = PREVIEWLOOK_VALIGN_TOP;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_STYLE] = PREVIEWLOOK_ROUNDED;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    cJSON *root = get_json();
    ASSERT_STREQ(cJSON_GetObjectItem(root, "valign")->valuestring, "top");
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 300);
    cJSON_Delete(root);

    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_VALIGN] = PREVIEWLOOK_VALIGN_BOTTOM;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_STREQ(cJSON_GetObjectItem(root, "valign")->valuestring, "bottom");
    cJSON_Delete(root);

    // Center removes the key
    memcpy(saved, v, sizeof(v));
    v[PREVIEWLOOK_VALIGN] = PREVIEWLOOK_VALIGN_CENTER;
    ASSERT_EQ(previewlook_save(v, saved), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "valign"));
    ASSERT_NOT_NULL(cJSON_GetObjectItem(root, "future"));
    cJSON_Delete(root);

    put("{\"valign\":\"bottom\",\"future\":1}");
    ASSERT_EQ(previewlook_restore(), PREVIEWLOOK_SAVED);
    root = get_json();
    ASSERT_NULL(cJSON_GetObjectItem(root, "valign"));
    cJSON_Delete(root);
}

int main(void)
{
    RUN_TEST(missing_file_is_open_mainui_defaults);
    RUN_TEST(values_read_as_open_mainui_reads_them);
    RUN_TEST(save_writes_only_the_keys_changed);
    RUN_TEST(save_without_a_change_writes_nothing);
    RUN_TEST(first_change_makes_the_file);
    RUN_TEST(damaged_file_is_left_alone);
    RUN_TEST(restore_removes_this_pages_keys_only);
    RUN_TEST(value_off_the_steps_is_kept_between_its_neighbours);
    RUN_TEST(colour_of_its_own_comes_first);
    RUN_TEST(labels);
    RUN_TEST(width_read_as_open_mainui_reads_it);
    RUN_TEST(width_choices_default_then_160_to_480);
    RUN_TEST(width_written_as_a_number_default_removes_it);
    RUN_TEST(selected_on_top_read_written_and_restored);
    RUN_TEST(selection_background_read_written_and_restored);
    RUN_TEST(cover_look_page_has_room_for_every_row);
    RUN_TEST(vertical_alignment_read_written_and_restored);
    RUN_TEST(preview_pane_read_written_and_restored);
    RUN_TEST(position_read_written_and_restored);

    (void)!system("rm -rf " TEST_DIR);
    TEST_REPORT();
    return test_failures;
}
