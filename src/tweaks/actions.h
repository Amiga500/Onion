#ifndef TWEAKS_ACTIONS_H__
#define TWEAKS_ACTIONS_H__

#include "components/list.h"
#include "./formatters_basic.h"
#include "system/axp.h"
#include "system/osd.h"
#include "system/rumble.h"
#include "system/settings.h"
#include "theme/render/footer.h"
#include "theme/resources.h"
#include "theme/sound.h"
#include "utils/apps.h"
#include "utils/config.h"
#include "utils/file.h"
#include "utils/msleep.h"
#ifdef PLATFORM_MIYOOMINI
#include "shmvar/shmvar.h"
#endif

#include "./accent_shade.h"
#include "./accent_custom.h"
#include "./look_parts.h"
#include "./mainui_clock.h"
#include "./accent_palette.h"
#include "./appstate.h"
#include "system/battery_saver.h"
#include "./osd_follow.h"
#include "./diags.h"
#include "./reset.h"
#include "./simple_mode.h"
#include "./values.h"
#include "./volume_item.h"

void action_setAppShortcut(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int value = item->value;
    char *sett_pt = item->action_id == 0 ? settings.mainui_button_x
                                         : settings.mainui_button_y;
    InstalledApp *apps = getInstalledApps(true);

    memset(sett_pt, 0, JSON_STRING_LEN * sizeof(char));

    if (value == 0)
        return;

    value -= 1;

    if (value < installed_apps_count) {
        strcpy(sett_pt, "app:");
        strncat(sett_pt, apps[value].dirName, JSON_STRING_LEN - 5);
        return;
    }

    value -= installed_apps_count;

    if (value < NUM_TOOLS) {
        strcpy(sett_pt, "tool:");
        strncat(sett_pt, tools_short_names[value], JSON_STRING_LEN - 6);
        return;
    }

    value -= NUM_TOOLS;

    if (value < MAINUI_SHORTCUT_EXTRA_COUNT)
        strcpy(sett_pt, mainui_shortcut_extra_values[value]);
}

// The volume as it is now. Tweaks' settings.volume is the one saved when it
// started, and keymon saves a change a little later: a volume changed
// since then (in Tweaks, or just before) showed the preview at the old
// level, which jumped to the real one at the first volume key (Amiga500).
// keymon keeps the live value in shared memory.
// Attached once (read every frame by tweaks_followKeymon); UninitKeyShm
// only detaches (shmdt), the memory stays keymon's.
#ifdef PLATFORM_MIYOOMINI
static KeyShmInfo shm;
static int _tweaks_shm_state = 0; // 0 not tried, 1 attached, -1 failed

static bool _tweaks_shm(void)
{
    if (_tweaks_shm_state == 0) {
        InitKeyShm(&shm);
        _tweaks_shm_state = shm.addr != NULL && shm.addr != (void *)-1 ? 1 : -1;
    }
    return _tweaks_shm_state == 1;
}
#endif

static int tweaks_volumeNow(void)
{
#ifdef PLATFORM_MIYOOMINI
    if (_tweaks_shm()) {
        int volume = GetKeyShm(&shm, MONITOR_VOLUME);
        if (volume >= 0 && volume <= 20)
            return volume;
    }
#endif
    return settings.volume;
}

static int tweaks_brightnessNow(void)
{
#ifdef PLATFORM_MIYOOMINI
    if (_tweaks_shm())
        return GetKeyShm(&shm, MONITOR_BRIGHTNESS);
#endif
    return settings.brightness;
}

// Advanced > Volume's row (volume_item.h), once the Advanced menu is made
static ListItem *_tweaks_volume_item = NULL;

// Once a frame (osd_follow.h): a volume or brightness key stops Tweaks'
// own bar preview at once, and once keymon's bar is gone the whole screen
// is drawn again (true), over the old preview keymon put back.
static bool tweaks_followKeymon(uint32_t now)
{
    static OsdFollow follow;
    switch (osdFollow_update(&follow, tweaks_volumeNow(), tweaks_brightnessNow(), now)) {
    case OSD_FOLLOW_CHANGED:
        osd_hideBar();
        // the Volume row follows the volume keys
        if (_tweaks_volume_item != NULL)
            _tweaks_volume_item->value = tweaks_volumeNow();
        return false;
    case OSD_FOLLOW_REDRAW:
        return true;
    default:
        return false;
    }
}

// The width is the edge bar's: Tweaks shows the indicator chosen for a
// moment as a game shows it, then goes back to the menus' state.
void action_meterWidth(void *pt)
{
    config_setNumber("display/meterWidth", ((ListItem *)pt)->value);
    osd_hideBar();
    osd_setState(MODE_GAME);
    osd_showBrightnessBar(settings.brightness);
    osd_setState(MODE_UNKNOWN);
}

// Volume bar color: 0 Onion's (green, orange from 80 %, red from 90 %),
// 1 the accent; the panel's and the edge bar's. Shown for a moment on the
// indicator chosen in Volume/brightness indicator (Amiga500).
void action_setVolumeBarColor(void *pt)
{
    config_flag_set(OSD_VOLUME_ONION_FLAG, ((ListItem *)pt)->value == 0);
    osd_hideBar();
    osd_showVolumeBar(tweaks_volumeNow(), settings.mute);
}

