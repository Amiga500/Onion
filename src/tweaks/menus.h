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
#include "./icons.h"
#include "./main_menu.h"
#include "./network.h"
#include "./reset.h"
#include "./settings_search.h"
#include "./simple_mode.h"
#include "./tools.h"
#include "./all_games_menu.h"
#include "./manage_consoles_menu.h"
#include "./values.h"

// Rows shown both on their own page and on a tile of the simple page
// (simple_mode.h): one definition, so the two stay the same.
void menu_datetime(void *_);
void menu_buttonActionInGameMenu(void *_);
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
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Date and time...",
                                 .action = menu_datetime},
                             "The clock: sync it over the internet,\n"
                             "the time zone, and a time skip for\n"
                             "devices without a clock battery.");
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
                                 .value_max = 6,
                                 .value_labels = {"Classic", "Tinted", "Focus", "Minimal", "Dark", "Gradient", "Soft"},
                                 .value = theme_style >= 0 && theme_style <= 6 ? theme_style : 0,
                                 .action = action_setThemeStyle},
                             "Background, bars and home cards.\n"
                             "Classic: the theme's. Tinted: a\n"
                             "little color in the greys. Focus:\n"
                             "only the selected card in color.\n"
                             "Minimal: the icons alone. Dark:\n"
                             "black. Gradient: color into black.\n"
                             "Soft: Minimal on Gradient. Silky\n"
                             "RedOnion only.");
}

static ListItem *item_blueLightFilter(List *l)
{
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Blue light filter...",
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
                                 .value_labels = {"Red", "Coral", "Orange", "Brown", "Gold", "Olive", "Green", "Teal", "Cyan", "Blue", "Navy", "Purple", "Fuchsia", "Pink", "Graphite", "Custom"},
                                 .value = accent_listPosition(accent_color),
                                 .action = action_setAccentColor},
                             "The color of the selection, buttons\n"
                             "and menu icons, in the menus and the\n"
                             "RedOnion apps. Other themes keep\n"
                             "their own: only the RedOnion apps\n"
                             "(Search, Activity...) take it.\n"
                             "Custom: made in Custom color...");
}

// Look and feel > Custom color... (4.6.2): the Custom accent's colour,
// made with hue, saturation and brightness, and Balance (accent_custom.h).
// As Accent color, a change is saved at once and applied on leaving the
// page (accent_applyPending), and Accent color goes to Custom; the colour
// shows at once on what Tweaks draws in the accent (accent_preview).
#define ACCENT_CUSTOM_ROW_HUE 1
#define ACCENT_CUSTOM_ROW_SAT 2
#define ACCENT_CUSTOM_ROW_VAL 3

// The steps shown, after Balance moved the colour
static void accentCustom_syncRows(void)
{
    AccentCustom *c = accent_customColour();
    if (!_menu_accent_custom._created)
        return;
    _menu_accent_custom.items[ACCENT_CUSTOM_ROW_HUE].value = accentCustom_hueStep(c);
    _menu_accent_custom.items[ACCENT_CUSTOM_ROW_SAT].value = accentCustom_satStep(c);
    _menu_accent_custom.items[ACCENT_CUSTOM_ROW_VAL].value = accentCustom_valStep(c);
}

void look_previewForget(void); // look_preview.h, after this file

// The palette, and the colour to go back to when it is left with B: the
// last one saved
static AccentPalette accent_palette;
static uint32_t accent_paletteBack;

static void accentCustom_chosen(void)
{
    accent_paletteBack = accent_customColour()->rgb;
    char buf[8];
    snprintf(buf, sizeof(buf), "%06X", (unsigned int)accent_customColour()->rgb);
    config_setString("display/accentCustom", buf);
    config_setNumber("display/accentColor", ACCENT_CUSTOM_INDEX);
    // Accent color, where it is shown, on Custom
    List *pages[] = {&_menu_user_interface, &_menu_simple_look};
    for (size_t p = 0; p < sizeof(pages) / sizeof(pages[0]); p++) {
        if (!pages[p]->_created)
            continue;
        for (int i = 0; i < pages[p]->item_count; i++)
            if (pages[p]->items[i].action == action_setAccentColor)
                pages[p]->items[i].value = ACCENT_COUNT - 1;
    }
    accent_pending = true;
    accent_pending_page = menu_stack[menu_level];
    accent_preview(ACCENT_CUSTOM_INDEX);
    look_previewForget(); // Look's home screen in small: made again
    all_changed = true;
}

static void action_accentCustomHue(void *pt)
{
    accentCustom_setHueStep(accent_customColour(), ((ListItem *)pt)->value);
    accentCustom_chosen();
}

static void action_accentCustomSat(void *pt)
{
    accentCustom_setSatStep(accent_customColour(), ((ListItem *)pt)->value);
    accentCustom_chosen();
}

static void action_accentCustomVal(void *pt)
{
    accentCustom_setValStep(accent_customColour(), ((ListItem *)pt)->value);
    accentCustom_chosen();
}

static void action_accentCustomBalance(void *pt)
{
    (void)pt;
    accentCustom_balance(accent_customColour());
    accentCustom_syncRows();
    accentCustom_chosen();
}

static void formatter_accentCustomColour(void *pt, char *out_label)
{
    (void)pt;
    snprintf(out_label, STR_MAX, "#%06X", (unsigned int)accent_customColour()->rgb);
}

