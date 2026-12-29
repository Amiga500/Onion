/**
 * @file test_tweaks_game_lists.c
 * @brief Tweaks > Game lists and Home screen, on the real files
 *
 * Runs the production code of tweaks/game_lists_core.h and tweaks/main_menu.h
 * against a temporary config folder:
 *  - title scrolling Off keeps .romListTitleScroll ("-1,<speed>"), so an
 *    update can't add the default back and turn scrolling on again;
 *  - the scroll speeds offered are the ones Open MainUI renders exactly;
 *  - Game Info auto scroll: no file is Off (and keeps the speed for later),
 *    an empty file is 1500 ms at 40 px/s;
 *  - console-view.json: Games and Expert views, other keys kept, the grid
 *    for both removes the file, a damaged file is not overwritten;
 *    Console pictures writes "thumbs" (and makes the folder);
 *  - key repeat at the stock values removes its file;
 *  - Main menu defaults show Apps (not Expert) and follow .showRecents and
 *    .showExpert, as Open MainUI reads them, and a first change keeps Apps;
 *  - Search shows off while its app is missing, as Open MainUI hides it,
 *    and main-menu.json still enables it for when the app is installed;
 *    the same for a custom action without its label and launch.
 *
 * Build and run: make -f Makefile.unit test_tweaks_game_lists
 */

#include "onion_test.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DIR "/tmp/onion_test_tweaks_game_lists"
#define GAMELISTS_CONFIG_DIR TEST_DIR
#define GAMELISTS_ROMWINIDX_PATH TEST_DIR "/appconfigs-romwinidx.json"
#define MAINMENU_CONFIG_DIR TEST_DIR
#define MAINMENU_SD_DIR TEST_DIR "/sd"
#define CONSOLEVIEW_THUMBS_PARENT TEST_DIR "/app"
#define CONSOLEVIEW_SET_CMD "d='" TEST_DIR "/app'; make() { [ ! -e \"$d/full\" ] && mkdir -p \"$d/consoles-$1\" && : > \"$d/consoles-$1/.ready\"; }; make "
#define GAMELISTS_THEME_RESCALE_SCRIPT TEST_DIR "/rescale.sh"

#include "../src/tweaks/game_lists_core.h"

/* main_menu.h uses the Tweaks menu state from appstate.h. */
#define SYSTEM_LANG_H__
typedef int lang_hash;
static char **lang_list = NULL;
#ifndef LANG_MAX
#define LANG_MAX 400
#endif
#include "components/list.h"
static List *menu_stack[5];
static int menu_level = 0;
static bool header_changed = false;
static List _menu_game_lists;
static List _menu_home_screen, _menu_tabs_menus, _menu_main_menu_items, _menu_main_context_items, _menu_console_view,
    _menu_carousel_look, _menu_carousel_movement, _menu_game_menus, _menu_game_info_menu, _menu_saved_games,
    _menu_list_section, _menu_glo, _menu_settings_order;
static bool test_glo_network = true;
#define GLO_HAS_NETWORK test_glo_network
#include "../src/tweaks/main_menu.h"
/* Home screen > Manage consoles: its page is manage_consoles_menu.h (SDL) */
void menu_manageConsoles(void *_) { (void)_; }
void item_tweaksFirstPage(List *list) { (void)list; }
void item_quickMenu(List *list) { (void)list; }
void menu_manageApps(void *_) { (void)_; }
void menu_systemStartup(void *_) { (void)_; }
/* Settings order's Default order asks with reset.h's dialogs (SDL) */
bool _confirmReset(const char *t, const char *m) { (void)t; (void)m; return true; }
void _notifyResetDone(const char *t) { (void)t; }
/* Cover look's errors: info_dialog.h (SDL) */
static int test_error_shown = 0;
void __showInfoDialogButton(const char *t, const char *m) { (void)t; (void)m; test_error_shown++; }

/* game_lists.h: its menus, with appstate.h's lists declared here. */
#define TWEAKS_APPSTATE_H__
static List _menu_game_lists_layout, _menu_game_lists_scrolling, _menu_game_lists_previews, _menu_cover_look;
#include "../src/tweaks/game_lists.h"

void SDL_FreeSurface(SDL_Surface *surface) { (void)surface; }

static bool source_has(const char *path, const char *text);

static void reset_dir(void)
{
    (void)!system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR);
}

static void read_file(const char *path, char *out, size_t size)
{
    out[0] = '\0';
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return;
    size_t n = fread(out, 1, size - 1, fp);
    out[n] = '\0';
    fclose(fp);
}

static void touch(const char *path)
{
    FILE *fp = fopen(path, "w");
    if (fp != NULL)
        fclose(fp);
}

/* ---- Title scrolling ---- */

TEST(scroll_off_keeps_the_file)
{
    reset_dir();
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "1000,50\n");
    ASSERT_TRUE(gamelists_store_scroll(GAMELISTS_SCROLL_OFF, 50));
    char text[64];
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "-1,50\n");
}

TEST(scroll_off_reads_back_as_off_with_its_speed)
{
    reset_dir();
    gamelists_store_scroll(GAMELISTS_SCROLL_OFF, 150);
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(delay, GAMELISTS_SCROLL_OFF);
    ASSERT_EQ(speed, 150);
    ASSERT_EQ(gamelists_value_scroll_delay(), 0);
}

TEST(scroll_on_again_keeps_the_speed)
{
    reset_dir();
    gamelists_store_scroll(GAMELISTS_SCROLL_OFF, 150);
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    gamelists_store_scroll(1000, speed);
    char text[64];
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "1000,150\n");
}

TEST(scroll_missing_file_is_off)
{
    reset_dir();
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(delay, GAMELISTS_SCROLL_OFF);
    ASSERT_EQ(speed, GAMELISTS_SCROLL_DEFAULT_SPEED);
}

TEST(scroll_default_file_maps_to_menu)
{
    reset_dir();
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "1000,50");
    char label[64];
    gamelists_label_scroll_delay(gamelists_value_scroll_delay(), label, sizeof(label));
    ASSERT_STREQ(label, "1000 ms (default)");
    gamelists_label_scroll_speed(gamelists_value_scroll_speed(), label, sizeof(label));
    ASSERT_STREQ(label, "50 px/s (default)");
}

/* "(default)": the value a new install starts with, on every number of
   the Game lists menus; the shipped title scroll file says which. */
TEST(default_values_are_marked)
{
    char label[64];
    FILE *fp = fopen("../static/configs/.tmp_update/config/.romListTitleScroll", "r");
    ASSERT_TRUE(fp != NULL);
    int delay = 0, speed = 0;
    ASSERT_EQ(fscanf(fp, "%d,%d", &delay, &speed), 2);
    fclose(fp);
    ASSERT_EQ(delay, GAMELISTS_SCROLL_DEFAULT_DELAY);
    ASSERT_EQ(speed, GAMELISTS_SCROLL_DEFAULT_SPEED);

    gamelists_label_rows(0, label, sizeof(label));
    ASSERT_STREQ(label, "6 (default)");
    gamelists_label_rows(1, label, sizeof(label));
    ASSERT_STREQ(label, "7 rows");
    gamelists_label_scroll_delay(0, label, sizeof(label));
    ASSERT_STREQ(label, "Off");
    gamelists_label_scroll_delay(12, label, sizeof(label));
    ASSERT_STREQ(label, "1250 ms");
    gamelists_label_scroll_speed(1, label, sizeof(label));
    ASSERT_STREQ(label, "25 px/s");
    gamelists_label_repeat_delay(8, label, sizeof(label));
    ASSERT_STREQ(label, "500 ms (default)");
    gamelists_label_repeat_delay(9, label, sizeof(label));
    ASSERT_STREQ(label, "550 ms");
    gamelists_label_repeat_interval(7, label, sizeof(label));
    ASSERT_STREQ(label, "100 ms (default)");
    gamelists_label_repeat_interval(8, label, sizeof(label));
    ASSERT_STREQ(label, "120 ms");
    gamelists_label_video_preview(1, label, sizeof(label));
    ASSERT_STREQ(label, "Manual");
    gamelists_label_video_preview(2, label, sizeof(label));
    ASSERT_STREQ(label, "Immediate");
    gamelists_label_info_scroll_speed(3, label, sizeof(label));
    ASSERT_STREQ(label, "20 px/s (default)");
    gamelists_label_info_scroll_speed(4, label, sizeof(label));
    ASSERT_STREQ(label, "25 px/s");
    ASSERT_TRUE(source_has("../src/tweaks/game_lists.h", "{\"Rolling (default)\", \"Bounce\"}"));
}

/* Open MainUI 1.1.0: "<delay>,<speed>,bounce". Rolling stays two values. */
TEST(scroll_style_bounce_is_read)
{
    reset_dir();
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700,125,bounce\n");
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_BOUNCE);
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(delay, 700);
    ASSERT_EQ(speed, 125);
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700,125,rolling\n");
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_ROLLING);
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(delay, 700);
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700,125\n");
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_ROLLING);
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700, 125 , bounce \n");
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_BOUNCE);
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(speed, 125);
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700,125,bouncy\n");
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_ROLLING);
}

TEST(scroll_style_written_and_kept)
{
    reset_dir();
    char text[64];
    gamelists_store_scroll(1000, 50);
    ASSERT_TRUE(gamelists_set_scroll_style(GAMELISTS_SCROLL_BOUNCE));
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "1000,50,bounce\n");
    /* A new delay or speed keeps Bounce, Off too. */
    gamelists_store_scroll(500, 50);
    gamelists_store_scroll(500, 150);
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "500,150,bounce\n");
    gamelists_store_scroll(GAMELISTS_SCROLL_OFF, 150);
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "-1,150,bounce\n");
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    ASSERT_EQ(delay, GAMELISTS_SCROLL_OFF);
    ASSERT_EQ(speed, 150);
    /* Rolling goes back to two values, as older launchers read them. */
    gamelists_store_scroll(500, 150);
    ASSERT_TRUE(gamelists_set_scroll_style(GAMELISTS_SCROLL_ROLLING));
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "500,150\n");
}

TEST(scroll_style_without_file)
{
    reset_dir();
    ASSERT_EQ(gamelists_scroll_style(), GAMELISTS_SCROLL_ROLLING);
    ASSERT_TRUE(gamelists_set_scroll_style(GAMELISTS_SCROLL_BOUNCE));
    char text[64];
    read_file(GAMELISTS_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "-1,50,bounce\n");
}

/* Open MainUI 1.1.0: .romListVideoPreview, a delay in ms, 1000 when empty. */
TEST(video_preview_off_without_file)
{
    reset_dir();
    ASSERT_EQ(gamelists_load_video_preview(), GAMELISTS_VIDEO_OFF);
    char label[64];
    gamelists_label_video_preview(gamelists_value_video_preview(), label, sizeof(label));
    ASSERT_STREQ(label, "Off (default)");
}

TEST(video_preview_written_and_read)
{
    reset_dir();
    char text[32], label[64];
    ASSERT_TRUE(gamelists_store_video_preview(1500));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "1500\n");
    ASSERT_EQ(gamelists_load_video_preview(), 1500);
    gamelists_label_video_preview(gamelists_value_video_preview(), label, sizeof(label));
    ASSERT_STREQ(label, "After 1500 ms");
    ASSERT_TRUE(gamelists_store_video_preview(0));
    gamelists_label_video_preview(gamelists_value_video_preview(), label, sizeof(label));
    ASSERT_STREQ(label, "Immediate");
    ASSERT_TRUE(gamelists_store_video_preview(GAMELISTS_VIDEO_OFF));
    ASSERT_EQ(access(GAMELISTS_VIDEO_PREVIEW_PATH, F_OK), -1);
}

TEST(video_preview_empty_file_is_1000ms)
{
    reset_dir();
    touch(GAMELISTS_VIDEO_PREVIEW_PATH);
    ASSERT_EQ(gamelists_load_video_preview(), 1000);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "abc\n");
    ASSERT_EQ(gamelists_load_video_preview(), 1000);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "1200\n");
    char label[64];
    gamelists_label_video_preview(gamelists_value_video_preview(), label, sizeof(label));
    ASSERT_STREQ(label, "After 1000 ms"); /* nearest offered */
}

/* Open MainUI 1.1.0 rc4: "<delay>,fullscreen" plays the video full screen,
 * "<delay>" or "<delay>,cover" where the cover is. */
TEST(video_preview_size_read)
{
    reset_dir();
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER;
    int size;
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "1000,fullscreen\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 1000);
    ASSERT_EQ(size, GAMELISTS_VIDEO_FULLSCREEN);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "500,cover\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 500);
    ASSERT_EQ(size, GAMELISTS_VIDEO_COVER);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "750, fullscreen \n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 750);
    ASSERT_EQ(size, GAMELISTS_VIDEO_FULLSCREEN);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, ",fullscreen\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 1000); /* no delay: 1000 ms */
    ASSERT_EQ(size, GAMELISTS_VIDEO_FULLSCREEN);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "250,fullscreenx\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 250);
    ASSERT_EQ(size, GAMELISTS_VIDEO_COVER); /* only the exact word */
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "250\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 250);
    ASSERT_EQ(size, GAMELISTS_VIDEO_COVER);
}

/* After Open MainUI 1.2.2 rc3: .romListJumpLetter, a flag. */
TEST(jump_letter)
{
    reset_dir();
    ASSERT_EQ(gamelists_value_jump_letter(), 0);
    ListItem item = {.value = 1};
    gamelists_action_jump_letter(&item);
    ASSERT_EQ(access(GAMELISTS_CONFIG_DIR "/.romListJumpLetter", F_OK), 0);
    ASSERT_EQ(gamelists_value_jump_letter(), 1);
    item.value = 0;
    gamelists_action_jump_letter(&item);
    ASSERT_EQ(gamelists_value_jump_letter(), 0);
}

/* After Open MainUI 1.2.2 rc3: "manual", with or without the size. */
TEST(video_preview_manual)
{
    reset_dir();
    char text[64];
    int size;
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER;
    ASSERT_TRUE(gamelists_store_video_preview(GAMELISTS_VIDEO_MANUAL));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "manual\n");
    ASSERT_EQ(gamelists_value_video_preview(), 1);
    ASSERT_TRUE(gamelists_set_video_size(GAMELISTS_VIDEO_FULLSCREEN));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "manual,fullscreen\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), GAMELISTS_VIDEO_MANUAL);
    ASSERT_EQ(size, GAMELISTS_VIDEO_FULLSCREEN);
    /* the size stays, through a delay and Off */
    ASSERT_TRUE(gamelists_store_video_preview(500));
    ASSERT_TRUE(gamelists_store_video_preview(GAMELISTS_VIDEO_OFF));
    ASSERT_EQ(access(GAMELISTS_VIDEO_PREVIEW_PATH, F_OK), -1);
    ASSERT_TRUE(gamelists_store_video_preview(GAMELISTS_VIDEO_MANUAL));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "manual,fullscreen\n");
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, " manual , fullscreen\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), GAMELISTS_VIDEO_MANUAL);
    ASSERT_EQ(size, GAMELISTS_VIDEO_FULLSCREEN);
    gamelists_write_text(GAMELISTS_VIDEO_PREVIEW_PATH, "manually\n");
    ASSERT_EQ(gamelists_read_video_preview(&size), 1000); /* only the word */
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER;
}

TEST(video_preview_size_and_delay_keep_each_other)
{
    reset_dir();
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER;
    char text[32];
    ASSERT_TRUE(gamelists_store_video_preview(500));
    ASSERT_TRUE(gamelists_set_video_size(GAMELISTS_VIDEO_FULLSCREEN));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "500,fullscreen\n");
    ASSERT_TRUE(gamelists_store_video_preview(2000));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "2000,fullscreen\n");
    ASSERT_TRUE(gamelists_set_video_size(GAMELISTS_VIDEO_COVER));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "2000\n"); /* cover as the delay alone, read by every rc */
    ASSERT_EQ(gamelists_video_size(), GAMELISTS_VIDEO_COVER);
}

