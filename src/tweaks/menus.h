#ifndef TWEAKS_MENUS_H__
#define TWEAKS_MENUS_H__

#include <SDL/SDL_image.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "components/kbinput_wrapper.h"
#include "components/list.h"
#include "system/device_model.h"
#include "system/display.h"
#include "utils/apps.h"

#include "./actions.h"
#include "./appstate.h"
#include "./bios_check_rows.h"
#include "./diags.h"
#include "./formatters.h"
#include "./game_lists.h"
#include "./guest_profile.h"
#include "./icons.h"
#include "./main_menu.h"
#include "./network.h"
#include "./quick_menu.h"
#include "./effects_menu.h"
#include "./reset.h"
#include "./settings_search.h"
#include "./simple_mode.h"
#include "./tools.h"
#include "./all_games_menu.h"
#include "./manage_consoles_menu.h"
#include "./values.h"

void menu_datetime(void *_);
void menu_buttonActionInGameMenu(void *_);
void menu_buttonMore(void *_);
void menu_blueLight(void *_);

static ListItem *item_resumeLastGame(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Resume the last game",
                                 .item_type = TOGGLE,
                                 .value = (int)settings.startup_auto_resume,
                                 .action = action_setStartupAutoResume},
                             "If you turn the device off while a game\n"
                             "is running, the game resumes where you\n"
                             "left off at the next startup.");
}

static ListItem *item_homeScreenTab(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Home screen tab",
                                 .item_type = MULTIVALUE,
                                 .value_max = 5,
                                 .value_formatter = formatter_startupTab,
                                 .value = settings.startup_tab,
                                 .action = action_setStartupTab},
                             "The tab MainUI shows at startup.");
}

static ListItem *item_dateTime(List *l)
{
    ListItem item = {.label = "Date and time...", .action = menu_datetime};
    strcpy(item.description, HAS_WIFI() ? "Internet, time zone" : "Time skip");
    return list_addItemWithInfoNote(l, item,
                                    "The clock: show it in the menu, sync\n"
                                    "it over the internet, the time zone,\n"
                                    "and a time skip for devices without a\n"
                                    "clock battery.");
}

static ListItem *item_lowBatteryWarning(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Low battery warning",
                                 .item_type = MULTIVALUE,
                                 .value_max = 5,
                                 .value_formatter = formatter_battWarn,
                                 .value = settings.low_battery_warn_at / 5,
                                 .action = action_setLowBatteryWarnAt},
                             "Show a red battery icon in the top right\n"
                             "corner when the battery is at or below\n"
                             "this level.");
}

static ListItem *item_vibrationStrength(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Vibration strength",
                                 .item_type = MULTIVALUE,
                                 .value_max = 3,
                                 .value_labels = {"Off", "Low", "Normal (default)", "High"},
                                 .value = settings.vibration,
                                 .action = action_setVibration},
                             "Vibration strength for haptic feedback\n"
                             "when you press system shortcuts.");
}

static ListItem *item_menuInGame(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "MENU in game...",
                                 .description = "Short, long, double press",
                                 .action = menu_buttonActionInGameMenu},
                             "What MENU does while you play, for a\n"
                             "short, long or double press:\n"
                             "GameSwitcher, Exit to menu (saves and\n"
                             "quits), Quick switch (the game played\n"
                             "before this one), Quick menu\n"
                             "(RetroArch's menu) or Off.");
}

static ListItem *item_themeStyle(List *l)
{
    int theme_style = 0;
    config_get("display/themeStyle", CONFIG_INT, &theme_style);
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Theme style",
                                 .item_type = MULTIVALUE,
                                 .disabled = !accent_themeIsSilky(),
                                 .value_max = LOOK_STYLES - 1,
                                 .value_labels = {"Classic (default)", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft", "Outline", "Horizon", "Retro", "Raised", "Inset", "Neon", "Glass", "Duotone", "Round", "Corners", "Racing", "Peaks", "Tiles"},
                                 .value = theme_style >= 0 && theme_style < LOOK_STYLES ? theme_style : 0,
                                 .action = action_setThemeStyle},
                             "Background, bars and home cards.\n"
                             "Classic: the theme's. Focus: only\n"
                             "the selected card in color.\n"
                             "Minimal: the icons alone. Dark:\n"
                             "black. Outline: lines. The others:\n"
                             "more color. Look editor changes\n"
                             "each part. Silky RedOnion.");
}

static ListItem *item_blueLightFilter(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Blue light filter...",
                                 .description = "Strength, schedule",
                                 .action = menu_blueLight},
                             "A warmer screen, easier on the eyes at\n"
                             "night: turn it on now, or on and off by\n"
                             "itself at set times.");
}

static ListItem *item_accentColor(List *l)
{
    int accent_color = 0;
    config_get("display/accentColor", CONFIG_INT, &accent_color);
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Accent color",
                                 .item_type = MULTIVALUE,
                                 // every theme: with another than
                                 // Silky RedOnion only the RedOnion
                                 // apps take it (zazzagone)
                                 .value_max = ACCENT_COUNT - 1,
                                 .value_colour = accent_valueColour,
                                 .value_labels = {"Red (default)", "Scarlet", "Coral", "Orange", "Brown", "Gold", "Olive", "Forest", "Green", "Teal", "Cyan", "Petrol", "Blue", "Navy", "Indigo", "Purple", "Violet", "Orchid", "Plum", "Fuchsia", "Pink", "Rose", "Graphite", "Custom"},
                                 .value = accent_listPosition(accent_color),
                                 .action = action_setAccentColor},
                             "The color of the selection, buttons\n"
                             "and menu icons, in the menus and the\n"
                             "RedOnion apps. Other themes keep\n"
                             "their own: only the RedOnion apps\n"
                             "(Search, Activity...) take it.\n"
                             "Custom: made in Custom color...");
}

// Look > Custom color... (4.6.2): the Custom accent's colour,
// made with hue, saturation and brightness, and Balance (accent_custom.h).
// Saved with A, on either of its two pages; Accent color goes to Custom and
// the page they were opened from applies it (accent_applyPending).
// The palette, and the colour to go back to when it is left with B: the
// last one saved
static AccentPalette accent_palette;
static uint32_t accent_paletteBack;

// Saved, for the page it was opened from (look_editor.h)
static bool accent_customChosen = false;

static void accentCustom_chosen(void)
{
    accent_customChosen = true;
    accent_paletteBack = accent_customColour()->rgb;
    char buf[8];
    snprintf(buf, sizeof(buf), "%06X", (unsigned int)accent_customColour()->rgb);
    config_setString("display/accentCustom", buf);
    config_setNumber("display/accentColor", ACCENT_CUSTOM_INDEX);
    // Accent color on Custom
    for (int i = 0; _menu_look._created && i < _menu_look.item_count; i++)
        if (_menu_look.items[i].action == action_setAccentColor)
            _menu_look.items[i].value = ACCENT_COUNT - 1;
    accent_pending = true;
    accent_pending_page = menu_stack[menu_level];
    accent_preview(ACCENT_CUSTOM_INDEX);
    all_changed = true;
}

// Fine tune (X on the palette): a bar for hue, saturation and brightness,
// drawn by accent_finetune_render.h. Its list holds the bars' names, the one
// selected and the notes SELECT shows; the values are the colour's.
static void menu_accentFineTune(void)
{
    if (menu_level + 1 >= (int)(sizeof(menu_stack) / sizeof(menu_stack[0])))
        return;
    if (!_menu_accent_custom._created) {
        _menu_accent_custom = list_createWithTitle(ACCENT_PARTS, LIST_SMALL, "Fine tune");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){.label = "Hue"},
                                 "The color itself, around the color\n"
                                 "wheel: 0 red, 60 yellow, 120 green,\n"
                                 "180 cyan, 240 blue, 300 magenta.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){.label = "Saturation"},
                                 "How strong the color is: 0% is grey.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){.label = "Brightness"},
                                 "How light the color is: 0% is black.\n"
                                 "Too light or Too dark: X, Balance,\n"
                                 "makes it readable, as little changed\n"
                                 "as needed.");
    }
    _menu_accent_custom.active_pos = 0;
    menu_stack[++menu_level] = &_menu_accent_custom;
    header_changed = true;
}

// The first page: the palette (accent_palette.h, drawn by
// accent_palette_render.h). Its list holds only the note SELECT shows.
void menu_accentCustom(void *_)
{
    (void)_;
    if (!_menu_accent_palette._created) {
        _menu_accent_palette = list_createWithTitle(1, LIST_SMALL, "Custom color");
        list_addItemWithInfoNote(&_menu_accent_palette,
                                 (ListItem){.label = "Custom color"},
                                 "Pick a color and press A to save it.\n"
                                 "A dot: too light for white text, it is\n"
                                 "saved darker. The row below shows the\n"
                                 "color as it will be.\n"
                                 "X: hue, saturation and brightness.");
    }
    accent_paletteBack = accent_customColour()->rgb;
    accentPal_open(&accent_palette, accent_paletteBack);
    menu_stack[++menu_level] = &_menu_accent_palette;
    header_changed = true;
}

static bool accentPalette_shown(void)
{
    return isMenu(&_menu_accent_palette);
}

static bool accentFineTune_shown(void)
{
    return isMenu(&_menu_accent_custom);
}

// A: the readable colour both pages show is saved. Then back to the page the palette was opened from.
static void accentCustom_save(void)
{
    AccentCustom *c = accent_customColour();
    accentCustom_set(c, accentPalette_shown() ? accentPal_saved(&accent_palette) : accentCustom_saved(c->rgb));
    accentCustom_chosen();
    while (accentPalette_shown() || accentFineTune_shown())
        menu_stack[menu_level--] = NULL;
}

// X on the palette: Fine tune, from the colour picked
static void accentPalette_fineTune(void)
{
    accentCustom_set(accent_customColour(), accentPal_picked(&accent_palette));
    menu_accentFineTune();
}