static void formatter_accentCustomHue(void *pt, char *out_label)
{
    snprintf(out_label, STR_MAX, "%d\xC2\xB0", ((ListItem *)pt)->value * 360 / ACCENT_HUE_STEPS);
}

static void formatter_accentCustomPercent(void *pt, char *out_label)
{
    snprintf(out_label, STR_MAX, "%d%%", ((ListItem *)pt)->value * 100 / ACCENT_SV_STEPS);
}

static void formatter_accentCustomReadability(void *pt, char *out_label)
{
    (void)pt;
    accentCustom_readability(accent_customColour()->rgb, out_label, STR_MAX);
}

// The colour's code written in the colour (its shade readable on the row)
static bool accentCustom_valueColour(void *self, SDL_Color usual, SDL_Color *out)
{
    (void)self;
    SDL_Color shades[3];
    if (!accent_paletteShades(ACCENT_CUSTOM_INDEX, shades))
        return false;
    *out = accentShade_readable(shades, usual);
    return true;
}

static void menu_accentFineTune(void)
{
    if (menu_level + 1 >= (int)(sizeof(menu_stack) / sizeof(menu_stack[0])))
        return;
    AccentCustom *c = accent_customColour();
    if (!_menu_accent_custom._created) {
        _menu_accent_custom = list_createWithTitle(6, LIST_SMALL, "Fine tune");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Color",
                                     .item_type = MULTIVALUE,
                                     .disable_arrows = true,
                                     .disable_a_btn = true,
                                     .value_formatter = formatter_accentCustomColour,
                                     .value_colour = accentCustom_valueColour},
                                 "The color being made. It shows at\n"
                                 "once on this page; the menus and\n"
                                 "apps take it when you leave it.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Hue",
                                     .item_type = MULTIVALUE,
                                     .value_max = ACCENT_HUE_STEPS - 1,
                                     .value = accentCustom_hueStep(c),
                                     .value_formatter = formatter_accentCustomHue,
                                     .action = action_accentCustomHue},
                                 "The color itself, around the color\n"
                                 "wheel: 0 red, 60 yellow, 120 green,\n"
                                 "180 cyan, 240 blue, 300 magenta.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Saturation",
                                     .item_type = MULTIVALUE,
                                     .value_max = ACCENT_SV_STEPS,
                                     .value = accentCustom_satStep(c),
                                     .value_formatter = formatter_accentCustomPercent,
                                     .action = action_accentCustomSat},
                                 "How strong the color is: 0% is grey.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Brightness",
                                     .item_type = MULTIVALUE,
                                     .value_max = ACCENT_SV_STEPS,
                                     .value = accentCustom_valStep(c),
                                     .value_formatter = formatter_accentCustomPercent,
                                     .action = action_accentCustomVal},
                                 "How light the color is: 0% is black.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Readability",
                                     .item_type = MULTIVALUE,
                                     .disable_arrows = true,
                                     .disable_a_btn = true,
                                     .value_formatter = formatter_accentCustomReadability},
                                 "White text on the color, as on the\n"
                                 "selected row: 4.5:1 or more reads\n"
                                 "well. Too light or Too dark: press\n"
                                 "Balance.");
        list_addItemWithInfoNote(&_menu_accent_custom,
                                 (ListItem){
                                     .label = "Balance",
                                     .action = action_accentCustomBalance},
                                 "Makes the color readable, keeping\n"
                                 "its hue: a light color gets darker,\n"
                                 "a very dark one lighter, as little\n"
                                 "as needed.");
    }
    else
        accentCustom_syncRows();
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

// A: the colour saved, and back to the page before, which applies it
// (accent_applyPending)
static void accentPalette_save(void)
{
    accentCustom_set(accent_customColour(), accentPal_saved(&accent_palette));
    accentCustom_syncRows();
    accentCustom_chosen();
    menu_stack[menu_level] = NULL;
    menu_level--;
}

// X: Fine tune, from the colour picked; nothing is saved until it is
// changed there
static void accentPalette_fineTune(void)
{
    accentCustom_set(accent_customColour(), accentPal_picked(&accent_palette));
    menu_accentFineTune();
}

// B on Fine tune: the palette again, on the colour made there; B on the
// palette: the last colour saved is the Custom one again.
static void accentPalette_onBack(void)
{
    if (isMenu(&_menu_accent_custom))
        accentPal_open(&accent_palette, accent_customColour()->rgb);
    else if (accentPalette_shown())
        accentCustom_set(accent_customColour(), accent_paletteBack);
}

static ListItem *item_accentCustom(List *l)
{
    return list_addItemWithInfoNote(l,
                                    (ListItem){
                                        .label = "Custom color...",
                                        .action = menu_accentCustom},
                                    "Make your own accent color: pick it\n"
                                    "from a palette, or set its hue,\n"
                                    "saturation and brightness.");
}