TEST(video_preview_size_waits_while_off)
{
    reset_dir();
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER;
    char text[32];
    /* Off, then Full screen: no file appears, the size waits for a delay. */
    ASSERT_TRUE(gamelists_set_video_size(GAMELISTS_VIDEO_FULLSCREEN));
    ASSERT_EQ(access(GAMELISTS_VIDEO_PREVIEW_PATH, F_OK), -1);
    ASSERT_EQ(gamelists_video_size(), GAMELISTS_VIDEO_FULLSCREEN);
    ASSERT_TRUE(gamelists_store_video_preview(1000));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "1000,fullscreen\n");
    /* Off and on again keeps Full screen. */
    ASSERT_TRUE(gamelists_store_video_preview(GAMELISTS_VIDEO_OFF));
    ASSERT_EQ(access(GAMELISTS_VIDEO_PREVIEW_PATH, F_OK), -1);
    ASSERT_EQ(gamelists_video_size(), GAMELISTS_VIDEO_FULLSCREEN);
    ASSERT_TRUE(gamelists_store_video_preview(250));
    read_file(GAMELISTS_VIDEO_PREVIEW_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "250,fullscreen\n");
}

TEST(scroll_speeds_are_rendered_exactly)
{
    /* Open MainUI moves a whole number of pixels per 40 ms frame. */
    for (int i = 0; i < GAMELISTS_ARRAY_COUNT(gamelists_scroll_speeds); i++) {
        int speed = gamelists_scroll_speeds[i];
        ASSERT_TRUE(speed == 5 || speed % 25 == 0);
        ASSERT_TRUE(speed >= 5 && speed <= 400);
    }
}

TEST(scroll_speed_snaps_to_offered_value)
{
    reset_dir();
    gamelists_write_text(GAMELISTS_SCROLL_PATH, "700,120");
    char label[64];
    gamelists_label_scroll_speed(gamelists_value_scroll_speed(), label, sizeof(label));
    ASSERT_STREQ(label, "125 px/s");
}

TEST(pair_parser_accepts_open_mainui_forms)
{
    int a, b;
    ASSERT_TRUE(gamelists_parse_pair("1000,50", &a, &b));
    ASSERT_EQ(a, 1000);
    ASSERT_EQ(b, 50);
    ASSERT_TRUE(gamelists_parse_pair("500 25\n", &a, &b));
    ASSERT_EQ(b, 25);
    ASSERT_TRUE(gamelists_parse_pair("-1,120", &a, &b));
    ASSERT_EQ(a, -1);
    ASSERT_FALSE(gamelists_parse_pair("1000", &a, &b));
    ASSERT_FALSE(gamelists_parse_pair("", &a, &b));
    ASSERT_FALSE(gamelists_parse_pair(NULL, &a, &b));
}

/* ---- Key repeat, rows, font ---- */

TEST(repeat_stock_values_remove_the_file)
{
    reset_dir();
    ASSERT_TRUE(gamelists_store_repeat(300, 50));
    ASSERT_EQ(access(GAMELISTS_REPEAT_PATH, F_OK), 0);
    ASSERT_TRUE(gamelists_store_repeat(500, 100));
    ASSERT_TRUE(access(GAMELISTS_REPEAT_PATH, F_OK) != 0);
}

TEST(rows_and_font_menu_values)
{
    reset_dir();
    ASSERT_EQ(gamelists_value_rows(), 0);
    gamelists_write_int(GAMELISTS_ROWS_PATH, 9);
    ASSERT_EQ(gamelists_value_rows(), 3);
    gamelists_write_int(GAMELISTS_ROWS_PATH, 99);
    ASSERT_EQ(gamelists_rows(), GAMELISTS_ROWS_MAX);

    char label[64];
    ASSERT_EQ(gamelists_value_font(), 0);
    gamelists_label_font(0, label, sizeof(label));
    ASSERT_STREQ(label, "Theme default");
    gamelists_write_int(GAMELISTS_FONT_PATH, 24);
    gamelists_label_font(gamelists_value_font(), label, sizeof(label));
    ASSERT_STREQ(label, "24 px");
}

/* Game Info's text size (Open MainUI 1.2.1, Rob's plan): Default without
 * the file, 15..36 written as a plain number, Default removes it, a size
 * out of the range shows as Default (MainUI ignores it too). */
TEST(game_info_font_size)
{
    char label[64];
    remove(GAMELISTS_INFO_FONT_PATH);
    ASSERT_EQ(gamelists_value_info_font(), 0);
    gamelists_label_info_font(0, label, sizeof(label));
    ASSERT_STREQ(label, "Default");

    ListItem item = {.value = 25 - GAMELISTS_INFO_FONT_MIN + 1};
    gamelists_action_info_font(&item);
    char text[32] = "";
    read_file(GAMELISTS_INFO_FONT_PATH, text, sizeof(text));
    ASSERT_EQ(atoi(text), 25);
    ASSERT_EQ(gamelists_value_info_font(), item.value);
    gamelists_label_info_font(gamelists_value_info_font(), label, sizeof(label));
    ASSERT_STREQ(label, "25 px");

    item.value = GAMELISTS_INFO_FONT_MAX - GAMELISTS_INFO_FONT_MIN + 1;
    gamelists_action_info_font(&item);
    gamelists_label_info_font(gamelists_value_info_font(), label, sizeof(label));
    ASSERT_STREQ(label, "36 px");

    gamelists_write_int(GAMELISTS_INFO_FONT_PATH, 40);
    ASSERT_EQ(gamelists_value_info_font(), 0);

    item.value = 0;
    gamelists_action_info_font(&item);
    ASSERT_EQ(access(GAMELISTS_INFO_FONT_PATH, F_OK), -1);

    /* the game list's size is a file of its own, left as it was */
    gamelists_write_int(GAMELISTS_FONT_PATH, 30);
    item.value = 20 - GAMELISTS_INFO_FONT_MIN + 1;
    gamelists_action_info_font(&item);
    read_file(GAMELISTS_FONT_PATH, text, sizeof(text));
    ASSERT_EQ(atoi(text), 30);
}

/* A new row count drops the saved list positions: the device's file and
 * its copy on the card, which runtime.sh puts back at boot (v5-alpha
 * ba86c834, not ported: after a power cut the old positions came back). */
TEST(rows_change_drops_both_saved_positions)
{
    reset_dir();
    char sd_copy[512];
    snprintf(sd_copy, sizeof(sd_copy), "%s/romwinidx.json", GAMELISTS_CONFIG_DIR);
    FILE *f = fopen(GAMELISTS_ROMWINIDX_PATH, "w");
    if (f) fclose(f);
    f = fopen(sd_copy, "w");
    if (f) fclose(f);
    ListItem item = {0};
    item.value = 2; /* a row count other than the current one */
    gamelists_action_rows(&item);
    ASSERT_TRUE(access(GAMELISTS_ROMWINIDX_PATH, F_OK) != 0);
    ASSERT_TRUE(access(sd_copy, F_OK) != 0);
}

TEST(write_leaves_no_temporary_file)
{
    reset_dir();
    gamelists_write_int(GAMELISTS_ROWS_PATH, 8);
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", GAMELISTS_ROWS_PATH, (long)getpid());
    ASSERT_TRUE(access(tmp, F_OK) != 0);
}

/* ---- Main menu ---- */

TEST(main_menu_default_shows_apps_not_expert)
{
    reset_dir();
    bool menu[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(menu, context);
    ASSERT_FALSE(menu[0]); /* Recents */
    ASSERT_TRUE(menu[1]);  /* Favorites */
    ASSERT_TRUE(menu[2]);  /* Games */
    ASSERT_FALSE(menu[3]); /* Expert */
    ASSERT_TRUE(menu[4]);  /* Apps */
    ASSERT_TRUE(menu[5]);  /* Settings */
}

TEST(main_menu_default_follows_legacy_markers)
{
    reset_dir();
    touch(TEST_DIR "/.showRecents");
    touch(TEST_DIR "/.showExpert");
    bool menu[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(menu, context);
    ASSERT_TRUE(menu[0]);
    ASSERT_TRUE(menu[3]);
}

TEST(main_menu_first_change_keeps_apps)
{
    reset_dir();
    ASSERT_TRUE(mainmenu_store_menu_item(0, true)); /* show Recents */
    bool menu[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(menu, context);
    ASSERT_TRUE(menu[0]);
    ASSERT_TRUE(menu[4]); /* Apps still there */
    ASSERT_FALSE(menu[3]);

    char text[2048];
    read_file(TEST_DIR "/main-menu.json", text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"apps\":\ttrue") != NULL || strstr(text, "\"apps\": true") != NULL);
}

TEST(main_menu_unnamed_section_follows_marker)
{
    reset_dir();
    gamelists_write_text(TEST_DIR "/main-menu.json", "{\"menu\": {\"games\": true, \"apps\": true}}");
    touch(TEST_DIR "/.showExpert");
    bool menu[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(menu, context);
    ASSERT_TRUE(menu[3]);  /* not named: marker */
    ASSERT_FALSE(menu[1]); /* not named, no marker: hidden, as Open MainUI */
}

TEST(main_menu_explicit_false_beats_marker)
{
    reset_dir();
    gamelists_write_text(TEST_DIR "/main-menu.json", "{\"menu\": {\"games\": true, \"expert\": false}}");
    touch(TEST_DIR "/.showExpert");
    bool menu[MAINMENU_MENU_COUNT], context[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_states(menu, context);
    ASSERT_FALSE(menu[3]);
}

static void install_app(const char *name)
{
    char command[256];
    snprintf(command, sizeof(command), "mkdir -p " TEST_DIR "/sd/App/%s && touch " TEST_DIR "/sd/App/%s/launch.sh", name, name);
    (void)!system(command);
}

TEST(search_without_app_shows_off)
{
    reset_dir();
    install_app("Tweaks");
    bool menu[MAINMENU_MENU_COUNT], shown[MAINMENU_CONTEXT_COUNT], stored[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu, shown);
    ASSERT_FALSE(shown[2]); /* Search: no App/Search/launch.sh */
    ASSERT_TRUE(shown[1]);  /* Refresh all roms */
    ASSERT_TRUE(shown[10]); /* Tweaks */
    mainmenu_load_states(menu, stored);
    ASSERT_TRUE(stored[2]); /* the default itself is unchanged */

    install_app("Search");
    mainmenu_load_shown_states(menu, shown);
    ASSERT_TRUE(shown[2]);
}

TEST(search_named_in_file_without_app_shows_off)
{
    reset_dir();
    gamelists_write_text(TEST_DIR "/main-menu.json", "{\"context\": {\"search\": true}}");
    bool menu[MAINMENU_MENU_COUNT], shown[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu, shown);
    ASSERT_FALSE(shown[2]);
    install_app("Search");
    mainmenu_load_shown_states(menu, shown);
    ASSERT_TRUE(shown[2]);
}

TEST(other_change_keeps_search_for_later_install)
{
    reset_dir();
    ListItem item = {.item_type = TOGGLE, .value = 1, .action_id = 0}; /* Shutdown */
    mainmenu_action_context_item(&item);
    ASSERT_EQ(item.value, 1);

    char text[2048];
    read_file(TEST_DIR "/main-menu.json", text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"search\":\ttrue") != NULL);
    install_app("Search");
    bool menu[MAINMENU_MENU_COUNT], shown[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu, shown);
    ASSERT_TRUE(shown[2]);
}

TEST(search_toggle_without_app_stays_off)
{
    reset_dir();
    ListItem item = {.item_type = TOGGLE, .value = 1, .action_id = 2};
    mainmenu_action_context_item(&item);
    ASSERT_EQ(item.value, 0);
}

TEST(custom_action_without_definition_shows_off)
{
    reset_dir();
    gamelists_write_text(TEST_DIR "/main-menu.json",
                         "{\"context\": {\"custom1\": true, \"custom2\": true},"
                         " \"custom\": {\"custom2\": {\"label\": \"Wi-Fi\","
                         " \"launch\": \"/mnt/SDCARD/App/wifi.sh\"}}}");
    bool menu[MAINMENU_MENU_COUNT], shown[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu, shown);
    ASSERT_FALSE(shown[11]); /* custom1: enabled, not defined */
    ASSERT_TRUE(shown[12]);  /* custom2: enabled and defined */
    ASSERT_FALSE(shown[13]); /* custom3: neither */

    ListItem item = {.item_type = TOGGLE, .value = 1, .action_id = 13};
    mainmenu_action_context_item(&item);
    ASSERT_EQ(item.value, 0);
}

TEST(custom_action_needs_label_and_launch)
{
    reset_dir();
    gamelists_write_text(TEST_DIR "/main-menu.json",
                         "{\"context\": {\"custom1\": true},"
                         " \"custom\": {\"custom1\": {\"label\": \"\", \"launch\": \"x.sh\"}}}");
    bool menu[MAINMENU_MENU_COUNT], shown[MAINMENU_CONTEXT_COUNT];
    mainmenu_load_shown_states(menu, shown);
    ASSERT_FALSE(shown[11]);
}

/* ---- Game Info auto scroll ---- */

TEST(info_scroll_off_without_file)
{
    reset_dir();
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, GAMELISTS_INFO_SCROLL_OFF);
    ASSERT_EQ(gamelists_value_info_scroll_delay(), 0);
    char label[64];
    gamelists_label_info_scroll_delay(0, label, sizeof(label));
    ASSERT_STREQ(label, "Off (default)");
}

TEST(info_scroll_empty_file_is_2000ms_20px)
{
    reset_dir();
    touch(GAMELISTS_INFO_SCROLL_PATH);
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, 2000);
    ASSERT_EQ(speed, 20);
}

TEST(info_scroll_written_and_read)
{
    reset_dir();
    ASSERT_TRUE(gamelists_store_info_scroll(2000, 30));
    char text[64];
    read_file(GAMELISTS_INFO_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "2000,30\n");
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, 2000);
    ASSERT_EQ(speed, 30);
    gamelists_write_text(GAMELISTS_INFO_SCROLL_PATH, "99999,500\n");
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, 30000);
    ASSERT_EQ(speed, 150);
    gamelists_write_text(GAMELISTS_INFO_SCROLL_PATH, "800\n");
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, 800);
    ASSERT_EQ(speed, 20);
}

TEST(info_scroll_off_removes_the_file_and_keeps_the_speed)
{
    reset_dir();
    gamelists_store_info_scroll(1000, 75);
    ASSERT_TRUE(gamelists_store_info_scroll(GAMELISTS_INFO_SCROLL_OFF, 75));
    ASSERT_TRUE(access(GAMELISTS_INFO_SCROLL_PATH, F_OK) != 0);
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    ASSERT_EQ(delay, GAMELISTS_INFO_SCROLL_OFF);
    ASSERT_EQ(speed, 75);
    gamelists_store_info_scroll(500, speed);
    char text[64];
    read_file(GAMELISTS_INFO_SCROLL_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "500,75\n");
}

/* ---- Console view ---- */

TEST(console_view_missing_file_is_grid)
{
    reset_dir();
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_GRID);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_EXPERT), CONSOLEVIEW_GRID);
}

TEST(console_view_written_and_read)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_CAROUSEL));
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_LIST));
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_CAROUSEL);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_EXPERT), CONSOLEVIEW_LIST);
    char text[256];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"games\":\t\"carousel\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"expert\":\t\"list\"") != NULL);
}

