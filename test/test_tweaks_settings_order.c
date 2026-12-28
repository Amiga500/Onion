/**
 * @file test_tweaks_settings_order.c
 * @brief Tweaks > Home screen > Settings order (Amiga500, 4.6.0-b3)
 *
 * The production code of tweaks/main_menu.h runs here on a temporary config
 * folder: the order of the Settings rows written to main-menu.json as Open
 * MainUI reads it, every other key kept, nothing hidden or shown, a file
 * that can't be read left alone, and "Default order" removing only
 * "settings".
 *
 * Build and run: make -f Makefile.unit test_tweaks_settings_order
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TEST_DIR "/tmp/onion_test_tweaks_settings_order"
#define MAINMENU_CONFIG_DIR TEST_DIR
#define MAINMENU_SD_DIR TEST_DIR "/sd"
#define CONSOLEVIEW_THUMBS_PARENT TEST_DIR "/app"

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

/* tools.h: KyleBing's console pictures, not chosen here */
void _runCommandPopup(const char *title, const char *cmd)
{
    (void)title;
    (void)cmd;
}
/* Home screen > Manage consoles: its page is manage_consoles_menu.h (SDL) */
void menu_manageConsoles(void *_) { (void)_; }
void menu_manageApps(void *_) { (void)_; }
void menu_systemStartup(void *_) { (void)_; }
void item_tweaksFirstPage(List *list) { (void)list; }
void item_quickMenu(List *list) { (void)list; }
/* Default order's question and "Done" (reset.h, SDL): the answer set here */
static bool confirm_answer = true;
static int confirm_asked = 0, reset_notified = 0;
bool _confirmReset(const char *t, const char *m)
{
    (void)t;
    (void)m;
    confirm_asked++;
    return confirm_answer;
}
void _notifyResetDone(const char *t)
{
    (void)t;
    reset_notified++;
}

void SDL_FreeSurface(SDL_Surface *surface) { (void)surface; }

#define CONFIG TEST_DIR "/main-menu.json"
enum { SHUTDOWN, BRIGHTNESS, WIFI, SOUND, MUSIC, SLEEP, DISPLAY, TWEAKS, THEMES, LANGUAGE, ABOUT };

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    static char buf[1 << 20];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

/* A clean folder, then the page opened (it reads the file). */
static void open_page(const char *config)
{
    if (system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR "/sd") != 0)
        fprintf(stderr, "setup failed\n");
    if (config != NULL)
        write_file(CONFIG, config);
    list_free(&_menu_settings_order);
    memset(&_menu_settings_order, 0, sizeof(_menu_settings_order));
    menu_level = 0;
    menu_settingsOrder(NULL);
}

/* Left (-1) or right (+1) on the setting at a place, as list_keyLeft/Right
   do; Default order is the first row, the settings after it. */
static void press(int row, int direction)
{
    _menu_settings_order.active_pos = SETORDER_TOP + row;
    if (direction < 0)
        list_keyLeft(&_menu_settings_order, false);
    else
        list_keyRight(&_menu_settings_order, false);
}

/* The order and shown rows as Open MainUI would read them from the file. */
static void file_order(int order[SETORDER_COUNT], bool shown[SETORDER_COUNT])
{
    char *text = read_file(CONFIG);
    cJSON *root = text ? cJSON_Parse(text) : NULL;
    setorder_read(root, order, shown);
    cJSON_Delete(root);
}

static bool row_is(int row, int kind)
{
    return strcmp(_menu_settings_order.items[SETORDER_TOP + row].label, setorder_labels[kind]) == 0;
}

TEST(no_file_shows_mainui_own_order)
{
    open_page(NULL);
    ASSERT_EQ(_menu_settings_order.item_count, SETORDER_COUNT + 1);
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(2, WIFI));
    ASSERT_TRUE(row_is(10, ABOUT));
    ASSERT_TRUE(access(CONFIG, F_OK) != 0);
}