static ListItem *item_osdStyle(List *l)
{
    display_init(true);
    return list_addItemWithInfoNote(l,
                             (ListItem){
                                 .label = "Volume/brightness indicator",
                                 .item_type = MULTIVALUE,
                                 .value_max = 2,
                                 .value_labels = {"Bottom", "Top", "Edge bar"},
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

        item_resumeLastGame(&_menu_system_startup);
        list_addItemWithInfoNote(&_menu_system_startup,
                                 (ListItem){
                                     .label = "Open at startup",
                                     .item_type = MULTIVALUE,
                                     .value_max = 3,
                                     .value_labels = {"MainUI", "GameSwitcher", "RetroArch", "AdvanceMENU"},
                                     .value = settings.startup_application,
                                     .action = action_setStartupApplication},
                                 "What opens when the device starts:\n"
                                 "MainUI, the GameSwitcher, RetroArch or\n"
                                 "AdvanceMENU.");
        item_homeScreenTab(&_menu_system_startup);
    }
    menu_stack[++menu_level] = &_menu_system_startup;
    header_changed = true;
}

// System > Screen: the blue light filter and the volume/brightness
// indicator (in Look and feel before 4.6.1: screen, not theme).
void menu_systemDisplay(void *_)
{
    settings.blue_light_state = config_flag_get(".blfOn");
    all_changed = true;
    if (!_menu_system_display._created) {
        _menu_system_display = list_createWithTitle(4, LIST_SMALL, "Screen");
        item_blueLightFilter(&_menu_system_display);
        item_osdStyle(&_menu_system_display);
        list_addItemWithInfoNote(&_menu_system_display,
                                 (ListItem){
                                     .label = "Volume/brightness bar width",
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
                                     .label = "Volume bar color",
                                     .item_type = MULTIVALUE,
                                     // Silky RedOnion only, as the accent
                                     .disabled = !accent_themeIsSilky(),
                                     .value_max = 1,
                                     .value_labels = {"Onion", "Accent"},
                                     .value = config_flag_get(OSD_VOLUME_ONION_FLAG) ? 0 : 1,
                                     .action = action_setVolumeBarColor},
                                 "The volume on the indicator, panel\n"
                                 "or edge bar. Onion: green, orange\n"
                                 "from 80% and red from 90%.\n"
                                 "Accent: the accent color.");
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
        _menu_date_time = list_create(7, LIST_SMALL);
        strcpy(_menu_date_time.title, "Date and time");
        list_addItem(&_menu_date_time,
                     (ListItem){
                         .label = "[DATESTRING]",
                         .disabled = 1,
                         .action = NULL});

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
                                     .label = "Emulated time skip",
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

void menu_system(void *_)
{
    if (!_menu_system._created) {
        _menu_system = list_createWithTitle(7, LIST_SMALL, "System");
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Startup...",
                                     .action = menu_systemStartup},
                                 "What happens when the device starts:\n"
                                 "resume the last game, what opens first\n"
                                 "and the home screen tab.");
        item_dateTime(&_menu_system);
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Screen...",
                                     .description = "Blue light, volume indicator",
                                     .action = menu_systemDisplay},
                                 "The blue light filter and the\n"
                                 "indicator shown while you change the\n"
                                 "volume or brightness.");
        item_lowBatteryWarning(&_menu_system);
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Low battery: save and quit",
                                     .item_type = MULTIVALUE,
                                     .value_max = BATTERY_EXIT_LEVEL_COUNT - 1,
                                     .value_formatter = formatter_battExit,
                                     .value = battery_exitLevelIndex(settings.low_battery_autosave_at),
                                     .action = action_setLowBatteryAutoSave},
                                 "At this battery level the game is saved\n"
                                 "(RetroArch auto save state) and closed,\n"
                                 "then the console turns off. 10-20 %:\n"
                                 "stop early, with a clean save.");
        list_addItemWithInfoNote(&_menu_system,
                                 (ListItem){
                                     .label = "Battery saver",
                                     .item_type = TOGGLE,
                                     .value = (int)batterySaver_isOn(),
                                     .action = action_setBatterySaver},
                                 HAS_WIFI() ? "Uses less battery: lowers the brightness\n"
                                              "to 4 and turns Wi-Fi off (with the\n"
                                              "hotspot on, once it is turned off).\n\n"
                                              "Turn it off to get both back as they\n"
                                              "were. What you changed yourself in the\n"
                                              "meantime is kept."
                                            : "Uses less battery: lowers the brightness\n"
                                              "to 4.\n\n"
                                              "Turn it off to get it back as it was. A\n"
                                              "brightness you set yourself in the\n"
                                              "meantime is kept.");
        // Flip-specific: Lid close action
        if (DEVICE_ID == MIYOO285) {
            list_addItemWithInfoNote(&_menu_system,
                                     (ListItem){
                                         .label = "Lid close",
                                         .item_type = MULTIVALUE,
                                         .value_max = 2,
                                         .value_labels = {"Suspend", "Shutdown", "Nothing"},
                                         .value = settings.lid_close_action,
                                         .action = action_setLidCloseAction},
                                     "What happens when you close the lid.");
        }
    }
    menu_stack[++menu_level] = &_menu_system;
    header_changed = true;
}