TEST(console_view_keeps_the_other_keys)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\n  // mine\n  \"thumbs\": \"/mnt/SDCARD/miyoo/app/consoles\",\n"
                         "  \"count\": false,\n  \"carousel\": {\"labels\": true},\n}\n");
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_CAROUSEL));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "/mnt/SDCARD/miyoo/app/consoles") != NULL);
    ASSERT_TRUE(strstr(text, "\"count\":\tfalse") != NULL);
    ASSERT_TRUE(strstr(text, "\"labels\":\ttrue") != NULL);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_CAROUSEL);
    /* Back to the grid keeps the file, as it has other keys. */
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_GRID));
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) == 0);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_GRID);
}

TEST(console_view_grid_for_both_removes_the_file)
{
    reset_dir();
    consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_LIST);
    consoleview_store_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_CAROUSEL);
    consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_GRID);
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) == 0);
    consoleview_store_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_GRID);
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) != 0);
}

TEST(console_view_damaged_file_is_left_alone)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"games\": \"list\"");
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_GRID);
    ASSERT_FALSE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_CAROUSEL));
    char text[64];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{\"games\": \"list\"");
}

TEST(console_view_unknown_value_is_grid)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"games\": \"Carousel\", \"expert\": 1}");
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_GRID);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_EXPERT), CONSOLEVIEW_GRID);
}

TEST(console_pictures_on_writes_the_folder_and_creates_it)
{
    reset_dir();
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_THEME);
    ASSERT_TRUE(consoleview_store_thumbs(CONSOLEVIEW_THUMBS_KYLEBING));
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_KYLEBING);
    char text[256];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"thumbs\":\t\"" CONSOLEVIEW_THUMBS_DIR "\"") != NULL);
    struct stat st;
    ASSERT_TRUE(stat(CONSOLEVIEW_THUMBS_DIR, &st) == 0 && S_ISDIR(st.st_mode));
    /* The views keep it. */
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_CAROUSEL));
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_KYLEBING);
}

TEST(console_pictures_keep_a_folder_already_named)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"thumbs\": \"/mnt/SDCARD/Mine\"}");
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_OTHER);
    ASSERT_TRUE(consoleview_store_thumbs(CONSOLEVIEW_THUMBS_OTHER));
    char text[256];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "/mnt/SDCARD/Mine") != NULL);
    /* Another choice, then back to it. */
    ASSERT_TRUE(consoleview_store_thumbs(CONSOLEVIEW_THUMBS_KYLEBING));
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_KYLEBING);
    ASSERT_TRUE(consoleview_store_thumbs(CONSOLEVIEW_THUMBS_OTHER));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "/mnt/SDCARD/Mine") != NULL);
}

static int set_runs;
void _runCommandPopup(const char *title, const char *cmd)
{
    set_runs++;
    ASSERT_TRUE(strncmp(cmd, CONSOLEVIEW_SET_CMD, strlen(CONSOLEVIEW_SET_CMD)) == 0);
    if (system(cmd) != 0)
        printf("%s: not made\n", title);
}

TEST(another_set_made_once_when_chosen)
{
    reset_dir();
    ASSERT_EQ(system("rm -rf '" CONSOLEVIEW_THUMBS_DIR "-redonion' '" CONSOLEVIEW_THUMBS_DIR "-realistic' '" CONSOLEVIEW_THUMBS_PARENT "/full'"), 0);
    consoleview_store_thumbs(CONSOLEVIEW_THUMBS_KYLEBING);
    ListItem item = {.value = CONSOLEVIEW_THUMBS_REDONION};
    set_runs = 0;
    /* They could not be made: the choice stays as it was. */
    gamelists_write_text(CONSOLEVIEW_THUMBS_PARENT "/full", "x");
    consoleview_action_thumbs(&item);
    ASSERT_EQ(set_runs, 1);
    ASSERT_EQ(item.value, CONSOLEVIEW_THUMBS_KYLEBING);
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_KYLEBING);
    remove(CONSOLEVIEW_THUMBS_PARENT "/full");
    item.value = CONSOLEVIEW_THUMBS_REDONION;
    consoleview_action_thumbs(&item);
    ASSERT_EQ(set_runs, 2);
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_REDONION);
    char text[256];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, CONSOLEVIEW_THUMBS_DIR "-redonion\"") != NULL);
    /* Already there: nothing to wait for. */
    consoleview_store_thumbs(CONSOLEVIEW_THUMBS_THEME);
    consoleview_action_thumbs(&item);
    ASSERT_EQ(set_runs, 2);
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_REDONION);
    /* The realistic ones have their own folder. */
    item.value = CONSOLEVIEW_THUMBS_REALISTIC;
    consoleview_action_thumbs(&item);
    ASSERT_EQ(set_runs, 3);
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_REALISTIC);
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, CONSOLEVIEW_THUMBS_DIR "-realistic\"") != NULL);
}

TEST(console_pictures_off_removes_the_key)
{
    reset_dir();
    consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_LIST);
    consoleview_store_thumbs(CONSOLEVIEW_THUMBS_KYLEBING);
    ASSERT_TRUE(consoleview_store_thumbs(CONSOLEVIEW_THUMBS_THEME));
    ASSERT_EQ(consoleview_thumbs(), CONSOLEVIEW_THUMBS_THEME);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_LIST);
    /* Grid and no pictures is stock: no file. */
    consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_GRID);
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) != 0);
}

/* list_addItem() drops items past the capacity a menu is created with, so
 * every Tweaks menu built with a fixed number must have room for all the
 * items it may add. Each list_addItem up to the menu's push is counted,
 * also the ones behind a device check: the bound holds on every model. */
static int menus_overflowing(const char *path, int *menus)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return 1;
    static char src[1 << 20];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';

    int overflows = 0;
    for (char *p = src; (p = strstr(p, "list_create")) != NULL; p++) {
        char *open = p + strlen("list_create");
        if (strncmp(open, "WithTitle", 9) == 0)
            open += 9;
        else if (strncmp(open, "WithSticky", 10) == 0)
            open += 10;
        if (*open != '(' || !isdigit((unsigned char)open[1]))
            continue; /* not a call with a number */
        char *after = NULL;
        int capacity = (int)strtol(open + 1, &after, 10);
        while (*after == ' ')
            after++;
        if (*after != ',')
            continue; /* a computed size: 1 + n */
        char *end = strstr(open, "menu_stack[++menu_level]");
        char *main_end = strstr(open, "menu_stack[0]");
        if (end == NULL || (main_end != NULL && main_end < end))
            end = main_end;
        if (end == NULL)
            continue;
        int items = 0;
        for (char *q = open; (q = strstr(q, "list_addItem")) != NULL && q < end; q++) {
            char *line = q;
            while (line > src && line[-1] != '\n')
                line--;
            while (*line == ' ')
                line++;
            if (strncmp(line, "//", 2) != 0) /* not commented out */
                items++;
        }
        (*menus)++;
        if (items > capacity) {
            fprintf(stderr, "    %s: a menu made for %d adds %d items\n", path, capacity, items);
            overflows++;
        }
    }
    return overflows;
}

/* The main menu's second lines are drawn in the theme's list font and are
 * not scrolled: 34 characters fit with the wider theme fonts (a tester's
 * theme cut a 40-character one). */
TEST(main_menu_descriptions_fit)
{
    FILE *fp = fopen("../src/tweaks/menus.h", "r");
    ASSERT_TRUE(fp != NULL);
    char line[512];
    int found = 0;
    while (fgets(line, sizeof(line), fp)) {
        const char *d = strstr(line, ".description = \"");
        if (d == NULL)
            continue;
        d += strlen(".description = \"");
        const char *end = strchr(d, '"');
        ASSERT_TRUE(end != NULL);
        if ((int)(end - d) > 34)
            fprintf(stderr, "    too long for a theme: %.*s\n", (int)(end - d), d);
        ASSERT_TRUE(end - d <= 34);
        found++;
    }
    fclose(fp);
    ASSERT_TRUE(found >= 8);
}

TEST(pdf_light_on_by_default_and_switched_off_by_file)
{
    remove(TEST_DIR "/.noPdfLight");
    remove(TEST_DIR "/.noPdfLight_");
    ASSERT_TRUE(pdflight_on());
    ListItem item = {.value = 0};
    action_pdfLight(&item);
    ASSERT_TRUE(access(TEST_DIR "/.noPdfLight", F_OK) == 0);
    ASSERT_TRUE(access(TEST_DIR "/.noPdfLight_", F_OK) != 0);
    ASSERT_FALSE(pdflight_on());
    item.value = 1;
    action_pdfLight(&item);
    ASSERT_TRUE(access(TEST_DIR "/.noPdfLight", F_OK) != 0);
    /* the other half of the pair, for the Backup app */
    ASSERT_TRUE(access(TEST_DIR "/.noPdfLight_", F_OK) == 0);
    ASSERT_TRUE(pdflight_on());
    remove(TEST_DIR "/.noPdfLight_");
}

TEST(every_tweaks_menu_has_room_for_its_items)
{
    const char *files[] = {"../src/tweaks/menus.h", "../src/tweaks/main_menu.h",
                           "../src/tweaks/game_lists.h", "../src/tweaks/network.h"};
    int menus = 0, overflows = 0;
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
        overflows += menus_overflowing(files[i], &menus);
    ASSERT_EQ(overflows, 0);
    ASSERT_TRUE(menus >= 30); /* the scan found the menus */
}

TEST(console_view_options_written_and_read)
{
    reset_dir();
    /* No file: every option shows the choice that writes nothing (Open
     * MainUI's own), wherever it is in its list. */
    for (int i = 0; i < CONSOLEVIEW_OPTION_COUNT; i++) {
        ASSERT_EQ(consoleview_option(i), consoleview_default_index(i));
        /* but List row icons: every choice is written, as RedOnion's default
         * (Console, migration 00036) is not Open MainUI's (Folder) */
        if (i != CONSOLEVIEW_ROW_ICON)
            ASSERT_TRUE(consoleview_options[i].values[consoleview_default_index(i)] == NULL);
    }
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_ROW_ICON), 0); /* Folder, Open MainUI's */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_ANIMATION), 0); /* Slide */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_OPACITY), 1);   /* Dimmed, 50% */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_SCALE), 2);     /* 70% */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_GAP), 3);       /* 40 px */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_OFFSET), 2);    /* Centred */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_PADDING), 2);   /* 12 px */
    ASSERT_EQ(consoleview_default_index(CONSOLEVIEW_DURATION), 2);  /* 180 ms */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_OPACITY, 2));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_SELECTION, 1));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_COUNT, 1));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"opacity_unselected\":\t0.3") != NULL);
    ASSERT_TRUE(strstr(text, "\"selection\":\tfalse") != NULL);
    ASSERT_TRUE(strstr(text, "\"count\":\tfalse") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_OPACITY), 2);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SELECTION), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_COUNT), 1);
    /* "slide" written before (Slide was a choice of its own) reads as Slide. */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": {\"animation\": \"slide\"}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ANIMATION), 0);
    /* Migration 00026's carousel: 0.7, 0.5, smooth, 180 ms read as 70%,
     * Dimmed, Smooth and 180 ms, not as a "Default". */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"carousel\": {\"selection\": false, \"scale_unselected\": 0.7, "
                         "\"opacity_unselected\": 0.5, \"easing\": \"smooth\", \"duration_ms\": 180}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SCALE), 2);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_OPACITY), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_EASING), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 2);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SELECTION), 1);
    /* "None" is written as such: Open MainUI's default changes later. */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ANIMATION, 1));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"animation\":\t\"none\"") != NULL);
}

/* Open MainUI 1.1.0 rc9: easing and duration_ms in the carousel section. */
TEST(console_view_motion_and_slide_time)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_EASING, 1));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_DURATION, 4));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"easing\":\t\"smooth\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"duration_ms\":\t300") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_EASING), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 4);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_DURATION, 0));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"duration_ms\":\t100") != NULL);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_DURATION, 3));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"duration_ms\":\t240") != NULL);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_DURATION, 5));
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 5);
    ASSERT_FALSE(consoleview_store_option(CONSOLEVIEW_DURATION, 6));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_REPEAT, 2));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"repeat_ms\":\t200") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_REPEAT), 2);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_REPEAT, 0));
    /* Rob's suggested values read back; a time not offered shows as
     * Default and is kept. */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": {\"duration_ms\": 300, \"repeat_ms\": 200}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 4);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_REPEAT), 2);
    /* rc10's suggestions: 180 ms, repeat 100. */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": {\"duration_ms\": 180, \"repeat_ms\": 100}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 2); /* 180 ms, Open MainUI's own */
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_REPEAT), 1);
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": {\"duration_ms\": 250, \"repeat_ms\": 200}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_DURATION), 2);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_EASING, 1));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"duration_ms\":\t250") != NULL);
    ASSERT_TRUE(strstr(text, "\"repeat_ms\":\t200") != NULL);
    /* Both back to Open MainUI's own (Ease-out, 180 ms): the keys go, and
     * the file with them. */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_EASING, 0));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_DURATION, 2));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "easing") == NULL);
    ASSERT_TRUE(strstr(text, "\"duration_ms\"") == NULL);
}

/* The rest of the rc8-rc10 keys: sizes, spacing, offset (negative too),
 * padding, VSync, grid navigation, list folder icons. */
TEST(console_view_layout_keys)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_SCALE, 3));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_GAP, 2));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_OFFSET, 0));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_PADDING, 0));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_VSYNC, 1));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_GRID_NAV, 1));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_FOLDER_ICON, 1));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_OPACITY, 2));
    char text[1024];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"scale_unselected\":\t0.6") != NULL);
    ASSERT_TRUE(strstr(text, "\"gap\":\t32") != NULL);
    ASSERT_TRUE(strstr(text, "\"offset_y\":\t-40") != NULL);
    ASSERT_TRUE(strstr(text, "\"selection_padding\":\t0") != NULL);
    ASSERT_TRUE(strstr(text, "\"vsync\":\tfalse") != NULL);
    ASSERT_TRUE(strstr(text, "\"navigation\":\t\"stock\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"folder_icon\":\tfalse") != NULL);
    ASSERT_TRUE(strstr(text, "\"opacity_unselected\":\t0.3") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SCALE), 3);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_GAP), 2);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_OFFSET), 0);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_PADDING), 0);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_VSYNC), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_GRID_NAV), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_FOLDER_ICON), 1);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_OPACITY), 2);
}

static ListItem *menu_item(List *list, const char *label)
{
    for (int i = 0; i < list->item_count; i++) {
        if (strcmp(list->items[i].label, label) == 0)
            return &list->items[i];
    }
    return NULL;
}

static ListItem *console_view_item(const char *label)
{
    return menu_item(&_menu_console_view, label);
}

static bool console_view_greyed(const char *label)
{
    ListItem *item = console_view_item(label);
    return item != NULL && item->disabled;
}

static bool home_screen_greyed(const char *label)
{
    ListItem *item = menu_item(&_menu_home_screen, label);
    return item != NULL && item->disabled;
}

static const char *const console_view_checked_labels[] = {
    "Expert tab view", "Remember last console", "Game count",
    "SELECT menu on consoles...", "Wrap around", "Grid navigation", "Grid: long names", "Console pictures",
    "List: row icons", "Vertical position", "Carousel look...", "Carousel movement..."};
static const char *const home_screen_checked_labels[] = {
    "Games tab view", "Console view...", "Manage consoles...", "Manage apps...",
    "Tabs and menus...", "Startup..."};

static void console_view_set_layout(int screen, int layout)
{
    /* Games tab view is on Home, one page up */
    ListItem *item = screen == CONSOLEVIEW_GAMES ? menu_item(&_menu_home_screen, "Games tab view")
                                                 : console_view_item("Expert tab view");
    ASSERT_TRUE(item != NULL);
    item->value = layout;
    item->action(item);
}

static void console_view_menus_free(void)
{
    list_free(&_menu_console_view);
    _menu_console_view._created = false;
    list_free(&_menu_home_screen);
    _menu_home_screen._created = false;
    menu_level = 0;
}