TEST(a_row_moved_up_is_written)
{
    open_page(NULL);
    press(2, -1); /* Wi-Fi above Brightness */
    ASSERT_TRUE(row_is(1, WIFI));
    ASSERT_TRUE(row_is(2, BRIGHTNESS));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP + 1);
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[0], SHUTDOWN);
    ASSERT_EQ(order[1], WIFI);
    ASSERT_EQ(order[2], BRIGHTNESS);
    ASSERT_EQ(order[10], ABOUT);
    for (int i = 0; i < SETORDER_COUNT; i++)
        ASSERT_TRUE(shown[i]);
    /* a new file gets the tabs and the SELECT menu as they were */
    char *text = read_file(CONFIG);
    ASSERT_TRUE(strstr(text, "\"menu\"") != NULL);
    ASSERT_TRUE(strstr(text, "\"context\"") != NULL);
}

TEST(the_ends_stay)
{
    /* Left on the first setting, Right on the last: nothing moves, nothing
       is written (the list's wrap took it to the other end) */
    open_page(NULL);
    bool changed = false;
    _menu_settings_order.active_pos = SETORDER_TOP + 0;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_LEFT, &changed));
    _menu_settings_order.active_pos = SETORDER_TOP + 10;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_RIGHT, &changed));
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(10, ABOUT));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP + 10);
    ASSERT_TRUE(access(CONFIG, F_OK) != 0);
}

TEST(left_and_right_redraw_the_page)
{
    /* Left on Wi-Fi: moved, written, and Tweaks told to redraw (through
       the list the row showed the same number, the screen stayed old) */
    open_page(NULL);
    bool changed = false;
    _menu_settings_order.active_pos = SETORDER_TOP + 2;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_LEFT, &changed));
    ASSERT_TRUE(changed);
    ASSERT_TRUE(row_is(1, WIFI));
    ASSERT_TRUE(row_is(2, BRIGHTNESS));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP + 1);
    changed = false;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_RIGHT, &changed));
    ASSERT_TRUE(changed);
    ASSERT_TRUE(row_is(2, WIFI));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP + 2);
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[1], BRIGHTNESS);
    ASSERT_EQ(order[2], WIFI);
}

TEST(other_keys_and_hidden_rows_are_kept)
{
    open_page("{\n\t\"menu\": {\"apps\": false, \"games\": true},\n"
              "\t\"custom\": {\"custom1\": {\"label\": \"Mine\"}},\n"
              "\t\"settings\": {\"fixes\": true, \"about_device\": false, \"note\": 1}\n}\n");
    ASSERT_TRUE(row_is(0, TWEAKS));
    ASSERT_TRUE(row_is(1, ABOUT));
    press(1, +1); /* About below Shutdown */
    char *text = read_file(CONFIG);
    cJSON *root = cJSON_Parse(text);
    ASSERT_TRUE(root != NULL);
    cJSON *menu = cJSON_GetObjectItemCaseSensitive(root, "menu");
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(menu, "apps")));
    ASSERT_TRUE(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root, "custom"), "custom1") != NULL);
    cJSON *settings = cJSON_GetObjectItemCaseSensitive(root, "settings");
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(settings, "about")));
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(settings, "tweaks")));
    ASSERT_TRUE(cJSON_GetObjectItemCaseSensitive(settings, "note") != NULL);
    ASSERT_TRUE(cJSON_GetObjectItemCaseSensitive(settings, "about_device") == NULL);
    cJSON_Delete(root);
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[0], TWEAKS);
    ASSERT_EQ(order[1], SHUTDOWN);
    ASSERT_EQ(order[2], ABOUT);
    ASSERT_FALSE(shown[ABOUT]);
}

/* An order made before Menu music was there: under Menu sound, shown */
TEST(menu_music_goes_under_menu_sound)
{
    open_page("{\"settings\": {\"about\": true, \"menu_sound\": false, \"tweaks\": true, \"wifi\": false}}\n");
    ASSERT_TRUE(row_is(0, ABOUT));
    ASSERT_TRUE(row_is(1, SOUND));
    ASSERT_TRUE(row_is(2, MUSIC));
    ASSERT_TRUE(row_is(3, TWEAKS));
    ASSERT_TRUE(row_is(4, WIFI));
    ASSERT_TRUE(row_is(5, SHUTDOWN));
    press(0, 1);
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[0], SOUND);
    ASSERT_EQ(order[1], ABOUT);
    ASSERT_EQ(order[2], MUSIC);
    ASSERT_FALSE(shown[SOUND]);
    ASSERT_TRUE(shown[MUSIC]);
    /* its own place, when the file has one */
    open_page("{\"settings\": {\"music\": true, \"about\": true, \"sound\": true}}\n");
    ASSERT_TRUE(row_is(0, MUSIC));
    ASSERT_TRUE(row_is(1, ABOUT));
    ASSERT_TRUE(row_is(2, SOUND));
}