// B on Fine tune: the palette again, on the colour made there; B on the
// palette: the last colour saved is the Custom one again.
static void accentCustom_onBack(void)
{
    if (accentFineTune_shown())
        accentPal_open(&accent_palette, accent_customColour()->rgb);
    else if (accentPalette_shown())
        accentCustom_set(accent_customColour(), accent_paletteBack);
}

static ListItem *item_accentCustom(List *l)
{
    return list_addItemWithInfoNote(l,
                                    (ListItem){
                                        .label = "Custom color...",
                                        .description = "Your own color",
                                        .action = menu_accentCustom},
                                    "Make your own accent color: pick it\n"
                                    "from a palette, or set its hue,\n"
                                    "saturation and brightness.");
}

void menu_lookEditor(void *_); // look_editor.h, after this file

static ListItem *item_lookEditor(List *l)
{
    return list_addItemWithInfoNote(l,
                                    (ListItem){
                                        .label = "Look editor...",
                                        .description = "Full screen, ready looks",
                                        .disabled = !accent_themeIsSilky(),
                                        .action = menu_lookEditor},
                                    "The home screen and the game list over\n"
                                    "the whole screen while you change them:\n"
                                    "style, color, background, home cards,\n"
                                    "bars, selected row, icons, labels.\n"
                                    "Silky RedOnion only.");
}

static ListItem *item_osdStyle(List *l)
{
    display_init(true);
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "On-screen bar",
                                 .item_type = MULTIVALUE,
                                 .value_max = 2,
                                 .value_labels = {"Bottom", "Top", "Edge bar (default)"},
                                 .value = value_osdStyle(),
                                 .action = action_setOsdStyle},
                             "Shown while you change the brightness,\n"
                             "or the volume on the Mini Plus, in the\n"
                             "menus, apps and games: a panel at the\n"
                             "bottom or top, or Onion's bar on the\n"
                             "edge. The panel may flicker in games.");
}


void menu_systemStartup(void *_)
{
    if (!_menu_system_startup._created) {
        _menu_system_startup = list_createWithTitle(3, LIST_SMALL, "Startup");
        list_addItemWithInfoNote(&_menu_system_startup,
                                 (ListItem){
                                     .label = "Open at startup",
                                     .item_type = MULTIVALUE,
                                     .value_max = 3,
                                     .value_labels = {"MainUI (default)", "GameSwitcher", "RetroArch", "AdvanceMENU"},
                                     .value = settings.startup_application,
                                     .action = action_setStartupApplication},
                                 "What opens when the device starts:\n"
                                 "MainUI, the GameSwitcher, RetroArch or\n"
                                 "AdvanceMENU.");
        item_homeScreenTab(&_menu_system_startup);
        list_addItemWithInfoNote(&_menu_system_startup,
                                 (ListItem){
                                     .label = "Fast boot",
                                     .item_type = TOGGLE,
                                     .value = config_flag_get(FAST_BOOT_FLAG),
                                     .action = action_setFastBoot},
                                 "A sooner menu: no RedOnion logo, CPU at\n"
                                 "1200 MHz (no overclock). The menu may\n"
                                 "jump for a moment when it appears.");
    }
    menu_stack[++menu_level] = &_menu_system_startup;
    header_changed = true;
}

// Screen: the blue light filter, the volume/brightness indicator and what
// is shown while a game starts or saves.
void menu_systemDisplay(void *_)
{
    settings.blue_light_state = config_flag_get(".blfOn");
    all_changed = true;
    if (!_menu_system_display._created) {
        _menu_system_display = list_createWithTitle(6, LIST_SMALL, "Screen");
        item_blueLightFilter(&_menu_system_display);
        item_osdStyle(&_menu_system_display);
        list_addItemWithInfoNote(&_menu_system_display,
                                 (ListItem){
                                     .label = "On-screen bar width",
                                     .item_type = MULTIVALUE,
                                     // the edge bar's width: greyed out with
                                     // the panel (Bottom, Top)
                                     .disabled = value_osdStyle() != 2,
                                     .value_max = 15,
                                     .value_formatter = formatter_meterWidth,
                                     .value = value_meterWidth(),
                                     .action = action_meterWidth},
                                 "Width of the bar on the edge of the\n"
                                 "screen, with Edge bar only. 0 px\n"
                                 "hides the indicator.");
        list_addItemWithInfoNote(&_menu_system_display,
                                 (ListItem){
                                     .label = "Volume color",
                                     .item_type = MULTIVALUE,
                                     // Silky RedOnion only, as the accent
                                     .disabled = !accent_themeIsSilky(),
                                     .value_max = 1,
                                     .value_labels = {"Onion", "Accent (default)"},
                                     .value = config_flag_get(OSD_VOLUME_ONION_FLAG) ? 0 : 1,
                                     .action = action_setVolumeBarColor},
                                 "The volume on the indicator, panel\n"
                                 "or edge bar. Onion: green, orange\n"
                                 "from 80% and red from 90%.\n"
                                 "Accent: the accent color.");
        list_addItemWithInfoNote(&_menu_system_display,
                                 (ListItem){
                                     .label = "Loading/saving screen",
                                     .item_type = MULTIVALUE,
                                     .value_max = 4,
                                     .value_labels = {"Picture + text", "Picture only", "Black", "Text only", "None"},
                                     .value = settings.launch_screen,
                                     .action = action_setLaunchScreen},
                                 "Shown while a game starts or saves:\n"
                                 "the game screenshot with the message,\n"
                                 "the screenshot alone, black, the\n"
                                 "message on the theme's full screen,\n"
                                 "or None: the screen stays as it was.\n"
                                 "Default: Picture + text.");
        if (DEVICE_ID == MIYOO283) {
            list_addItemWithInfoNote(&_menu_system_display,
                                     (ListItem){
                                         .label = "Brightness keys",
                                         .item_type = MULTIVALUE,
                                         .value_max = 1,
                                         .value_labels = {"SELECT+R2/L2 (default)",
                                                          "MENU+UP/DOWN"},
                                         .value = config_flag_get(".altBrightness"),
                                         .action = action_setAltBrightness},
                                     "The shortcut that changes the\n"
                                     "brightness: SELECT+R2/L2 or\n"
                                     "MENU+UP/DOWN.");
        }
    }
    menu_stack[++menu_level] = &_menu_system_display;
    header_changed = true;
}

bool _writeDateString(char *label_out)
{
    char new_label[STR_MAX];
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    strftime(new_label, STR_MAX - 1, "Now: %Y-%m-%d %H:%M:%S", &tm);
    if (strncmp(new_label, label_out, STR_MAX) != 0) {
        strcpy(label_out, new_label);
        return true;
    }
    return false;
}

void menu_datetime(void *_)
{
    if (!_menu_date_time._created) {
        _menu_date_time = list_create(9, LIST_SMALL);
        strcpy(_menu_date_time.title, "Date and time");
        list_addItem(&_menu_date_time,
                     (ListItem){
                         .label = "[DATESTRING]",
                         .disabled = 1,
                         .action = NULL});
        list_addItemWithInfoNote(&_menu_date_time,
                                 (ListItem){
                                     .label = "Show clock",
                                     .item_type = TOGGLE,
                                     .value = mainuiClock_get(MAINUI_CLOCK_FLAG),
                                     .action = action_setMainuiClock},
                                 "Show the time at the top of the menu.\n"
                                 "You see it when you close Tweaks.");
        list_addItemWithInfoNote(&_menu_date_time,
                                 (ListItem){
                                     .label = "12-hour format",
                                     .item_type = TOGGLE,
                                     .value = mainuiClock_get(MAINUI_CLOCK_12H_FLAG),
                                     .action = action_setMainuiClock12h},
                                 "On: 09:05 pm. Off: 21:05.\n"
                                 "Kept also while the clock is off.");

        network_loadState();

        if (HAS_WIFI() || network_state.ntp) {
            list_addItemWithInfoNote(&_menu_date_time,
                                     (ListItem){
                                         .label = "Set automatically via internet",
                                         .item_type = TOGGLE,
                                         .value = (int)network_state.ntp,
                                         .action = network_setNtpState},
                                     "Use the internet connection to sync\n"
                                     "date and time on startup.");
        }
        if (HAS_WIFI()) {
            list_addItemWithInfoNote(&_menu_date_time,
                                     (ListItem){
                                         .label = "Wait for sync on startup",
                                         .item_type = TOGGLE,
                                         .disabled = !network_state.ntp,
                                         .value = (int)network_state.ntp_wait,
                                         .action = network_setNtpWaitState},
                                     "Wait at startup until the date and time\n"
                                     "are synced, so they are right before a\n"
                                     "game starts.");
            list_addItemWithInfoNote(&_menu_date_time,
                                     (ListItem){
                                         .label = "Enable Wi-Fi temporarily",
                                         .item_type = TOGGLE,
                                         .disabled = !network_state.ntp,
                                         .value = (int)network_state.force_wifi_on_startup,
                                         .action = network_setNtpForceState},
                                     "Enables Wi-Fi temporarily at startup\n"
                                     "to sync the time. It will be turned off\n"
                                     "again after the sync (if it was off).");
            list_addItemWithInfoNote(&_menu_date_time,
                                     (ListItem){
                                         .label = "Get time zone via IP address",
                                         .item_type = TOGGLE,
                                         .disabled = !network_state.ntp,
                                         .value = !network_state.manual_tz,
                                         .action = network_setTzManualState},
                                     "Find your time zone from your IP\n"
                                     "address.\n"
                                     " \n"
                                     "You may want to turn this off if you\n"
                                     "use a VPN.");
            list_addItemWithInfoNote(&_menu_date_time,
                                     (ListItem){
                                         .label = "Select time zone",
                                         .item_type = MULTIVALUE,
                                         .disabled = !network_state.ntp || !network_state.manual_tz,
                                         .value_max = 48,
                                         .value_formatter = formatter_timezone,
                                         .value = value_timezone(),
                                         .action = network_setTzSelectState},
                                     "Set your time zone by hand. Daylight\n"
                                     "saving time is not applied by itself:\n"
                                     "change it when the clocks change.");
        }
        list_addItemWithInfoNote(&_menu_date_time,
                                 (ListItem){
                                     .label = "Add hours at startup",
                                     .item_type = MULTIVALUE,
                                     .disabled = network_state.ntp,
                                     .value_max = 24,
                                     .value_formatter = formatter_timeSkip,
                                     .value = settings.time_skip,
                                     .action = action_setTimeSkip},
                                 "Without a clock battery the time stands\n"
                                 "still while the device is off. This adds\n"
                                 "a number of hours at each startup.");
    }
    _writeDateString(_menu_date_time.items[0].label);
    menu_stack[++menu_level] = &_menu_date_time;
    header_changed = true;
}