static void console_view_menus_build(void)
{
    console_view_menus_free();
    menu_homeScreen(NULL);
    menu_consolePage(NULL);
}

TEST(console_view_option_views)
{
    for (int option = 0; option < CONSOLEVIEW_OPTION_COUNT; option++) {
        int expected;
        switch (option) {
        case CONSOLEVIEW_COUNT:
            expected = CONSOLEVIEW_FOR_ALL;
            break;
        case CONSOLEVIEW_WRAP:
            expected = CONSOLEVIEW_FOR_CAROUSEL | CONSOLEVIEW_FOR_GRID;
            break;
        case CONSOLEVIEW_GRID_NAV:
        case CONSOLEVIEW_LONG_LABELS:
            expected = CONSOLEVIEW_FOR_GRID;
            break;
        case CONSOLEVIEW_FOLDER_ICON:
        case CONSOLEVIEW_ROW_ICON:
            expected = CONSOLEVIEW_FOR_LIST;
            break;
        default: /* the carousel's look and movement */
            expected = CONSOLEVIEW_FOR_CAROUSEL;
            break;
        }
        ASSERT_EQ(consoleview_option_views(option), expected);
    }
}

/* Apps view (Open MainUI 1.2.1): "apps": "grid" in console-view.json, only
 * that exact string; List writes "apps": "list" (the grid is RedOnion's
 * default, migration 00044); the other keys are kept; the Apps grid opens Wrap around and
 * Grid navigation even when Games and Expert don't use the grid. */
TEST(console_view_apps_grid)
{
    reset_dir();
    ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_LIST);
    const char *lists[] = {"{\"apps\": \"list\"}", "{\"apps\": \"Grid\"}", "{\"apps\": true}", "{ apps"};
    for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); i++) {
        gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, lists[i]);
        ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_LIST);
    }

    reset_dir();
    ASSERT_TRUE(consoleview_store_apps_view(CONSOLEVIEW_APPS_GRID));
    ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_GRID);
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"apps\":\t\"grid\"") != NULL);
    ASSERT_TRUE(consoleview_store_apps_view(CONSOLEVIEW_APPS_LIST));
    ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_LIST);
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"apps\":\t\"list\"") != NULL); /* kept: not the default */

    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"games\": \"carousel\", \"count\": false, \"grid\": {\"wrap\": false}}");
    ASSERT_TRUE(consoleview_store_apps_view(CONSOLEVIEW_APPS_GRID));
    ASSERT_TRUE(consoleview_store_apps_view(CONSOLEVIEW_APPS_LIST));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"apps\":\t\"list\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"games\":\t\"carousel\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"count\":\tfalse") != NULL);
    ASSERT_TRUE(strstr(text, "\"wrap\":\tfalse") != NULL);

    /* A file that can't be read is left alone */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{ broken");
    ASSERT_FALSE(consoleview_store_apps_view(CONSOLEVIEW_APPS_GRID));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{ broken");

    /* Games and Expert as lists: the grid's options greyed out, until Apps
       is a grid (its row in Manage apps) */
    reset_dir();
    console_view_menus_build();
    console_view_set_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_LIST);
    console_view_set_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_LIST);
    ASSERT_TRUE(console_view_greyed("Wrap around"));
    ASSERT_TRUE(console_view_greyed("Grid navigation"));
    /* the row in Manage apps (manage_consoles_menu.h) */
    ASSERT_TRUE(source_has("../src/tweaks/manage_consoles_menu.h",
                           "                                     .label = \"Apps view\",\n"
                           "                                     .item_type = MULTIVALUE,\n"
                           "                                     .value_max = 1,\n"
                           "                                     .value_labels = {\"List\", \"Grid (default)\"},\n"
                           "                                     .value = consoleview_apps_view(),\n"
                           "                                     .action = consoleview_action_apps_view},"));
    ListItem row = {.item_type = MULTIVALUE, .value = CONSOLEVIEW_APPS_GRID,
                    .action = consoleview_action_apps_view};
    ListItem *apps = &row;
    apps->action(apps);
    ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_GRID);
    ASSERT_FALSE(console_view_greyed("Wrap around"));
    ASSERT_FALSE(console_view_greyed("Grid navigation"));
    ASSERT_TRUE(console_view_greyed("Carousel look..."));
    apps->value = CONSOLEVIEW_APPS_LIST;
    apps->action(apps);
    ASSERT_TRUE(console_view_greyed("Wrap around"));
}

/* Grid: long names (Open MainUI 2.0.0): grid.long_labels,
 * "start"; centered with "center", no key or anything else; only that key changes, and title
 * scrolling (.romListTitleScroll) neither moves nor greys it out. For the
 * grids of Games and Expert only: an Apps grid does not open it. */
TEST(console_view_long_labels)
{
    reset_dir();
    const char *off[] = {"{}", "{\"grid\": {\"long_labels\": \"center\"}}", "{\"grid\": {\"long_labels\": \"Start\"}}",
                         "{\"grid\": {\"long_labels\": true}}", "{\"grid\": true}", "{\"long_labels\": \"start\"}", "{ broken"};
    for (size_t i = 0; i < sizeof(off) / sizeof(off[0]); i++) {
        gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, off[i]);
        ASSERT_EQ(consoleview_option(CONSOLEVIEW_LONG_LABELS), 0);
    }
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"games\": \"grid\", \"new\": 7, \"grid\": {\"navigation\": \"stock\", \"other\": [1]}}");
    console_view_menus_build();
    ListItem *item = console_view_item("Grid: long names");
    ASSERT_TRUE(item != NULL);
    ASSERT_EQ(item->item_type, MULTIVALUE);
    ASSERT_STREQ(item->value_labels[0], "Centered (default)");
    ASSERT_STREQ(item->value_labels[1], "From the start");
    ASSERT_EQ(item->value, 0);
    item->value = 1;
    item->action(item);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_LONG_LABELS), 1);
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"long_labels\":\t\"start\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"navigation\":\t\"stock\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"other\":\t[1]") != NULL);
    ASSERT_TRUE(strstr(text, "\"new\":\t7") != NULL);
    item->value = 0;
    item->action(item);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_LONG_LABELS), 0);
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"navigation\":\t\"stock\"") != NULL);
    ASSERT_TRUE(strstr(text, "long_labels") == NULL);

    ASSERT_FALSE(console_view_greyed("Grid: long names"));
    console_view_set_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_LIST);
    ASSERT_FALSE(console_view_greyed("Grid: long names")); /* Expert */
    console_view_set_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_CAROUSEL);
    ASSERT_TRUE(console_view_greyed("Grid: long names"));
    ListItem apps = {.item_type = MULTIVALUE, .value = CONSOLEVIEW_APPS_GRID,
                     .action = consoleview_action_apps_view};
    apps.action(&apps);
    ASSERT_FALSE(console_view_greyed("Grid navigation"));
    ASSERT_TRUE(console_view_greyed("Grid: long names"));
}

TEST(console_view_greys_out_unused_options)
{
    reset_dir();
    console_view_menus_build();
    for (size_t i = 0; i < sizeof(console_view_checked_labels) / sizeof(console_view_checked_labels[0]); i++)
        ASSERT_TRUE(console_view_item(console_view_checked_labels[i]) != NULL);
    for (size_t i = 0; i < sizeof(home_screen_checked_labels) / sizeof(home_screen_checked_labels[0]); i++)
        ASSERT_TRUE(menu_item(&_menu_home_screen, home_screen_checked_labels[i]) != NULL);

    /* No file: Games and Expert are grids. */
    ASSERT_TRUE(console_view_greyed("Carousel look..."));
    ASSERT_TRUE(console_view_greyed("Carousel movement..."));
    for (size_t i = 0; i < sizeof(home_screen_checked_labels) / sizeof(home_screen_checked_labels[0]); i++)
        ASSERT_FALSE(home_screen_greyed(home_screen_checked_labels[i]));
    ASSERT_TRUE(console_view_greyed("Console pictures"));
    ASSERT_TRUE(console_view_greyed("List: row icons"));
    ASSERT_FALSE(console_view_greyed("Wrap around"));
    ASSERT_FALSE(console_view_greyed("Grid navigation"));
    ASSERT_FALSE(console_view_greyed("Game count"));
    ASSERT_FALSE(console_view_greyed("SELECT menu on consoles..."));
    ASSERT_FALSE(console_view_greyed("Remember last console"));
    ASSERT_FALSE(console_view_greyed("Expert tab view"));

    /* Games as a list, Expert still a grid. */
    console_view_set_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_LIST);
    ASSERT_TRUE(console_view_greyed("Carousel look..."));
    ASSERT_TRUE(console_view_greyed("Vertical position"));
    ASSERT_FALSE(console_view_greyed("Console pictures"));
    ASSERT_FALSE(console_view_greyed("List: row icons"));
    ASSERT_FALSE(console_view_greyed("Grid navigation"));
    ASSERT_FALSE(console_view_greyed("Wrap around"));

    /* Console page: what always applies first, the view options last. */
    for (size_t i = 0; i < sizeof(console_view_checked_labels) / sizeof(console_view_checked_labels[0]); i++)
        ASSERT_STREQ(_menu_console_view.items[i].label, console_view_checked_labels[i]);

    /* Expert as a carousel: no grid left, the carousel menus open. */
    console_view_set_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_CAROUSEL);
    ASSERT_FALSE(console_view_greyed("Carousel look..."));
    ASSERT_FALSE(console_view_greyed("Vertical position"));
    ASSERT_FALSE(console_view_greyed("Carousel movement..."));
    ASSERT_FALSE(console_view_greyed("Wrap around"));
    ASSERT_TRUE(console_view_greyed("Grid navigation"));
    ASSERT_FALSE(console_view_greyed("List: row icons"));

    /* Both lists: wrap around only moves the carousel and the grid. */
    console_view_set_layout(CONSOLEVIEW_EXPERT, CONSOLEVIEW_LIST);
    ASSERT_TRUE(console_view_greyed("Wrap around"));
    ASSERT_TRUE(console_view_greyed("Carousel movement..."));
    ASSERT_FALSE(console_view_greyed("Console pictures"));

    /* Built again, the menus grey out the same; a carousel option keeps
       its value while its menu is greyed out. */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_GAP, 3));
    console_view_menus_build();
    ASSERT_TRUE(console_view_greyed("Carousel look..."));
    ASSERT_FALSE(console_view_greyed("List: row icons"));
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_GAP), 3);

    console_view_menus_free();
}

/* Carousel look > Console size: the selected console's size (carousel
 * "scale", Open MainUI 50-100 %), 100 % without the key. zazzagone found
 * the consoles nicer at 50 % (4.5.1 beta 9). */
TEST(console_size_option)
{
    reset_dir();
    console_view_menus_build();
    menu_level = 0;
    list_free(&_menu_carousel_look);
    _menu_carousel_look._created = false;
    menu_carouselLook(NULL);
    menu_level = 0;

    ListItem *item = menu_item(&_menu_carousel_look, "Console size");
    ASSERT_TRUE(item != NULL);
    ASSERT_EQ(item->item_type, MULTIVALUE);
    ASSERT_EQ(item->value_max, 3);
    ASSERT_STREQ(item->value_labels[0], "Full");
    ASSERT_STREQ(item->value_labels[3], "50%");
    ASSERT_EQ(item->value, 0);

    char text[512];
    item->value = 3;
    item->action(item);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SIZE), 3);
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"scale\":\t0.5") != NULL);
    item->value = 1;
    item->action(item);
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"scale\":\t0.85") != NULL);
    item->value = 0;
    item->action(item);
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) != 0);

    list_free(&_menu_carousel_look);
    _menu_carousel_look._created = false;
    console_view_menus_free();
}

TEST(console_view_row_icon)
{
    reset_dir();
    char text[512];
    /* Open MainUI's list.row_icon: Folder (its default, nothing written),
     * Console, None */
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 0);
    /* the old switch, off: no icon, shown as None */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"list\": {\"folder_icon\": false}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 2);
    /* a valid row_icon wins over it */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"list\": {\"folder_icon\": false, \"row_icon\": \"console\"}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 1);
    /* one Open MainUI ignores (case-sensitive): folder_icon still applies */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"list\": {\"folder_icon\": false, \"row_icon\": \"Console\"}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 2);
    /* a choice drops folder_icon, so the two never disagree; the rest stays */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"games\": \"list\", \"list\": {\"folder_icon\": false, \"thumbs\": true}}");
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ROW_ICON, 1));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"row_icon\":\t\"console\"") != NULL);
    ASSERT_TRUE(strstr(text, "folder_icon") == NULL);
    ASSERT_TRUE(strstr(text, "\"thumbs\":\ttrue") != NULL);
    ASSERT_TRUE(strstr(text, "\"games\":\t\"list\"") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 1);
    /* None is written as such, with folder_icon: false for an Open MainUI
     * without row_icon (1.2.0 rc7 reads only folder_icon) */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ROW_ICON, 2));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"row_icon\":\t\"none\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"folder_icon\":\tfalse") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 2);
    /* and Console takes it away again */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ROW_ICON, 1));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "folder_icon") == NULL);
    /* Folder is written as such: RedOnion's default is Console (migration
     * 00036 writes it once), so a missing row_icon only means never chosen */
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"games\": \"list\", \"list\": {\"folder_icon\": false}}");
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ROW_ICON, 0));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "folder_icon") == NULL);
    ASSERT_TRUE(strstr(text, "\"row_icon\":\t\"folder\"") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 0);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 0);
    /* Tweaks' item: three values, stored through the option */
    console_view_menus_build();
    ListItem *item = menu_item(&_menu_console_view, "List: row icons");
    ASSERT_TRUE(item != NULL);
    if (item != NULL) {
        ASSERT_EQ(item->item_type, MULTIVALUE);
        ASSERT_EQ(item->value_max, 2);
        item->value = 1;
        item->action(item);
        ASSERT_EQ(consoleview_option(CONSOLEVIEW_ROW_ICON), 1);
    }
    console_view_menus_free();
}

/* Game count, Wrap around, Console names and VSync are
 * switches: on is the option's default (no key), off writes false. */
TEST(console_view_on_off_switches)
{
    reset_dir();
    console_view_menus_build();
    menu_level = 0;
    list_free(&_menu_carousel_look);
    list_free(&_menu_carousel_movement);
    _menu_carousel_look._created = _menu_carousel_movement._created = false;
    menu_carouselLook(NULL);
    menu_level = 0;
    menu_carouselMovement(NULL);
    menu_level = 0;

    struct { List *list; const char *label; int option; const char *key; } sw[] = {
        {&_menu_console_view, "Game count", CONSOLEVIEW_COUNT, "\"count\":\tfalse"},
        {&_menu_console_view, "Wrap around", CONSOLEVIEW_WRAP, "\"wrap\":\tfalse"},
        {&_menu_carousel_look, "Console names", CONSOLEVIEW_LABELS, "\"labels\":\tfalse"},
        {&_menu_carousel_movement, "VSync", CONSOLEVIEW_VSYNC, "\"vsync\":\tfalse"},
    };
    char text[512];
    for (size_t i = 0; i < sizeof(sw) / sizeof(sw[0]); i++) {
        ListItem *item = menu_item(sw[i].list, sw[i].label);
        ASSERT_TRUE(item != NULL);
        ASSERT_EQ(item->item_type, TOGGLE);
        ASSERT_EQ(item->value, 1); /* no file: on */
        item->value = 0;
        item->action(item);
        ASSERT_EQ(consoleview_option(sw[i].option), 1);
        read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
        ASSERT_TRUE(strstr(text, sw[i].key) != NULL);
        item->value = 1;
        item->action(item);
        ASSERT_EQ(consoleview_option(sw[i].option), 0);
        read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
        ASSERT_TRUE(strstr(text, sw[i].key) == NULL);
    }
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) != 0);

    list_free(&_menu_carousel_look);
    list_free(&_menu_carousel_movement);
    _menu_carousel_look._created = _menu_carousel_movement._created = false;
    console_view_menus_free();
}