TEST(an_array_keeps_its_hidden_rows_hidden)
{
    open_page("{\"settings\": [\"shutdown\", \"tweaks\", \"menu_sound\"]}\n");
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(1, TWEAKS));
    ASSERT_TRUE(row_is(2, SOUND));
    press(2, -1);
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[0], SHUTDOWN);
    ASSERT_EQ(order[1], SOUND);
    ASSERT_EQ(order[2], TWEAKS);
    ASSERT_TRUE(shown[SHUTDOWN] && shown[SOUND] && shown[TWEAKS]);
    ASSERT_FALSE(shown[WIFI]);
    ASSERT_FALSE(shown[ABOUT]);
}

/* Default order asks first (Andy, 6/12): No leaves the file as it was */
TEST(default_order_asks_first)
{
    const char *custom = "{\"settings\": {\"about\": true}}\n";
    open_page(custom);
    confirm_asked = reset_notified = 0;
    confirm_answer = false;
    _menu_settings_order.items[0].action(&_menu_settings_order.items[0]);
    confirm_answer = true;
    ASSERT_EQ(confirm_asked, 1);
    ASSERT_EQ(reset_notified, 0);
    ASSERT_TRUE(strcmp(read_file(CONFIG), custom) == 0);
    ASSERT_TRUE(row_is(0, ABOUT));
    _menu_settings_order.items[0].action(&_menu_settings_order.items[0]);
    ASSERT_EQ(confirm_asked, 2);
    ASSERT_EQ(reset_notified, 1);
    ASSERT_TRUE(row_is(0, SHUTDOWN));
}

TEST(default_order_removes_only_settings)
{
    open_page("{\"menu\": {\"apps\": true}, \"settings\": {\"about\": true}}\n");
    ASSERT_TRUE(row_is(0, ABOUT));
    _menu_settings_order.items[0].action(&_menu_settings_order.items[0]);
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(10, ABOUT));
    char *text = read_file(CONFIG);
    ASSERT_TRUE(strstr(text, "\"settings\"") == NULL);
    ASSERT_TRUE(strstr(text, "\"apps\"") != NULL);
}

/* Pick up (robcodedev, 6/12): A on Wi-Fi, Up twice, the rows show the new
   order and nothing is written until A puts it down. */
TEST(a_setting_carried_and_put_down)
{
    open_page(NULL);
    bool changed = false;
    _menu_settings_order.active_pos = SETORDER_TOP + 2;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_A, &changed));
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_UP, &changed));
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_UP, &changed));
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_UP, &changed)); /* held at the top */
    ASSERT_TRUE(row_is(0, WIFI));
    ASSERT_TRUE(row_is(1, SHUTDOWN));
    ASSERT_TRUE(row_is(2, BRIGHTNESS));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP);
    char value[STR_MAX];
    setorder_value(&_menu_settings_order.items[SETORDER_TOP], value);
    ASSERT_STREQ(value, "[1]");
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_OTHER, &changed)); /* waits */
    ASSERT_TRUE(access(CONFIG, F_OK) != 0);
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_A, &changed));
    int order[SETORDER_COUNT];
    bool shown[SETORDER_COUNT];
    file_order(order, shown);
    ASSERT_EQ(order[0], WIFI);
    ASSERT_EQ(order[1], SHUTDOWN);
    ASSERT_EQ(order[2], BRIGHTNESS);
    setorder_value(&_menu_settings_order.items[SETORDER_TOP], value);
    ASSERT_STREQ(value, "1");
    ASSERT_FALSE(setorder_pickKey(ORDER_KEY_UP, &changed)); /* Tweaks' own again */
}