void menu_buttonActionMainUIMenu(void *_)
{
    if (!_menu_button_action_mainui_menu._created) {
        _menu_button_action_mainui_menu = list_create(3, LIST_SMALL);
        strcpy(_menu_button_action_mainui_menu.title, "MENU in MainUI");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Short press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = BUTTON_MAINUI_LABELS,
                                     .value = settings.mainui_single_press,
                                     .action_id = 0,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a short press of\n"
                                 "MENU in MainUI (menus and game lists).");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Long press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = BUTTON_MAINUI_LABELS,
                                     .value = settings.mainui_long_press,
                                     .action_id = 1,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a long press of\n"
                                 "MENU in MainUI (menus and game lists).");
        list_addItemWithInfoNote(&_menu_button_action_mainui_menu,
                                 (ListItem){
                                     .label = "Double press",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = BUTTON_MAINUI_LABELS,
                                     .value = settings.mainui_double_press,
                                     .action_id = 2,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a double press of\n"
                                 "MENU in MainUI (menus and game lists).");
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
                                     .value_labels = BUTTON_INGAME_LABELS,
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
                                     .value_labels = BUTTON_INGAME_LABELS,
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
                                     .value_labels = BUTTON_INGAME_LABELS,
                                     .value = settings.ingame_double_press,
                                     .action_id = 5,
                                     .action = action_setMenuButtonKeymap},
                                 "Set the action for a double press of\n"
                                 "MENU while playing.");
    }
    menu_stack[++menu_level] = &_menu_button_action_ingame_menu;
    header_changed = true;
}