// System > Battery and power
void menu_batteryPercentage(void *_);

void menu_batteryPower(void *_)
{
    (void)_;
    if (!_menu_battery_power._created) {
        _menu_battery_power = list_createWithTitle(6, LIST_SMALL, "Battery and power");
        item_lowBatteryWarning(&_menu_battery_power);
        list_addItemWithInfoNote(&_menu_battery_power,
                                 (ListItem){
                                     .label = "Save and quit at",
                                     .item_type = MULTIVALUE,
                                     .value_max = BATTERY_EXIT_LEVEL_COUNT - 1,
                                     .value_formatter = formatter_battExit,
                                     .value = battery_exitLevelIndex(settings.low_battery_autosave_at),
                                     .action = action_setLowBatteryAutoSave},
                                 "At this battery level the game is saved\n"
                                 "(RetroArch auto save state) and closed,\n"
                                 "then the console turns off. 10-20 %:\n"
                                 "stop early, with a clean save.");
        list_addItemWithInfoNote(&_menu_battery_power,
                                 (ListItem){
                                     .label = "Battery saver",
                                     .item_type = TOGGLE,
                                     .value = (int)batterySaver_isOn(),
                                     .action = action_setBatterySaver},
                                 HAS_WIFI() ? "Uses less battery: halves the brightness\n"
                                              "(4 at most) and turns Wi-Fi off (with\n"
                                              "the hotspot on, once it is turned off).\n\n"
                                              "Turn it off to get both back as they\n"
                                              "were. What you changed yourself in the\n"
                                              "meantime is kept."
                                            : "Uses less battery: halves the brightness\n"
                                              "(4 at most).\n\n"
                                              "Turn it off to get it back as it was. A\n"
                                              "brightness you set yourself in the\n"
                                              "meantime is kept.");
        list_addItemWithInfoNote(&_menu_battery_power,
                                 (ListItem){
                                     .label = "Battery saver at",
                                     .item_type = MULTIVALUE,
                                     .value_max = BATTERY_SAVER_LEVEL_COUNT - 1,
                                     .value_formatter = formatter_battSaverAt,
                                     .value = battery_saverLevelIndex(settings.battery_saver_at),
                                     .action = action_setBatterySaverAt},
                                 HAS_WIFI() ? "Turns the battery saver on by itself at\n"
                                              "this level, and off on the charger.\n\n"
                                              "Wi-Fi goes off once nothing uses it.\n"
                                              "Turned off by hand, it stays off until\n"
                                              "the battery is charged."
                                            : "Turns the battery saver on by itself at\n"
                                              "this level, and off on the charger.\n\n"
                                              "Turned off by hand, it stays off until\n"
                                              "the battery is charged.");
        list_addItemWithInfoNote(&_menu_battery_power,
                                 (ListItem){
                                     .label = "Battery percentage...",
                                     .description = "Font, size, position",
                                     .action = menu_batteryPercentage},
                                 "Show or hide the battery percentage, its\n"
                                 "font, size and place. Theme: as the\n"
                                 "theme sets it.");
        // Flip-specific: Lid close action
        if (DEVICE_ID == MIYOO285) {
            list_addItemWithInfoNote(&_menu_battery_power,
                                     (ListItem){
                                         .label = "Lid close",
                                         .item_type = MULTIVALUE,
                                         .value_max = 2,
                                         .value_labels = {"Suspend (default)", "Shutdown", "Nothing"},
                                         .value = settings.lid_close_action,
                                         .action = action_setLidCloseAction},
                                     "What happens when you close the lid.");
        }
    }
    menu_stack[++menu_level] = &_menu_battery_power;
    header_changed = true;
}

void menu_buttonActionMainUIMenu(void *_)
{
    if (!_menu_button_action_mainui_menu._created) {
        _menu_button_action_mainui_menu = list_create(3, LIST_SMALL);
        strcpy(_menu_button_action_mainui_menu.title, "MENU in menus");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Short press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.mainui_single_press,
                                     .action_id = 0,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a short press of\n"
                                 "MENU in the menus and game lists.");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Long press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.mainui_long_press,
                                     .action_id = 1,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a long press of\n"
                                 "MENU in the menus and game lists.");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Double press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.mainui_double_press,
                                     .action_id = 2,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a double press of\n"
                                 "MENU in the menus and game lists.");
    }
    menu_stack[++menu_level] = &_menu_button_action_mainui_menu;
    header_changed = true;
}

void menu_buttonActionInGameMenu(void *_)
{
    if (!_menu_button_action_ingame_menu._created) {
        _menu_button_action_ingame_menu = list_createWithTitle(3, LIST_SMALL, "MENU in game");
        list_addItemWithInfoNote(&_menu_button_action_ingame_menu,
                                 (ListItem){
                                     .label = "Short press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 4,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.ingame_single_press,
                                     .action_id = 3,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a short press of\n"
                                 "MENU while playing.");
        list_addItemWithInfoNote(&_menu_button_action_ingame_menu,
                                 (ListItem){
                                     .label = "Long press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 4,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.ingame_long_press,
                                     .action_id = 4,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a long press of\n"
                                 "MENU while playing.");
        list_addItemWithInfoNote(&_menu_button_action_ingame_menu,
                                 (ListItem){
                                     .label = "Double press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 4,
                                     .value_formatter = formatter_menuButton,
                                     .value = settings.ingame_double_press,
                                     .action_id = 5,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a double press of\n"
                                 "MENU while playing.");
    }
    menu_stack[++menu_level] = &_menu_button_action_ingame_menu;
    header_changed = true;
}

// Buttons > Vibration and swaps
void menu_buttonMore(void *_)
{
    (void)_;
    if (!_menu_button_more._created) {
        _menu_button_more = list_createWithTitle(6, LIST_SMALL, "Vibration and swaps");
        // with Vibrate on MENU: the two vibration rows together
        item_vibrationStrength(&_menu_button_more);
        list_addItemWithInfoNote(&_menu_button_more,
                                 (ListItem){
                                     .label = "Vibrate on MENU",
                                     .item_type = TOGGLE,
                                     .value = (int)settings.menu_button_haptics,
                                     .action = action_setMenuButtonHaptics},
                                 "Vibrate when MENU is pressed once or\n"
                                 "twice (its shortcuts).");
        list_addItemWithInfoNote(&_menu_button_more,
                                 (ListItem){
                                     .label = "Swap L/L2 and R/R2",
                                     .item_type = TOGGLE,
                                     .value = value_getSwapTriggers(),
                                     .action = action_advancedSetSwapTriggers},
                                 "Swap the function of L<>L2 and R<>R2\n"
                                 "(only affects in-game actions).");
        list_addItemWithInfoNote(&_menu_button_more,
                                 (ListItem){
                                     .label = "Swap A/B in menus",
                                     .item_type = TOGGLE,
                                     .value = config_flag_get(".swapab"),
                                     .action = action_setSwapAB},
                                 "B confirms and A goes back in MainUI,\n"
                                 "GameSwitcher, Tweaks and RedOnion's\n"
                                 "apps, from now on. Games keep their\n"
                                 "buttons.");
        // Held-button repeat is MainUI's, everywhere in it: here with the
        // other buttons (4.5.1, Amiga500).
        list_addItemWithInfoNote(
            &_menu_button_more,
            (ListItem){
                .label = "Held button: delay",
                .item_type = MULTIVALUE,
                .value_max = 38,
                .value = gamelists_value_repeat_delay(),
                .value_formatter = gamelists_formatter_repeat_delay,
                .action = gamelists_action_repeat_delay},
            "Wait before a held button starts to\n"
            "repeat, in all MainUI screens.");
        list_addItemWithInfoNote(
            &_menu_button_more,
            (ListItem){
                .label = "Held button: repeat",
                .item_type = MULTIVALUE,
                .value_max = GAMELISTS_ARRAY_COUNT(gamelists_repeat_intervals) - 1,
                .value = gamelists_value_repeat_interval(),
                .value_formatter = gamelists_formatter_repeat_interval,
                .action = gamelists_action_repeat_interval},
            "Time between repeats while a button\n"
            "is held, in all MainUI screens.");
    }
    menu_stack[++menu_level] = &_menu_button_more;
    header_changed = true;
}

void menu_buttonAction(void *_)
{
    if (!_menu_button_action._created) {
        _menu_button_action = list_createWithTitle(6, LIST_SMALL, "Buttons");
        item_menuInGame(&_menu_button_action);
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "MENU in menus...",
                                     .description = "Short, long, double press",
                                     .action = menu_buttonActionMainUIMenu},
                                 "What MENU does in the menus, for a short,\n"
                                 "long or double press: the SELECT menu,\n"
                                 "the GameSwitcher, or Resume game (the\n"
                                 "last game played, where you left off).");

        getInstalledApps(true);
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "X in menus",
                                     .item_type = MULTIVALUE,
                                     .value_max = installed_apps_count + NUM_TOOLS + MAINUI_SHORTCUT_EXTRA_COUNT,
                                     .value = value_appShortcut(0),
                                     .value_formatter = formatter_appShortcut,
                                     .action_id = 0,
                                     .action = action_setAppShortcut},
                                 "What X does in the menus and game lists:\n"
                                 "an app, a tool, GLO (the game's options),\n"
                                 "Toggle favorite, Play video (start or\n"
                                 "stop the video preview), Screen saver or\n"
                                 "Disabled.");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Y in menus",
                                     .item_type = MULTIVALUE,
                                     .value_max = installed_apps_count + NUM_TOOLS + MAINUI_SHORTCUT_EXTRA_COUNT,
                                     .value = value_appShortcut(1),
                                     .value_formatter = formatter_appShortcut,
                                     .action_id = 1,
                                     .action = action_setAppShortcut},
                                 "What Y does in the menus and game lists:\n"
                                 "an app, a tool, GLO (the game's options),\n"
                                 "Toggle favorite, Play video (start or\n"
                                 "stop the video preview), Screen saver or\n"
                                 "Disabled.");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "POWER (short press)",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Standby (default)", "Shutdown"},
                                     .value = (int)settings.disable_standby,
                                     .action = action_setDisableStandby},
                                 "A short press of POWER: Standby (sleep)\n"
                                 "or Shutdown.");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Vibration and swaps...",
                                     .description = "Strength, A/B, L/R, holding",
                                     .action = menu_buttonMore},
                                 "Vibration, buttons exchanged, and how a\n"
                                 "held button repeats.");
    }
    menu_stack[++menu_level] = &_menu_button_action;
    header_changed = true;
}