// Outside a game: 0 the panel at the bottom, 1 at the top (in a game the
// edge bar), 2 the edge bar everywhere. Read by keymon each time the
// indicator appears, so it changes at once.
int value_osdStyle(void)
{
    if (config_flag_get(OSD_EDGE_BAR_FLAG))
        return 2;
    return config_flag_get(OSD_PANEL_TOP_FLAG) ? 1 : 0;
}

void action_setOsdStyle(void *pt)
{
    int value = ((ListItem *)pt)->value;
    osd_hideBar();
    config_flag_set(OSD_PANEL_TOP_FLAG, value == 1);
    config_flag_set(OSD_EDGE_BAR_FLAG, value == 2);
    // Shown with the volume, in its colour (the accent in the panel): the
    // brightness, white, did not show the look (Amiga500)
    osd_showVolumeBar(tweaks_volumeNow(), settings.mute);
    // The bar width is greyed out unless Edge bar (menus.h)
    reset_menus = true;
    all_changed = true;
}

void action_blueLight(void *pt)
{
    blf_changing = true;

    if (settings.blue_light_state || exists("/tmp/.blfOn")) {
        system("/mnt/SDCARD/.tmp_update/script/blue_light.sh set_default &");
        remove("/tmp/.blfOn");
    }
    else {
        system("/mnt/SDCARD/.tmp_update/script/blue_light.sh enable &");
    }

    settings.blue_light_state = ((ListItem *)pt)->value;
    config_flag_set(".blfOn", ((ListItem *)pt)->value);
    reset_menus = true;
    all_changed = true;
}

void action_blueLightLevel(void *pt)
{
    if (settings.blue_light_state) {
        blf_changing = true;
        reset_menus = true;
    }

    ListItem *item = (ListItem *)pt;

    settings.blue_light_level = item->value;
    config_setNumber("display/blueLightLevel", item->value);

    if (settings.blue_light_state || exists("/tmp/.blfOn")) {
        system("/mnt/SDCARD/.tmp_update/script/blue_light.sh set_intensity &");
    }
}

void action_blueLightSchedule(void *pt)
{
    blf_changing = true;
    reset_menus = true;

    ListItem *item = (ListItem *)pt;
    settings.blue_light_schedule = ((ListItem *)pt)->value;
    config_flag_set(".blf", settings.blue_light_schedule);

    if (item->value == 0) {
        system("/mnt/SDCARD/.tmp_update/script/blue_light.sh set_default &");
        settings.blue_light_state = 0;
        remove("/tmp/.blfOn");
    }
    else {
        system("/mnt/SDCARD/.tmp_update/script/blue_light.sh check &"); // check if we're within the time values and start now
        remove("/tmp/.blfIgnoreSchedule");
    }

    reset_menus = true;
    all_changed = true;
}

void action_blueLightTimeOn(void *pt)
{
    char time_str[10];
    formatter_Time(pt, time_str);
    strcpy(settings.blue_light_time, time_str);
    config_setString("display/blueLightTime", time_str);
}

void action_blueLightTimeOff(void *pt)
{
    char time_str[10];
    formatter_Time(pt, time_str);
    strcpy(settings.blue_light_time_off, time_str);
    config_setString("display/blueLightTimeOff", time_str);
}

void action_setStartupAutoResume(void *pt)
{
    settings.startup_auto_resume = ((ListItem *)pt)->value == 1;
}

void action_setStartupApplication(void *pt)
{
    settings.startup_application = ((ListItem *)pt)->value;
}

void action_setVibration(void *pt)
{
    sound_change();
    skip_next_change = true;
    settings.vibration = ((ListItem *)pt)->value;
    short_pulse();
}

void action_setBatterySaverAt(void *pt);

// "Battery saver at" stays above "Save and quit at": raised with it
void action_setLowBatteryAutoSave(void *pt)
{
    settings.low_battery_autosave_at = battery_exitLevelPercent(((ListItem *)pt)->value);
    settings.battery_saver_at = batterySaver_level(settings.battery_saver_at, settings.low_battery_autosave_at);
    for (int i = 0; i < _menu_battery_power.item_count; i++)
        if (_menu_battery_power.items[i].action == action_setBatterySaverAt)
            _menu_battery_power.items[i].value = battery_saverLevelIndex(settings.battery_saver_at);
}

// A level at or under "Save and quit at" is stepped over
void action_setBatterySaverAt(void *pt)
{
    ListItem *item = (ListItem *)pt;
    item->value = battery_saverLevelStep(battery_saverLevelIndex(settings.battery_saver_at), item->value,
                                         settings.low_battery_autosave_at);
    settings.battery_saver_at = battery_saverLevelPercent(item->value);
}