void menu_buttonAction(void *_)
{
    if (!_menu_button_action._created) {
        _menu_button_action = list_createWithTitle(12, LIST_SMALL, "Buttons");
        item_menuInGame(&_menu_button_action);
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "MENU in MainUI...",
                                     .action = menu_buttonActionMainUIMenu},
                                 "What MENU does in MainUI, for a short,\n"
                                 "long or double press: the SELECT menu,\n"
                                 "the GameSwitcher, or Resume game (the\n"
                                 "last game played, where you left off).");

        getInstalledApps(true);
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "X in MainUI",
                                     .item_type = MULTIVALUE,
                                     .value_max = installed_apps_count + NUM_TOOLS + MAINUI_SHORTCUT_EXTRA_COUNT,
                                     .value = value_appShortcut(0),
                                     .value_formatter = formatter_appShortcut,
                                     .action_id = 0,
                                     .action = action_setAppShortcut},
                                 "Set the X button action in MainUI:\n"
                                 "an app, a tool, GLO (the game's options),\n"
                                 "Toggle favorite (add or remove the game\n"
                                 "from Favorites) or Disabled (no action).");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Y in MainUI",
                                     .item_type = MULTIVALUE,
                                     .value_max = installed_apps_count + NUM_TOOLS + MAINUI_SHORTCUT_EXTRA_COUNT,
                                     .value = value_appShortcut(1),
                                     .value_formatter = formatter_appShortcut,
                                     .action_id = 1,
                                     .action = action_setAppShortcut},
                                 "Set the Y button action in MainUI:\n"
                                 "an app, a tool, GLO (the game's options),\n"
                                 "Toggle favorite (add or remove the game\n"
                                 "from Favorites) or Disabled (no action).");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "POWER (short press)",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Standby", "Shutdown"},
                                     .value = (int)settings.disable_standby,
                                     .action = action_setDisableStandby},
                                 "A short press of POWER: Standby (sleep)\n"
                                 "or Shutdown.");
        if (DEVICE_ID == MIYOO283) {
            list_addItemWithInfoNote(&_menu_button_action,
                                     (ListItem){
                                         .label = "Brightness keys",
                                         .item_type = MULTIVALUE,
                                         .value_max = 1,
                                         .value_labels = {"SELECT+R2/L2",
                                                          "MENU+UP/DOWN"},
                                         .value = config_flag_get(".altBrightness"),
                                         .action = action_setAltBrightness},
                                     "The shortcut that changes the\n"
                                     "brightness: SELECT+R2/L2 or\n"
                                     "MENU+UP/DOWN.");
        }
        // with Vibrate on MENU: the two vibration rows together
        item_vibrationStrength(&_menu_button_action);
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Vibrate on MENU",
                                     .item_type = TOGGLE,
                                     .value = (int)settings.menu_button_haptics,
                                     .action = action_setMenuButtonHaptics},
                                 "Vibrate when MENU is pressed once or\n"
                                 "twice (its shortcuts).");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Swap L/L2 and R/R2",
                                     .item_type = TOGGLE,
                                     .value = value_getSwapTriggers(),
                                     .action = action_advancedSetSwapTriggers},
                                 "Swap the function of L<>L2 and R<>R2\n"
                                 "(only affects in-game actions).");
        list_addItemWithInfoNote(&_menu_button_action,
                                 (ListItem){
                                     .label = "Swap A/B in menus",
                                     .item_type = TOGGLE,
                                     .value = config_flag_get(".swapab"),
                                     .action = action_setSwapAB},
                                 "B confirms and A goes back in MainUI,\n"
                                 "GameSwitcher, Tweaks and RedOnion's\n"
                                 "apps. Games keep their buttons. Takes\n"
                                 "effect when each one starts again\n"
                                 "(Tweaks: the next time it is opened).");
        // Held-button repeat is MainUI's, everywhere in it: here with the
        // other buttons, not under Game lists (4.5.1, Amiga500).
        list_addItemWithInfoNote(
            &_menu_button_action,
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
            &_menu_button_action,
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

void menu_themeOverrides(void *_)
{
    if (!_menu_theme_overrides._created) {
        _menu_theme_overrides = list_create(7, LIST_SMALL);
        strcpy(_menu_theme_overrides.title, "Theme tweaks");
        list_addItemWithInfoNote(&_menu_theme_overrides,
                                 (ListItem){
                                     .label = "Battery percentage...",
                                     .action = menu_batteryPercentage},
                                 "Show or hide the battery percentage, its\n"
                                 "font, size and place. Theme: as the\n"
                                 "theme sets it.");
        list_addItemWithInfoNote(&_menu_theme_overrides,
                                 (ListItem){
                                     .label = "Mute background music",
                                     .item_type = TOGGLE,
                                     .value = settings.bgm_mute,
                                     .action = action_toggleBackgroundMusic},
                                 "Mute the theme's background music.");
        list_addItemWithInfoNote(&_menu_theme_overrides,
                                 (ListItem){
                                     .label = "Hide icon labels",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_hideLabelsIcons(),
                                     .action = action_hideLabelsIcons},
                                 "Hide the labels under the main menu icons.");
        list_addItemWithInfoNote(&_menu_theme_overrides,
                                 (ListItem){
                                     .label = "Hide button hints",
                                     .item_type = MULTIVALUE,
                                     .value_max = 2,
                                     .value_labels = THEME_TOGGLE_LABELS,
                                     .value = value_hideLabelsHints(),
                                     .action = action_hideLabelsHints},
                                 "Hide the button hints at the bottom of\n"
                                 "the screen.");
        // list_addItem(&_menu_theme_overrides, (ListItem){
        // 	.label = "[Title] Font size", .item_type = MULTIVALUE,
        // .value_max = num_font_sizes, .value_formatter = formatter_fontSize
        // });
        // list_addItem(&_menu_theme_overrides, (ListItem){
        // 	.label = "[List] Font size", .item_type = MULTIVALUE, .value_max
        // = num_font_sizes, .value_formatter = formatter_fontSize
        // });
        // list_addItem(&_menu_theme_overrides, (ListItem){
        // 	.label = "[Hint] Font size", .item_type = MULTIVALUE, .value_max
        // = num_font_sizes, .value_formatter = formatter_fontSize
        // });
    }
    menu_stack[++menu_level] = &_menu_theme_overrides;
    header_changed = true;
}

void menu_blueLight(void *_)
{
    bool schedule_show = (HAS_WIFI() || settings.rtc_available || settings.blue_light_schedule);
    bool schedule_disable = (!settings.rtc_available && !network_state.ntp && !settings.blue_light_schedule);
    if (!_menu_user_blue_light._created) {
        network_loadState();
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

void menu_lookAndFeel(void *_)
{
    if (!_menu_user_interface._created) {
        _menu_user_interface = list_createWithTitle(10, LIST_SMALL, "Look and feel");
        // The accent colour first: the look's most visible choice (4.5.1,
        // Amiga500).
        item_accentColor(&_menu_user_interface);
        item_accentCustom(&_menu_user_interface);
        item_themeStyle(&_menu_user_interface);
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Theme tweaks...",
                                     .action = menu_themeOverrides},
                                 "Change parts of the theme without\n"
                                 "editing it: the battery percentage,\n"
                                 "background music, icon labels and button\n"
                                 "hints.");
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Icons...",
                                     .action = menu_icons},
                                 "Console, app and expert icons: apply an\n"
                                 "icon pack (from Icons or a theme), or\n"
                                 "change one icon at a time.");
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Loading/saving screen",
                                     .item_type = MULTIVALUE,
                                     .value_max = 4,
                                     .value_labels = {"Screenshot + message", "Screenshot only", "Black", "Message only", "None"},
                                     .value = settings.launch_screen,
                                     .action = action_setLaunchScreen},
                                 "Shown while a game starts or saves:\n"
                                 "the game screenshot with the message,\n"
                                 "the screenshot alone, black, the\n"
                                 "message on the theme's full screen,\n"
                                 "or None: the screen stays as it was.");
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Button hints at the bottom",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Classic", "B A, page left"},
                                     .value = settings.mainui_footer_alt,
                                     .action = action_setFooterLayout},
                                 "Bottom bar of the menus, lists and\n"
                                 "Tweaks: Classic, as stock, or the page\n"
                                 "number on the left and the hints in\n"
                                 "button order, B then A. GameSwitcher:\n"
                                 "only with themes that have the B A bar\n"
                                 "(Silky RedOnion).");
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Long SELECT menu labels",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"Shorten with ...", "Cut"},
                                     .value = settings.mainui_menu_no_ellipsis,
                                     .action = action_setLongMenuLabels},
                                 "SELECT menu labels too long for the\n"
                                 "theme: shortened with ... or cut at\n"
                                 "the edge. Silky RedOnion fits them all.");
        // Tweaks' own look last, after the theme's
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "SELECT INFO in the footer",
                                     .item_type = TOGGLE,
                                     .value = !config_flag_get(".tweaksInfoHintOff"),
                                     .action = action_setInfoHint},
                                 "SELECT INFO at the bottom on rows\n"
                                 "with a note, here, in the game menu\n"
                                 "(GLO) and Kids Mode. Off: SELECT\n"
                                 "still opens it.");
        list_addItemWithInfoNote(&_menu_user_interface,
                                 (ListItem){
                                     .label = "Notes under the list",
                                     .item_type = TOGGLE,
                                     .value = !config_flag_get(".tweaksNoteBoxOff"),
                                     .action = action_setNoteBox},
                                 "A box under Tweaks' lists with the\n"
                                 "selected option's note. Off: larger\n"
                                 "rows; SELECT shows the note.");
    }
    menu_stack[++menu_level] = &_menu_user_interface;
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
                                 "button hints back to the theme's own\n"
                                 "settings.");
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
        _menu_advanced = list_createWithTitle(7, LIST_SMALL, "Advanced");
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
                                     .label = "CPU speed keys (SELECT+START+L/R)",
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
                                     .action = menu_diagnostics},
                                 "Logging, and scripts that check or fix\n"
                                 "common problems: network check, log\n"
                                 "export and more.");
        if (exists(RESET_CONFIGS_PAK)) {
            list_addItemWithInfoNote(&_menu_advanced,
                                     (ListItem){
                                         .label = "Reset settings...",
                                         .action = menu_resetSettings},
                                     "Put settings back to their defaults:\n"
                                     "Tweaks, theme tweaks, MainUI, RetroArch,\n"
                                     "AdvanceMENU, or all of them. Games and\n"
                                     "saves are kept.");
        }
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
                                     .value_labels = {"High quality", "Native fast", "Balanced", "Performance"},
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
                                     .value_labels = {"Auto", "10 fps", "15 fps", "20 fps", "25 fps", "30 fps"},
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
                                     .label = "Make game list for short-name ROMs",
                                     .action = tool_buildShortRomGameList},
                                 "For arcade games with short file names\n"
                                 "(e.g. sf2.zip): shows their real names\n"
                                 "in the game list and sorts them by\n"
                                 "those.");
        list_addItemWithInfoNote(&_menu_tools,
                                 (ListItem){
                                     .label = "Make miyoogamelist with digest names",
                                     .action = tool_generateMiyoogamelists},
                                 "Use this tool to clean your game names\n"
                                 "without having to rename the ROM files\n"
                                 "(removes brackets, rankings, and much more).\n"
                                 "This generates a 'miyoogamelist.xml' file\n"
                                 "which comes with some limitations, such\n"
                                 "as no subfolder support.");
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
                                     .label = "Restore removed games",
                                     .action = tool_restorePlayActivity},
                                 "Games removed from the Activity\n"
                                 "Tracker (X there) come back in its\n"
                                 "list, with all their play time.");
    }
    menu_stack[++menu_level] = &_menu_tools;
    header_changed = true;
}