// Battery percentage: its look only matters while it is shown: Visible On,
// or Theme with a theme that shows it.
static void battery_update_enabled(void)
{
    if (!_menu_battery_percentage._created)
        return;
    int visible = _menu_battery_percentage.items[0].value; // Theme, Off, On
    bool off = visible == 1 || (visible == 0 && !resources.theme_back.batteryPercentage.visible);
    for (int i = 1; i < _menu_battery_percentage.item_count; i++)
        _menu_battery_percentage.items[i].disabled = off;
}

static void battery_action_visible(void *pt)
{
    action_batteryPercentageVisible(pt);
    battery_update_enabled();
}

void menu_batteryPercentage(void *_)
{
    if (!_menu_battery_percentage._created) {
        _menu_battery_percentage = list_createWithTitle(7, LIST_SMALL, "Battery percentage");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Visible",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_batteryPercentageVisible(),
                                     .action = battery_action_visible},
                                 "Show the battery percentage beside the\n"
                                 "battery icon. Theme: as the theme sets\n"
                                 "it, the same in every option here.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Font family",
                                     .item_type = MULTIVALUE,
                                     .value_max = num_font_families,
                                     .value_formatter = formatter_fontFamily,
                                     .value = value_batteryPercentageFontFamily(),
                                     .action = action_batteryPercentageFontFamily},
                                 "The font of the battery percentage.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Font size",
                                     .item_type = MULTIVALUE,
                                     .value_max = num_font_sizes,
                                     .value_formatter = formatter_fontSize,
                                     .value = value_batteryPercentageFontSize(),
                                     .action = action_batteryPercentageFontSize},
                                 "The size of the battery percentage.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Text alignment",
                                     .item_type = MULTIVALUE,
                                     .value_max = 3,
                                     .value_labels = {"Theme", "Left", "Center", "Right"},
                                     .value = value_batteryPercentagePosition(),
                                     .action = action_batteryPercentagePosition},
                                 "Where the percentage goes. Left: after\n"
                                 "the icon. Right: before it. Center: on\n"
                                 "the icon.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Fixed position",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_batteryPercentageFixed(),
                                     .action = action_batteryPercentageFixed},
                                 "On: the percentage stays within the\n"
                                 "icon's width, at its left, middle or\n"
                                 "right (Text alignment), for themes with\n"
                                 "room for it in the icon. Off: beside the\n"
                                 "icon.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Horizontal offset",
                                     .item_type = MULTIVALUE,
                                     .value_max = BATTPERC_MAX_OFFSET * 2 + 1,
                                     .value_formatter = formatter_positionOffset,
                                     .value = value_batteryPercentageOffsetX(),
                                     .action = action_batteryPercentageOffsetX},
                                 "Move the percentage left (-) or right\n"
                                 "(+), up to 48 px.");
        list_addItemWithInfoNote(&_menu_battery_percentage,
                                 (ListItem){
                                     .label = "Vertical offset",
                                     .item_type = MULTIVALUE,
                                     .value_max = BATTPERC_MAX_OFFSET * 2 + 1,
                                     .value_formatter = formatter_positionOffset,
                                     .value = value_batteryPercentageOffsetY(),
                                     .action = action_batteryPercentageOffsetY},
                                 "Move the percentage up (-) or down (+),\n"
                                 "up to 48 px.");
        battery_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_battery_percentage;
    header_changed = true;
}

void menu_blueLight(void *_)
{
    network_loadState(); // before the clock's state is looked at
    bool schedule_show = (HAS_WIFI() || settings.rtc_available || settings.blue_light_schedule);
    bool schedule_disable = (!settings.rtc_available && !network_state.ntp && !settings.blue_light_schedule);
    if (!_menu_user_blue_light._created) {
        _menu_user_blue_light = list_createWithTitle(6, LIST_SMALL, "Blue light filter");
        if (schedule_show) {
            list_addItem(&_menu_user_blue_light,
                         (ListItem){
                             .label = "[DATESTRING]",
                             .disabled = 1,
                             .action = NULL});
        }
        list_addItemWithInfoNote(&_menu_user_blue_light,
                                 (ListItem){
                                     .label = "Blue light filter",
                                     .disable_arrows = blf_changing,
                                     .disable_a_btn = blf_changing,
                                     .item_type = TOGGLE,
                                     .value = (int)settings.blue_light_state || exists("/tmp/.blfOn"),
                                     .action = action_blueLight},
                                 "Turn the filter on or off now, at the\n"
                                 "selected strength.");
        if (schedule_show) {
            list_addItemWithInfoNote(&_menu_user_blue_light,
                                     (ListItem){
                                         .label = "",
                                         .disabled = schedule_disable,
                                         .item_type = TOGGLE,
                                         .value = (int)settings.blue_light_schedule,
                                         .action = action_blueLightSchedule},
                                     "Turn the filter on and off by itself at\n"
                                     "the times below.");
        }
        list_addItemWithInfoNote(&_menu_user_blue_light,
                                 (ListItem){
                                     .label = "Strength",
                                     .item_type = MULTIVALUE,
                                     .disable_arrows = blf_changing,
                                     .disable_a_btn = blf_changing,
                                     .value_max = 4,
                                     .value_labels = BLUELIGHT_LABELS,
                                     .action = action_blueLightLevel,
                                     .value = value_blueLightLevel()},
                                 "How strong the blue light filter is.");
        if (schedule_show) {
            list_addItemWithInfoNote(&_menu_user_blue_light,
                                     (ListItem){
                                         .label = "Turn on at",
                                         .disabled = !settings.blue_light_schedule,
                                         .item_type = MULTIVALUE,
                                         .value_max = 95,
                                         .value_formatter = formatter_TimeOn,
                                         .action = action_blueLightTimeOn,
                                         .value = value_blueLightTimeOn()},
                                     "When the schedule turns the filter on.");
            list_addItemWithInfoNote(&_menu_user_blue_light,
                                     (ListItem){
                                         .label = "Turn off at",
                                         .disabled = !settings.blue_light_schedule,
                                         .item_type = MULTIVALUE,
                                         .value_max = 95,
                                         .value_formatter = formatter_TimeOff,
                                         .action = action_blueLightTimeOff,
                                         .value = value_blueLightTimeOff()},
                                     "When the schedule turns the filter off.");
        }
    }
    if (schedule_show) {
        _writeDateString(_menu_user_blue_light.items[0].label);
        char scheduleToggleLabel[100];
        strcpy(scheduleToggleLabel, exists("/tmp/.blfIgnoreSchedule") ? "Schedule (ignored)" : "Schedule");
        strcpy(_menu_user_blue_light.items[2].label, scheduleToggleLabel);
    }
    menu_stack[++menu_level] = &_menu_user_blue_light;
    header_changed = true;
}

// Look > Icons (icons.h)
ListItem *item_hideIconLabels(List *l)
{
    return list_addItemWithInfoNote(l,
                                 (ListItem){
                                     .label = "Hide icon labels",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_hideLabelsIcons(),
                                     .action = action_hideLabelsIcons},
                                 "Hide the labels under the main menu icons.");
}

// Look > Hints and notes
void menu_hintsNotes(void *_)
{
    (void)_;
    if (!_menu_hints_notes._created) {
        _menu_hints_notes = list_createWithTitle(6, LIST_SMALL, "Hints and notes");
        list_addItemWithInfoNote(&_menu_hints_notes,
                                 (ListItem){
                                     .label = "Bottom bar layout",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Classic (default)", "B A, page left"},
                                     .value = settings.mainui_footer_alt,
                                     .action = action_setFooterLayout},
                                 "Bottom bar of the menus, lists and\n"
                                 "Tweaks: Classic, as stock, or the page\n"
                                 "number on the left and the hints in\n"
                                 "button order, B then A. GameSwitcher:\n"
                                 "only with themes that have the B A bar\n"
                                 "(Silky RedOnion).");
        list_addItemWithInfoNote(&_menu_hints_notes,
                                 (ListItem){
                                     .label = "Hide button hints",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_hideLabelsHints(),
                                     .action = action_hideLabelsHints},
                                 "Hide the button hints at the bottom of\n"
                                 "the screen.");
        list_addItemWithInfoNote(&_menu_hints_notes,
                                 (ListItem){
                                     .label = "SELECT INFO in the footer",
                                     .item_type = TOGGLE,
                                     .value = !config_flag_get(".tweaksInfoHintOff"),
                                     .action = action_setInfoHint},
                                 "SELECT INFO at the bottom on rows\n"
                                 "with a note, here, in the game menu\n"
                                 "(GLO) and Kids Mode. Off: SELECT\n"
                                 "still opens it.");
        list_addItemWithInfoNote(&_menu_hints_notes,
                                 (ListItem){
                                     .label = "Notes under the list",
                                     .item_type = TOGGLE,
                                     .value = !config_flag_get(".tweaksNoteBoxOff"),
                                     .action = action_setNoteBox},
                                 "A box under Tweaks' lists with the\n"
                                 "selected option's note. Off: larger\n"
                                 "rows; SELECT shows the note.");
        list_addItemWithInfoNote(&_menu_hints_notes,
                                 (ListItem){
                                     .label = "Long menu labels",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Shorten with ...", "Cut"},
                                     .value = settings.mainui_menu_no_ellipsis,
                                     .action = action_setLongMenuLabels},
                                 "SELECT menu labels too long for the\n"
                                 "theme: shortened with ... or cut at\n"
                                 "the edge. Silky RedOnion fits them all.\n"
                                 "Default: Shorten with ...");
    }
    menu_stack[++menu_level] = &_menu_hints_notes;
    header_changed = true;
}