/* Video preview size, the Game Info text speed and the long-name style and
 * speed are greyed out while what they depend on is Off. */
static ListItem *gamelists_item(List *list, const char *label)
{
    return menu_item(list, label);
}

static void gamelists_set(List *list, const char *label, int value)
{
    ListItem *item = gamelists_item(list, label);
    ASSERT_TRUE(item != NULL);
    item->value = value;
    item->action(item);
}

/* Games > Text and scrolling: the long names' rows, then Game Info's three
 * (Rob: not about previews), none left in Previews. */
TEST(text_and_scrolling_has_both)
{
    reset_dir();
    list_free(&_menu_game_lists_previews);
    list_free(&_menu_game_lists_scrolling);
    _menu_game_lists_previews._created = _menu_game_lists_scrolling._created = false;
    ASSERT_TRUE(source_has("../src/tweaks/menus.h", ".action = menu_gameListsScrolling}"));
    menu_level = 0;
    menu_gameListsScrolling(NULL);
    menu_level = 0;
    menu_gameListsPreviews(NULL);
    menu_level = 0;
    const char *rows[] = {"Long names: delay", "Long names: style", "Long names: speed",
                          "Game Info: auto scroll", "Game Info: speed", "Game Info: text size"};
    ASSERT_EQ(_menu_game_lists_scrolling.item_count, 6);
    for (int i = 0; i < 6; i++) {
        ASSERT_STREQ(_menu_game_lists_scrolling.items[i].label, rows[i]);
        ASSERT_TRUE(gamelists_item(&_menu_game_lists_previews, rows[i]) == NULL);
    }
}

TEST(game_lists_options_follow_what_they_depend_on)
{
    reset_dir();
    list_free(&_menu_game_lists_scrolling);
    list_free(&_menu_game_lists_previews);
    _menu_game_lists_scrolling._created = _menu_game_lists_previews._created = false;
    menu_level = 0;
    menu_gameListsScrolling(NULL);
    menu_level = 0;
    menu_gameListsPreviews(NULL);
    menu_level = 0;
    List *sc = &_menu_game_lists_scrolling, *pv = &_menu_game_lists_previews;
    List *gi = sc; /* both on one page, each its own */

    /* The switching option comes first, so the menu opens on it. */
    ASSERT_STREQ(sc->items[0].label, "Long names: delay");
    ASSERT_STREQ(pv->items[0].label, "Preview pane");

    gamelists_set(pv, "Video preview", 0);
    ASSERT_TRUE(gamelists_item(pv, "Video preview size")->disabled);
    gamelists_set(pv, "Video preview", 5);
    ASSERT_FALSE(gamelists_item(pv, "Video preview size")->disabled);

    gamelists_set(gi, "Game Info: auto scroll", 0);
    ASSERT_TRUE(gamelists_item(gi, "Game Info: speed")->disabled);
    gamelists_set(gi, "Game Info: auto scroll", 2);
    ASSERT_FALSE(gamelists_item(gi, "Game Info: speed")->disabled);
    ASSERT_FALSE(gamelists_item(pv, "Video preview size")->disabled);

    gamelists_set(sc, "Long names: delay", 0);
    ASSERT_TRUE(gamelists_item(sc, "Long names: style")->disabled);
    ASSERT_TRUE(gamelists_item(sc, "Long names: speed")->disabled);
    /* Held-button repeat is MainUI-wide: under Buttons, not here. */
    ASSERT_TRUE(gamelists_item(sc, "Held button: delay") == NULL);
    ASSERT_TRUE(gamelists_item(sc, "Held button: repeat") == NULL);
    gamelists_set(sc, "Long names: delay", 3);
    ASSERT_FALSE(gamelists_item(sc, "Long names: style")->disabled);
    ASSERT_FALSE(gamelists_item(sc, "Long names: speed")->disabled);

    /* Built again with scrolling Off: greyed out from the start. */
    gamelists_set(sc, "Long names: delay", 0);
    list_free(sc);
    sc->_created = false;
    menu_level = 0;
    menu_gameListsScrolling(NULL);
    menu_level = 0;
    ASSERT_TRUE(gamelists_item(sc, "Long names: speed")->disabled);
    ASSERT_FALSE(sc->items[sc->active_pos].disabled);

    list_free(sc);
    list_free(pv);
    sc->_created = pv->_created = false;
}

/* Slide motion and Slide time need a slide, Selection box padding a box,
 * and LEFT opens Saved Games needs Saved Games in the Game Info menu. */
static void carousel_menus_build(void)
{
    list_free(&_menu_carousel_look);
    list_free(&_menu_carousel_movement);
    _menu_carousel_look._created = _menu_carousel_movement._created = false;
    menu_level = 0;
    menu_carouselLook(NULL);
    menu_level = 0;
    menu_carouselMovement(NULL);
    menu_level = 0;
}

TEST(options_follow_the_option_they_need)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_layout(CONSOLEVIEW_GAMES, CONSOLEVIEW_CAROUSEL));
    console_view_menus_build();
    carousel_menus_build();
    List *look = &_menu_carousel_look, *move = &_menu_carousel_movement;

    ASSERT_FALSE(menu_item(move, "Slide motion")->disabled);
    ASSERT_FALSE(menu_item(move, "Slide time")->disabled);
    ListItem *anim = menu_item(move, "Animation");
    anim->value = 1; /* None */
    anim->action(anim);
    ASSERT_TRUE(menu_item(move, "Slide motion")->disabled);
    ASSERT_TRUE(menu_item(move, "Slide time")->disabled);
    ASSERT_FALSE(menu_item(move, "Holding: time per move")->disabled);
    ASSERT_FALSE(menu_item(move, "VSync")->disabled);
    anim->value = 0; /* Slide */
    anim->action(anim);
    ASSERT_FALSE(menu_item(move, "Slide time")->disabled);

    ListItem *box = menu_item(look, "Selection box");
    box->value = 1; /* Off */
    box->action(box);
    ASSERT_TRUE(menu_item(look, "Selection box padding")->disabled);
    ASSERT_FALSE(menu_item(look, "Space between consoles")->disabled);
    /* Built again: greyed out from the start. */
    carousel_menus_build();
    ASSERT_TRUE(menu_item(&_menu_carousel_look, "Selection box padding")->disabled);
    box = menu_item(&_menu_carousel_look, "Selection box");
    box->value = 0; /* Theme */
    box->action(box);
    ASSERT_FALSE(menu_item(&_menu_carousel_look, "Selection box padding")->disabled);

    /* LEFT opens Saved Games and the Game Info menu's Saved Games. */
    list_free(&_menu_game_info_menu);
    list_free(&_menu_saved_games);
    _menu_game_info_menu._created = _menu_saved_games._created = false;
    menu_level = 0;
    menu_gameInfoMenu(NULL);
    menu_level = 0;
    menu_savedGames(NULL);
    menu_level = 0;
    ListItem *left = menu_item(&_menu_saved_games, "LEFT opens Saved Games");
    ASSERT_FALSE(left->disabled);
    ListItem *sg = menu_item(&_menu_game_info_menu, "Saved Games");
    sg->value = 0;
    sg->action(sg);
    ASSERT_TRUE(left->disabled);
    ASSERT_FALSE(_menu_saved_games.items[_menu_saved_games.active_pos].disabled);
    sg->value = 1;
    sg->action(sg);
    ASSERT_FALSE(left->disabled);

    /* The whole Saved Games menu in Game lists follows it too. */
    list_free(&_menu_game_lists);
    _menu_game_lists = list_createWithTitle(2, LIST_SMALL, "Game lists");
    list_addItem(&_menu_game_lists, (ListItem){.label = "Game Info menu...", .action = menu_gameInfoMenu});
    list_addItem(&_menu_game_lists, (ListItem){.label = "Saved Games...", .action = menu_savedGames});
    sg->value = 0;
    sg->action(sg);
    ASSERT_TRUE(_menu_game_lists.items[1].disabled);
    ASSERT_FALSE(_menu_game_lists.items[0].disabled);
    sg->value = 1;
    sg->action(sg);
    ASSERT_FALSE(_menu_game_lists.items[1].disabled);
    list_free(&_menu_game_lists);
    _menu_game_lists._created = false;

    list_free(&_menu_carousel_look);
    list_free(&_menu_carousel_movement);
    list_free(&_menu_game_info_menu);
    list_free(&_menu_saved_games);
    _menu_carousel_look._created = _menu_carousel_movement._created = false;
    _menu_game_info_menu._created = _menu_saved_games._created = false;
    console_view_menus_free();
}

/* The menus these tests can't build: the greying is in their source. */
static bool source_has(const char *path, const char *text)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return false;
    static char src[1 << 20];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    return strstr(src, text) != NULL;
}

TEST(greyed_out_options_in_other_menus)
{
    /* VNC's Framerate while VNC is off (toggling it rebuilds the menus). */
    ASSERT_TRUE(source_has("../src/tweaks/network.h",
                           ".label = \"Framerate\",\n"
                           "                                     .item_type = MULTIVALUE,\n"
                           "                                     .disabled = !network_state.vncserv,"));
    /* The blue light times while the schedule is off (same). */
    ASSERT_TRUE(source_has("../src/tweaks/menus.h",
                           ".label = \"Turn on at\",\n"
                           "                                         .disabled = !settings.blue_light_schedule,"));
    ASSERT_TRUE(source_has("../src/tweaks/menus.h",
                           ".label = \"Turn off at\",\n"
                           "                                         .disabled = !settings.blue_light_schedule,"));
    /* Battery percentage: the rest while Visible is Off, at once. */
    ASSERT_TRUE(source_has("../src/tweaks/menus.h", ".action = battery_action_visible}"));
    ASSERT_TRUE(source_has("../src/tweaks/menus.h", "_menu_battery_percentage.items[i].disabled = off;"));
    /* "-" follows the theme: off when the theme hides it. */
    ASSERT_TRUE(source_has("../src/tweaks/menus.h",
                           "visible == 1 || (visible == 0 && !resources.theme_back.batteryPercentage.visible)"));
    /* Game lists greys out Saved Games... from the start too. */
    ASSERT_TRUE(source_has("../src/tweaks/menus.h",
                           "        savedgames_update_enabled();\n    }\n    menu_stack[++menu_level] = &_menu_game_lists;"));
}

/* The Game Info menu and Saved Games each get their own toggles. */
TEST(game_info_and_saved_games_menus)
{
    reset_dir();
    list_free(&_menu_game_menus);
    list_free(&_menu_game_info_menu);
    list_free(&_menu_saved_games);
    _menu_game_menus._created = _menu_game_info_menu._created = _menu_saved_games._created = false;
    menu_level = 0;
    menu_listMenus(NULL);
    menu_level = 0;
    menu_gameInfoMenu(NULL);
    menu_level = 0;
    menu_savedGames(NULL);
    menu_level = 0;

    /* Menus: a page per list, GLO, then the Game Info menu. */
    const char *subs[] = {"Games...", "Favorites...", "Recents...", "Search...", "GLO (game options)...",
                          "Game Info menu..."};
    ASSERT_EQ(_menu_game_menus.item_count, 6);
    for (int i = 0; i < 6; i++)
        ASSERT_STREQ(_menu_game_menus.items[i].label, subs[i]);

    /* Each list's submenu has its own actions, short labels. */
    const char *titles[] = {"Games menu", "Favorites menu", "Recents menu", "Search menu"};
    const int counts[] = {7, 6, 3, 2};
    for (int i = 0; i < 4; i++) {
        menu_level = 0;
        _menu_game_menus.items[i].action(&_menu_game_menus.items[i]);
        ASSERT_TRUE(menu_stack[menu_level] == &_menu_list_section);
        ASSERT_STREQ(_menu_list_section.title, titles[i]);
        ASSERT_EQ(_menu_list_section.item_count, counts[i]);
    }
    menu_level = 0;
    _menu_game_menus.items[0].action(&_menu_game_menus.items[0]);
    ASSERT_STREQ(_menu_list_section.items[0].label, "Launch");
    ListItem *refresh = menu_item(&_menu_list_section, "Refresh");
    ASSERT_TRUE(refresh != NULL);
    /* Its toggle still writes game-menu.json. */
    refresh->value = 0;
    refresh->action(refresh);
    ASSERT_FALSE(gamemenu_shown(refresh->action_id));
    refresh->value = 1;
    refresh->action(refresh);
    ASSERT_TRUE(gamemenu_shown(refresh->action_id));
    menu_level = 0;
    _menu_game_menus.items[3].action(&_menu_game_menus.items[3]);
    ASSERT_TRUE(menu_item(&_menu_list_section, "Favorite") != NULL);
    ASSERT_TRUE(menu_item(&_menu_list_section, "Gallery") == NULL);
    /* The same page for the consoles, opened from Home > Console view. */
    menu_level = 0;
    ListItem consoles = {.action_id = GAMEMENU_CONSOLES};
    menu_listSection(&consoles);
    ASSERT_STREQ(_menu_list_section.title, "Consoles menu");
    ASSERT_EQ(_menu_list_section.item_count, 3);
    ASSERT_TRUE(menu_item(&_menu_list_section, "Restore hidden items") != NULL);
    menu_level = 0;
    list_free(&_menu_list_section);

    const char *info[] = {"Gallery", "Saved Games", "Game Maps", "Walkthrough",
                          "Manual", "Game Info layout", "RIGHT opens the gallery", "RIGHT in a list: gallery",
                          "Enlarge small images", "Lighter manuals (PDF)"};
    ASSERT_EQ(_menu_game_info_menu.item_count, 10);
    for (int i = 0; i < 10; i++)
        ASSERT_STREQ(_menu_game_info_menu.items[i].label, info[i]);

    const char *saved[] = {"LEFT opens Saved Games", "Show the Auto Save", "Enlarge small pictures",
                           "Console screen shape", "Arcade games", "Loading an older save", "Layout"};
    ASSERT_EQ(_menu_saved_games.item_count, 7);
    for (int i = 0; i < 7; i++)
        ASSERT_STREQ(_menu_saved_games.items[i].label, saved[i]);

    /* Their switches still write the same keys. */
    ListItem *left = menu_item(&_menu_saved_games, "LEFT opens Saved Games");
    left->value = 1;
    left->action(left);
    ASSERT_TRUE(gamemenu_switch(0));
    char text[256];
    read_file(GAMEMENU_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"left_shortcut\":\ttrue") != NULL);

    /* Layout (rc19): Framed is the default, Overlay is written. */
    ListItem *layout = menu_item(&_menu_saved_games, "Layout");
    ASSERT_EQ(layout->value, 0);
    ASSERT_STREQ(layout->value_labels[0], "Framed (default)");
    layout->value = 1;
    layout->action(layout);
    ASSERT_EQ(gamemenu_layout(), 1);

    list_free(&_menu_game_menus);
    list_free(&_menu_game_info_menu);
    list_free(&_menu_saved_games);
    _menu_game_menus._created = _menu_game_info_menu._created = _menu_saved_games._created = false;
}

/* List menus > GLO (game options): each switch writes or removes
   config/.hideGlo<name>, which game_list_options.sh reads. */
static bool glo_flag_exists(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/.hideGlo%s", TEST_DIR, name);
    return access(path, F_OK) == 0;
}

static void glo_menu_rebuild(void)
{
    list_free(&_menu_glo);
    _menu_glo._created = false;
    menu_level = 0;
    menu_gloEntries(NULL);
    ASSERT_TRUE(menu_stack[menu_level] == &_menu_glo);
    menu_level = 0;
}

