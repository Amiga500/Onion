#ifndef TWEAKS_GAME_LISTS_H__
#define TWEAKS_GAME_LISTS_H__

// SPDX-License-Identifier: GPL-3.0-only
//
// Tweaks > Game lists: the game-list settings Open MainUI reads.
// Adapted from robcodedev/onionos-mainui-patcher (tools/src/tweaks); the file
// handling is in game_lists_core.h. Not taken over: "Rebuild caches after case
// change", since Open MainUI applies the sort order when it reads a cache, so
// a cache never needs rebuilding for it.

#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>

#include "components/list.h"
#include "system/romscreen_cover.h"
#include "system/settings.h"
#include "utils/config.h"

#include "./appstate.h"
#include "./game_lists_core.h"

#ifndef GAMELISTS_ROMWINIDX_PATH
#define GAMELISTS_ROMWINIDX_PATH "/appconfigs/romwinidx.json"
#endif
#ifndef GAMELISTS_THEME_RESCALE_SCRIPT
#define GAMELISTS_THEME_RESCALE_SCRIPT "/mnt/SDCARD/.tmp_update/script/rescale_theme_list_icons.sh"
#endif
// "Resizing icons..." only when the script runs longer than this: with the
// icons at the size already it ends in about 50 ms, and a message shown that
// briefly looked like a glitch.
#define GAMELISTS_BUSY_AFTER_MS 150
#define GAMELISTS_PREF_RESCALE_ICONS "gameLists/rescaleThemeListIcons"

static bool gamelists_rescale_pending = false;

// Set by tweaks.c: shows "Resizing icons..." (true) while the icons are made
// again after a row change, about 1.5 s on a Mini Plus with nothing on the
// screen before, and takes it away (false). NULL: nothing shown.
static void (*gamelists_busy)(bool shown) = NULL;

static long gamelists_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int gamelists_value_rescale_icons(void)
{
    int value = 1;
    if (!config_get(GAMELISTS_PREF_RESCALE_ICONS, CONFIG_INT, &value))
        return 1;
    return value != 0;
}

// Row height Open MainUI uses for a row count (docs/THEMES.md).
static int gamelists_row_height_for_rows(int rows)
{
    return 360 / gamelists_clamp(rows, GAMELISTS_ROWS_MIN, GAMELISTS_ROWS_MAX);
}

