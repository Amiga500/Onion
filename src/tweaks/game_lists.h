#ifndef TWEAKS_GAME_LISTS_H__
#define TWEAKS_GAME_LISTS_H__

// SPDX-License-Identifier: GPL-3.0-only
//
// Tweaks > Games: the game-list settings Open MainUI reads.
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
#include "./preview_look.h"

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

static void gamelists_formatter_info_font(void *pt, char *out_label)
{
    gamelists_label_info_font(((ListItem *)pt)->value, out_label, STR_MAX);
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

static void gamelists_action_info_font(void *pt)
{
    int value = ((ListItem *)pt)->value;
    if (value <= 0)
        gamelists_remove_file(GAMELISTS_INFO_FONT_PATH);
    else
        gamelists_write_int(GAMELISTS_INFO_FONT_PATH, value + GAMELISTS_INFO_FONT_MIN - 1);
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

static void gamelists_action_jump_letter(void *pt)
{
    if (((ListItem *)pt)->value != 0)
        gamelists_write_text(GAMELISTS_JUMP_LETTER_PATH, "");
    else
        gamelists_remove_file(GAMELISTS_JUMP_LETTER_PATH);
}

static void gamelists_action_fixed_favorite_position(void *pt)
{
    if (((ListItem *)pt)->value != 0)
        gamelists_remove_file(GAMELISTS_DYNAMIC_FAV_PATH);
    else
        gamelists_write_text(GAMELISTS_DYNAMIC_FAV_PATH, "");
}

// Tweaks > Games > Previews > Screenshot as missing cover: Off, Missing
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
                                                                                                    : "Off (default)",
            STR_MAX - 1);
    out_label[STR_MAX - 1] = '\0';
}

// An option that only matters while another is on is greyed out while that
// one is Off (its first value): the video size without video preview, the
// Game Info text speed without auto scroll, the long-name style and speed
// without scrolling. They keep their values.
static void gamelists_action_preview_pane(void *pt);
void menu_coverLook(void *);

static void gamelists_update_list(List *list)
{
    bool video = true, info = true, names = true, pane = true;
    for (int i = 0; i < list->item_count; i++) {
        void (*action)(void *) = list->items[i].action;
        if (action == gamelists_action_preview_pane)
            pane = list->items[i].value != 0;
        else if (action == gamelists_action_video_preview)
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
        else if (item->action == menu_coverLook)
            item->disabled = !pane;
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
        _menu_game_lists_layout = list_createWithTitle(6, LIST_SMALL, "List layout");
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
                .value_labels = {"Case-insensitive (default)", "Case-sensitive"},
                .value = gamelists_value_sort(),
                .action = gamelists_action_sort},
            "Case-sensitive puts names that start\n"
            "with a capital letter first.");

        list_addItemWithInfoNote(
            &_menu_game_lists_layout,
            (ListItem){
                .label = "Show letter on jump",
                .item_type = TOGGLE,
                .value = gamelists_value_jump_letter(),
                .action = gamelists_action_jump_letter},
            "Show the letter when jumping from one\n"
            "letter to the next in a game list.");
    }
    menu_stack[++menu_level] = &_menu_game_lists_layout;
    header_changed = true;
}

// Games > Text and scrolling: the long names, and the text of Game Info
void menu_gameListsScrolling(void *_)
{
    (void)_;
    if (!_menu_game_lists_scrolling._created) {
        _menu_game_lists_scrolling = list_createWithTitle(6, LIST_SMALL, "Text and scrolling");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Long names: delay",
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
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Game Info: auto scroll",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_info_scroll_delays) - 1,
                .value = gamelists_value_info_scroll_delay(),
                .value_formatter = gamelists_formatter_info_scroll_delay,
                .action = gamelists_action_info_scroll_delay},
            "Scroll a long description in Game Info\n"
            "by itself, after this wait. L2/R2 pause it.");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Game Info: speed",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_info_scroll_speeds) - 1,
                .value = gamelists_value_info_scroll_speed(),
                .value_formatter = gamelists_formatter_info_scroll_speed,
                .action = gamelists_action_info_scroll_speed},
            "How fast the Game Info description\n"
            "scrolls, in pixels per second.");
        list_addItemWithInfoNote(
            &_menu_game_lists_scrolling,
            (ListItem){
                .label = "Game Info: text size",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_INFO_FONT_MAX - GAMELISTS_INFO_FONT_MIN + 1,
                .value = gamelists_value_info_font(),
                .value_formatter = gamelists_formatter_info_font,
                .action = gamelists_action_info_font},
            "Text size of the game details in Game\n"
            "Info. Default: 3/4 of the game list's.");
        gamelists_update_list(&_menu_game_lists_scrolling);
    }
    menu_stack[++menu_level] = &_menu_game_lists_scrolling;
    header_changed = true;
}