// Tweaks > System > Battery saver (system/battery_saver.h). The brightness changes
// on the screen at once. Wi-Fi goes off, or back on, when Tweaks is closed:
// the network check that follows a change in the Network menu does it.
void action_setBatterySaver(void *pt)
{
#ifdef PLATFORM_MIYOOMINI
    // A brightness or volume key pressed just before: keymon's save first
    if (_tweaks_shm())
        batterySaver_waitForKeymon(GetKeyShm(&shm, MONITOR_BRIGHTNESS), GetKeyShm(&shm, MONITOR_VOLUME));
#endif
    BatterySaverChange changed = batterySaver_set(((ListItem *)pt)->value == 1, HAS_WIFI());
    // Not turned off when system.json could not be written: the row says so
    ((ListItem *)pt)->value = batterySaver_isOn() ? 1 : 0;
    if (changed.brightness)
        display_setBrightness(settings.brightness);
    if (changed.wifi) {
        temp_flag_set("network_changed", true);
        // The rows of the Network menu follow settings.wifi_on
        reset_menus = true;
        all_changed = true;
    }
}

// Tweaks > Look > Accent colour (Silky RedOnion). Written at once,
// applied once chosen (below): script/accent_color.sh puts the theme
// images in the colour into the theme overrides, then Tweaks loads them
// again and is drawn in it. MainUI and the other programs read them when
// they start.
// The colours and their order: accent_order.h.
// The row of Tweaks' list for a saved colour (red for an unknown one)
static int accent_listPosition(int palette_index)
{
    const int at = accent_findPosition(palette_index);
    return at >= 0 ? at : 0;
}

// Applying a colour (its pictures copied, Tweaks' own reloaded) takes about
// half a second. LEFT/RIGHT step through the colours: it was done at every
// step, then once the colour stayed 500 ms; either way the list stuck
// while choosing (robcodedev, 4.5.1 beta 6: "nothing should happen until
// B"). The choice is only saved while on its page, which stays quick; the
// colour is applied once it is chosen: on leaving the page (B, or another
// page opened from it), and on leaving Tweaks, where only its pictures are
// copied (leaving: true), Tweaks has nothing more to draw. While choosing,
// the colour shows at once where Tweaks draws it (accent_preview). MainUI
// and Kids Mode apply the saved one when they start anyway (runtime.sh).
static bool accent_pending = false;
static List *accent_pending_page = NULL;