void menu_look(void *_)
{
    (void)_;
    if (!_menu_look._created) {
        _menu_look = list_createWithTitle(7, LIST_SMALL, "Look");
        item_lookEditor(&_menu_look);
        item_accentColor(&_menu_look);
        item_accentCustom(&_menu_look);
        item_themeStyle(&_menu_look);
        list_addItemWithInfoNote(&_menu_look,
                                 (ListItem){
                                     .label = "Icons...",
                                     .description = "Packs, single icons, labels",
                                     .action = menu_icons},
                                 "Console, app and expert icons: apply an\n"
                                 "icon pack (from Icons or a theme), or\n"
                                 "change one icon at a time.");
        list_addItemWithInfoNote(&_menu_look,
                                 (ListItem){
                                     .label = "Effects and sounds...",
                                     .description = "Screen saver, music",
                                     .action = menu_effects},
                                 "The screen saver, moving backgrounds and\n"
                                 "the sounds and music of the theme.");
        list_addItemWithInfoNote(&_menu_look,
                                 (ListItem){
                                     .label = "Hints and notes...",
                                     .description = "Bottom bar, notes",
                                     .action = menu_hintsNotes},
                                 "The bottom bar's hints and the notes\n"
                                 "under Tweaks' lists.");
    }
    menu_stack[++menu_level] = &_menu_look;
    header_changed = true;
}

void menu_resetSettings(void *_)
{
    if (!_menu_reset_settings._created) {
        _menu_reset_settings = list_createWithTitle(7, LIST_SMALL, "Reset settings");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset system tweaks",
                                     .action = action_resetTweaks},
                                 "Tweaks' settings back to their defaults,\n"
                                 "the network setup too. The theme, games\n"
                                 "and saves are kept.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset theme tweaks",
                                     .action = action_resetThemeOverrides},
                                 "Battery percentage, icon labels and\n"
                                 "button hints back to the theme's own.\n"
                                 "Theme pictures of yours are deleted.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset MainUI settings",
                                     .action = action_resetMainUI},
                                 "Resets the settings stored on the device,\n"
                                 "such as theme, display options and\n"
                                 "volume. Also resets the Wi-Fi setup.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset RetroArch main configuration",
                                     .action = action_resetRAMain},
                                 "RetroArch's main settings\n"
                                 "(retroarch.cfg: video, audio,\n"
                                 "hotkeys...) back to RedOnion's defaults.\n"
                                 "Core options and game overrides are\n"
                                 "kept.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset all RetroArch core overrides",
                                     .action = action_resetRACores},
                                 "Removes the options and overrides saved\n"
                                 "for each core and game, and puts back\n"
                                 "RedOnion's. Saves and save states are\n"
                                 "kept.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset AdvanceMENU/MAME/MESS",
                                     .action = action_resetAdvanceMENU},
                                 "AdvanceMENU and the AdvanceMAME/MESS\n"
                                 "settings back to RedOnion's defaults.");
        list_addItemWithInfoNote(&_menu_reset_settings,
                                 (ListItem){
                                     .label = "Reset everything", .action = action_resetAll},
                                 "All the resets above at once: Tweaks,\n"
                                 "theme tweaks, MainUI (Wi-Fi setup too),\n"
                                 "RetroArch and AdvanceMENU. Games, saves\n"
                                 "and save states are kept.");
    }
    menu_stack[++menu_level] = &_menu_reset_settings;
    header_changed = true;
}

// A row of the BIOS check: A opens its note, as SELECT does.
void action_biosCheckNote(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (item->info_note[0] != '\0')
        __showInfoDialog(item->label, item->info_note);
}

// Runs the check (it reads the folder of every console: a few seconds on a
// full card) and lists what it found. Again at each visit, so a file copied
// over the network since then is seen.
void menu_biosCheck(void *_)
{
    // A script killed by a signal counts as done for _runCommandThread: with
    // the rows of the visit before gone, the page says the check could not
    // run instead of showing them
    remove(BIOS_CHECK_ROWS);
    bool ran = _runCommandBusy("BIOS check", "Checking the consoles' BIOS files...",
                               BIOS_CHECK_SCRIPT " > /dev/null 2>&1");

    BiosCheckRow *rows = NULL;
    int count = ran ? bios_check_readRows(BIOS_CHECK_ROWS, &rows) : -1;

    list_free(&_menu_bios_check);
    _menu_bios_check = bios_check_list(rows, count, action_biosCheckNote);
    free(rows);

    menu_stack[++menu_level] = &_menu_bios_check;
    header_changed = true;
}

void menu_diagnostics(void *pt)
{
    if (!_menu_diagnostics._created) {
        diags_getEntries();

        _menu_diagnostics = list_createWithSticky(2 + diags_numScripts, "Diagnostics");
        list_addItemWithInfoNote(&_menu_diagnostics,
                                 (ListItem){
                                     .label = "Enable logging",
                                     .sticky_note = "Enable global logging",
                                     .item_type = TOGGLE,
                                     .value = (int)settings.enable_logging,
                                     .action = action_setEnableLogging},
                                 "Log what the system and the network do.\n"
                                 "The logs go to .tmp_update/logs on the\n"
                                 "SD card.");
        list_addItemWithInfoNote(&_menu_diagnostics,
                                 (ListItem){
                                     .label = "BIOS check...",
                                     .sticky_note = "Find the BIOS files your consoles lack",
                                     .action = menu_biosCheck},
                                 "Lists the BIOS files the consoles with\n"
                                 "games lack, and where each one goes.\n"
                                 "The whole report is saved to\n"
                                 "BIOS/bios_check.txt on the SD card.");
        for (int i = 0; i < diags_numScripts; i++) {
            ListItem diagItem = {
                .label = "",
                .payload_ptr = &scripts[i].filename,
                .action = action_runDiagnosticScript,
            };

            const char *prefix;
            if (strncmp(scripts[i].filename, "util", 4) == 0) {
                prefix = "Util:%.62s";
            }
            else if (strncmp(scripts[i].filename, "fix", 3) == 0) {
                prefix = "Fix:%.62s";
            }
            else {
                prefix = "%.62s";
            }

            snprintf(diagItem.label, DIAG_MAX_LABEL_LENGTH - 1, prefix, scripts[i].label);
            strncpy(diagItem.sticky_note, "Idle: Selected script not running", STR_MAX - 1);

            char *parsed_Tooltip = diags_parseNewLines(scripts[i].tooltip);
            list_addItemWithInfoNote(&_menu_diagnostics, diagItem, parsed_Tooltip);
            free(parsed_Tooltip);
        }
    }

    menu_stack[++menu_level] = &_menu_diagnostics;
    header_changed = true;
}

void menu_advanced(void *_)
{
    if (!_menu_advanced._created) {
        _menu_advanced = list_createWithTitle(6, LIST_SMALL, "Advanced");
        list_addItemWithInfoNote(&_menu_advanced,
                                 (ListItem){
                                     .label = "Fast forward speed",
                                     .item_type = MULTIVALUE,
                                     .value_max = 50,
                                     .value = value_getFrameThrottle(),
                                     .value_formatter = formatter_fastForward,
                                     .action = action_advancedSetFrameThrottle},
                                 "The highest fast forward speed in\n"
                                 "RetroArch. Unlimited: as fast as the\n"
                                 "game can run.");
        // Overclocking: with the expert rows, not the everyday buttons
        list_addItemWithInfoNote(&_menu_advanced,
                                 (ListItem){
                                     .label = "CPU speed keys",
                                     .item_type = TOGGLE,
                                     .value = config_flag_get(".cpuClockHotkey"),
                                     .action = action_setCpuClockHotkey},
                                 "SELECT+START+R1 / L1 raise or lower the\n"
                                 "CPU speed by 100 MHz (overclocking).");
        // For a device whose volume buttons are broken: a repair tool
        _tweaks_volume_item = list_addItemWithInfoNote(&_menu_advanced,
                                 (ListItem){
                                     .label = "Volume",
                                     .item_type = MULTIVALUE,
                                     .value_max = TWEAKS_VOLUME_MAX,
                                     .value_formatter = formatter_volume,
                                     .value = tweaks_volumeNow(),
                                     .action = action_setVolume},
                                 "The sound volume, as the volume buttons\n"
                                 "set it. For a device whose volume\n"
                                 "buttons do not work.");
        list_addItemWithInfoNote(&_menu_advanced,
                                 (ListItem){
                                     .label = "Screen PWM frequency",
                                     .item_type = MULTIVALUE,
                                     .value_max = 9,
                                     .value_labels = PWM_FREQUENCIES,
                                     .value = value_getPWMFrequency(),
                                     .action = action_advancedSetPWMFreqency},
                                 "Frequency of the screen backlight PWM.\n"
                                 "Lower values can buzz less.\n"
                                 "Experimental.");
        if (DEVICE_ID == MIYOO354) {
            list_addItemWithInfoNote(&_menu_advanced,
                                     (ListItem){
                                         .label = "LCD undervolt",
                                         .item_type = MULTIVALUE,
                                         .value_max = 4,
                                         .value_labels = {"Off (default)", "-0.1V", "-0.2V", "-0.3V", "-0.4V"},
                                         .value = value_getLcdVoltage(),
                                         .action = action_advancedSetLcdVoltage},
                                     "Lowers the screen's voltage. Try it if\n"
                                     "you see small artifacts (lines or\n"
                                     "flicker) on the display. Off is the\n"
                                     "default.");
        }
        list_addItemWithInfoNote(&_menu_advanced,
                                 (ListItem){
                                     .label = "Diagnostics...",
                                     .description = "Logs, checks",
                                     .action = menu_diagnostics},
                                 "Logging, and scripts that check or fix\n"
                                 "common problems: network check, log\n"
                                 "export and more.");
    }
    if (_tweaks_volume_item != NULL)
        _tweaks_volume_item->value = tweaks_volumeNow();
    menu_stack[++menu_level] = &_menu_advanced;
    header_changed = true;
}

