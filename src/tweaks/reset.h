#ifndef TWEAKS_RESET_H__
#define TWEAKS_RESET_H__

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "system/device_model.h"
#include "system/keymap_sw.h"
#include "theme/render/dialog.h"
#include "theme/sound.h"
#include "utils/file.h"

#include "./appstate.h"
#include "system/battery_saver.h"
#include "./reset_keep.h"

#define RESET_CONFIGS_PAK "/mnt/SDCARD/.tmp_update/config/configs.pak"

// A question (A: yes, B: no); after yes, busy_str until _notifyResetDone()
bool _confirmAction(const char *title_str, const char *message_str, const char *busy_str)
{
    bool retval = false;
    bool confirm_quit = false;
    SDLKey changed_key = SDLK_UNKNOWN;

    keys_enabled = false;

    background_cache = page_make(screen);
    SDL_BlitSurface(screen, NULL, background_cache, NULL);

    theme_renderDialog(screen, title_str, message_str, true);
    page_show(screen, video);

    while (!confirm_quit) {
        if (updateKeystate(keystate, &confirm_quit, true, &changed_key)) {
            if (changed_key == SW_BTN_B && keystate[SW_BTN_B] == PRESSED)
                confirm_quit = true;
            else if (changed_key == SW_BTN_A && keystate[SW_BTN_A] == PRESSED) {
                retval = true;
                confirm_quit = true;
            }
        }
        keystate_rest(15); // wait for input without spinning
    }

    if (changed_key != SDLK_UNKNOWN)
        sound_change();

    if (retval) {
        // The screen from before the question, then "Resetting...": the
        // confirmation was copied INTO the cache here, and "Resetting..."
        // and "Done" were drawn over it, its box and buttons showing under
        // them (with the boxes fitted to their text since the new dialog).
        SDL_BlitSurface(background_cache, NULL, screen, NULL);
        theme_renderDialog(screen, title_str, busy_str, false);
        page_show(screen, video);
    }
    else {
        // Cancelled: _notifyResetDone() (which frees it) will not run.
        SDL_FreeSurface(background_cache);
        background_cache = NULL;
        keys_enabled = true;
        all_changed = true;
    }

    return retval;
}

bool _confirmReset(const char *title_str, const char *message_str)
{
    return _confirmAction(title_str, message_str, "Resetting...");
}

// title_str NULL: not done, only back to the page
void _notifyResetDone(const char *title_str)
{
    SDL_BlitSurface(background_cache, NULL, screen, NULL);
    if (title_str != NULL)
        theme_renderDialog(screen, title_str, "Done", false);
    page_show(screen, video);
    if (title_str != NULL)
        msleep(300);

    SDL_FreeSurface(background_cache);
    background_cache = NULL;
    keys_enabled = true;
    all_changed = true;

    sync();
}

