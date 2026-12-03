#ifndef PACMAN_APPLY_H__
#define PACMAN_APPLY_H__

#include "theme/render/canvas_ui.h"
#include "utils/file.h"
#include "utils/log.h"

#include "./fileActions.h"
#include "./globals.h"

void applyAllChanges(bool auto_update)
{
    // installation
    char cmd[STR_MAX * 2 + 100];

    // Package Manager's own copy follows the theme (script/system_skin.sh);
    // the one in .tmp_update/res belongs to the installer.
    SDL_Surface *surfaceBackground = IMG_Load("/mnt/SDCARD/App/PackageManager/res/waitingBG.png");
    if (!surfaceBackground)
        surfaceBackground = IMG_Load("/mnt/SDCARD/.tmp_update/res/waitingBG.png");
    SDL_Surface *surfaceMessage;
    // From the app: each package's name in the dialog box over the screen
    // shown (kept here, so a box is not drawn over the one before), not
    // on a page of its own. The installer's run (--auto_update) keeps the
    // picture with the name, as the installer's screens before it.
    SDL_Surface *shown = auto_update ? NULL : SDL_ConvertSurface(screen, screen->format, SDL_SWSURFACE);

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

            if (should_install) {
                printf_debug("Installing %s...\n", package->name);
                if (shown) {
                    SDL_BlitSurface(shown, NULL, screen, NULL);
                    CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
                    cui_noticeBox(&c, "Installing", package->name);
                }
                else {
                    SDL_BlitSurface(surfaceBackground, NULL, screen, NULL);

                    surfaceMessage = TTF_RenderUTF8_Blended(
                        font35, package->name, color_white);
                    SDL_BlitSurface(surfaceMessage, NULL, screen, &rectMessage);
                    SDL_FreeSurface(surfaceMessage);
                }

                SDL_BlitSurface(screen, NULL, video, NULL);
                SDL_Flip(video);

                sprintf(cmd, "/mnt/SDCARD/.tmp_update/script/pacman_install.sh \"%s\" \"%s\"", data_path, package->name);
                system(cmd);
                sync();

                callPackageInstaller(data_path, package->name, true);
            }
            else if (package->installed) {
                printf_debug("Removing %s...\n", package->name);
                callPackageInstaller(data_path, package->name, false);

                // app removal
                char pathAppUninstall[1000];
                sprintf(pathAppUninstall, "%s/%s", data_path, package->name);
                appUninstall(pathAppUninstall, strlen(pathAppUninstall));
            }
        }
    }

    if (shown)
        SDL_FreeSurface(shown);
}

#endif // PACMAN_APPLY_H__