void menu_screen_recorder(void *pt)
{
    if (!_menu_screen_recorder._created) {
        _menu_screen_recorder = list_createWithSticky(10, "Screen recorder");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Start/stop recorder",
                                     .sticky_note = "Status:...",
                                     .action = tool_screenRecorder},
                                 "Start or stop the recorder.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Profile",
                                     .sticky_note = "Quality or smoothness",
                                     .item_type = MULTIVALUE,
                                     .value_max = 3,
                                     .value_labels = {"High quality", "Native fast (default)", "Balanced", "Performance"},
                                     .value = value_recProfile(),
                                     .action = action_setRecProfile},
                                 "High quality: full size, sharpest,\n"
                                 "for menus and apps. Native fast\n"
                                 "(default): full size, light on the\n"
                                 "game. Balanced: 75 % size. Performance:\n"
                                 "half size, smoothest. Used at the next\n"
                                 "recording.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Frame rate",
                                     .sticky_note = "Frames recorded each second",
                                     .item_type = MULTIVALUE,
                                     .value_max = 5,
                                     .value_labels = {"Auto (default)", "10 fps", "15 fps", "20 fps", "25 fps", "30 fps"},
                                     .value = value_recFps(),
                                     .action = action_setRecFps},
                                 "Frames recorded each second. Auto:\n"
                                 "the profile's (High quality 25, Native\n"
                                 "fast 15, Balanced 20, Performance 25).\n"
                                 "More frames take more of the CPU.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "CPU boost",
                                     .sticky_note = "1600 MHz while recording",
                                     .item_type = TOGGLE,
                                     .value = !config_flag_get(".recCpuBoostOff"),
                                     .action = action_setRecCpuBoost},
                                 "1600 MHz while recording, also when a\n"
                                 "game sets its own speed; back to the\n"
                                 "usual speed when it stops. Turn it off\n"
                                 "if your console is unstable at 1600.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Countdown (seconds)",
                                     .sticky_note = "Specify the countdown",
                                     .item_type = MULTIVALUE,
                                     .value_max = 10,
                                     .value = (int)settings.rec_countdown,
                                     .value_formatter = formatter_recCountdown,
                                     .action = action_toggleScreenRecCountdown},
                                 "Countdown before recording starts:\n"
                                 "the screen pulses white once a second.\n"
                                 "It also pulses once when recording\n"
                                 "starts and stops. Not in the video.");
        // Its icon is drawn by imgpop at fixed 640x480 places
        // (screen_recorder.sh): on a 752x560 panel (Mini v4, Mini Flip) it
        // was not seen, so the option is not offered there. The Flip is
        // told by its model: its resolution file can say 640x480.
        if (DISPLAY_WIDTH == 640 && DEVICE_ID != MIYOO285)
            list_addItemWithInfoNote(&_menu_screen_recorder,
                                     (ListItem){
                                         .label = "Indicator icon",
                                         .sticky_note = "Turn the indicator on/off",
                                         .item_type = TOGGLE,
                                         .value = (int)settings.rec_indicator,
                                         .action = action_toggleScreenRecIndicator},
                                     "Show a flashing icon to remind you that\n"
                                     "you're still recording.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Hotkey",
                                     .sticky_note = "Turn the hotkey (MENU+A) on/off",
                                     .item_type = TOGGLE,
                                     .value = (int)settings.rec_hotkey,
                                     .action = action_toggleScreenRecHotkey},
                                 "Turn the hotkey on or off.\n"
                                 " \n"
                                 "Hold MENU+A for 2 seconds to start or\n"
                                 "stop recording.");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Reset screen recorder",
                                     .sticky_note = "Hard kill ffmpeg if it's crashed",
                                     .action = action_hardKillFFmpeg},
                                 "Performs a hard kill of ffmpeg.\n\n"
                                 "WARNING: If you're currently\n"
                                 "recording, you may lose the file!");
        list_addItemWithInfoNote(&_menu_screen_recorder,
                                 (ListItem){
                                     .label = "Delete all recordings",
                                     .sticky_note = "Empties the recordings directory",
                                     .action = action_deleteAllRecordings},
                                 "Deletes all recorded videos.\n"
                                 " \n"
                                 "WARNING: This action cannot\n"
                                 "be undone!");
    }

    int isRecordingActive = exists("/tmp/recorder_active");
    const char *recordingStatus = isRecordingActive ? "Status: Now recording..." : "Status: Idle.";
    strncpy(_menu_screen_recorder.items[0].sticky_note, recordingStatus, sizeof(_menu_screen_recorder.items[0].sticky_note) - 1);
    _menu_screen_recorder.items[0].sticky_note[sizeof(_menu_screen_recorder.items[0].sticky_note) - 1] = '\0';
    menu_stack[++menu_level] = &_menu_screen_recorder;
    header_changed = true;
}

void menu_tools_m3uGenerator(void *_)
{
    if (!_menu_tools_m3uGenerator._created) {
        _menu_tools_m3uGenerator = list_createWithTitle(2, LIST_SMALL, "Make M3U files");
        list_addItemWithInfoNote(&_menu_tools_m3uGenerator,
                                 (ListItem){
                                     .label = "Multiple directories (.Game_Name)",
                                     .action = tool_generateM3uFiles_md},
                                 "One folder for each game (.Game_Name).");
        list_addItemWithInfoNote(&_menu_tools_m3uGenerator,
                                 (ListItem){
                                     .label = "Single directory (.multi-disc)",
                                     .action = tool_generateM3uFiles_sd},
                                 "One folder (.multi-disc) holds all the\n"
                                 "multi-disc files.");
    }
    menu_stack[++menu_level] = &_menu_tools_m3uGenerator;
    header_changed = true;
}

void menu_tools(void *_)
{
    if (!_menu_tools._created) {
        _menu_tools = list_create(NUM_TOOLS + 1, LIST_SMALL);
        strcpy(_menu_tools.title, "Tools");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Make CUE files for BIN games",
                                     .action = tool_generateCueFiles},
                                 "PS1 games in .bin format need a\n"
                                 "matching .cue file: this tool makes\n"
                                 "them.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Make M3U files for multi-disc games...",
                                     .action = menu_tools_m3uGenerator},
                                 "Multi-disc PS1 games need a playlist\n"
                                 "(.m3u): one entry in the list and one\n"
                                 "save file for the whole game.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Show full arcade names",
                                     .action = tool_buildShortRomGameList},
                                 "For arcade games with short file names\n"
                                 "(e.g. sf2.zip): shows their real names\n"
                                 "in the game list and sorts them by\n"
                                 "those.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Clean up game names",
                                     .action = tool_generateMiyoogamelists},
                                 "Use this tool to clean your game names\n"
                                 "without having to rename the ROM files\n"
                                 "(removes brackets, rankings, and much more).\n"
                                 "It makes a 'miyoogamelist.xml' file: only the\n"
                                 "games in it are listed, so run it again after\n"
                                 "adding games.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Screen recorder...",
                                     .action = menu_screen_recorder},
                                 "Record the screen to a video\n"
                                 "(Media/Videos/Recorded): start and stop,\n"
                                 "countdown, MENU+A hotkey, delete\n"
                                 "recordings.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Restore play times",
                                     .action = tool_restorePlayActivity},
                                 "Games removed from the Activity\n"
                                 "Tracker (X there) come back in its\n"
                                 "list, with all their play time.");
    }
    menu_stack[++menu_level] = &_menu_tools;
    header_changed = true;
}

// System: Network on the models with Wi-Fi, Reset settings with its pak.
void menu_guestProfile(void *_)
{
    (void)_;
    if (!_menu_guest_profile._created) {
        _menu_guest_profile = list_createWithTitle(2, LIST_SMALL, "Guest profile");
        list_addItemWithInfoNote(&_menu_guest_profile,
                                 (ListItem){
                                     .label = "Copy main settings to Guest",
                                     .action = action_copySettingsToGuest},
                                 "RetroArch overrides, core options, remaps\n"
                                 "and CPU speed. Saves, states, lists and\n"
                                 "theme stay apart.");
        list_addItemWithInfoNote(&_menu_guest_profile,
                                 (ListItem){
                                     .label = "Guest follows main settings",
                                     .item_type = TOGGLE,
                                     .value = config_flag_get(GUEST_FOLLOWS_FLAG),
                                     .action = action_setGuestFollowsMain},
                                 "Copy them each time the Guest Mode app\n"
                                 "switches to the Guest. Settings changed\n"
                                 "only in the Guest are replaced.");
    }
    menu_stack[++menu_level] = &_menu_guest_profile;
    header_changed = true;
}