// small_only: "Resize theme icons to fit" is off, only the console list's
// small icons follow the theme's folder icon and the row height.
static bool gamelists_run_theme_rescale(int rows, bool small_only)
{
    if (settings.theme[0] == '\0')
        return false;

    char height[16], row_count[16];
    snprintf(height, sizeof(height), "%d", gamelists_row_height_for_rows(rows));
    snprintf(row_count, sizeof(row_count), "%d", rows);

    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        execl("/bin/sh", "sh", GAMELISTS_THEME_RESCALE_SCRIPT, settings.theme, height,
              row_count, small_only ? "small" : (char *)NULL, (char *)NULL);
        _exit(127);
    }

    int status = 0;
    long started = gamelists_now_ms();
    bool shown = false;
    for (;;) {
        pid_t done = waitpid(pid, &status, gamelists_busy != NULL && !shown ? WNOHANG : 0);
        if (done == pid)
            break;
        if (done < 0) {
            if (errno == EINTR)
                continue;
            if (shown)
                gamelists_busy(false);
            return false;
        }
        if (gamelists_now_ms() - started >= GAMELISTS_BUSY_AFTER_MS) {
            gamelists_busy(true);
            shown = true;
        }
        else
            usleep(10000);
    }
    if (shown)
        gamelists_busy(false);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void gamelists_formatter_rows(void *pt, char *out_label)
{
    gamelists_label_rows(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_font(void *pt, char *out_label)
{
    gamelists_label_font(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_scroll_delay(void *pt, char *out_label)
{
    gamelists_label_scroll_delay(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_video_preview(void *pt, char *out_label)
{
    gamelists_label_video_preview(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_scroll_speed(void *pt, char *out_label)
{
    gamelists_label_scroll_speed(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_info_scroll_delay(void *pt, char *out_label)
{
    gamelists_label_info_scroll_delay(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_info_scroll_speed(void *pt, char *out_label)
{
    gamelists_label_info_scroll_speed(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_repeat_delay(void *pt, char *out_label)
{
    gamelists_label_repeat_delay(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_formatter_repeat_interval(void *pt, char *out_label)
{
    gamelists_label_repeat_interval(((ListItem *)pt)->value, out_label, STR_MAX);
}

static void gamelists_action_rows(void *pt)
{
    int rows = ((ListItem *)pt)->value + GAMELISTS_ROWS_MIN;
    if (rows == gamelists_rows())
        return;

    bool stored = rows == GAMELISTS_ROWS_MIN ? gamelists_remove_file(GAMELISTS_ROWS_PATH)
                                             : gamelists_write_int(GAMELISTS_ROWS_PATH, rows);
    if (stored) {
        // Saved list positions belong to the old row count.
        gamelists_remove_file(GAMELISTS_ROMWINIDX_PATH);
        // and its copy on the card, which runtime.sh puts back at boot
        gamelists_remove_file(GAMELISTS_CONFIG_DIR "/romwinidx.json");
        gamelists_rescale_pending = true;
    }
}

static void gamelists_action_rescale_icons(void *pt)
{
    int enabled = ((ListItem *)pt)->value != 0;
    config_setNumber(GAMELISTS_PREF_RESCALE_ICONS, enabled);
    if (enabled)
        gamelists_rescale_pending = true;
}

static void gamelists_action_font(void *pt)
{
    int value = ((ListItem *)pt)->value;
    if (value <= 0)
        gamelists_remove_file(GAMELISTS_FONT_PATH);
    else
        gamelists_write_int(GAMELISTS_FONT_PATH, value + GAMELISTS_FONT_MIN - 1);
}

static void gamelists_update_enabled(void);

static void gamelists_action_scroll_delay(void *pt)
{
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    delay = gamelists_scroll_delays[((ListItem *)pt)->value];
    gamelists_store_scroll(delay, speed);
    gamelists_update_enabled();
}

static void gamelists_action_scroll_speed(void *pt)
{
    int delay, speed;
    gamelists_load_scroll(&delay, &speed);
    speed = gamelists_scroll_speeds[((ListItem *)pt)->value];
    gamelists_store_scroll(delay, speed);
}

static void gamelists_action_scroll_style(void *pt)
{
    gamelists_set_scroll_style(((ListItem *)pt)->value == 1 ? GAMELISTS_SCROLL_BOUNCE
                                                            : GAMELISTS_SCROLL_ROLLING);
}

static void gamelists_action_video_preview(void *pt)
{
    gamelists_store_video_preview(gamelists_video_delays[((ListItem *)pt)->value]);
    gamelists_update_enabled();
}

static void gamelists_action_video_size(void *pt)
{
    gamelists_set_video_size(((ListItem *)pt)->value == 1 ? GAMELISTS_VIDEO_FULLSCREEN
                                                          : GAMELISTS_VIDEO_COVER);
}

static void gamelists_action_info_scroll_delay(void *pt)
{
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    delay = gamelists_info_scroll_delays[((ListItem *)pt)->value];
    gamelists_store_info_scroll(delay, speed);
    gamelists_update_enabled();
}

static void gamelists_action_info_scroll_speed(void *pt)
{
    int delay, speed;
    gamelists_load_info_scroll(&delay, &speed);
    speed = gamelists_info_scroll_speeds[((ListItem *)pt)->value];
    gamelists_store_info_scroll(delay, speed);
}

static void gamelists_action_repeat_delay(void *pt)
{
    int delay, interval;
    gamelists_load_repeat(&delay, &interval);
    delay = 100 + ((ListItem *)pt)->value * 50;
    gamelists_store_repeat(delay, interval);
}

static void gamelists_action_repeat_interval(void *pt)
{
    int delay, interval;
    gamelists_load_repeat(&delay, &interval);
    interval = gamelists_repeat_intervals[((ListItem *)pt)->value];
    gamelists_store_repeat(delay, interval);
}

static void gamelists_action_sort(void *pt)
{
    if (((ListItem *)pt)->value != 0)
        gamelists_write_text(GAMELISTS_SORT_PATH, "");
    else
        gamelists_remove_file(GAMELISTS_SORT_PATH);
}

static void gamelists_action_fixed_favorite_position(void *pt)
{
    if (((ListItem *)pt)->value != 0)
        gamelists_remove_file(GAMELISTS_DYNAMIC_FAV_PATH);
    else
        gamelists_write_text(GAMELISTS_DYNAMIC_FAV_PATH, "");
}

// Tweaks > Game lists > Previews > Screenshot as missing cover: Off, Missing
// only (a game without a cover gets one, never changed), Keep updated (the
// covers made here follow the latest picture; others are never replaced).
// keymon and the GameSwitcher read the flags each time they save a picture.
#define GAMELISTS_COVER_OFF 0
#define GAMELISTS_COVER_MISSING 1
#define GAMELISTS_COVER_UPDATED 2

static int gamelists_romscreen_cover_mode(void)
{
    if (!config_flag_get(ROMSCREEN_COVER_FLAG))
        return GAMELISTS_COVER_OFF;
    return config_flag_get(ROMSCREEN_COVER_UPDATE_FLAG) ? GAMELISTS_COVER_UPDATED
                                                       : GAMELISTS_COVER_MISSING;
}

static void gamelists_set_romscreen_cover_mode(int mode)
{
    config_flag_set(ROMSCREEN_COVER_UPDATE_FLAG, mode == GAMELISTS_COVER_UPDATED);
    config_flag_set(ROMSCREEN_COVER_FLAG, mode != GAMELISTS_COVER_OFF);
}

static void gamelists_action_romscreen_cover(void *pt)
{
    gamelists_set_romscreen_cover_mode(((ListItem *)pt)->value);
}

static void gamelists_formatter_romscreen_cover(void *pt, char *out_label)
{
    int v = ((ListItem *)pt)->value;
    strncpy(out_label, v == GAMELISTS_COVER_UPDATED ? "Keep updated" : v == GAMELISTS_COVER_MISSING ? "Missing only"
                                                                                                    : "Off",
            STR_MAX - 1);
    out_label[STR_MAX - 1] = '\0';
}

// An option that only matters while another is on is greyed out while that
// one is Off (its first value): the video size without video preview, the
// Game Info text speed without auto scroll, the long-name style and speed
// without scrolling. They keep their values.
static void gamelists_update_list(List *list)
{
    bool video = true, info = true, names = true;
    for (int i = 0; i < list->item_count; i++) {
        void (*action)(void *) = list->items[i].action;
        if (action == gamelists_action_video_preview)
            video = list->items[i].value != 0;
        else if (action == gamelists_action_info_scroll_delay)
            info = list->items[i].value != 0;
        else if (action == gamelists_action_scroll_delay)
            names = list->items[i].value != 0;
    }
    for (int i = 0; i < list->item_count; i++) {
        ListItem *item = &list->items[i];
        if (item->action == gamelists_action_video_size)
            item->disabled = !video;
        else if (item->action == gamelists_action_info_scroll_speed)
            item->disabled = !info;
        else if (item->action == gamelists_action_scroll_style || item->action == gamelists_action_scroll_speed)
            item->disabled = !names;
    }
    if (list->item_count > 0 && list->items[list->active_pos].disabled)
        list_ensureVisible(list, 1);
}

static void gamelists_update_enabled(void)
{
    if (_menu_game_lists_scrolling._created)
        gamelists_update_list(&_menu_game_lists_scrolling);
    if (_menu_game_lists_previews._created)
        gamelists_update_list(&_menu_game_lists_previews);
}

// Called when leaving the menu with B and when Tweaks exits (MENU closes it
// from any menu): resize the theme's list icons once, after any number of
// Rows changes.
static void gamelists_on_menu_exit(void)
{
    if (!gamelists_rescale_pending)
        return;
    if (gamelists_run_theme_rescale(gamelists_rows(), !gamelists_value_rescale_icons()))
        gamelists_rescale_pending = false;
}

void menu_gameListsLayout(void *_)
{
    (void)_;
    if (!_menu_game_lists_layout._created) {
        _menu_game_lists_layout = list_createWithTitle(5, LIST_SMALL, "Game lists: layout");
        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Rows per page",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ROWS_MAX - GAMELISTS_ROWS_MIN,
                .value = gamelists_value_rows(),
                .value_formatter = gamelists_formatter_rows,
                .action = gamelists_action_rows},
            "Number of visible rows in ROM, Favorites,\n"
            "Recents and Search game lists.");

        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Resize theme icons to fit",
                .item_type = TOGGLE,
                .value = gamelists_value_rescale_icons(),
                .action = gamelists_action_rescale_icons},
            "After changing Rows per page, resize the\n"
            "theme's list icons when leaving this menu.\n"
            "The originals are kept as .bak; 6 rows\n"
            "puts them back.");

        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Fixed favorite star",
                .item_type = TOGGLE,
                .value = gamelists_value_fixed_favorite_position(),
                .action = gamelists_action_fixed_favorite_position},
            "Keep the favorite star in a fixed place.\n"
            "Off: the star follows the title.");

        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Font size",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_FONT_MAX - GAMELISTS_FONT_MIN + 1,
                .value = gamelists_value_font(),
                .value_formatter = gamelists_formatter_font,
                .action = gamelists_action_font},
            "Text size in game lists only.\n"
            "Theme default uses the theme's size.");

        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Sorting",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Case-insensitive", "Case-sensitive"},
                .value = gamelists_value_sort(),
                .action = gamelists_action_sort},
            "Case-sensitive puts names that start\n"
            "with a capital letter first.");
    }
    menu_stack[++menu_level] = &_menu_game_lists_layout;
    header_changed = true;
}

void menu_gameListsScrolling(void *_)
{
    (void)_;
    if (!_menu_game_lists_scrolling._created) {
        _menu_game_lists_scrolling = list_createWithTitle(3, LIST_SMALL, "Game lists: scrolling");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Long names: start after",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_scroll_delays) - 1,
                .value = gamelists_value_scroll_delay(),
                .value_formatter = gamelists_formatter_scroll_delay,
                .action = gamelists_action_scroll_delay},
            "Wait before a selected long title starts\n"
            "scrolling. Off stops title scrolling.");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Long names: style",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Rolling (default)", "Bounce"},
                .value = gamelists_scroll_style() == GAMELISTS_SCROLL_BOUNCE,
                .action = gamelists_action_scroll_style},
            "Rolling: a long title goes round and\n"
            "starts again. Bounce: it goes to its end\n"
            "and back.");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Long names: speed",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_scroll_speeds) - 1,
                .value = gamelists_value_scroll_speed(),
                .value_formatter = gamelists_formatter_scroll_speed,
                .action = gamelists_action_scroll_speed},
            "How fast long titles scroll, in pixels\n"
            "per second.");
        gamelists_update_list(&_menu_game_lists_scrolling);
    }
    menu_stack[++menu_level] = &_menu_game_lists_scrolling;
    header_changed = true;
}

