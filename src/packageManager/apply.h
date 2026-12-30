#ifndef PACMAN_APPLY_H__
#define PACMAN_APPLY_H__

#include "utils/file.h"
#include "utils/log.h"
#include "utils/str.h"

#include "utils/process.h"

#include "theme/render/accent_surface.h"

#include "./fileActions.h"
#include "./globals.h"
#include "./pm_accent.h"
#include "./pm_copy_failed.h"
#include "./pm_log.h"
#include "./pm_only.h"

// The packages not copied whole are added to failed.
// only: with auto_update, the packages to copy (pm_only.h); NULL: all
void applyAllChanges(bool auto_update, const char *only, PmCopyFailed *failed)
{
    // Package Manager's own copy follows the theme (script/system_skin.sh);
    // the one in .tmp_update/res belongs to the installer.
    SDL_Surface *surfaceBackground = IMG_Load("/mnt/SDCARD/App/PackageManager/res/waitingBG.png");
    bool from_theme = surfaceBackground != NULL;
    if (!surfaceBackground)
        surfaceBackground = IMG_Load("/mnt/SDCARD/.tmp_update/res/waitingBG.png");
    if (pm_waitingTakesAccent(from_theme, accent_themeActive_now()))
        accent_recolourSurface(surfaceBackground);
    SDL_Surface *surfaceMessage;

    if (auto_update)
        pm_log("applying the changes");
    int unchanged = 0;

    for (int nT = 0; nT < tab_count; nT++) {
        const char *data_path = layer_dirs[nT];

        if (strlen(data_path) == 0 || !exists(data_path))
            continue;

        SDL_Rect rectMessage = {10, 420, 603, 48};

        for (int nLayer = 0; nLayer < package_count[nT]; nLayer++) {
            Package *package = &packages[nT][nLayer];

            bool should_apply =
                auto_update || (package->installed && !package->complete) ||
                package->changed;
            bool should_install = package->installed != package->changed ||
                                  (package->installed &&
                                   !package->complete && !package->changed);

            if (!should_apply)
                continue;

            if (auto_update && only && package->installed &&
                !pm_onlyListed(only, basename((char *)data_path), package->name) &&
                isPackageComplete(data_path, package->name)) {
                applyPackageIcon(data_path, package->name);
                unchanged++;
                continue;
            }

            if (should_install) {
                printf_debug("Installing %s...\n", package->name);
                SDL_BlitSurface(surfaceBackground, NULL, screen, NULL);

                surfaceMessage = TTF_RenderUTF8_Blended(
                    font35, package->name, color_white);
                SDL_BlitSurface(surfaceMessage, NULL, screen, &rectMessage);
                SDL_FreeSurface(surfaceMessage);

                page_show(screen, video);

                if (auto_update)
                    pm_log("%s: copying", package->name);
                char *copy[] = {"sh", "/mnt/SDCARD/.tmp_update/script/pacman_install.sh",
                                (char *)data_path, package->name, NULL};
                int copied = process_run_wait(copy);
                sync();
                if (copied != 0)
                    pm_copyFailed_add(failed, package->name);

                int installed = callPackageInstaller(data_path, package->name, true);
                if (auto_update)
                    pm_log("%s: copied (%d), its install.sh (%d)", package->name,
                           copied, pm_exitCode(installed));
            }
            else if (package->installed) {
                printf_debug("Removing %s...\n", package->name);
                if (auto_update)
                    pm_log("%s: removing", package->name);
                callPackageInstaller(data_path, package->name, false);

                // app removal
                char pathAppUninstall[1000];
                sprintf(pathAppUninstall, "%s/%s", data_path, package->name);
                appUninstall(pathAppUninstall, strlen(pathAppUninstall));
            }
        }
    }
    if (auto_update)
        pm_log("%d package(s) not changed, not copied again", unchanged);
    if (auto_update)
        pm_log("changes applied");
}

#endif // PACMAN_APPLY_H__