/* B puts it back, nothing written; MENU still closes Tweaks; A on Default
   order is Default order's */
TEST(b_puts_it_back)
{
    open_page(NULL);
    bool changed = false;
    _menu_settings_order.active_pos = SETORDER_TOP + 0;
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_A, &changed));
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_DOWN, &changed));
    ASSERT_TRUE(row_is(1, SHUTDOWN));
    ASSERT_FALSE(setorder_pickKey(ORDER_KEY_MENU, &changed));
    ASSERT_TRUE(setorder_pickKey(ORDER_KEY_B, &changed));
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(1, BRIGHTNESS));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP);
    ASSERT_TRUE(access(CONFIG, F_OK) != 0);
    _menu_settings_order.active_pos = 0;
    ASSERT_FALSE(setorder_pickKey(ORDER_KEY_A, &changed));
}

/* Default order first (Andy, 6/12), the cursor on the first setting */
TEST(default_order_first_cursor_on_a_setting)
{
    open_page(NULL);
    ASSERT_STREQ(_menu_settings_order.items[0].label, "Default order");
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP);
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    ASSERT_TRUE(row_is(10, ABOUT));
}

TEST(a_damaged_file_is_left_alone)
{
    const char *bad = "{\"settings\": {\"wifi\": true,,, oops\n";
    open_page(bad);
    ASSERT_TRUE(row_is(0, SHUTDOWN));
    press(2, -1);
    ASSERT_TRUE(strcmp(read_file(CONFIG), bad) == 0);
    ASSERT_TRUE(row_is(2, WIFI));
    ASSERT_EQ(_menu_settings_order.active_pos, SETORDER_TOP + 2);
}

/* Every key written is one Open MainUI reads. */
TEST(keys_are_open_mainui_ones)
{
    char *src = read_file("../third-party/open-mainui/src/menus/stock_settings.c");
    ASSERT_TRUE(src != NULL);
    for (int i = 0; i < SETORDER_COUNT; i++) {
        char quoted[32];
        if (i == MUSIC && strstr(src, "\"music\"") == NULL)
            continue; /* 2.0.0: the source here is older */
        snprintf(quoted, sizeof(quoted), "\"%s\"", setorder_keys[i]);
        ASSERT_TRUE(strstr(src, quoted) != NULL);
    }
}

TEST(home_screen_opens_the_page)
{
    char *src = read_file("../src/tweaks/main_menu.h");
    ASSERT_TRUE(src != NULL);
    char *home = strstr(src, "void menu_tabsAndMenus(void *_)\n{");
    ASSERT_TRUE(home != NULL);
    ASSERT_TRUE(strstr(home, ".action = menu_settingsOrder") != NULL);
    /* and Home opens that page */
    home = strstr(src, "void menu_homeScreen(void *_)\n{");
    ASSERT_TRUE(home != NULL);
    ASSERT_TRUE(strstr(home, ".action = menu_tabsAndMenus") != NULL);
}

int main(void)
{
    RUN_TEST(no_file_shows_mainui_own_order);
    RUN_TEST(a_row_moved_up_is_written);
    RUN_TEST(the_ends_stay);
    RUN_TEST(left_and_right_redraw_the_page);
    RUN_TEST(other_keys_and_hidden_rows_are_kept);
    RUN_TEST(menu_music_goes_under_menu_sound);
    RUN_TEST(an_array_keeps_its_hidden_rows_hidden);
    RUN_TEST(default_order_asks_first);
    RUN_TEST(default_order_removes_only_settings);
    RUN_TEST(default_order_first_cursor_on_a_setting);
    RUN_TEST(a_setting_carried_and_put_down);
    RUN_TEST(b_puts_it_back);
    RUN_TEST(a_damaged_file_is_left_alone);
    RUN_TEST(keys_are_open_mainui_ones);
    RUN_TEST(home_screen_opens_the_page);
    TEST_REPORT();
    if (system("rm -rf " TEST_DIR) != 0)
        fprintf(stderr, "cleanup failed\n");
    return test_failures;
}
