#include "utils/log.h"
#include "utils/input_wait.h"
#include "utils/msleep.h"
#include "utils/sdl_keymaps.h"

#include "./apply.h"
#include "./changes.h"
#include "./fileActions.h"
#include "./globals.h"
#include "./keystateHandler.h"
#include "./listActions.h"
#include "./pm_log.h"
#include "./render.h"
#include "./summary.h"

int main(int argc, char *argv[])
{
    log_setName("packageManager");

    bool show_confirm = false;
    bool auto_update = false;
    char *only = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--confirm") == 0)
            show_confirm = true;
        else if (strcmp(argv[i], "--auto_update") == 0)
            auto_update = true;
        else if (strcmp(argv[i], "--only") == 0 && i + 1 < argc)
            only = pm_onlyRead(argv[++i]);
        else {
            printf("unknown argument: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    if (auto_update)
        pm_log("start");

    initResources();

    if (auto_update)
        pm_log("screen ready");

    if (!auto_update) {
        /* New UI: the header, and what it is doing in the middle */
        CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
        cui_rect(&c, 0, 0, CUI_W, CUI_H, CUI_BG);
        cui_header(&c, "cube", "Package Manager", "Loading", cui_batteryLevel());
        cui_text(&c, 320, 240, "Reading the packages...", 22, CUI_GREY, CUI_CENTER);
        page_show(screen, video);
    }

    loadPackages(auto_update);

    if (auto_update)
        pm_log("packages read");

    if (show_confirm) {
        layerToggleAll(0, true);
    }

    bool quit = false;
    bool state_changed = true;
    bool apply_changes = false;

    if (auto_update) {
        apply_singleIcon("/mnt/SDCARD/App/PackageManager/config.json");
        quit = true;
        apply_changes = true;
    }

    while (!quit) {
        state_changed |= keystateHandler(&quit, &apply_changes, show_confirm, auto_update);

        if (quit)
            break;

        if (state_changed) {
            renderApplication();
            state_changed = false;
        }
        else {
            CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
            if (cui_battery_again(&c))
                page_show(screen, video);
            keystate_rest(15); // wait for input without spinning
        }
    }

    PmCopyFailed copy_failed = {0};
    if (apply_changes) {
        applyAllChanges(auto_update, only, &copy_failed);
    }

#ifndef PLATFORM_MIYOOMINI
    msleep(200);
#endif

    free(only);
    freeResources();

    // The installer has its own screen, and the log says it there
    char message[400];
    if (!auto_update && pm_copyFailed_message(&copy_failed, message, sizeof(message))) {
        char *panel[] = {"/mnt/SDCARD/.tmp_update/bin/infoPanel", "-t", "PACKAGE MANAGER", "-m", message, "--ok", NULL};
        process_run_wait(panel);
    }

    if (auto_update)
        pm_log("end");

    return EXIT_SUCCESS;
}
