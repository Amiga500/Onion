#ifndef TWEAKS_GUEST_PROFILE_H__
#define TWEAKS_GUEST_PROFILE_H__

#include <stdbool.h>
#include <stdlib.h>
#include <sys/wait.h>

#include "utils/config.h"
#include "utils/file.h"

#include "./appstate.h"
#include "./reset.h"

// Tweaks > System > Guest profile (Veuks): the Guest profile gets the main
// profile's emulator settings, Saves/<profile>/config (RetroArch overrides,
// core options, remaps, CPU clock; standalone Saturn and ScummVM).
// script/guest_copy_settings.sh does the copy, here on demand and in Guest
// Mode before switching to the Guest when .guestFollowsMain is set.
#define GUEST_COPY_SCRIPT "/mnt/SDCARD/.tmp_update/script/guest_copy_settings.sh"
#define GUEST_FOLLOWS_FLAG ".guestFollowsMain"

// The page is there only for who has a Guest: MainProfile while the Guest is
// the current profile
static bool guest_exists(void)
{
    return is_dir("/mnt/SDCARD/Saves/GuestProfile") || is_dir("/mnt/SDCARD/Saves/MainProfile");
}

void action_copySettingsToGuest(void *pt)
{
    (void)pt;
    const char title_str[] = "Copy settings to Guest";
    if (!_confirmAction(title_str,
                        "Replace the Guest's settings\n"
                        "with the main profile's?",
                        "Copying..."))
        return;
    const int status = system("sh " GUEST_COPY_SCRIPT);
    const int code = status != -1 && WIFEXITED(status) ? WEXITSTATUS(status) : 2;
    _notifyResetDone(code == 0 ? title_str : NULL);
    if (code != 0)
        __showInfoDialogButton(title_str, code == 1   ? "No Guest profile found."
                                          : code == 3 ? "The main profile has no settings\nof its own to copy."
                                                      : "The settings could not be copied\n(SD card full?).\nThe Guest's are as they were.");
}

void action_setGuestFollowsMain(void *pt)
{
    config_flag_set(GUEST_FOLLOWS_FLAG, ((ListItem *)pt)->value);
}

#endif // TWEAKS_GUEST_PROFILE_H__