void menu_system(void *_)
{
    (void)_;
    if (!_menu_system._created) {
        _menu_system = list_createWithTitle(7, LIST_SMALL, "System");
        if (IS_MIYOO_PLUS_OR_FLIP()) {
            list_addItemWithInfoNote(&_menu_system,
                                     (ListItem){
                                         .label = "Network...",
                                         .description = "Wi-Fi, file sharing, SSH",
                                         .action = menu_network},
                                     "Wi-Fi hotspot, WPS, file sharing, SSH,\n"
                                     "FTP, VNC and Syncthing.");
        }
        item_dateTime(&_menu_system);
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Battery and power...",
                                     .description = "Warning, saver, percentage",
                                     .action = menu_batteryPower},
                                 "Low battery, battery saver and the\n"
                                 "battery percentage.");
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Tools...",
                                     .description = "CUE, M3U, recorder",
                                     .action = menu_tools},
                                 "Make CUE and M3U files, record the\n"
                                 "screen, restore removed games.");
        if (guest_exists()) {
            list_addItemWithInfoNote(&_menu_system,
                                     (ListItem){
                                         .label = "Guest profile...",
                                         .description = "Settings from the main one",
                                         .action = menu_guestProfile},
                                     "Give the Guest profile the main one's\n"
                                     "emulator settings, once or at each\n"
                                     "switch.");
        }
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Advanced...",
                                     .description = "Speed, PWM, diagnostics",
                                     .action = menu_advanced},
                                 "Fast forward, CPU speed keys, volume,\n"
                                 "screen frequency and diagnostics.");
        if (exists(RESET_CONFIGS_PAK)) {
            list_addItemWithInfoNote(&_menu_system,
                                     (ListItem){
                                         .label = "Reset settings...",
                                         .description = "Back to the defaults",
                                         .action = menu_resetSettings},
                                     "Put settings back to their defaults:\n"
                                     "Tweaks, theme tweaks, MainUI, RetroArch,\n"
                                     "AdvanceMENU, or all of them. Games and\n"
                                     "saves are kept.");
        }
    }
    menu_stack[++menu_level] = &_menu_system;
    header_changed = true;
}

// Games: resuming the last one, then the game lists and Game Info.
void menu_gameListsMenu(void *_)
{
    (void)_;
    if (!_menu_game_lists._created) {
        _menu_game_lists = list_createWithTitle(6, LIST_SMALL, "Games");
        item_resumeLastGame(&_menu_game_lists);
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){
                                     .label = "List layout...",
                                     .description = "Rows, font, sorting",
                                     .action = menu_gameListsLayout},
                                 "Rows per page, font size, sorting and\n"
                                 "the favorite star in game lists.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){
                                     .label = "Previews...",
                                     .description = "Covers, video",
                                     .action = menu_gameListsPreviews},
                                 "Video preview, covers and their look\n"
                                 "in the lists.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){
                                     .label = "Saved Games...",
                                     .description = "Auto save, older saves",
                                     .action = menu_savedGames},
                                 "Shortcut, auto save, pictures, and what\n"
                                 "loading an older save does to the last\n"
                                 "auto save.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){
                                     .label = "Menus...",
                                     .description = "Lists, GLO, Game Info",
                                     .action = menu_listMenus},
                                 "What the SELECT menus of Games,\n"
                                 "Favorites, Recents and Search show, GLO\n"
                                 "(the game's options) and the Game Info\n"
                                 "menu.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){
                                     .label = "Text and scrolling...",
                                     .description = "Long names, Game Info",
                                     .action = menu_gameListsScrolling},
                                 "How long game names scroll, and the text\n"
                                 "of Game Info: scrolling and size.");
        savedgames_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_game_lists;
    header_changed = true;
}

// Home > Tabs and menus > Quick Menu: written at once (quick_menu.h). Not
// written: said, and the row goes back.
static void quickMenu_notSaved(int result)
{
    __showInfoDialogButton("Quick Menu", result == PREVIEWLOOK_DAMAGED
                                             ? "Not saved: quick-menu.json in\n.tmp_update/config is not valid\nJSON. Fix or remove it."
                                             : "Could not save the change:\nthe SD card could not be written.");
}

static void action_setQuickMenu(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int result = quickmenu_set(item->value);
    if (result != PREVIEWLOOK_SAVED)
        item->value = quickmenu_get();
    item[1].disabled = !quickmenu_directUsed(item->value); // START opens, the row below
    if (result != PREVIEWLOOK_SAVED)
        quickMenu_notSaved(result);
}

static void action_setQuickMenuDirect(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int result = quickmenu_setDirect(item->value);
    if (result == PREVIEWLOOK_SAVED)
        return;
    item->value = quickmenu_getDirect();
    quickMenu_notSaved(result);
}

static void formatter_quickMenuDirect(void *pt, char *out_label)
{
    const ListItem *item = (const ListItem *)pt;
    snprintf(out_label, STR_MAX, "%s", quickmenu_direct_names[item->value]);
}

void item_quickMenu(List *list)
{
    const int direct = quickmenu_getDirect();
    list_addItemWithInfoNote(list,
                             (ListItem){
                                 .label = "Quick Menu",
                                 .item_type = MULTIVALUE,
                                 .value_max = 2,
                                 .value_labels = {"On (default)", "On, no hint", "Off"},
                                 .value = quickmenu_get(),
                                 .action = action_setQuickMenu},
                             "START opens a menu with Search, Apps,\n"
                             "Wi-Fi and more. On, no hint: it is not\n"
                             "shown in the bottom bar. Off: START\n"
                             "only reads a list of games again.");
    list_addItemWithInfoNote(list,
                             (ListItem){
                                 .label = "START opens", // right below Quick Menu: see its action
                                 .item_type = MULTIVALUE,
                                 .disabled = !quickmenu_directUsed(quickmenu_get()),
                                 .value_max = direct == QUICKMENU_DIRECT_OTHER ? direct : QUICKMENU_DIRECTS - 1,
                                 .value_formatter = formatter_quickMenuDirect,
                                 .value = direct,
                                 .action = action_setQuickMenuDirect},
                             "The Quick Menu, or one page at once: no\n"
                             "button opens the menu then. Not used\n"
                             "while Quick Menu is Off.");
}

// Home > Tabs and menus: how the first page is shown
void item_tweaksFirstPage(List *list)
{
    list_addItemWithInfoNote(list,
                             (ListItem){
                                 .label = "Tweaks first page",
                                 .item_type = MULTIVALUE,
                                 .value_max = 1,
                                 .value_labels = {"Tiles (default)", "List"},
                                 .value = config_flag_get(TWEAKS_FIRST_LIST_FLAG),
                                 .action = action_setTweaksFirstPage},
                             "How Tweaks opens: six tiles, or the same\n"
                             "six pages as a list. X searches in both.");
}

// The first page as it was made: a list, or the tiles
static bool _root_is_list = false;

static void *_get_tile_icon(const char *name)
{
    char path[STR_MAX];
    snprintf(path, STR_MAX - 1, "res/tile/%s.png", name);
    SDL_Surface *icon = is_file(path) ? IMG_Load(path) : NULL;
    if (icon != NULL && _root_is_list) { // a row's: half a tile's
        SDL_Surface *small = zoomSurface(icon, 0.5, 0.5, SMOOTHING_ON);
        SDL_FreeSurface(icon);
        icon = small;
    }
    return (void *)icon;
}

// The first page: every option is under one of its six tiles, or rows
// (simple_mode.h)
void menu_root(void)
{
    if (!_menu_tiles._created) {
        _root_is_list = config_flag_get(TWEAKS_FIRST_LIST_FLAG);
        _menu_tiles = list_createWithTitle(6, LIST_SMALL, "Tweaks");
        list_addItem(&_menu_tiles, (ListItem){.label = "Look", .description = "Colors, style, icons", .action = menu_look, .icon_ptr = _get_tile_icon("look")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Home", .description = "Consoles, apps", .action = menu_homeScreen, .icon_ptr = _get_tile_icon("home")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Games", .description = "Lists, covers, saves", .action = menu_gameListsMenu, .icon_ptr = _get_tile_icon("play")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Buttons", .description = "MENU, X, Y", .action = menu_buttonAction, .icon_ptr = _get_tile_icon("buttons")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Screen", .description = "Blue light, bar", .action = menu_systemDisplay, .icon_ptr = _get_tile_icon("screen")});
        list_addItem(&_menu_tiles, (ListItem){.label = "System", .description = "Battery, tools", .action = menu_system, .icon_ptr = _get_tile_icon("system")});
        if (IS_MIYOO_PLUS_OR_FLIP())
            strcpy(_menu_tiles.items[5].description, "Network, battery");
    }
    menu_level = 0;
    menu_stack[0] = &_menu_tiles;
    header_changed = true;
}

// ---- X on the first page: search (settings_search.h)

// The pages a found row is on, opened one after the other from the tiles
// as their rows do
static void (*const search_page_open[SEARCH_PAGE_COUNT])(void *) = {
    [SEARCH_PAGE_HOME] = menu_homeScreen,
    [SEARCH_PAGE_TABS_MENUS] = menu_tabsAndMenus,
    [SEARCH_PAGE_TABS] = menu_mainMenuItems,
    [SEARCH_PAGE_MANAGE_APPS] = menu_manageApps,
    [SEARCH_PAGE_CONSOLE_PAGE] = menu_consolePage,
    [SEARCH_PAGE_CAROUSEL_LOOK] = menu_carouselLook,
    [SEARCH_PAGE_CAROUSEL_MOVE] = menu_carouselMovement,
    [SEARCH_PAGE_SELECT_MENU] = menu_mainContextItems,
    [SEARCH_PAGE_STARTUP] = menu_systemStartup,
    [SEARCH_PAGE_GAME_LISTS] = menu_gameListsMenu,
    [SEARCH_PAGE_GL_LAYOUT] = menu_gameListsLayout,
    [SEARCH_PAGE_GL_SCROLLING] = menu_gameListsScrolling,
    [SEARCH_PAGE_GL_PREVIEWS] = menu_gameListsPreviews,
    [SEARCH_PAGE_COVER_LOOK] = menu_coverLook,
    [SEARCH_PAGE_LIST_MENUS] = menu_listMenus,
    [SEARCH_PAGE_GAME_INFO_MENU] = menu_gameInfoMenu,
    [SEARCH_PAGE_SAVED_GAMES] = menu_savedGames,
    [SEARCH_PAGE_BUTTONS] = menu_buttonAction,
    [SEARCH_PAGE_BUTTONS_MORE] = menu_buttonMore,
    [SEARCH_PAGE_LOOK] = menu_look,
    [SEARCH_PAGE_HINTS_NOTES] = menu_hintsNotes,
    [SEARCH_PAGE_EFFECTS] = menu_effects,
    [SEARCH_PAGE_SCREEN_SAVER] = menu_screenSaver,
    [SEARCH_PAGE_ICONS] = menu_icons,
    [SEARCH_PAGE_SCREEN] = menu_systemDisplay,
    [SEARCH_PAGE_BLUE_LIGHT] = menu_blueLight,
    [SEARCH_PAGE_SYSTEM] = menu_system,
    [SEARCH_PAGE_DATE_TIME] = menu_datetime,
    [SEARCH_PAGE_BATTERY] = menu_batteryPower,
    [SEARCH_PAGE_NETWORK] = menu_network,
    [SEARCH_PAGE_TOOLS] = menu_tools,
    [SEARCH_PAGE_SCREEN_RECORDER] = menu_screen_recorder,
    [SEARCH_PAGE_GUEST] = menu_guestProfile,
    [SEARCH_PAGE_ADVANCED] = menu_advanced,
    [SEARCH_PAGE_DIAGNOSTICS] = menu_diagnostics,
};