// "Making the color..." over the page while accent_color.sh makes the
// pictures of Custom, or of a colour made as it (accent_isMade), about
// 10 s on a Mini+: before, Tweaks seemed frozen.
// Only with Silky RedOnion and pictures not made for this colour.
#define ACCENT_CUSTOM_MADE "/mnt/SDCARD/.tmp_update/config/accent-custom/.made"
#define ACCENT_CUSTOM_BUSY "Making the color..."
static uint32_t accent_toRgb(SDL_Color c)
{
    return (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
}
static AccentCustom *accent_customColour(void);
static bool accent_paletteColour(int index, SDL_Color *out, char *out_name);
static void accent_customNotice(void)
{
    int index = 0;
    SDL_Color c;
    char name[32];
    config_get("display/accentColor", CONFIG_INT, &index);
    if (!accent_isMade(index) || !accent_paletteColour(index, &c, name) || video == NULL || screen == NULL ||
        !accentCustom_themeIs(settings.theme, "Silky RedOnion") ||
        !accentCustom_needsMaking(ACCENT_CUSTOM_MADE, accent_toRgb(c)))
        return;
    theme_clearDialogProgress();
    theme_renderDialogBusy(screen, index == ACCENT_CUSTOM_INDEX ? "Custom color" : "Accent color", ACCENT_CUSTOM_BUSY);
    page_show(screen, video);
}

void accent_applyPending(bool leaving)
{
    if (!accent_pending)
        return;
    if (!leaving && menu_stack[menu_level] == accent_pending_page)
        return; // still choosing
    accent_pending = false;
    remove("/tmp/accent_custom_failed"); // chosen now: tried again
    accent_customNotice();
    system("sh /mnt/SDCARD/.tmp_update/script/accent_color.sh");
    if (leaving)
        return;
    resources_reloadImages();
    // the background too: the Theme style changes it (Amiga500)
    if (resources._background_loaded) {
        if (resources.background != NULL)
            SDL_FreeSurface(resources.background);
        resources.background = NULL;
        resources._background_loaded = false;
    }
    ui_resetColors();
    theme_renderHeader_cleanup();
    theme_renderStandardHint_cleanup();
    theme_renderDialog_cleanup();
    all_changed = true;
}

// The name and accent (first) colour of a palette line
// (res/accent/palette.txt: "name accent light dark", RRGGBB; comment lines
// skipped). False when it is not there.
#define ACCENT_RES "/mnt/SDCARD/.tmp_update/res/accent"
#define ACCENT_PALETTE ACCENT_RES "/palette.txt"

// The Custom accent's colour (config/display/accentCustom, RRGGBB), read
// once. None saved yet: the colour in use, to start from (red with Custom
// itself or an unknown one).
static AccentCustom accent_custom;
static AccentCustom *accent_customColour(void)
{
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        char buf[16];
        uint32_t rgb = 0x9E2C45;
        if (!config_getString("display/accentCustom", buf, sizeof(buf)) || !accentCustom_parse(buf, &rgb)) {
            int index = 0;
            SDL_Color c;
            char name[32];
            config_get("display/accentColor", CONFIG_INT, &index);
            if (index != ACCENT_CUSTOM_INDEX && accent_paletteColour(index, &c, name))
                rgb = (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
        }
        accentCustom_set(&accent_custom, rgb);
    }
    return &accent_custom;
}

static bool accent_paletteColour(int index, SDL_Color *out, char *out_name)
{
    if (index == ACCENT_CUSTOM_INDEX) {
        uint32_t rgb = accent_customColour()->rgb;
        *out = (SDL_Color){(rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF};
        strcpy(out_name, "custom");
        return true;
    }
    FILE *fp = fopen(ACCENT_PALETTE, "r");
    if (fp == NULL)
        return false;
    char line[128], name[32];
    unsigned int rgb;
    int n = 0;
    bool found = false;
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
            continue;
        if (n++ != index)
            continue;
        if (sscanf(line, "%31s %6x", name, &rgb) == 2) {
            *out = (SDL_Color){(rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF};
            strcpy(out_name, name);
            found = true;
        }
        break;
    }
    fclose(fp);
    return found;
}

// The A, B and X buttons of the footer in the colour chosen: its own
// small pictures (res/accent/<colour>/skin, the theme's for red), loaded
// in place of the ones in use (a few ms; nothing copied). made: a colour
// without pictures (accent_isMade), rgb. Tweaks' images
// are all loaded again once the colour is applied (resources_reloadImages).
// A picture's red moved to the Custom colour, as accentgen makes the
// pictures (theme/accent_gen.h): for the preview of the buttons.
static void accent_recolourCustom(SDL_Surface *s, uint32_t rgb)
{
    int bpp = s->format->BytesPerPixel;
    if (bpp != 4 || (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0))
        return;
    double target[3];
    agen_target(rgb, target);
    for (int y = 0; y < s->h; y++) {
        Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
        for (int x = 0; x < s->w; x++) {
            Uint8 px[4];
            SDL_GetRGBA(row[x], s->format, &px[0], &px[1], &px[2], &px[3]);
            if (px[3] == 0)
                continue;
            agen_recolourPixel(px, target);
            row[x] = SDL_MapRGBA(s->format, px[0], px[1], px[2], px[3]);
        }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
}

static void accent_previewButtons(const char *theme_path, const char *colour, bool made, uint32_t rgb)
{
    // not static: which picture goes to which hint depends on the swap
    const struct {
        ThemeImages request;
        const char *rel;
    } buttons[] = {{swapab_on() ? BUTTON_B : BUTTON_A, "skin/icon-A-54.png"},
                   {swapab_on() ? BUTTON_A : BUTTON_B, "skin/icon-B-54.png"},
                   {BUTTON_X, "skin/extra/icon-X-54.png"}};
    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
        char path[STR_MAX * 2];
        // Made: the theme's, recoloured here (its pictures are made
        // when the colour is applied)
        if (strcmp(colour, "red") == 0 || made)
            snprintf(path, sizeof(path), "%s/%s", theme_path, buttons[i].rel);
        else
            snprintf(path, sizeof(path), ACCENT_RES "/%s/%s", colour, buttons[i].rel);
        if (!exists(path))
            continue;
        SDL_Surface *s = theme_loadImageFile(path);
        if (s == NULL)
            continue;
        if (made)
            accent_recolourCustom(s, rgb);
        if (resources.surfaces[buttons[i].request] != NULL)
            SDL_FreeSurface(resources.surfaces[buttons[i].request]);
        resources.surfaces[buttons[i].request] = s;
    }
    _button_x_absent = false;
}

// True when the active theme is Silky RedOnion, the only one the accent
// colour changes (script/accent_color.sh): with another theme Tweaks'
// option is greyed out (menu_lookAndFeel).
static bool accent_themeIsSilky(void)
{
    const char *path = theme()->path;
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    const char *name = path + len;
    while (name > path && name[-1] != '/')
        name--;
    return (size_t)(path + len - name) == strlen("Silky RedOnion") &&
           strncmp(name, "Silky RedOnion", path + len - name) == 0;
}

// A palette line's three shades (accent, light, dark), read once.
#define ACCENT_PALETTE_MAX 32
static bool accent_paletteShades(int index, SDL_Color out[3])
{
    if (index == ACCENT_CUSTOM_INDEX) {
        uint32_t pal[3];
        agen_palette(accent_customColour()->rgb, pal);
        for (int i = 0; i < 3; i++)
            out[i] = (SDL_Color){(pal[i] >> 16) & 0xFF, (pal[i] >> 8) & 0xFF, pal[i] & 0xFF};
        return true;
    }
    static SDL_Color shades[ACCENT_PALETTE_MAX][3];
    static int count = -1;
    if (count < 0) {
        count = 0;
        FILE *fp = fopen(ACCENT_PALETTE, "r");
        if (fp != NULL) {
            char line[128], name[32];
            unsigned int rgb[3];
            while (count < ACCENT_PALETTE_MAX && fgets(line, sizeof(line), fp)) {
                if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
                    continue;
                if (sscanf(line, "%31s %6x %6x %6x", name, &rgb[0], &rgb[1], &rgb[2]) != 4)
                    break; // the lines after it would be numbered wrong
                for (int i = 0; i < 3; i++)
                    shades[count][i] = (SDL_Color){(rgb[i] >> 16) & 0xFF, (rgb[i] >> 8) & 0xFF, rgb[i] & 0xFF};
                count++;
            }
            fclose(fp);
        }
    }
    if (index < 0 || index >= count)
        return false;
    for (int i = 0; i < 3; i++)
        out[i] = shades[index][i];
    return true;
}

// Accent color's value in its colour with another theme than Silky
// RedOnion, where nothing else shows it (accent_shade.h); Silky RedOnion
// shows it on the whole page (accent_preview).
static bool accent_valueColour(void *self, SDL_Color usual, SDL_Color *out)
{
    int pos = ((ListItem *)self)->value;
    SDL_Color shades[3];
    if (pos < 0 || pos >= ACCENT_COUNT || accent_themeIsSilky() ||
        !accent_paletteShades(ACCENT_ORDER[pos], shades))
        return false;
    *out = accentShade_readable(shades, usual);
    return true;
}

// The colour shows at once on what Tweaks draws in the accent (the
// selected row, switches, the header badge, SELECT) and on the A, B and X
// buttons: the other pictures follow on leaving the page. Only with Silky
// RedOnion, the theme it changes.
static void accent_preview(int palette_index)
{
    const char *path = theme()->path;
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    if (!accent_themeIsSilky())
        return;
    SDL_Color c;
    char colour[32];
    if (accent_paletteColour(palette_index, &c, colour)) {
        ui_previewAccent(c);
        char theme_path[STR_MAX];
        snprintf(theme_path, sizeof(theme_path), "%.*s", (int)len, path);
        accent_previewButtons(theme_path, colour, accent_isMade(palette_index), accent_toRgb(c));
        all_changed = true;
    }
}

void action_setAccentColor(void *pt)
{
    int pos = ((ListItem *)pt)->value;
    if (pos < 0 || pos >= ACCENT_COUNT)
        pos = 0;
    config_setNumber("display/accentColor", ACCENT_ORDER[pos]);
    // Custom chosen here before Custom color... was ever used: its first
    // colour (the one shown in the preview) saved too. Without it the
    // colour script found no colour and applied red.
    if (ACCENT_ORDER[pos] == ACCENT_CUSTOM_INDEX) {
        char buf[16];
        uint32_t saved;
        if (!config_getString("display/accentCustom", buf, sizeof(buf)) || !accentCustom_parse(buf, &saved)) {
            snprintf(buf, sizeof(buf), "%06X", (unsigned int)accent_customColour()->rgb);
            config_setString("display/accentCustom", buf);
        }
    }
    accent_pending = true;
    accent_pending_page = menu_stack[menu_level];
    accent_preview(ACCENT_ORDER[pos]);
}

// Tweaks > Look > Theme style (Silky RedOnion): 0 Classic (the
// theme's own pictures), 1 Tinted... 19 Tiles (look_parts.h). Saved at once, applied with the
// colour (accent_applyPending): script/accent_color.sh copies the style's
// background, bars and main menu cards (Amiga500).
void action_setThemeStyle(void *pt)
{
    int value = ((ListItem *)pt)->value;
    if (value < 0 || value >= LOOK_STYLES)
        value = 0;
    config_setNumber("display/themeStyle", value);
    // the whole style again, without the Look editor's parts; the home
    // icons are not the style's: they stay
    char parts[LOOK_LINE_MAX], style_parts[LOOK_LINE_MAX];
    if (config_getString(LOOK_PARTS_CONFIG, parts, sizeof(parts))) {
        look_styleParts(value, parts, style_parts, sizeof(style_parts));
        config_setString(LOOK_PARTS_CONFIG, style_parts);
    }
    accent_pending = true;
    accent_pending_page = menu_stack[menu_level];
}

void action_setLaunchScreen(void *pt)
{
    settings.launch_screen = ((ListItem *)pt)->value;
}

// Home > Startup > Fast boot: runtime.sh reads the file at the next start. A
// clock written in it by hand (1200 to 1800) goes when it is turned off.
#define FAST_BOOT_FLAG ".fastBoot"
void action_setFastBoot(void *pt)
{
    config_flag_set(FAST_BOOT_FLAG, ((ListItem *)pt)->value == 1);
}

// System > Date and time: Open MainUI's clock
void action_setMainuiClock(void *pt)
{
    mainuiClock_set(MAINUI_CLOCK_FLAG, ((ListItem *)pt)->value == 1);
}

void action_setMainuiClock12h(void *pt)
{
    mainuiClock_set(MAINUI_CLOCK_12H_FLAG, ((ListItem *)pt)->value == 1);
}

// Home > Tabs and menus > Tweaks first page: Tiles or List. The menus are
// made again (menu_resetAll), the first page too, this one staying open.
void action_setTweaksFirstPage(void *pt)
{
    config_flag_set(TWEAKS_FIRST_LIST_FLAG, ((ListItem *)pt)->value == 1);
    reset_menus = true;
}

// Written at once, not only when Tweaks closes: the footer of Tweaks and of
// the other RedOnion programs follows the same flag as Open MainUI.
void action_setFooterLayout(void *pt)
{
    settings.mainui_footer_alt = ((ListItem *)pt)->value == 1;
    config_flag_set(".mainuiFooterAltLayout", settings.mainui_footer_alt);
    theme_footerSetAltLayout(settings.mainui_footer_alt);
    footer_changed = true;
}

// Look > Hints and notes > Notes under the list: config/.tweaksNoteBoxOff when off
// (on by default, as since beta 6).
// Look > Hints and notes > SELECT INFO in the footer: on (as before) or off
// (config/.tweaksInfoHintOff); SELECT opens the note anyway (a tester,
// zazzagone, asked for it without the note box's repeat).
void action_setInfoHint(void *pt)
{
    bool on = ((ListItem *)pt)->value == 1;
    config_flag_set(".tweaksInfoHintOff", !on);
    footer_changed = true;
}

void action_setNoteBox(void *pt)
{
    bool on = ((ListItem *)pt)->value == 1;
    config_flag_set(".tweaksNoteBoxOff", !on);
    theme_listSetNoteBox(on);
    all_changed = true;
}

void action_setLongMenuLabels(void *pt)
{
    settings.mainui_menu_no_ellipsis = ((ListItem *)pt)->value == 1;
    config_flag_set(".noContextMenuEllipsis", settings.mainui_menu_no_ellipsis);
}

void action_setLidCloseAction(void *pt)
{
    settings.lid_close_action = ((ListItem *)pt)->value;
}

void action_setDisableStandby(void *pt)
{
    settings.disable_standby = ((ListItem *)pt)->value == 1;
}

void action_setEnableLogging(void *pt)
{
    settings.enable_logging = ((ListItem *)pt)->value == 1;
    char new_value[22];
    sprintf(new_value, "log_to_file = %s", settings.enable_logging ? "\"true\"" : "\"false\"");
    file_changeKeyValue(RETROARCH_CONFIG, "log_to_file =", new_value);
}

void action_runDiagnosticScript(void *payload_ptr)
{ // run the script based on what the payload_ptr gives us
    ListItem *item = (ListItem *)payload_ptr;
    char *filename = (char *)item->payload_ptr;
    char script_path[DIAG_MAX_PATH_LENGTH + 1];
    snprintf(script_path, sizeof(script_path), "%s/%s", DIAG_SCRIPT_PATH, filename);

    pthread_t thread;
    __sync_fetch_and_add(&diags_threads, 1);
    if (pthread_create(&thread, NULL, diags_runScript, payload_ptr) != 0) {
        __sync_fetch_and_sub(&diags_threads, 1);
        list_updateStickyNote(item, "Failed to run script..."); // threading issues
        list_changed = true;
        return;
    }

    pthread_detach(thread);
}

void action_setMenuButtonHaptics(void *pt)
{
    settings.menu_button_haptics = ((ListItem *)pt)->value == 1;
}

void action_setMenuButtonKeymap(void *pt)
{
    ListItem *item = (ListItem *)pt;
    static int *dests[] = {
        &settings.mainui_single_press, &settings.mainui_long_press,
        &settings.mainui_double_press, &settings.ingame_single_press,
        &settings.ingame_long_press, &settings.ingame_double_press};
    *(dests[item->action_id]) = item->value;
}

void action_batteryPercentageVisible(void *pt)
{
    static bool applied_values[] = {false, false, true};
    applied_values[0] = resources.theme_back.batteryPercentage.visible;
    int item_value = ((ListItem *)pt)->value;
    resources.theme.batteryPercentage.visible = applied_values[item_value];

    static int value_types[] = {cJSON_NULL, cJSON_False, cJSON_True};
    theme_changeOverride("batteryPercentage", "visible", NULL,
                         value_types[item_value]);

    battery_changed = true;
}

void action_batteryPercentageFontFamily(void *pt)
{
    int item_value = ((ListItem *)pt)->value;
    char theme_value[JSON_STRING_LEN];
    strcpy(theme_value, resources.theme_back.batteryPercentage.font);

    if (item_value == 0) {
        strcpy(resources.theme.batteryPercentage.font, theme_value);
    }
    else {
        char font_path[JSON_STRING_LEN] = "/mnt/SDCARD/miyoo/app/";
        strcat(font_path, font_families[item_value - 1]);
        strcpy(resources.theme.batteryPercentage.font, font_path);
    }

    theme_changeOverride("batteryPercentage", "font",
                         resources.theme.batteryPercentage.font,
                         item_value == 0 ? cJSON_NULL : cJSON_String);
    resource_reloadFont(BATTERY);
    battery_changed = true;
}

void action_batteryPercentageFontSize(void *pt)
{
    int theme_value = resources.theme_back.batteryPercentage.size;
    int item_value = ((ListItem *)pt)->value;
    int new_value = item_value == 0 ? theme_value : font_sizes[item_value - 1];
    resources.theme.batteryPercentage.size = new_value;

    theme_changeOverride("batteryPercentage", "size", &new_value,
                         item_value == 0 ? cJSON_NULL : cJSON_Number);
    resource_reloadFont(BATTERY);
    battery_changed = true;
}

void action_batteryPercentagePosition(void *pt)
{
    static Theme_TextAlign applied_values[] = {LEFT, LEFT, CENTER, RIGHT};
    applied_values[0] = resources.theme_back.batteryPercentage.textAlign;
    int item_value = ((ListItem *)pt)->value;
    resources.theme.batteryPercentage.textAlign = applied_values[item_value];

    theme_changeOverride("batteryPercentage", "onleft", NULL, cJSON_NULL);

    static char *value_types[] = {"", "left", "center", "right"};
    if (item_value != 0)
        theme_changeOverride("batteryPercentage", "textAlign", value_types[item_value], cJSON_String);
    else
        theme_changeOverride("batteryPercentage", "textAlign", NULL, cJSON_NULL);

    battery_changed = true;
}

void action_batteryPercentageFixed(void *pt)
{
    static bool applied_values[] = {false, false, true};
    applied_values[0] = resources.theme_back.batteryPercentage.fixed;
    int item_value = ((ListItem *)pt)->value;
    resources.theme.batteryPercentage.fixed = applied_values[item_value];

    static int value_types[] = {cJSON_NULL, cJSON_False, cJSON_True};
    theme_changeOverride("batteryPercentage", "fixed", NULL, value_types[item_value]);

    battery_changed = true;
}

void action_batteryPercentageOffsetX(void *pt)
{
    int theme_value = resources.theme_back.batteryPercentage.offsetX;
    int item_value = ((ListItem *)pt)->value;
    int new_value = item_value == 0 ? theme_value : item_value - 1 - BATTPERC_MAX_OFFSET;
    resources.theme.batteryPercentage.offsetX = new_value;

    theme_changeOverride("batteryPercentage", "offsetX", &new_value, item_value == 0 ? cJSON_NULL : cJSON_Number);

    battery_changed = true;
}

void action_batteryPercentageOffsetY(void *pt)
{
    int theme_value = resources.theme_back.batteryPercentage.offsetY;
    int item_value = ((ListItem *)pt)->value;
    int new_value = item_value == 0 ? theme_value : item_value - 1 - BATTPERC_MAX_OFFSET;
    resources.theme.batteryPercentage.offsetY = new_value;

    theme_changeOverride("batteryPercentage", "offsetY", &new_value, item_value == 0 ? cJSON_NULL : cJSON_Number);

    battery_changed = true;
}

void action_hideLabelsIcons(void *pt)
{
    static bool applied_values[] = {false, false, true};
    applied_values[0] = resources.theme_back.hideLabels.icons;
    int item_value = ((ListItem *)pt)->value;
    resources.theme.hideLabels.icons = applied_values[item_value];

    static int value_types[] = {cJSON_NULL, cJSON_False, cJSON_True};
    theme_changeOverride("hideLabels", "icons", NULL, value_types[item_value]);
}

void action_toggleBackgroundMusic(void *pt)
{
    settings.bgm_mute = ((ListItem *)pt)->value == 1;
};

void action_hideLabelsHints(void *pt)
{
    static bool applied_values[] = {false, false, true};
    applied_values[0] = resources.theme_back.hideLabels.hints;
    int item_value = ((ListItem *)pt)->value;
    resources.theme.hideLabels.hints = applied_values[item_value];

    static int value_types[] = {cJSON_NULL, cJSON_False, cJSON_True};
    theme_changeOverride("hideLabels", "hints", NULL, value_types[item_value]);

    footer_changed = true;
}

void action_setShowRecents(void *pt)
{
    settings.show_recents = ((ListItem *)pt)->value == 1;
}

void action_setShowExpert(void *pt)
{
    settings.show_expert = ((ListItem *)pt)->value == 1;
}

void action_setVolume(void *pt)
{
    int volume = tweaks_volumeToApply(((ListItem *)pt)->value, false);
    settings.volume = volume;
    setVolume(tweaks_volumeToApply(volume, settings.mute));
    settings_saveSystemProperty("vol", volume);
    // Saved: Tweaks' own save at exit takes the file's value again, so a
    // volume key pressed after this is not undone when Tweaks closes
    __settings.volume = volume;
}

void action_setLowBatteryWarnAt(void *pt)
{
    settings.low_battery_warn_at = ((ListItem *)pt)->value * 5;
    config_setNumber("battery/warnAt", settings.low_battery_warn_at);
}

void action_setStartupTab(void *pt)
{
    settings.startup_tab = ((ListItem *)pt)->value;
}

void action_setTimeSkip(void *pt)
{
    settings.time_skip = ((ListItem *)pt)->value;
}

void action_advancedSetFrameThrottle(void *pt)
{
    int item_value = ((ListItem *)pt)->value;
    stored_value_frame_throttle = item_value;
    stored_value_frame_throttle_changed = true;
}

void action_advancedSetPWMFreqency(void *pt)
{
    FILE *fp;
    int item_value = ((ListItem *)pt)->value;
    int pwmfrequency = atoi(((ListItem *)pt)->value_labels[item_value]);
    char *filename = "/sys/class/pwm/pwmchip0/pwm0/period";
    file_put(fp, filename, "%d", pwmfrequency);
    config_setNumber(".pwmfrequency", item_value);
}

void action_advancedSetSwapTriggers(void *pt)
{
    int item_value = ((ListItem *)pt)->value;
    stored_value_swap_triggers = item_value;
    stored_value_swap_triggers_changed = true;
}

void action_setCpuClockHotkey(void *pt)
{
    config_flag_set(".cpuClockHotkey", ((ListItem *)pt)->value);
}

void action_setAltBrightness(void *pt)
{
    config_flag_set(".altBrightness", ((ListItem *)pt)->value);
}

// .swapab, read by Open MainUI 1.2.1 and swap_ab.h; here at once, when A
// and B are up (swapab_applyPending)
void action_setSwapAB(void *pt)
{
    config_flag_set(".swapab", ((ListItem *)pt)->value);
    keystate_swapab_pending = true;
}

// Tweaks' own buttons after a change of the option: the keys (keystate.h)
// and the two pictures of the hints, exchanged as they are (an accent being
// previewed keeps its color). True: everything is to be drawn again.
static bool swapab_applyPending(const KeyState keystate[320])
{
    if (!keystate_applySwapAB(keystate))
        return false;
    SDL_Surface *a = resources.surfaces[BUTTON_A];
    resources.surfaces[BUTTON_A] = resources.surfaces[BUTTON_B];
    resources.surfaces[BUTTON_B] = a;
    return true;
}

void action_toggleScreenRecIndicator(void *pt)
{
    config_flag_set(".recIndicator", ((ListItem *)pt)->value);
    settings.rec_indicator = ((ListItem *)pt)->value == 1;
}

void action_toggleScreenRecCountdown(void *pt)
{
    config_setNumber("recCountdown", ((ListItem *)pt)->value);
    settings.rec_countdown = ((ListItem *)pt)->value;
}

// Screen recorder profile (config/recProfile, read by screen_recorder.sh at
// each start): 0 High quality, 1 Native fast (default), 2 Balanced,
// 3 Performance.
int value_recProfile(void)
{
    int value = 1;
    if (config_get("recProfile", CONFIG_INT, &value) && value >= 0 && value <= 3)
        return value;
    return 1;
}

void action_setRecProfile(void *pt)
{
    config_setNumber("recProfile", ((ListItem *)pt)->value);
}

// Frames captured each second (config/recFps): Auto (0, the profile's) or
// one of these.
static const int rec_fps_values[] = {0, 10, 15, 20, 25, 30};

int value_recFps(void)
{
    int fps = 0;
    config_get("recFps", CONFIG_INT, &fps);
    for (int i = 0; i < (int)(sizeof(rec_fps_values) / sizeof(rec_fps_values[0])); i++)
        if (rec_fps_values[i] == fps)
            return i;
    return 0;
}

void action_setRecFps(void *pt)
{
    int i = ((ListItem *)pt)->value;
    if (i < 0 || i >= (int)(sizeof(rec_fps_values) / sizeof(rec_fps_values[0])))
        i = 0;
    config_setNumber("recFps", rec_fps_values[i]);
}

// CPU boost while recording: on unless config/.recCpuBoostOff
void action_setRecCpuBoost(void *pt)
{
    config_flag_set(".recCpuBoostOff", ((ListItem *)pt)->value == 0);
}

void action_toggleScreenRecHotkey(void *pt)
{
    config_flag_set(".recHotkey", ((ListItem *)pt)->value);
    settings.rec_hotkey = ((ListItem *)pt)->value == 1;
}

void action_hardKillFFmpeg(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int status = system("/mnt/SDCARD/.tmp_update/script/screen_recorder.sh hardkill");
    if (status != 0) {
        list_updateStickyNote(item, "Status: Error occurred.");
    }
    else {
        list_updateStickyNote(item, "Status: FFmpeg process stopped");
    }
    list_changed = true;
}

void action_deleteAllRecordings(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int fileCheck;
    fileCheck = exists("/tmp/recorder_active");

    if (fileCheck) {
        if (!_disable_confirm && !_confirmReset("Recording!", "You're still recording!\nAre you sure you want to\ndelete all recordings?")) {
            return;
        }
        else {
            system("/mnt/SDCARD/.tmp_update/script/screen_recorder.sh hardkill &");
            // A status (shown in the note box too): written directly it
            // was not, after a recording started with MENU+A (review)
            list_updateStickyNote(&_menu_screen_recorder.items[0], "Status: Idle.");
        }
    }
    else {
        if (!_disable_confirm && !_confirmReset("Delete?", "Are you sure you want to\ndelete all recordings?")) {
            list_updateStickyNote(item, "Canceled");
            return;
        }
    }

    system("rm -f /mnt/SDCARD/Media/Videos/Recorded/*.mp4");
    list_updateStickyNote(item, "Recorded directory emptied!");
    if (!_disable_confirm)
        _notifyResetDone("Deleted!");
}

void action_advancedSetLcdVoltage(void *pt)
{
    int value = 0x0e - ((ListItem *)pt)->value;

    if (value == 0x0e) {
        axp_lcd_set(0x0e);
        config_flag_set(".lcdvolt", false);
        return;
    }

    if (value < 0x09 || value > 0x0e) {
        config_flag_set(".lcdvolt", false);
        return;
    }

    int res = axp_lcd_set(value);

    if (res != 0) {
        printf_debug("Error: Failed to set LCD voltage: %d\n",
                     1600 + value * 100);
        config_flag_set(".lcdvolt", false);
        msleep(200);
        return;
    }

    printf_debug("LCD voltage set to: %d\n", 1600 + value * 100);

    config_flag_set(".lcdvolt", true);

    FILE *fp;
    file_put(fp, LCD_VOLT_CONFIG, "%x", 0x0e);
}

const char *action_LaunchKeyboardWrapper(const char *initial_value, const char *title)
{
    const char *result = launch_keyboard(initial_value, title);
    all_changed = true;
    return result;
}

#endif // TWEAKS_ACTIONS_H__