TEST(glo_entries_in_list_menus)
{
    reset_dir();
    test_glo_network = true;
    glo_menu_rebuild();

    const char *labels[] = {"Reset game", "Game manual", "Game core", "Hide game",
                            "Filter list", "Netplay", "Scraper"};
    ASSERT_EQ(GLO_ENTRY_COUNT, 7);
    ASSERT_STREQ(_menu_glo.title, "GLO (game options)");
    ASSERT_EQ(_menu_glo.item_count, 7);
    for (int i = 0; i < 7; i++) {
        ListItem *item = &_menu_glo.items[i];
        ASSERT_STREQ(item->label, labels[i]);
        ASSERT_EQ(item->value, 1);
    }

    /* Off writes the flag, On removes it; the names the script uses. */
    const char *flags[] = {"Reset", "Manual", "Core", "Hide", "Filter", "Netplay", "Scraper"};
    for (int i = 0; i < 7; i++) {
        ListItem *item = menu_item(&_menu_glo, labels[i]);
        item->value = 0;
        item->action(item);
        ASSERT_TRUE(glo_flag_exists(flags[i]));
    }
    glo_menu_rebuild();
    for (int i = 0; i < 7; i++)
        ASSERT_EQ(menu_item(&_menu_glo, labels[i])->value, 0);
    ListItem *filter = menu_item(&_menu_glo, "Filter list");
    filter->value = 1;
    filter->action(filter);
    ASSERT_FALSE(glo_flag_exists("Filter"));
    ASSERT_TRUE(glo_flag_exists("Reset"));

    /* No Wi-Fi: no Netplay or Scraper switch. */
    test_glo_network = false;
    glo_menu_rebuild();
    ASSERT_TRUE(menu_item(&_menu_glo, "Netplay") == NULL);
    ASSERT_TRUE(menu_item(&_menu_glo, "Scraper") == NULL);
    ASSERT_TRUE(menu_item(&_menu_glo, "Filter list") != NULL);
    test_glo_network = true;

    /* Game lists itself no longer has the old switch. */
    ASSERT_FALSE(source_has("../src/tweaks/menus.h", "Filter list in game options"));

    list_free(&_menu_glo);
    _menu_glo._created = false;
}

TEST(console_view_remember_flag)
{
    reset_dir();
    ASSERT_FALSE(consoleview_remembers());
    ASSERT_TRUE(consoleview_store_remember(true));
    ASSERT_TRUE(access(TEST_DIR "/.rememberConsole", F_OK) == 0);
    ASSERT_TRUE(consoleview_remembers());
    ASSERT_TRUE(consoleview_store_remember(false));
    ASSERT_FALSE(consoleview_remembers());
    ASSERT_TRUE(consoleview_store_remember(false));
    /* Same flag runtime.sh reads. */
    FILE *fp = fopen("../static/build/.tmp_update/runtime.sh", "r");
    if (fp != NULL) {
        static char buf[1 << 17];
        size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
        fclose(fp);
        buf[n] = '\0';
        if (strstr(buf, "console_position_flag") != NULL)
            ASSERT_TRUE(strstr(buf, "console_position_flag=\"$sysdir/config/.rememberConsole\"") != NULL);
    }
}

TEST(console_view_selection_colours)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_SELECTION, 2));
    char text[256];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"selection\":\t\"#FFFFFF1F\"") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SELECTION), 2);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_SELECTION, 3));
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SELECTION), 3);
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_SELECTION, 1));
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_SELECTION), 1);
}

#define GM_PATH TEST_DIR "/game-menu.json"

TEST(game_menus_default_without_file)
{
    reset_dir();
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++)
        ASSERT_TRUE(gamemenu_shown(i));
}

// An action by its section and id: its index moves when one is added.
static int gm_item(int section, const char *id)
{
    for (int i = 0; i < GAMEMENU_ITEM_COUNT; i++)
        if (gamemenu_items[i].section == section && strcmp(gamemenu_items[i].id, id) == 0)
            return i;
    return -1;
}

TEST(game_menus_hide_and_show_again)
{
    reset_dir();
    int del = gm_item(0, "delete");
    ASSERT_TRUE(gamemenu_store(del, false));
    char text[1024];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"roms\":\t[\"launch\", \"favorite\", \"rename\", \"hide\", \"search\", \"refresh\"]") != NULL);
    ASSERT_TRUE(strstr(text, "favorites") == NULL);
    ASSERT_FALSE(gamemenu_shown(del));
    ASSERT_TRUE(gamemenu_shown(gm_item(0, "search")));
    /* Back on: in its place, the section is default again, file gone. */
    ASSERT_TRUE(gamemenu_store(del, true));
    ASSERT_TRUE(access(GM_PATH, F_OK) != 0);
    /* Search: both off makes an empty menu (hidden), not a missing one. */
    ASSERT_TRUE(gamemenu_store(gm_item(3, "launch"), false));
    ASSERT_TRUE(gamemenu_store(gm_item(3, "favorite"), false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"search_results\":\t[]") != NULL);
    ASSERT_FALSE(gamemenu_shown(gm_item(3, "launch")));
    ASSERT_FALSE(gamemenu_shown(gm_item(3, "favorite")));
    ASSERT_TRUE(gamemenu_shown(0));
}

/* Open MainUI 1.2.2: a list written before Rename and Hide is kept as it is,
 * the two rows show as off and go to their place when turned on. */
TEST(game_menus_rename_and_hide_in_an_older_list)
{
    reset_dir();
    gamelists_write_text(GM_PATH, "{\"roms\": [\"launch\", \"favorite\", \"search\", \"refresh\"]}");
    ASSERT_FALSE(gamemenu_shown(gm_item(0, "rename")));
    ASSERT_FALSE(gamemenu_shown(gm_item(0, "hide")));
    ASSERT_TRUE(gamemenu_store(gm_item(0, "hide"), true));
    ASSERT_TRUE(gamemenu_store(gm_item(0, "rename"), true));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "[\"launch\", \"favorite\", \"rename\", \"hide\", \"search\", \"refresh\"]") != NULL);
}

/* The consoles' menu is "menu" in console-view.json, beside its other keys. */
TEST(game_menus_console_menu)
{
    reset_dir();
    int all = gm_item(GAMEMENU_CONSOLES, "refresh_all");
    int one = gm_item(GAMEMENU_CONSOLES, "refresh");
    int restore = gm_item(GAMEMENU_CONSOLES, "restore_hidden");
    ASSERT_TRUE(gamemenu_shown(all) && gamemenu_shown(one) && gamemenu_shown(restore));
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_VSYNC, 1));
    ASSERT_TRUE(gamemenu_store(one, false));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"menu\":\t[\"refresh_all\", \"restore_hidden\"]") != NULL);
    ASSERT_TRUE(strstr(text, "\"vsync\":\tfalse") != NULL);
    ASSERT_TRUE(access(GM_PATH, F_OK) != 0);
    /* Back to the default: only its key goes. */
    ASSERT_TRUE(gamemenu_store(one, true));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"menu\"") == NULL);
    ASSERT_TRUE(strstr(text, "\"vsync\":\tfalse") != NULL);
    /* All off is an empty menu. A list from an older Tweaks is kept. */
    ASSERT_TRUE(gamemenu_store(all, false) && gamemenu_store(one, false) && gamemenu_store(restore, false));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"menu\":\t[]") != NULL);
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"menu\": [\"refresh\"]}");
    ASSERT_FALSE(gamemenu_shown(all));
    ASSERT_TRUE(gamemenu_shown(one));
    ASSERT_FALSE(gamemenu_shown(restore));
    ASSERT_TRUE(gamemenu_store(restore, true));
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "[\"refresh\", \"restore_hidden\"]") != NULL);
}

/* Open MainUI 1.2.2: "game_info": {"layout"}. */
TEST(game_info_layout)
{
    reset_dir();
    ASSERT_EQ(gamemenu_info_layout(), 0);
    ASSERT_TRUE(gamemenu_store_info_layout(2));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"layout\":\t\"info_activity\"") != NULL);
    ASSERT_EQ(gamemenu_info_layout(), 2);
    ASSERT_TRUE(gamemenu_store_info_layout(0));
    ASSERT_TRUE(access(GM_PATH, F_OK) != 0);
    /* The other keys stay, in the object and beside it. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"layout\": \"overlay\"}, \"game_info\": {\"layout\": \"info\", \"other\": 1}}");
    ASSERT_EQ(gamemenu_info_layout(), 1);
    ASSERT_TRUE(gamemenu_store_info_layout(3));
    ASSERT_EQ(gamemenu_info_layout(), 3);
    ASSERT_TRUE(gamemenu_store_info_layout(4));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"layout\":\t\"cover_activity\"") != NULL);
    ASSERT_EQ(gamemenu_info_layout(), 4);
    ASSERT_FALSE(gamemenu_store_info_layout(5));
    ASSERT_TRUE(gamemenu_store_info_layout(0));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"other\":\t1") != NULL);
    ASSERT_TRUE(strstr(text, "cover_title") == NULL);
    ASSERT_TRUE(strstr(text, "\"layout\":\t\"overlay\"") != NULL);
    ASSERT_EQ(gamemenu_layout(), 1);
    /* Case-sensitive, and an unknown value is the default. */
    gamelists_write_text(GM_PATH, "{\"game_info\": {\"layout\": \"Info\"}}");
    ASSERT_EQ(gamemenu_info_layout(), 0);
    /* Not ours to replace, and a broken file is left alone. */
    gamelists_write_text(GM_PATH, "{\"game_info\": 5}");
    ASSERT_FALSE(gamemenu_store_info_layout(1));
    gamelists_write_text(GM_PATH, "{\"game_info\": ");
    ASSERT_FALSE(gamemenu_store_info_layout(1));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{\"game_info\": ");
}

TEST(game_menus_keep_a_hand_made_order)
{
    reset_dir();
    int removed = gm_item(2, "remove_recent");
    gamelists_write_text(GM_PATH, "{\"recents\": [\"clear_recents\", \"launch\", \"other\"]}");
    ASSERT_FALSE(gamemenu_shown(removed));
    ASSERT_TRUE(gamemenu_store(removed, true));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    /* After launch (before it by default), the unknown id kept. */
    ASSERT_TRUE(strstr(text, "[\"clear_recents\", \"launch\", \"remove_recent\", \"other\"]") != NULL);
    ASSERT_TRUE(gamemenu_store(gm_item(2, "clear_recents"), false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "[\"launch\", \"remove_recent\", \"other\"]") != NULL);
}

/* rc12: the Game Info menu ("details"), where Game Info always stays. */
TEST(game_menus_game_info_menu)
{
    reset_dir();
    int first = gm_item(GAMEMENU_DETAILS, "gallery"), last = gm_item(GAMEMENU_DETAILS, "manual");
    int saves = gm_item(GAMEMENU_DETAILS, "saved_games");
    ASSERT_TRUE(gamemenu_items[gm_item(GAMEMENU_DETAILS, "game_info")].fixed);
    ASSERT_TRUE(gamemenu_store(saves, false));
    char text[1024];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"details\":\t[\"game_info\", \"gallery\", \"maps\", \"walkthrough\", \"manual\"]") != NULL);
    ASSERT_FALSE(gamemenu_shown(saves));
    for (int i = first; i <= last; i++)
        ASSERT_TRUE(gamemenu_store(i, false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"details\":\t[\"game_info\"]") != NULL);
    for (int i = first; i <= last; i++)
        ASSERT_TRUE(gamemenu_store(i, true));
    ASSERT_TRUE(access(GM_PATH, F_OK) != 0);
}

TEST(game_menus_resume_mode)
{
    reset_dir();
    ASSERT_EQ(gamemenu_resume_mode(), 0);
    ASSERT_TRUE(gamemenu_store_resume_mode(2));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"resume_mode\":\t\"swap\"") != NULL);
    ASSERT_EQ(gamemenu_resume_mode(), 2);
    ASSERT_TRUE(gamemenu_store_resume_mode(1));
    ASSERT_EQ(gamemenu_resume_mode(), 1);
    /* Kept beside a menu section; Backup is written too, since RedOnion's
     * default (migration 00028) is Overwrite. */
    ASSERT_TRUE(gamemenu_store(gm_item(0, "delete"), false));
    ASSERT_TRUE(gamemenu_store_resume_mode(0));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"resume_mode\":\t\"backup\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"roms\"") != NULL);
    ASSERT_EQ(gamemenu_resume_mode(), 0);
    /* A missing key or an unknown value is Backup, as in MainUI. */
    gamelists_write_text(GM_PATH, "{}");
    ASSERT_EQ(gamemenu_resume_mode(), 0);
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"resume_mode\": \"weird\"}}");
    ASSERT_EQ(gamemenu_resume_mode(), 0);
    ASSERT_FALSE(gamemenu_store_resume_mode(3));
    gamelists_write_text(GM_PATH, "{\"saved_games\": 5}");
    ASSERT_FALSE(gamemenu_store_resume_mode(1));
}

TEST(game_menus_switches)
{
    reset_dir();
    /* Open MainUI's defaults with no file (rc15). */
    ASSERT_FALSE(gamemenu_switch(0)); /* left_shortcut */
    ASSERT_FALSE(gamemenu_switch(1)); /* show_auto */
    ASSERT_TRUE(gamemenu_switch(2));  /* upscale_preview */
    ASSERT_TRUE(gamemenu_switch(3));  /* correct_aspect_ratio (on from rc15) */
    ASSERT_TRUE(gamemenu_switch(4));  /* gallery right_shortcut */
    ASSERT_FALSE(gamemenu_switch(5)); /* gallery direct_from_list (rc8) */
    ASSERT_TRUE(gamemenu_switch(6));  /* gallery upscale_images */
    ASSERT_TRUE(gamemenu_store_switch(0, true));
    ASSERT_TRUE(gamemenu_store_switch(4, false));
    ASSERT_TRUE(gamemenu_store_resume_mode(2));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"left_shortcut\":\ttrue") != NULL);
    ASSERT_TRUE(strstr(text, "\"right_shortcut\":\tfalse") != NULL);
    ASSERT_TRUE(gamemenu_switch(0));
    ASSERT_FALSE(gamemenu_switch(4));
    /* Defaults remove their key only; the resume mode stays. */
    ASSERT_TRUE(gamemenu_store_switch(0, false));
    ASSERT_TRUE(gamemenu_store_switch(4, true));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "left_shortcut") == NULL);
    ASSERT_TRUE(strstr(text, "gallery") == NULL);
    ASSERT_TRUE(strstr(text, "\"resume_mode\":\t\"swap\"") != NULL);
    ASSERT_TRUE(gamemenu_store_resume_mode(0));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"resume_mode\":\t\"backup\"") != NULL);
    /* Comments (rc14 accepts them) are read; a wrong type is the default. */
    gamelists_write_text(GM_PATH, "{\n// mine\n\"saved_games\": {\"show_auto\": true, \"upscale_preview\": \"no\"},\n}");
    ASSERT_TRUE(gamemenu_switch(1));
    ASSERT_TRUE(gamemenu_switch(2));
    ASSERT_FALSE(gamemenu_store_switch(9, true));
    /* The gallery's switches share its section: off writes it, back on
     * removes only that key, the others stay. */
    reset_dir();
    ASSERT_TRUE(gamemenu_store_switch(4, false));
    ASSERT_TRUE(gamemenu_store_switch(6, false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"upscale_images\":\tfalse") != NULL);
    ASSERT_FALSE(gamemenu_switch(6));
    ASSERT_TRUE(gamemenu_store_switch(6, true));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "upscale_images") == NULL);
    ASSERT_TRUE(strstr(text, "\"right_shortcut\":\tfalse") != NULL);
    ASSERT_TRUE(gamemenu_switch(6));
    /* direct_from_list (rc8): off by default, so on is written and off
     * removes the key again. */
    reset_dir();
    ASSERT_TRUE(gamemenu_store_switch(5, true));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"direct_from_list\":\ttrue") != NULL);
    ASSERT_TRUE(gamemenu_switch(5));
    ASSERT_TRUE(gamemenu_store_switch(5, false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "direct_from_list") == NULL);
    ASSERT_FALSE(gamemenu_switch(5));
}