void *_get_menu_icon(const char *name)
{
    char path[STR_MAX * 2] = {0};
    const char *config_path = "/mnt/SDCARD/App/Tweaks/config.json";

    if (is_file(config_path)) {
        cJSON *config = json_load(config_path);
        char icon_path[STR_MAX];
        if (json_getString(config, "icon", icon_path))
            snprintf(path, STR_MAX * 2 - 1, "%s/%s.png", dirname(icon_path),
                     name);
    }

    if (!is_file(path))
        snprintf(path, STR_MAX * 2 - 1, "res/%s.png", name);

    return (void *)IMG_Load(path);
}

// Unified look: the main menu's small line icons (res/line/<name>.png, 24
// px); the icon pack's picture when one is missing.
void *_get_menu_line_icon(const char *line_name, const char *fallback)
{
    char path[STR_MAX];
    snprintf(path, STR_MAX - 1, "res/line/%s.png", line_name);
    if (is_file(path))
        return (void *)IMG_Load(path);
    return _get_menu_icon(fallback);
}

// Tweaks > Game lists: everything about Games, Favorites, Recents, Search
// and Game Info.
void menu_gameListsMenu(void *_)
{
    (void)_;
    if (!_menu_game_lists._created) {
        _menu_game_lists = list_createWithTitle(7, LIST_SMALL, "Game lists");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Layout...", .action = menu_gameListsLayout},
                                 "Rows per page, font size, sorting and\n"
                                 "the favorite star in game lists.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Scrolling...", .action = menu_gameListsScrolling},
                                 "How long game names scroll: when they\n"
                                 "start, how and how fast.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Previews...", .action = menu_gameListsPreviews},
                                 "Video preview, covers and their look\n"
                                 "in the lists.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Game Info text...", .action = menu_gameInfoText},
                                 "How the Game Info description scrolls\n"
                                 "and the size of its text.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "List menus...", .action = menu_listMenus},
                                 "Which actions the SELECT menus of Games,\n"
                                 "Favorites, Recents and Search show, and\n"
                                 "what GLO (the game's options) shows.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Game Info menu...", .action = menu_gameInfoMenu},
                                 "What the Game Info menu (SELECT in Game\n"
                                 "Info) shows: gallery, Saved Games, maps,\n"
                                 "walkthrough, manual.");
        list_addItemWithInfoNote(&_menu_game_lists,
                                 (ListItem){.label = "Saved Games...", .action = menu_savedGames},
                                 "Shortcut, auto save, pictures, and what\n"
                                 "playing an older save does to the last\n"
                                 "auto save.");
        savedgames_update_enabled();
    }
    menu_stack[++menu_level] = &_menu_game_lists;
    header_changed = true;
}

// X, the "All settings" tile or "Simple settings...": the other page is
// made after the key is handled (tweaks.c), not from inside the row's
// action, whose list is freed by the change.
static bool root_switch_pending = false;

static void action_switchRoot(void *_)
{
    (void)_;
    root_switch_pending = true;
}