void menu_gameListsPreviews(void *_)
{
    (void)_;
    if (!_menu_game_lists_previews._created) {
        _menu_game_lists_previews = list_createWithTitle(5, LIST_SMALL, "Game lists: previews");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Video preview",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_video_delays) - 1,
                .value = gamelists_value_video_preview(),
                .value_formatter = gamelists_formatter_video_preview,
                .action = gamelists_action_video_preview},
            "Play the selected game's video in the\n"
            "list (media/videos), after this wait.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Video preview size",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Cover", "Full screen"},
                .value = gamelists_video_size() == GAMELISTS_VIDEO_FULLSCREEN,
                .action = gamelists_action_video_size},
            "Cover: the video plays where the cover\n"
            "is. Full screen: over the whole screen.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Game Info text: auto scroll",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_info_scroll_delays) - 1,
                .value = gamelists_value_info_scroll_delay(),
                .value_formatter = gamelists_formatter_info_scroll_delay,
                .action = gamelists_action_info_scroll_delay},
            "Scroll a long description in Game Info\n"
            "by itself, after this wait. L2/R2 pause it.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Game Info text: speed",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_info_scroll_speeds) - 1,
                .value = gamelists_value_info_scroll_speed(),
                .value_formatter = gamelists_formatter_info_scroll_speed,
                .action = gamelists_action_info_scroll_speed},
            "How fast the Game Info description\n"
            "scrolls, in pixels per second.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Screenshot as missing cover",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_COVER_UPDATED,
                .value_formatter = gamelists_formatter_romscreen_cover,
                .value = gamelists_romscreen_cover_mode(),
                .action = gamelists_action_romscreen_cover},
            "A game without a cover gets the picture\n"
            "the GameSwitcher keeps when you leave it.\n"
            "Keep updated: covers made this way follow\n"
            "the latest one. Others are never replaced.");
        gamelists_update_list(&_menu_game_lists_previews);
    }
    menu_stack[++menu_level] = &_menu_game_lists_previews;
    header_changed = true;
}

#endif // TWEAKS_GAME_LISTS_H__