void action_resetTweaks(void *pt)
{
    const char title_str[] = "Reset system tweaks";
    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to\nreset system tweaks?"))
        return;
    // The settings go, not the folder: configs.pak only holds the default
    // settings. What is not one of them (the installer's state, the update
    // channel, Syncthing, the applied theme, the cores chosen per console...)
    // is kept: see reset_keep.h.
    // The battery saver keeps what to give back in that folder: off first
    BatterySaverChange saver = batterySaver_beforeTweaksReset(HAS_WIFI());
    if (saver.brightness)
        display_setBrightness(settings.brightness);
    // SSH, FTP, HTTP... are off in the settings from here on: the network
    // check on closing Tweaks stops the ones running. They went on, open to
    // the network, until the next restart (Guigacmt). The hotspot and the
    // screen sharing are not in that check: below.
    if (HAS_WIFI() || saver.wifi)
        temp_flag_set("network_changed", true);
    bool hotspot = config_flag_get(".hotspotState");
    bool vnc = config_flag_get(".vncServer");
    reset_clearConfigDir("/mnt/SDCARD/.tmp_update/config");
    if (hotspot)
        system("/mnt/SDCARD/.tmp_update/script/network/update_networking.sh hotspot toggle > /dev/null 2>&1 &");
    if (vnc)
        system("killall -9 vncserver > /dev/null 2>&1");
    network_forget = true; // read again: SSH, FTP... are off now
    system("7z x -aoa " RESET_CONFIGS_PAK " -o/mnt/SDCARD/ -ir!.tmp_update/config/*");
    // RedOnion's defaults that only a migration creates; keeping
    // migration_state without these would leave them off for good.
    char migrations[512];
    if (reset_migrationCommand(migrations, sizeof(migrations), "/mnt/SDCARD/.tmp_update/script/migration"))
        system(migrations);
    keystate_swapab_pending = true; // the swap is off again, here too
    reset_menus = true;
    settings_load();
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetThemeOverrides(void *pt)
{
    const char title_str[] = "Reset theme tweaks";
    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to\nreset theme tweaks?"))
        return;
    file_remove_recursive("/mnt/SDCARD/Saves/CurrentProfile/theme");
    mkdirs("/mnt/SDCARD/Saves/CurrentProfile/theme");
    // The values of this session too: they were saved again on closing
    // Tweaks, and the reset was undone (Guigacmt). Its screens go back to the
    // theme's own at once.
    theme_dropOverrides();
    resources.theme.batteryPercentage = resources.theme_back.batteryPercentage;
    resources.theme.hideLabels = resources.theme_back.hideLabels;
    resource_reloadFont(BATTERY);
    battery_changed = true;
    reset_menus = true;
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetMainUI(void *pt)
{
    const char title_str[] = "Reset MainUI settings";

    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to\nreset MainUI settings?"))
        return;

    remove("/mnt/SDCARD/system.json");
    remove("/mnt/SDCARD/.tmp_update/config/.menuMusicVolume"); // of Settings too, in a file of its own

    char src_path[80];
    snprintf(src_path, sizeof(src_path), "/mnt/SDCARD/.tmp_update/res/miyoo%d_system.json", DEVICE_ID);
    file_copy(src_path, "/mnt/SDCARD/system.json");

    // The boot puts this device's copy (config/system/<serial>.json, saved
    // at each shutdown and game launch) back over system.json: it gets the
    // defaults too, or a power-off without a shutdown brought the old
    // settings back. "Reset system tweaks" keeps that folder.
    getDeviceSerial();
    if (DEVICE_SN[0] != '\0') {
        char device_path[96];
        snprintf(device_path, sizeof(device_path), "/mnt/SDCARD/.tmp_update/config/system/%s.json", DEVICE_SN);
        if (is_file(device_path))
            file_copy("/mnt/SDCARD/system.json", device_path);
    }

    // The battery saver gives nothing back over the defaults
    batterySaver_forget();

    if (IS_MIYOO_PLUS_OR_FLIP()) {
        remove("/appconfigs/wpa_supplicant.conf");
        file_copy("/mnt/SDCARD/.tmp_update/res/wpa_supplicant.reset", "/appconfigs/wpa_supplicant.conf");
    }

    reset_menus = true;
    settings_load();
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetRAMain(void *pt)
{
    const char title_str[] = "Reset RetroArch main configuration";
    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to reset\nRetroArch main configuration?"))
        return;
    system("7z x -aoa " RESET_CONFIGS_PAK " -o/mnt/SDCARD/ -ir!RetroArch/*");
    // Changed in this session: not written over the new file on closing
    // Tweaks (Guigacmt)
    stored_value_frame_throttle_changed = false;
    stored_value_swap_triggers_changed = false;
    reset_menus = true;
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetRACores(void *pt)
{
    const char title_str[] = "Reset all RetroArch core overrides";
    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to reset\nall RetroArch core overrides?"))
        return;
    file_remove_recursive("/mnt/SDCARD/Saves/CurrentProfile/config");
    mkdirs("/mnt/SDCARD/Saves/CurrentProfile/config");
    system("7z x " RESET_CONFIGS_PAK " -o/mnt/SDCARD/ -ir!Saves/CurrentProfile/config/*");
    reset_menus = true;
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetAdvanceMENU(void *pt)
{
    const char title_str[] = "Reset AdvanceMENU/MAME/MESS";
    if (!_disable_confirm && !_confirmReset(title_str, "Are you sure you want to\nreset AdvanceMENU/MAME/MESS?"))
        return;
    system("7z x -aoa " RESET_CONFIGS_PAK " -o/mnt/SDCARD/ -ir!BIOS/.advance/*");
    reset_menus = true;
    if (!_disable_confirm)
        _notifyResetDone(title_str);
}

void action_resetAll(void *pt)
{
    const char title_str[] = "Reset everything";
    if (!_confirmReset(title_str, "Are you sure you want to\nreset everything?"))
        return;
    _disable_confirm = true;
    action_resetTweaks(pt);
    action_resetThemeOverrides(pt);
    action_resetMainUI(pt);
    action_resetRAMain(pt);
    action_resetRACores(pt);
    action_resetAdvanceMENU(pt);
    _disable_confirm = false;
    reset_menus = true;
    settings_load();
    _notifyResetDone(title_str);
}

#endif // TWEAKS_RESET_H__