/* ---- Previews > Cover look: preview.json (preview_look.h) ---- */

// reset.h and info_dialog.h (tweaks.c)
bool _confirmReset(const char *title_str, const char *message_str);
void _notifyResetDone(const char *title_str);
void __showInfoDialogButton(const char *title, const char *message);

#define COVERLOOK_TITLE "Cover look"

// What the page shows, what the file holds (written when the page is left),
// and the choices of each row, its value an index into them.
static int coverlook_values[PREVIEWLOOK_COUNT];
static int coverlook_saved[PREVIEWLOOK_COUNT];
static int coverlook_choices[PREVIEWLOOK_COUNT][PREVIEWLOOK_CHOICES_MAX];

static void coverlook_set_item(ListItem *item)
{
    int option = item->action_id;
    int count = previewlook_choices(option, coverlook_values[option], coverlook_choices[option]);
    item->value_min = 0;
    item->value_max = count - 1;
    item->value = previewlook_index_of(coverlook_choices[option], count, coverlook_values[option]);
}

static void coverlook_action(void *pt);

// The rounded style's own rows (radius, padding, colour, opacity) greyed
// out with the Classic style: they change nothing there (Rob).
static bool coverlook_rounded_only(int option)
{
    return option == PREVIEWLOOK_RADIUS || option == PREVIEWLOOK_PADDING ||
           option == PREVIEWLOOK_COLOUR || option == PREVIEWLOOK_OPACITY;
}

static void coverlook_update_enabled(void)
{
    if (!_menu_cover_look._created)
        return;
    bool classic = coverlook_values[PREVIEWLOOK_STYLE] != PREVIEWLOOK_ROUNDED;
    for (int i = 0; i < _menu_cover_look.item_count; i++) {
        ListItem *item = &_menu_cover_look.items[i];
        if (item->action == coverlook_action)
            item->disabled = classic && coverlook_rounded_only(item->action_id);
    }
    // the cursor off a row just greyed out (a save that failed put the
    // page back to Classic with the cursor on Corner radius)
    if (_menu_cover_look.item_count > 0 && _menu_cover_look.items[_menu_cover_look.active_pos].disabled)
        list_ensureVisible(&_menu_cover_look, 1);
}

// The values from the file, on every row.
static void coverlook_reload(void)
{
    previewlook_load(coverlook_values);
    memcpy(coverlook_saved, coverlook_values, sizeof(coverlook_saved));
    if (!_menu_cover_look._created)
        return;
    for (int i = 0; i < _menu_cover_look.item_count; i++) {
        if (_menu_cover_look.items[i].item_type == MULTIVALUE)
            coverlook_set_item(&_menu_cover_look.items[i]);
        else if (_menu_cover_look.items[i].item_type == TOGGLE)
            _menu_cover_look.items[i].value = coverlook_values[_menu_cover_look.items[i].action_id];
    }
    coverlook_update_enabled();
}

static void coverlook_formatter(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    int value = coverlook_choices[item->action_id][item->value];
    static int defaults[PREVIEWLOOK_COUNT];
    static bool defaults_read = false;
    if (!defaults_read) {
        cJSON *none = cJSON_CreateObject();
        previewlook_read(none, defaults);
        cJSON_Delete(none);
        defaults_read = true;
    }
    previewlook_label(item->action_id, value, out_label, STR_MAX);
    // width and selection background already say "Default"
    if (value == defaults[item->action_id] && strcmp(out_label, "Default") != 0)
        strcat(out_label, " (default)");
}