void menu_simpleLook(void *_)
{
    if (!_menu_simple_look._created) {
        _menu_simple_look = list_createWithTitle(2, LIST_SMALL, "Look");
        item_accentColor(&_menu_simple_look);
        item_themeStyle(&_menu_simple_look);
    }
    menu_stack[++menu_level] = &_menu_simple_look;
    header_changed = true;
}

void menu_simpleHome(void *_)
{
    if (!_menu_simple_home._created) {
        _menu_simple_home = list_createWithTitle(2, LIST_SMALL, "Home");
        item_gamesTabView(&_menu_simple_home);
        item_homeScreenTab(&_menu_simple_home);
    }
    menu_stack[++menu_level] = &_menu_simple_home;
    header_changed = true;
}

void menu_simplePlay(void *_)
{
    if (!_menu_simple_play._created) {
        _menu_simple_play = list_createWithTitle(3, LIST_SMALL, "Play");
        item_resumeLastGame(&_menu_simple_play);
        item_menuInGame(&_menu_simple_play);
        item_vibrationStrength(&_menu_simple_play);
    }
    menu_stack[++menu_level] = &_menu_simple_play;
    header_changed = true;
}

void menu_simpleScreen(void *_)
{
    // as Look and feel does before its Blue light filter row
    settings.blue_light_state = config_flag_get(".blfOn");
    all_changed = true;
    if (!_menu_simple_screen._created) {
        _menu_simple_screen = list_createWithTitle(2, LIST_SMALL, "Screen");
        item_blueLightFilter(&_menu_simple_screen);
        item_osdStyle(&_menu_simple_screen);
    }
    menu_stack[++menu_level] = &_menu_simple_screen;
    header_changed = true;
}

void menu_simpleSystem(void *_)
{
    if (!_menu_simple_system._created) {
        _menu_simple_system = list_createWithTitle(2, LIST_SMALL, "System");
        item_lowBatteryWarning(&_menu_simple_system);
        item_dateTime(&_menu_simple_system);
    }
    menu_stack[++menu_level] = &_menu_simple_system;
    header_changed = true;
}

static void *_get_tile_icon(const char *name)
{
    char path[STR_MAX];
    snprintf(path, STR_MAX - 1, "res/tile/%s.png", name);
    return is_file(path) ? (void *)IMG_Load(path) : NULL;
}

void menu_tiles(void)
{
    if (!_menu_tiles._created) {
        _menu_tiles = list_createWithTitle(6, LIST_SMALL, "Tweaks");
        list_addItem(&_menu_tiles, (ListItem){.label = "Look", .description = "Accent, theme style", .action = menu_simpleLook, .icon_ptr = _get_tile_icon("look")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Home", .description = "Views, start tab", .action = menu_simpleHome, .icon_ptr = _get_tile_icon("home")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Play", .description = "Resume, MENU", .action = menu_simplePlay, .icon_ptr = _get_tile_icon("play")});
        list_addItem(&_menu_tiles, (ListItem){.label = "Screen", .description = "Blue light, volume", .action = menu_simpleScreen, .icon_ptr = _get_tile_icon("screen")});
        list_addItem(&_menu_tiles, (ListItem){.label = "System", .description = "Battery, date, time", .action = menu_simpleSystem, .icon_ptr = _get_tile_icon("system")});
        list_addItem(&_menu_tiles, (ListItem){.label = "All settings", .description = "Every option", .action = action_switchRoot, .icon_ptr = _get_tile_icon("all")});
    }
    menu_level = 0;
    menu_stack[0] = &_menu_tiles;
    header_changed = true;
}

// ---- All settings > Search settings... (settings_search.h)

// The pages a found row is on, opened one after the other from All
// settings as their rows do
static void (*const search_page_open[SEARCH_PAGE_COUNT])(void *) = {
    [SEARCH_PAGE_HOME] = menu_homeScreen,
    [SEARCH_PAGE_TABS] = menu_mainMenuItems,
    [SEARCH_PAGE_MANAGE_APPS] = menu_manageApps,
    [SEARCH_PAGE_CONSOLE_PAGE] = menu_consolePage,
    [SEARCH_PAGE_CAROUSEL_LOOK] = menu_carouselLook,
    [SEARCH_PAGE_CAROUSEL_MOVE] = menu_carouselMovement,
    [SEARCH_PAGE_SELECT_MENU] = menu_mainContextItems,
    [SEARCH_PAGE_GAME_LISTS] = menu_gameListsMenu,
    [SEARCH_PAGE_GL_LAYOUT] = menu_gameListsLayout,
    [SEARCH_PAGE_GL_SCROLLING] = menu_gameListsScrolling,
    [SEARCH_PAGE_GL_PREVIEWS] = menu_gameListsPreviews,
    [SEARCH_PAGE_GAME_INFO_TEXT] = menu_gameInfoText,
    [SEARCH_PAGE_COVER_LOOK] = menu_coverLook,
    [SEARCH_PAGE_LIST_MENUS] = menu_listMenus,
    [SEARCH_PAGE_GAME_INFO_MENU] = menu_gameInfoMenu,
    [SEARCH_PAGE_SAVED_GAMES] = menu_savedGames,
    [SEARCH_PAGE_BUTTONS] = menu_buttonAction,
    [SEARCH_PAGE_LOOK] = menu_lookAndFeel,
    [SEARCH_PAGE_THEME_TWEAKS] = menu_themeOverrides,
    [SEARCH_PAGE_ICONS] = menu_icons,
    [SEARCH_PAGE_SYSTEM] = menu_system,
    [SEARCH_PAGE_STARTUP] = menu_systemStartup,
    [SEARCH_PAGE_DATE_TIME] = menu_datetime,
    [SEARCH_PAGE_SCREEN] = menu_systemDisplay,
    [SEARCH_PAGE_BLUE_LIGHT] = menu_blueLight,
    [SEARCH_PAGE_NETWORK] = menu_network,
    [SEARCH_PAGE_TOOLS] = menu_tools,
    [SEARCH_PAGE_SCREEN_RECORDER] = menu_screen_recorder,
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
    case SEARCH_NEEDS_RESET: // as menu_advanced
        return exists(RESET_CONFIGS_PAK);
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

// The results page for these words, over All settings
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
// results shown. Cancelled, or nothing typed: All settings.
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
    if (menu_level != 0 || menu_stack[0] != &_menu_main)
        return; // the search is a row of All settings
    if (search_keyboardResult(text, query, sizeof(query)) && search_hasWords(query))
        search_showResults(query);
}