TEST(game_menus_gallery_from_list_needs_right_shortcut)
{
    /* "RIGHT in a list: gallery" is greyed out while "RIGHT opens the
     * gallery" is off (Open MainUI ignores direct_from_list then). */
    reset_dir();
    list_free(&_menu_game_info_menu);
    _menu_game_info_menu._created = false;
    menu_level = 0;
    menu_gameInfoMenu(NULL);
    menu_level = 0;
    ListItem *right = menu_item(&_menu_game_info_menu, "RIGHT opens the gallery");
    ListItem *direct = menu_item(&_menu_game_info_menu, "RIGHT in a list: gallery");
    ASSERT_TRUE(right != NULL && direct != NULL);
    ASSERT_FALSE(direct->disabled);
    ASSERT_EQ(direct->value, 0);
    right->value = 0;
    right->action(right);
    ASSERT_TRUE(direct->disabled);
    right->value = 1;
    right->action(right);
    ASSERT_FALSE(direct->disabled);
    /* Built with right_shortcut already off: greyed out from the start. */
    ASSERT_TRUE(gamemenu_store_switch(4, false));
    list_free(&_menu_game_info_menu);
    _menu_game_info_menu._created = false;
    menu_gameInfoMenu(NULL);
    menu_level = 0;
    ASSERT_TRUE(menu_item(&_menu_game_info_menu, "RIGHT in a list: gallery")->disabled);
    /* Its own switch writes the key. */
    direct = menu_item(&_menu_game_info_menu, "RIGHT in a list: gallery");
    direct->value = 1;
    direct->action(direct);
    ASSERT_TRUE(gamemenu_switch(5));
    list_free(&_menu_game_info_menu);
    _menu_game_info_menu._created = false;
}

TEST(game_menus_arcade_saved_games)
{
    reset_dir();
    char text[512];
    /* No key: Open MainUI's ["ARCADE"], no Saved Games there. */
    ASSERT_FALSE(gamemenu_arcade_saved_games());
    ASSERT_TRUE(gamemenu_store_arcade_saved_games(true));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"disabled_rom_dirs\":\t[]") != NULL);
    ASSERT_TRUE(gamemenu_arcade_saved_games());
    /* Back off: the default list again, so the key (and the file) go. */
    ASSERT_TRUE(gamemenu_store_arcade_saved_games(false));
    ASSERT_FALSE(gamemenu_arcade_saved_games());
    ASSERT_TRUE(access(GM_PATH, F_OK) != 0);
    /* Folders a user listed stay; only ARCADE (any case) changes. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"disabled_rom_dirs\": [\"arcade\", \"SCUMMVM\"], \"show_auto\": true}}");
    ASSERT_FALSE(gamemenu_arcade_saved_games());
    ASSERT_TRUE(gamemenu_store_arcade_saved_games(true));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "SCUMMVM") != NULL);
    ASSERT_TRUE(strstr(text, "arcade") == NULL && strstr(text, "ARCADE") == NULL);
    ASSERT_TRUE(strstr(text, "\"show_auto\":\ttrue") != NULL);
    ASSERT_TRUE(gamemenu_arcade_saved_games());
    ASSERT_TRUE(gamemenu_store_arcade_saved_games(false));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "SCUMMVM") != NULL && strstr(text, "ARCADE") != NULL);
    ASSERT_FALSE(gamemenu_arcade_saved_games());
    /* A list without ARCADE already means on; not a list is the default. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"disabled_rom_dirs\": [\"NEOGEO\"]}}");
    ASSERT_TRUE(gamemenu_arcade_saved_games());
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"disabled_rom_dirs\": \"ARCADE\"}}");
    ASSERT_FALSE(gamemenu_arcade_saved_games());
    /* A saved_games that is not an object is left alone. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": 5}");
    ASSERT_FALSE(gamemenu_store_arcade_saved_games(true));
}

TEST(game_menus_saved_games_layout)
{
    reset_dir();
    /* rc19: no key is Framed; both choices are written out. */
    ASSERT_EQ(gamemenu_layout(), 0);
    ASSERT_TRUE(gamemenu_store_layout(1));
    char text[512];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"layout\":\t\"overlay\"") != NULL);
    ASSERT_EQ(gamemenu_layout(), 1);
    ASSERT_TRUE(gamemenu_store_resume_mode(2));
    ASSERT_TRUE(gamemenu_store_layout(0));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"layout\":\t\"framed\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"resume_mode\":\t\"swap\"") != NULL);
    ASSERT_EQ(gamemenu_layout(), 0);
    /* As in MainUI, any value but "overlay" (or a wrong type) is Framed;
     * bad indexes are refused. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"layout\": \"tiles\"}}");
    ASSERT_EQ(gamemenu_layout(), 0);
    gamelists_write_text(GM_PATH, "{\"saved_games\": {\"layout\": 1}}");
    ASSERT_EQ(gamemenu_layout(), 0);
    ASSERT_FALSE(gamemenu_store_layout(2));
    ASSERT_FALSE(gamemenu_store_layout(-1));
    /* A saved_games that is not an object is left alone. */
    gamelists_write_text(GM_PATH, "{\"saved_games\": 5}");
    ASSERT_FALSE(gamemenu_store_layout(1));
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{\"saved_games\": 5}");
}

TEST(game_menus_damaged_file_left_alone)
{
    reset_dir();
    gamelists_write_text(GM_PATH, "{\"roms\": ");
    ASSERT_FALSE(gamemenu_store(0, false));
    gamelists_write_text(GM_PATH, "{\"roms\": 5}");
    ASSERT_FALSE(gamemenu_store(0, false));
    char text[64];
    read_file(GM_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{\"roms\": 5}");
}

TEST(console_view_wrap_sets_carousel_and_grid)
{
    reset_dir();
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_WRAP, 1));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "\"grid\":") != NULL);
    ASSERT_TRUE(strstr(text, "\"carousel\":") != NULL);
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_WRAP), 1);
    /* Back to On: both keys and the empty sections go, and so does the file. */
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_WRAP, 0));
    ASSERT_TRUE(access(CONSOLEVIEW_CONFIG_PATH, F_OK) != 0);
}

TEST(console_view_defaults_remove_only_their_key)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH,
                         "{\"games\": \"carousel\", \"carousel\": {\"gap\": 32, \"animation\": \"slide\"}}");
    ASSERT_TRUE(consoleview_store_option(CONSOLEVIEW_ANIMATION, 0));
    char text[512];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "animation") == NULL);
    ASSERT_TRUE(strstr(text, "\"gap\":\t32") != NULL);
    ASSERT_EQ(consoleview_layout(CONSOLEVIEW_GAMES), CONSOLEVIEW_CAROUSEL);
}

TEST(console_view_value_not_offered_shows_open_mainui_own)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": {\"opacity_unselected\": 0.7}}");
    ASSERT_EQ(consoleview_option(CONSOLEVIEW_OPACITY), consoleview_default_index(CONSOLEVIEW_OPACITY));
    char text[128];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_TRUE(strstr(text, "0.7") != NULL);
}

TEST(console_view_option_damaged_file_left_alone)
{
    reset_dir();
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": ");
    ASSERT_FALSE(consoleview_store_option(CONSOLEVIEW_ANIMATION, 2));
    gamelists_write_text(CONSOLEVIEW_CONFIG_PATH, "{\"carousel\": 5}");
    ASSERT_FALSE(consoleview_store_option(CONSOLEVIEW_ANIMATION, 2));
    char text[64];
    read_file(CONSOLEVIEW_CONFIG_PATH, text, sizeof(text));
    ASSERT_STREQ(text, "{\"carousel\": 5}");
}

/* After a row change, B waits for the icons to be made again (about 1.5 s):
 * "Resizing icons..." is shown over the menu while the script runs long,
 * and not for a run that ends at once (icons at the size already). */
static int busy_on, busy_off;
static void busy_hook(bool shown)
{
    if (shown)
        busy_on++;
    else
        busy_off++;
}

static void write_rescale_script(const char *body)
{
    mkdir(TEST_DIR, 0755);
    FILE *f = fopen(TEST_DIR "/rescale.sh", "w");
    fprintf(f, "%s\n", body);
    fclose(f);
}

TEST(rescale_long_shows_the_busy_message) {
    write_rescale_script("sleep 0.4");
    snprintf(settings.theme, sizeof(settings.theme), "%s", "/mnt/SDCARD/Themes/Test");
    gamelists_busy = busy_hook;
    busy_on = busy_off = 0;
    gamelists_rescale_pending = true;
    gamelists_on_menu_exit();
    ASSERT_EQ(busy_on, 1);
    ASSERT_EQ(busy_off, 1);
    ASSERT_FALSE(gamelists_rescale_pending);
}

TEST(rescale_quick_shows_nothing) {
    write_rescale_script("exit 0");
    gamelists_busy = busy_hook;
    busy_on = busy_off = 0;
    gamelists_rescale_pending = true;
    gamelists_on_menu_exit();
    ASSERT_EQ(busy_on, 0);
    ASSERT_EQ(busy_off, 0);
    ASSERT_FALSE(gamelists_rescale_pending);
}

TEST(rescale_failed_takes_the_message_away) {
    write_rescale_script("sleep 0.4; exit 1");
    gamelists_busy = busy_hook;
    busy_on = busy_off = 0;
    gamelists_rescale_pending = true;
    gamelists_on_menu_exit();
    ASSERT_EQ(busy_on, 1);
    ASSERT_EQ(busy_off, 1);
    ASSERT_TRUE(gamelists_rescale_pending); /* tried again on the next exit */
    gamelists_busy = NULL;
    gamelists_rescale_pending = false;
}

/* ---- Previews > Cover look ---- */

static void coverlook_open(void)
{
    list_free(&_menu_cover_look);
    _menu_cover_look._created = false;
    menu_level = 0;
    menu_coverLook(NULL);
    menu_level = 0;
}

static char *coverlook_file(void)
{
    static char text[4096];
    FILE *fp = fopen(TEST_DIR "/preview.json", "r");
    if (fp == NULL)
        return NULL;
    size_t n = fread(text, 1, sizeof(text) - 1, fp);
    text[n] = '\0';
    fclose(fp);
    return text;
}

static void coverlook_put(const char *text)
{
    FILE *fp = fopen(TEST_DIR "/preview.json", "w");
    fputs(text, fp);
    fclose(fp);
}

/* A row of the page by its label: rows are added to it over time */
static int coverlook_index(const char *label)
{
    for (int i = 0; i < _menu_cover_look.item_count; i++)
        if (strcmp(_menu_cover_look.items[i].label, label) == 0)
            return i;
    return -1;
}

TEST(cover_look_is_on_the_previews_page)
{
    reset_dir();
    list_free(&_menu_game_lists_previews);
    _menu_game_lists_previews._created = false;
    menu_level = 0;
    menu_gameListsPreviews(NULL);
    menu_level = 0;
    ListItem *item = gamelists_item(&_menu_game_lists_previews, "Cover look...");
    ASSERT_TRUE(item != NULL);
    ASSERT_TRUE(item->action == menu_coverLook);
}

TEST(cover_look_written_once_when_the_page_is_left)
{
    reset_dir();
    coverlook_put("{\"radius\": 5, \"future\": 1}");
    coverlook_open();
    ListItem *radius = gamelists_item(&_menu_cover_look, "Corner radius");
    ASSERT_TRUE(radius != NULL);
    char label[STR_MAX];
    radius->value_formatter(radius, label);
    ASSERT_STREQ(label, "5 px");

    _menu_cover_look.active_pos = coverlook_index("Corner radius");
    ASSERT_STREQ(list_currentItem(&_menu_cover_look)->label, "Corner radius");
    list_keyRight(&_menu_cover_look, false); // 6
    list_keyRight(&_menu_cover_look, true);  // 8
    radius->value_formatter(radius, label);
    ASSERT_STREQ(label, "8 px (default)");
    ASSERT_STREQ(coverlook_file(), "{\"radius\": 5, \"future\": 1}"); // not yet

    coverlook_on_menu_exit(true);
    /* tweaks.c: leaving the page with B, and Tweaks closed with MENU */
    ASSERT_TRUE(source_has("../src/tweaks/tweaks.c", "if (menu_stack[menu_level] == &_menu_cover_look)\n                        coverlook_on_menu_exit(true);"));
    ASSERT_TRUE(source_has("../src/tweaks/tweaks.c", "    coverlook_on_menu_exit(true);\n\n    // The last page stays on the screen"));
    cJSON *root = cJSON_Parse(coverlook_file());
    ASSERT_EQ(cJSON_GetObjectItem(root, "radius")->valueint, 8);
    ASSERT_EQ(cJSON_GetObjectItem(root, "future")->valueint, 1);
    ASSERT_TRUE(cJSON_GetObjectItem(root, "style") == NULL);
    cJSON_Delete(root);
}

/* The rounded style's rows greyed out with Classic (Rob): radius, padding,
 * colour and opacity change nothing there; width and the selected row on
 * top work in both styles and stay. Switching the style updates at once. */
TEST(cover_look_rounded_rows_greyed_out_with_classic)
{
    reset_dir();
    coverlook_put("{\"style\": \"classic\"}");
    coverlook_open();
    const char *rounded_rows[] = {"Corner radius", "Padding", "Background color", "Background opacity"};
    for (int i = 0; i < 4; i++)
        ASSERT_TRUE(gamelists_item(&_menu_cover_look, rounded_rows[i])->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Preview style")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Preview width")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Selected row on top")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Restore defaults")->disabled);

    _menu_cover_look.active_pos = coverlook_index("Preview style");
    ASSERT_STREQ(list_currentItem(&_menu_cover_look)->label, "Preview style");
    list_keyRight(&_menu_cover_look, false); // Rounded
    for (int i = 0; i < 4; i++)
        ASSERT_FALSE(gamelists_item(&_menu_cover_look, rounded_rows[i])->disabled);
    list_keyLeft(&_menu_cover_look, false); // Classic again
    for (int i = 0; i < 4; i++)
        ASSERT_TRUE(gamelists_item(&_menu_cover_look, rounded_rows[i])->disabled);
    coverlook_on_menu_exit(true);
}

static void previews_open(void)
{
    list_free(&_menu_game_lists_previews);
    _menu_game_lists_previews._created = false;
    menu_level = 0;
    menu_gameListsPreviews(NULL);
    menu_level = 0;
}

/* Preview pane is the first row of Previews (Rob, 17/12): Off hides only
 * the pane, so only Cover look... is greyed out; the video rows stay (Full
 * screen plays without the pane). Written at once, other keys kept. */
TEST(preview_pane_first_on_the_previews_page)
{
    reset_dir();
    coverlook_put("{\"style\": \"rounded\", \"enabled\": false}");
    previews_open();
    ASSERT_STREQ(_menu_game_lists_previews.items[0].label, "Preview pane");
    ListItem *pane = &_menu_game_lists_previews.items[0];
    ASSERT_EQ(pane->value, 0);
    ASSERT_TRUE(gamelists_item(&_menu_game_lists_previews, "Cover look...")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_game_lists_previews, "Video preview")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_game_lists_previews, "Cover from screenshot")->disabled);

    _menu_game_lists_previews.active_pos = 0;
    list_keyRight(&_menu_game_lists_previews, false); // On
    ASSERT_FALSE(gamelists_item(&_menu_game_lists_previews, "Cover look...")->disabled);
    cJSON *root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_GetObjectItem(root, "enabled") == NULL);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    cJSON_Delete(root);

    list_keyLeft(&_menu_game_lists_previews, false); // Off again
    ASSERT_TRUE(gamelists_item(&_menu_game_lists_previews, "Cover look...")->disabled);
    ASSERT_EQ(_menu_game_lists_previews.active_pos, 0);
    root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(root, "enabled")));
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    cJSON_Delete(root);

    /* no longer on the Cover look page, whose rows are not greyed by it */
    coverlook_open();
    ASSERT_EQ(coverlook_index("Preview pane"), -1);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Preview width")->disabled);
    ASSERT_FALSE(gamelists_item(&_menu_cover_look, "Corner radius")->disabled);
    previews_open();
}