// Kept until the page is left: holding Left or Right writes nothing.
static void coverlook_action(void *pt)
{
    ListItem *item = (ListItem *)pt;
    coverlook_values[item->action_id] = coverlook_choices[item->action_id][item->value];
    if (item->action_id == PREVIEWLOOK_STYLE)
        coverlook_update_enabled();
}

// Selected row on top: a toggle, kept until the page is left as the others.
static void coverlook_action_toggle(void *pt)
{
    ListItem *item = (ListItem *)pt;
    coverlook_values[item->action_id] = item->value ? 1 : 0;
}

static void coverlook_show_error(int result)
{
    __showInfoDialogButton(COVERLOOK_TITLE, result == PREVIEWLOOK_DAMAGED
                                                ? "Not saved: preview.json in\n.tmp_update/config is not valid\nJSON. Fix or remove it."
                                                : "Could not save the change:\nthe SD card could not be written.");
}

// Called when leaving the page with B and when Tweaks exits: the changes
// written once. Not saved: an error shown and the page back to the file.
static void coverlook_on_menu_exit(bool show_error)
{
    if (!_menu_cover_look._created)
        return;
    int result = previewlook_save(coverlook_values, coverlook_saved);
    if (result == PREVIEWLOOK_SAVED) {
        memcpy(coverlook_saved, coverlook_values, sizeof(coverlook_saved));
        return;
    }
    if (show_error)
        coverlook_show_error(result);
    coverlook_reload();
}

static void coverlook_action_restore(void *pt)
{
    (void)pt;
    if (!_confirmReset(COVERLOOK_TITLE, "Back to the default\ncover look?"))
        return;
    int result = previewlook_restore();
    // _confirmReset() turned the keys off: "Done", and the keys on again
    _notifyResetDone(COVERLOOK_TITLE);
    if (result != PREVIEWLOOK_SAVED)
        coverlook_show_error(result);
    coverlook_reload();
}

static void coverlook_add(int option, const char *label, const char *note)
{
    ListItem item = {.label = "",
                     .item_type = MULTIVALUE,
                     .action_id = option,
                     .value_formatter = coverlook_formatter,
                     .action = coverlook_action};
    strncpy(item.label, label, STR_MAX - 1);
    coverlook_set_item(&item);
    list_addItemWithInfoNote(&_menu_cover_look, item, note);
}