// A result chosen: its pages opened from All settings, on its row. B then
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
        // rows (it activated "Search settings..." again: the keyboard,
        // then freed lists read, review), and B comes back to it.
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

bool tweaks_onTiles(void)
{
    return menu_stack[menu_level] == &_menu_tiles;
}

void menu_main(void)
{
    if (!_menu_main._created) {
        _menu_main = list_createWithTitle(10, LIST_SMALL, "Tweaks");
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Search settings...",
                         .description = "Find any option",
                         .action = menu_search,
                         .icon_ptr = _get_menu_line_icon("search", "tweaks_tools")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Home screen",
                         .description = "Tabs, consoles, SELECT menu",
                         .action = menu_homeScreen,
                         .icon_ptr = _get_menu_line_icon("home", "tweaks_user_interface")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Game lists",
                         .description = "Layout, scrolling, previews, menus",
                         .action = menu_gameListsMenu,
                         .icon_ptr = _get_menu_line_icon("game_lists", "tweaks_icons")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Buttons",
                         .description = "MENU, X, Y, POWER, vibration",
                         .action = menu_buttonAction,
                         .icon_ptr = _get_menu_line_icon("buttons", "tweaks_menu_button")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Look and feel",
                         .description = "Theme, icons, hints",
                         .action = menu_lookAndFeel,
                         .icon_ptr = _get_menu_line_icon("look_and_feel", "tweaks_user_interface")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "System",
                         .description = "Startup, time, battery, screen",
                         .action = menu_system,
                         .icon_ptr = _get_menu_line_icon("system", "tweaks_system")});
        if (IS_MIYOO_PLUS_OR_FLIP()) {
            list_addItem(&_menu_main,
                         (ListItem){
                             .label = "Network",
                             .description = "Wi-Fi, file sharing, SSH, FTP",
                             .action = menu_network,
                             .icon_ptr = _get_menu_line_icon("network", "tweaks_network")});
        }
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Tools",
                         .description = "CUE, M3U, game lists, recorder",
                         .action = menu_tools,
                         .icon_ptr = _get_menu_line_icon("tools", "tweaks_tools")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Advanced",
                         .description = "Screen, fast forward, reset",
                         .action = menu_advanced,
                         .icon_ptr = _get_menu_line_icon("advanced", "tweaks_advanced")});
        list_addItem(&_menu_main,
                     (ListItem){
                         .label = "Simple settings...",
                         .description = "The short page",
                         .action = action_switchRoot,
                         .icon_ptr = _get_menu_line_icon("simple", "tweaks_user_interface")});
    }
    menu_level = 0;
    menu_stack[0] = &_menu_main;
    header_changed = true;
}

// The page Tweaks opens on: the last one used (simple_mode.h)
static TweaksRoot tweaks_root;

void menu_root(void)
{
    if (tweaksRoot_all(&tweaks_root, config_flag_get(TWEAKS_ALL_SETTINGS_FLAG)))
        menu_main();
    else
        menu_tiles();
}

// From the tiles to every option or back. Every list is made again: a row
// on both pages shows the value set on the other.
void menu_switchRoot(void)
{
    root_switch_pending = false;
    config_flag_set(TWEAKS_ALL_SETTINGS_FLAG,
                    tweaksRoot_switch(&tweaks_root, config_flag_get(TWEAKS_ALL_SETTINGS_FLAG)));
    // Advanced > Volume's row goes with its list: a volume key wrote
    // into the freed one (tweaks_followKeymon, review)
    _tweaks_volume_item = NULL;
    menu_free_all();
    ui_tintedForget(); // the icons were freed with the lists
    menu_root();
    all_changed = true;
}

void menu_resetAll(void)
{
    int current_state[10][2];
    int current_level = menu_level;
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
    menu_free_all();
    ui_tintedForget(); // the icons were freed with the lists
    menu_root();
    search_replaying = true; // the results page, if on the path
    for (int i = 0; i <= current_level; i++) {
        menu_stack[i]->active_pos = current_state[i][0];
        menu_stack[i]->scroll_pos = current_state[i][1];
        if (i < current_level)
            list_activateItem(menu_stack[i]);
    }
    search_replaying = false;
    reset_menus = false;
}

#endif