/* A save that fails puts the page back to the file: back to Classic, the
 * cursor must not stay on a row just greyed out (review). */
TEST(cover_look_cursor_off_a_row_greyed_out)
{
    reset_dir();
    coverlook_put("{\"style\": \"classic\"}");
    coverlook_open();
    _menu_cover_look.active_pos = coverlook_index("Preview style");
    list_keyRight(&_menu_cover_look, false); // Rounded
    _menu_cover_look.active_pos = coverlook_index("Corner radius");
    ASSERT_STREQ(list_currentItem(&_menu_cover_look)->label, "Corner radius");
    coverlook_reload(); // what a failed save does: the file's Classic back
    ASSERT_FALSE(list_currentItem(&_menu_cover_look)->disabled);
}

/* Selected row on top (Open MainUI 1.2.1): a toggle under Preview width,
 * saved with the page as the others, the other keys kept */
TEST(cover_look_selected_row_on_top)
{
    reset_dir();
    coverlook_put("{\"width\": 320, \"future\": 1}");
    coverlook_open();
    int at = coverlook_index("Selected row on top");
    ASSERT_TRUE(at > coverlook_index("Preview width")); // under it
    ListItem *ontop = &_menu_cover_look.items[at];
    ASSERT_STREQ(ontop->label, "Selected row on top");
    ASSERT_EQ(ontop->item_type, TOGGLE);
    ASSERT_EQ(ontop->value, 0);

    _menu_cover_look.active_pos = at;
    list_keyRight(&_menu_cover_look, false); // On
    ASSERT_EQ(ontop->value, 1);
    ASSERT_STREQ(coverlook_file(), "{\"width\": 320, \"future\": 1}"); // not yet
    coverlook_on_menu_exit(true);
    cJSON *root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(root, "selectedontop")));
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    ASSERT_EQ(cJSON_GetObjectItem(root, "future")->valueint, 1);
    cJSON_Delete(root);

    // opened again: On; Off removes the key
    coverlook_open();
    ASSERT_EQ(_menu_cover_look.items[at].value, 1);
    _menu_cover_look.active_pos = at;
    list_keyLeft(&_menu_cover_look, false);
    coverlook_on_menu_exit(true);
    root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_GetObjectItem(root, "selectedontop") == NULL);
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    cJSON_Delete(root);
}

TEST(cover_look_not_saved_shows_why_and_the_file)
{
    reset_dir();
    coverlook_put("{ radius: 5");
    coverlook_open();
    int style = coverlook_index("Preview style");
    _menu_cover_look.active_pos = style;
    list_keyRight(&_menu_cover_look, false); // Rounded
    int shown = test_error_shown;
    coverlook_on_menu_exit(true);
    ASSERT_EQ(test_error_shown, shown + 1);
    ASSERT_STREQ(coverlook_file(), "{ radius: 5");
    char label[STR_MAX];
    _menu_cover_look.items[style].value_formatter(&_menu_cover_look.items[style], label);
    ASSERT_STREQ(label, "Classic (default)"); // what the file says
}

TEST(cover_look_restore_defaults)
{
    reset_dir();
    coverlook_put("{\"style\": \"rounded\", \"opacity\": 60, \"future\": 1}");
    coverlook_open();
    ListItem *restore = gamelists_item(&_menu_cover_look, "Restore defaults");
    ASSERT_TRUE(restore != NULL);
    restore->action(restore);
    ASSERT_STREQ(coverlook_file(), "{\n\t\"future\":\t1\n}\n");
    char label[STR_MAX];
    ListItem *opacity = gamelists_item(&_menu_cover_look, "Background opacity");
    opacity->value_formatter(opacity, label);
    ASSERT_STREQ(label, "25% (default)");
    coverlook_on_menu_exit(true); // nothing more to write
    ASSERT_STREQ(coverlook_file(), "{\n\t\"future\":\t1\n}\n");
}

TEST(cover_look_width_under_the_style)
{
    reset_dir();
    coverlook_put("{\"width\": 315, \"style\": \"rounded\"}");
    coverlook_open();
    int at = coverlook_index("Preview width");
    ASSERT_TRUE(at > 0);
    ASSERT_STREQ(_menu_cover_look.items[at - 1].label, "Preview style"); // right under it
    ListItem *width = &_menu_cover_look.items[at];
    char label[STR_MAX];
    width->value_formatter(width, label);
    ASSERT_STREQ(label, "315 px"); // as written, and not written again
    ASSERT_STREQ(coverlook_file(), "{\"width\": 315, \"style\": \"rounded\"}");

    _menu_cover_look.active_pos = at;
    list_keyLeft(&_menu_cover_look, false);
    width->value_formatter(width, label);
    ASSERT_STREQ(label, "310 px");
    list_keyRight(&_menu_cover_look, false);
    list_keyRight(&_menu_cover_look, false);
    width->value_formatter(width, label);
    ASSERT_STREQ(label, "320 px");
    coverlook_on_menu_exit(true);
    cJSON *root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_IsNumber(cJSON_GetObjectItem(root, "width")));
    ASSERT_EQ(cJSON_GetObjectItem(root, "width")->valueint, 320);
    ASSERT_STREQ(cJSON_GetObjectItem(root, "style")->valuestring, "rounded");
    cJSON_Delete(root);

    /* Default, at either end: no "width" at all */
    width->value = 0;
    width->action(width);
    width->value_formatter(width, label);
    ASSERT_STREQ(label, "Default");
    coverlook_on_menu_exit(true);
    root = cJSON_Parse(coverlook_file());
    ASSERT_TRUE(cJSON_GetObjectItem(root, "width") == NULL);
    cJSON_Delete(root);
    list_keyLeft(&_menu_cover_look, false);
    width->value_formatter(width, label);
    ASSERT_STREQ(label, "480 px");
}

/* "(default)" in the pages below is what a new install really starts with:
 * the real migrations that write its files are run on an empty config, and
 * then every row with a choice shows a marked value. A default changed in a
 * migration, or a new row without the mark, fails here. */
TEST(a_new_install_shows_only_default_values)
{
    reset_dir();
    (void)!system("mkdir -p " TEST_DIR "/app/consoles && : > " TEST_DIR "/app/consoles/_default.png");
    const char *env = "CONSOLE_VIEW_CONFIG=" CONSOLEVIEW_CONFIG_PATH " CONSOLE_PICTURES_DEST=" TEST_DIR "/app/consoles JQ=jq "
                      "GAME_MENU_CONFIG=" GAMEMENU_CONFIG_PATH;
    static const char *const migrations[] = {"00026_console_pictures_default", "00028_saved_games_overwrite_default",
                                             "00036_row_icons_console_default", "00044_apps_grid_default"};
    for (int i = 0; i < 4; i++) {
        char cmd[1024];
        snprintf(cmd, sizeof(cmd), "%s sh ../static/build/.tmp_update/script/migration/%s.sh", env, migrations[i]);
        ASSERT_EQ(system(cmd), 0);
    }
    ASSERT_EQ(consoleview_apps_view(), CONSOLEVIEW_APPS_GRID);
    ASSERT_TRUE(source_has("../src/tweaks/manage_consoles_menu.h", "{\"List\", \"Grid (default)\"}"));

    List *pages[] = {&_menu_home_screen, &_menu_console_view, &_menu_carousel_look, &_menu_carousel_movement,
                     &_menu_game_info_menu, &_menu_saved_games, &_menu_game_lists_layout, &_menu_game_lists_previews,
                     &_menu_cover_look};
    void (*open[])(void *) = {menu_homeScreen, menu_consolePage, menu_carouselLook, menu_carouselMovement,
                              menu_gameInfoMenu, menu_savedGames, menu_gameListsLayout, menu_gameListsPreviews,
                              menu_coverLook};
    gamelists_video_size_pending = GAMELISTS_VIDEO_COVER; /* as Tweaks starts */
    int choices = 0;
    for (int p = 0; p < 9; p++) {
        list_free(pages[p]);
        pages[p]->_created = false;
        menu_level = 0;
        open[p](NULL);
        for (int i = 0; i < pages[p]->item_count; i++) {
            ListItem *item = &pages[p]->items[i];
            if (item->item_type != MULTIVALUE)
                continue;
            char label[STR_MAX] = "";
            list_getItemValueLabel(item, label);
            bool marked = strstr(label, "(default)") != NULL || strcmp(label, "Default") == 0 ||
                          strcmp(label, "Theme default") == 0;
            if (!marked)
                printf("    %s: %s\n", item->label, label);
            ASSERT_TRUE(marked);
            /* and no other value of the row is marked */
            int was = item->value, count = 0;
            for (item->value = item->value_min; item->value <= item->value_max; item->value++) {
                list_getItemValueLabel(item, label);
                count += strstr(label, "(default)") != NULL;
            }
            item->value = was;
            ASSERT_TRUE(count <= 1);
            choices++;
        }
        list_free(pages[p]);
        pages[p]->_created = false;
    }
    menu_level = 0;
    ASSERT_TRUE(choices >= 25);
}

int main(void)
{
    RUN_TEST(rescale_long_shows_the_busy_message);
    RUN_TEST(rescale_quick_shows_nothing);
    RUN_TEST(rescale_failed_takes_the_message_away);
    RUN_TEST(scroll_off_keeps_the_file);
    RUN_TEST(scroll_off_reads_back_as_off_with_its_speed);
    RUN_TEST(scroll_on_again_keeps_the_speed);
    RUN_TEST(scroll_missing_file_is_off);
    RUN_TEST(scroll_default_file_maps_to_menu);
    RUN_TEST(default_values_are_marked);
    RUN_TEST(scroll_speeds_are_rendered_exactly);
    RUN_TEST(scroll_speed_snaps_to_offered_value);
    RUN_TEST(scroll_style_bounce_is_read);
    RUN_TEST(scroll_style_written_and_kept);
    RUN_TEST(scroll_style_without_file);
    RUN_TEST(video_preview_off_without_file);
    RUN_TEST(video_preview_written_and_read);
    RUN_TEST(video_preview_empty_file_is_1000ms);
    RUN_TEST(video_preview_size_read);
    RUN_TEST(jump_letter);
    RUN_TEST(video_preview_manual);
    RUN_TEST(video_preview_size_and_delay_keep_each_other);
    RUN_TEST(video_preview_size_waits_while_off);
    RUN_TEST(info_scroll_off_without_file);
    RUN_TEST(info_scroll_empty_file_is_2000ms_20px);
    RUN_TEST(info_scroll_written_and_read);
    RUN_TEST(info_scroll_off_removes_the_file_and_keeps_the_speed);
    RUN_TEST(console_view_missing_file_is_grid);
    RUN_TEST(console_view_written_and_read);
    RUN_TEST(console_view_keeps_the_other_keys);
    RUN_TEST(console_view_grid_for_both_removes_the_file);
    RUN_TEST(console_view_damaged_file_is_left_alone);
    RUN_TEST(console_view_unknown_value_is_grid);
    RUN_TEST(console_pictures_on_writes_the_folder_and_creates_it);
    RUN_TEST(console_pictures_keep_a_folder_already_named);
    RUN_TEST(another_set_made_once_when_chosen);
    RUN_TEST(console_pictures_off_removes_the_key);
    RUN_TEST(pdf_light_on_by_default_and_switched_off_by_file);
    RUN_TEST(every_tweaks_menu_has_room_for_its_items);
    RUN_TEST(main_menu_descriptions_fit);
    RUN_TEST(console_view_options_written_and_read);
    RUN_TEST(console_view_row_icon);
    RUN_TEST(console_view_motion_and_slide_time);
    RUN_TEST(console_view_layout_keys);
    RUN_TEST(console_view_option_views);
    RUN_TEST(console_view_long_labels);
    RUN_TEST(console_view_greys_out_unused_options);
    RUN_TEST(console_view_apps_grid);
    RUN_TEST(game_info_and_saved_games_menus);
    RUN_TEST(glo_entries_in_list_menus);
    RUN_TEST(console_view_on_off_switches);
    RUN_TEST(console_size_option);
    RUN_TEST(game_lists_options_follow_what_they_depend_on);
    RUN_TEST(options_follow_the_option_they_need);
    RUN_TEST(greyed_out_options_in_other_menus);
    RUN_TEST(console_view_remember_flag);
    RUN_TEST(console_view_selection_colours);
    RUN_TEST(game_menus_default_without_file);
    RUN_TEST(game_menus_hide_and_show_again);
    RUN_TEST(game_menus_rename_and_hide_in_an_older_list);
    RUN_TEST(game_menus_console_menu);
    RUN_TEST(game_info_layout);
    RUN_TEST(game_menus_keep_a_hand_made_order);
    RUN_TEST(game_menus_game_info_menu);
    RUN_TEST(game_menus_resume_mode);
    RUN_TEST(game_menus_switches);
    RUN_TEST(game_menus_gallery_from_list_needs_right_shortcut);
    RUN_TEST(game_menus_arcade_saved_games);
    RUN_TEST(game_menus_saved_games_layout);
    RUN_TEST(game_menus_damaged_file_left_alone);
    RUN_TEST(console_view_wrap_sets_carousel_and_grid);
    RUN_TEST(console_view_defaults_remove_only_their_key);
    RUN_TEST(console_view_value_not_offered_shows_open_mainui_own);
    RUN_TEST(console_view_option_damaged_file_left_alone);
    RUN_TEST(pair_parser_accepts_open_mainui_forms);
    RUN_TEST(repeat_stock_values_remove_the_file);
    RUN_TEST(rows_and_font_menu_values);
    RUN_TEST(rows_change_drops_both_saved_positions);
    RUN_TEST(write_leaves_no_temporary_file);
    RUN_TEST(main_menu_default_shows_apps_not_expert);
    RUN_TEST(main_menu_default_follows_legacy_markers);
    RUN_TEST(main_menu_first_change_keeps_apps);
    RUN_TEST(main_menu_unnamed_section_follows_marker);
    RUN_TEST(main_menu_explicit_false_beats_marker);
    RUN_TEST(search_without_app_shows_off);
    RUN_TEST(search_named_in_file_without_app_shows_off);
    RUN_TEST(other_change_keeps_search_for_later_install);
    RUN_TEST(search_toggle_without_app_stays_off);
    RUN_TEST(custom_action_without_definition_shows_off);
    RUN_TEST(custom_action_needs_label_and_launch);
    RUN_TEST(cover_look_is_on_the_previews_page);
    RUN_TEST(cover_look_written_once_when_the_page_is_left);
    RUN_TEST(cover_look_selected_row_on_top);
    RUN_TEST(cover_look_not_saved_shows_why_and_the_file);
    RUN_TEST(cover_look_restore_defaults);
    RUN_TEST(cover_look_width_under_the_style);
    RUN_TEST(cover_look_rounded_rows_greyed_out_with_classic);
    RUN_TEST(cover_look_cursor_off_a_row_greyed_out);
    RUN_TEST(preview_pane_first_on_the_previews_page);
    RUN_TEST(game_info_font_size);
    RUN_TEST(text_and_scrolling_has_both);
    RUN_TEST(a_new_install_shows_only_default_values);

    (void)!system("rm -rf " TEST_DIR);
    TEST_REPORT();
    return test_failures;
}