static bool search_deviceHas(int needs)
{
    switch (needs) {
    case SEARCH_NEEDS_WIFI:
        return IS_MIYOO_PLUS_OR_FLIP();
    case SEARCH_NEEDS_283:
        return DEVICE_ID == MIYOO283;
    case SEARCH_NEEDS_285:
        return DEVICE_ID == MIYOO285;
    case SEARCH_NEEDS_354:
        return DEVICE_ID == MIYOO354;
    case SEARCH_NEEDS_RESET: // as menu_system
        return exists(RESET_CONFIGS_PAK);
    case SEARCH_NEEDS_GUEST: // as menu_system
        return guest_exists();
    case SEARCH_NEEDS_REC_ICON: // as menu_screen_recorder
        return DISPLAY_WIDTH == 640 && DEVICE_ID != MIYOO285;
    default:
        return true;
    }
}

#define SEARCH_MAX_RESULTS 30
static char search_last[STR_MAX] = "";
static int search_open_pending = -1; // a result chosen (tweaks.c)
// menu_resetAll making the results page again: from the last words, not
// the keyboard (it opened again, review)
static bool search_replaying = false;

// The keyboard (bin/kbinput, as the Search app and Rename ROM) does not
// run while Tweaks has the screen: two programs cannot have it at once on
// the Miyoo, and it hung as it started (Amiga500, on the Plus). Tweaks
// writes the last words to SEARCH_REQUEST and closes; App/Tweaks/launch.sh
// then runs the keyboard, its answer in SEARCH_ANSWER, and opens Tweaks
// again with --search: search_resume shows the results.
#define SEARCH_REQUEST "/tmp/tweaks_search"
#define SEARCH_LAST "/tmp/tweaks_search_last"
#define SEARCH_ANSWER "/tmp/tweaks_search_out"

static void search_actionOpen(void *pt)
{
    search_open_pending = ((ListItem *)pt)->action_id;
}

// The results page for these words, over the tiles
static void search_showResults(const char *query)
{
    if (query != search_last)
        snprintf(search_last, sizeof(search_last), "%s", query);
    int found[SEARCH_MAX_RESULTS];
    int n = search_find(query, search_deviceHas, found, SEARCH_MAX_RESULTS);
    list_free(&_menu_search);
    _menu_search = list_createWithTitle(n > 0 ? n : 1, LIST_SMALL, "Search");
    if (n == 0) {
        // Not greyed out: a list whose only row is moved the cursor past
        // its end on DOWN (review). With no action A does nothing.
        ListItem none = {0};
        snprintf(none.label, sizeof(none.label), "Nothing found for \"%.200s\"", query);
        list_addItem(&_menu_search, none);
    }
    for (int i = 0; i < n; i++) {
        const SearchRow *row = &search_rows[found[i]];
        ListItem item = {.action = search_actionOpen, .action_id = found[i]};
        snprintf(item.label, sizeof(item.label), "%s", row->label);
        snprintf(item.description, sizeof(item.description), "%s", search_pageName(row));
        char note[STR_MAX];
        if (row->before != NULL)
            snprintf(note, sizeof(note), "In Tweaks > %s.\nBefore: %s.", row->path, row->before);
        else
            snprintf(note, sizeof(note), "In Tweaks > %s.\nSelect it to go there.", row->path);
        list_addItemWithInfoNote(&_menu_search, item, note);
    }
    menu_stack[++menu_level] = &_menu_search;
    header_changed = true;
}

void menu_search(void *_)
{
    (void)_;
    // menu_resetAll making the page again: from the last words
    if (search_replaying) {
        search_showResults(search_last);
        return;
    }
    FILE *fp = fopen(SEARCH_REQUEST ".tmp", "w");
    if (fp == NULL)
        return;
    bool written = fputs(search_last, fp) >= 0;
    written = fclose(fp) == 0 && written;
    if (!written || rename(SEARCH_REQUEST ".tmp", SEARCH_REQUEST) != 0) {
        remove(SEARCH_REQUEST ".tmp");
        return;
    }
    quit = true; // the keyboard, then Tweaks again (launch.sh)
}

// At start: a request left behind is dropped (Tweaks started some other
// way would not come back); with --search, the keyboard's answer read, the
// results shown. Cancelled, or nothing typed: the tiles.
void search_resume(const char *answer_path)
{
    remove(SEARCH_REQUEST);
    if (answer_path == NULL)
        return;
    char text[4096] = "";
    FILE *fp = fopen(SEARCH_LAST, "r");
    if (fp != NULL) {
        size_t len = fread(text, 1, STR_MAX - 1, fp);
        text[len] = '\0';
        fclose(fp);
        snprintf(search_last, sizeof(search_last), "%.*s", STR_MAX - 1, text);
    }
    text[0] = '\0';
    fp = fopen(answer_path, "r");
    if (fp != NULL) {
        size_t len = fread(text, 1, sizeof(text) - 1, fp);
        text[len] = '\0';
        fclose(fp);
    }
    remove(SEARCH_LAST);
    remove(answer_path);
    char query[STR_MAX];
    if (menu_level != 0)
        return;
    if (search_keyboardResult(text, query, sizeof(query)) && search_hasWords(query))
        search_showResults(query);
}

// A result chosen: its pages opened from the tiles, on its row. B then
// goes back up its real path.
void menu_searchOpen(void)
{
    int index = search_open_pending;
    search_open_pending = -1;
    if (index < 0 || index >= SEARCH_ROW_COUNT)
        return;
    const SearchRow *row = &search_rows[index];
    menu_level = 0;
    for (int d = 0; d < SEARCH_DEPTH && row->pages[d] != SEARCH_PAGE_NONE; d++) {
        void (*open)(void *) = search_page_open[row->pages[d]];
        if (open == NULL || menu_level >= 4)
            break;
        // The parent's cursor on the row that opens the page, as if it had
        // been chosen there: menu_resetAll replays the path from these
        // rows, and B comes back to it.
        // A page greyed out there (Saved Games while off) is not opened.
        List *parent = menu_stack[menu_level];
        int at = -1;
        for (int i = 0; i < parent->item_count && at < 0; i++)
            if (parent->items[i].action == open)
                at = i;
        if (at < 0 || parent->items[at].disabled)
            break;
        parent->active_pos = at;
        list_scroll(parent);
        open(NULL);
    }
    // On the row itself. A greyed-out one is not stood on: LEFT, RIGHT, A
    // and Y do not look at greyed out, the cursor never stops there, and
    // it changed it (review); list_scrollTo goes to the next row.
    List *list = menu_stack[menu_level];
    for (int i = 0; i < list->item_count; i++)
        if (strcmp(list->items[i].label, row->label) == 0) {
            if (list->items[i].disabled)
                list_scrollTo(list, i);
            else {
                list->active_pos = i;
                list_scroll(list);
            }
            break;
        }
    all_changed = true;
}

bool tweaks_onFirstPage(void)
{
    return menu_stack[menu_level] == &_menu_tiles;
}

bool tweaks_onTiles(void)
{
    return tweaks_onFirstPage() && !_root_is_list;
}

void menu_resetAll(void)
{
    int current_state[10][2];
    int current_level = menu_level;
    // The results page is opened with X, not by the tile under the cursor
    const bool on_search = current_level > 0 && menu_stack[1] == &_menu_search;
    for (int i = 0; i <= current_level; i++) {
        current_state[i][0] = menu_stack[i]->active_pos;
        current_state[i][1] = menu_stack[i]->scroll_pos;
    }
    // Cover look's values are written when its page is left: write them
    // now, or the rebuilt page reloaded the file without them
    coverlook_on_menu_exit(false);
    // Advanced > Volume's row goes with its list: a volume key wrote
    // into the freed one (tweaks_followKeymon, review)
    _tweaks_volume_item = NULL;
    // A diagnostic's threads still write their note in its row: its list
    // is not freed under them, the same one is shown again
    const bool diagnostics_kept = _menu_diagnostics._created && diags_busy();
    if (diagnostics_kept)
        _menu_diagnostics._created = false;
    menu_free_all();
    if (diagnostics_kept)
        _menu_diagnostics._created = true;
    ui_tintedForget(); // the icons were freed with the lists
    menu_root();
    search_replaying = true; // the results page, if on the path
    for (int i = 0; i <= current_level; i++) {
        menu_stack[i]->active_pos = current_state[i][0];
        menu_stack[i]->scroll_pos = current_state[i][1];
        if (i == 0 && on_search)
            menu_search(NULL);
        else if (i < current_level)
            list_activateItem(menu_stack[i]);
    }
    search_replaying = false;
    reset_menus = false;
}

#endif