void menu_coverLook(void *_)
{
    (void)_;
    coverlook_reload();
    if (!_menu_cover_look._created) {
        _menu_cover_look = list_createWithTitle(11, LIST_SMALL, "Cover look");
        coverlook_add(PREVIEWLOOK_STYLE, "Preview style",
                      "Classic: covers as always. Rounded:\n"
                      "rounded corners and a see-through\n"
                      "panel behind the cover or video.");
        coverlook_add(PREVIEWLOOK_WIDTH, "Preview width",
                      "The width kept for the cover, also\n"
                      "in Classic style: wider covers or\n"
                      "more room for names. Default: as\n"
                      "the theme lays it out.");
        coverlook_add(PREVIEWLOOK_VALIGN, "Vertical alignment",
                      "Where the cover or video sits in\n"
                      "its pane: top, center or bottom.\n"
                      "Open MainUI 1.2.1 or later.\n"
                      "Default: Center.");
        coverlook_add(PREVIEWLOOK_POSITION, "Preview position",
                      "Covers and videos to the right or\n"
                      "to the left of the game names. Full\n"
                      "screen videos and Game Info stay as\n"
                      "they are. Default: Right.");
        list_addItemWithInfoNote(&_menu_cover_look,
                                 (ListItem){.label = "Selected row on top",
                                            .item_type = TOGGLE,
                                            .action_id = PREVIEWLOOK_ONTOP,
                                            .value = coverlook_values[PREVIEWLOOK_ONTOP],
                                            .action = coverlook_action_toggle},
                                 "The selected game's row is drawn\n"
                                 "over its cover or video, across the\n"
                                 "whole screen: a long name shows\n"
                                 "without scrolling. Classic and\n"
                                 "Rounded style. Default: Off.");
        coverlook_add(PREVIEWLOOK_CLIP, "Selection background",
                      "Default: the theme's selection, the\n"
                      "preview may cover part of it.\n"
                      "Clipped: it stops at the preview.\n"
                      "Open MainUI 1.2.1 or later.");
        coverlook_add(PREVIEWLOOK_RADIUS, "Corner radius",
                      "How round the corners are.\n"
                      "Rounded style only. Default: 8 px.");
        coverlook_add(PREVIEWLOOK_PADDING, "Padding",
                      "How far the panel reaches past\n"
                      "the cover. Rounded style only.\n"
                      "Default: 6 px.");
        coverlook_add(PREVIEWLOOK_COLOUR, "Background color",
                      "The panel's colour. Rounded style\n"
                      "only. Default: black.");
        coverlook_add(PREVIEWLOOK_OPACITY, "Background opacity",
                      "How solid the panel is, 0% is none.\n"
                      "Rounded style only. Default: 25%.");
        list_addItemWithInfoNote(&_menu_cover_look,
                                 (ListItem){.label = "Restore defaults",
                                            .action = coverlook_action_restore},
                                 "Classic, on the right, default width,\n"
                                 "8 px corners, 6 px padding, black at\n"
                                 "25%, row beside the cover, the\n"
                                 "theme's selection, centred. Other\n"
                                 "settings in preview.json stay.");
        coverlook_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_cover_look;
    header_changed = true;
}

// Preview pane, first row of Previews (Rob): it hides only the pane, so
// Off greys out only Cover look...; with Video preview size Full screen the
// video still plays. Written at once, as the other rows of the page.
static void gamelists_action_preview_pane(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int values[PREVIEWLOOK_COUNT], saved[PREVIEWLOOK_COUNT];
    previewlook_load(values);
    memcpy(saved, values, sizeof(saved));
    values[PREVIEWLOOK_ENABLED] = item->value ? 1 : 0;
    int result = previewlook_save(values, saved);
    if (result != PREVIEWLOOK_SAVED) {
        coverlook_show_error(result);
        previewlook_load(values);
        item->value = values[PREVIEWLOOK_ENABLED];
    }
    gamelists_update_enabled();
}

void menu_gameListsPreviews(void *_)
{
    (void)_;
    if (!_menu_game_lists_previews._created) {
        int look[PREVIEWLOOK_COUNT];
        previewlook_load(look);
        _menu_game_lists_previews = list_createWithTitle(5, LIST_SMALL, "Previews");
        list_addItemWithInfoNote(&_menu_game_lists_previews,
                                 (ListItem){.label = "Preview pane",
                                            .item_type = TOGGLE,
                                            .value = look[PREVIEWLOOK_ENABLED],
                                            .action = gamelists_action_preview_pane},
                                 "Off: no covers beside the game lists,\n"
                                 "the names get the whole width. Videos\n"
                                 "play only with size Full screen. Game\n"
                                 "Info still shows covers. Open MainUI\n"
                                 "1.2.1 or later.");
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
            "list (media/videos), after this wait.\n"
            "Manual: only with the button set to Play\n"
            "video (Buttons > X or Y in menus).");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Video preview size",
                .item_type = MULTIVALUE,
                .value_max = 1,
                .value_labels = {"Cover (default)", "Full screen"},
                .value = gamelists_video_size() == GAMELISTS_VIDEO_FULLSCREEN,
                .action = gamelists_action_video_size},
            "Cover: the video plays where the cover\n"
            "is. Full screen: over the whole screen.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){
                .label = "Cover from screenshot",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_COVER_UPDATED,
                .value_formatter = gamelists_formatter_romscreen_cover,
                .value = gamelists_romscreen_cover_mode(),
                .action = gamelists_action_romscreen_cover},
            "A game without a cover gets the picture\n"
            "the GameSwitcher keeps when you leave it.\n"
            "Keep updated: covers made this way follow\n"
            "the latest one. Others are never replaced.");
        list_addItemWithInfoNote(
            &_menu_game_lists_previews,
            (ListItem){.label = "Cover look...", .action = menu_coverLook},
            "Classic or rounded covers in the\n"
            "lists, with a panel behind them.");
        gamelists_update_list(&_menu_game_lists_previews);
    }
    menu_stack[++menu_level] = &_menu_game_lists_previews;
    header_changed = true;
}

#endif // TWEAKS_GAME_LISTS_H__
