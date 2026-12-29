#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_ttf.h>
#include <fcntl.h>
#include <libgen.h>
#include <linux/fb.h>
#include <pthread.h>
#include <sqlite3/sqlite3.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "png/png.h"

#include "system/battery.h"
#include "system/lang.h"
#include "system/settings.h"
#include "system/state.h"
#include "theme/background.h"
#include "theme/sound.h"
#include "theme/theme.h"
#include "utils/config.h"
#include "utils/msleep.h"
#include "utils/surfaceSetAlpha.h"

#include "gs_appState.h"
#include "gs_bottom_bar.h"
#include "gs_frame.h"
#include "gs_history.h"
#include "gs_keystate.h"
#include "gs_overlay.h"
#include "gs_render.h"

static bool nameShown(const AppState *state)
{
    return state->view_mode != VIEW_FULLSCREEN && game_list_len > 0 && !state->pop_menu_open;
}

static bool nameScrolls(const AppState *state)
{
    return nameShown(state) && state->surfaceGameName != NULL &&
           state->surfaceGameName->w > state->game_name_max_width;
}

int main(int argc, char *argv[])
{
    appState.is_overlay = argc > 1 && strcmp(argv[1], "--overlay") == 0;

    log_setName("gameSwitcher");
    print_debug("\n\nDebug logging enabled");

    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    init(INIT_ALL);

    readFirstEntry(!appState.is_overlay);
    if (!overlay_init()) {
        overlay_giveBack();
        deinit();
        return EXIT_SUCCESS;
    }
    // The prefetch worker starts after readHistory() (first render), so it
    // never races with the list being (re)built.

    settings_load();
    lang_load();

    mkdirs("/mnt/SDCARD/.tmp_update/config/gameSwitcher");

    appState.show_time = config_flag_get("gameSwitcher/showTime");
    romscreen_prefetch_play_time = appState.show_time;
    appState.show_total = !config_flag_get("gameSwitcher/hideTotal");
    appState.show_legend = !config_flag_get("gameSwitcher/hideLegend");
    appState.view_mode = appState.view_restore = config_flag_get("gameSwitcher/minimal") ? VIEW_MINIMAL : VIEW_NORMAL;

    appState.transparent_bg = SDL_CreateRGBSurface(0, g_display.width, g_display.height, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    SDL_FillRect(appState.transparent_bg, NULL, 0xBE000000);

    int battery_percentage = battery_getPercentage();
    uint32_t last_battery_check = 0;

    appState.last_ticks = SDL_GetTicks();
    // First paint need not wait for the 30 Hz frame interval.
    appState.acc_ticks = appState.time_step;
    appState.legend_start = appState.last_ticks;
    appState.brightness_start = appState.last_ticks;

    appState.custom_header = loadOptionalImage("extra/gs-top-bar");
    // An alternative bar exists only in the theme or its overrides; the
    // system resources have none.
    appState.custom_footer = loadOptionalImage(gs_bottomBarName(
        theme_footerAltLayout(),
        theme_getImagePath(theme()->path, "extra/gs-bottom-bar-alt", NULL),
        theme_getImagePath(theme()->path, "extra/gs-bottom-bar", NULL)));

    appState.header_height = getHeightOrDefault(appState.custom_header, 60.0 * g_scale);
    appState.footer_height = getHeightOrDefault(appState.custom_footer, 60.0 * g_scale);

    print_debug("gameSwitcher started\n");

    while (!appState.quit) {
        uint32_t ticks = SDL_GetTicks();
        appState.acc_ticks += ticks - appState.last_ticks;
        appState.last_ticks = ticks;
        // After a standby the clock is hours ahead (the GameSwitcher was
        // only stopped): one frame, not a busy loop through every frame
        // missed (v5-alpha ba86c834, stability review).
        if (appState.acc_ticks > 10 * appState.time_step)
            appState.acc_ticks = appState.time_step;

        if (appState.show_legend && ticks - appState.legend_start > appState.legend_timeout) {
            appState.show_legend = false;
            config_flag_set("gameSwitcher/hideLegend", true);
            appState.changed = true;
        }

        if (appState.brightness_changed && ticks - appState.brightness_start > appState.brightness_timeout) {
            appState.brightness_changed = false;
            appState.changed = true;
        }

        handleKeystate(&appState);

        // Battery percentage is updated by batmon at most every second;
        // polling /tmp/percBat once per second is enough (was: every loop iteration).
        // Not before the first page: on the Mini Plus and Mini Flip it
        // starts a program (axp_test), 9 ms.
        if (!appState.first_render && ticks - last_battery_check >= 1000) {
            last_battery_check = ticks;
            if (battery_hasChanged(ticks, &battery_percentage))
                appState.changed = true;
            if (overlay_retroarchGone()) {
                print_debug("RetroArch ended under the overlay: runtime.sh takes over");
                appState.retroarch_gone = true;
                appState.quit = true;
            }
        }

        if (gs_quitNow(appState.quit, appState.changed, appState.first_render,
                       appState.exit_to_menu || appState.retroarch_gone))
            break;
        if (appState.quit)
            appState.acc_ticks = appState.time_step; // the last frame, now

        // What a key does is drawn now, not at the next frame. With nothing
        // to draw and no name that scrolls: until the next key, four looks
        // a second for the battery and the times above.
        if (keystate_came && appState.acc_ticks < appState.time_step)
            appState.acc_ticks = appState.time_step;
        if (!keystate_came && !appState.changed && !appState.first_render && !nameScrolls(&appState)) {
            keystate_rest(15);
            appState.last_ticks = SDL_GetTicks();
            appState.acc_ticks = 0;
            continue;
        }

        // Idle until the next frame instead of spinning on a CPU core
        if (appState.acc_ticks < appState.time_step) {
            input_wait(appState.time_step - appState.acc_ticks);
            continue;
        }

        if (appState.acc_ticks >= appState.time_step) {
            appState.acc_ticks -= appState.time_step;

            bool name_shown = nameShown(&appState);
            GsFrame_e frame = gs_frameKind(appState.changed, name_shown, nameScrolls(&appState));
            if (frame == GS_FRAME_SKIP)
                continue;

            // A scrolling name resting at either end: the same part of it
            // would be drawn again. Only its scroll goes on.
            if (frame == GS_FRAME_NAME_ONLY &&
                appState.game_name_size.x == gs_nameOffset(appState.gameNameScrollX,
                                                           appState.surfaceGameName->w,
                                                           appState.game_name_size.w)) {
                appState.gameNameScrollX = gs_nameScrollNext(
                    appState.gameNameScrollX, appState.gameNameScrollSpeed,
                    appState.surfaceGameName->w, appState.game_name_size.w,
                    appState.gameNameScrollStart, appState.gameNameScrollEnd);
                continue;
            }

            Game_s *game = &game_list[appState.current_game];
            processItem(game);

            if (appState.changed) {
                SDL_FillRect(screen, NULL, 0);

                if (game_list_len == 0) {
                    appState.current_bg = NULL;
                    SDL_Surface *empty = resource_getSurface(EMPTY_BG);
                    SDL_Rect empty_rect = {(g_display.width - empty->w) / 2, (g_display.height - empty->h) / 2};
                    SDL_BlitSurface(empty, NULL, screen, &empty_rect);
                }
                else {
                    appState.current_bg = loadRomScreen(appState.current_game);
                    romscreen_prefetch(appState.current_game);

                    if (appState.current_bg != NULL) {
                        renderCentered(appState.current_bg, appState.view_mode, NULL, NULL);
                    }
                }
            }

            if (name_shown) {
                renderGameName(&appState);
            }

            if (frame == GS_FRAME_NAME_ONLY) {
                // The vertical brightness slider can overlap the name bar.
                renderBrightness(&appState);
                render_rows(appState.game_name_bar.y, appState.game_name_bar.h);
                continue;
            }

            if (appState.view_mode == VIEW_NORMAL && !appState.pop_menu_open) {
                renderFooter(&appState);
            }

            if (appState.view_mode == VIEW_NORMAL) {
                renderHeader(&appState, battery_percentage);
            }

            renderLegend(&appState);
            renderBrightness(&appState);

            if (!appState.first_render) {
                renderPopMenu(&appState);
            }

            render();

            if (appState.first_render) {
                appState.first_render = false;
                romscreen_firstWait();
                readHistory();
                loadRomScreens(appState.is_overlay);
            }
            else {
                appState.changed = false;
            }
        }
    }

    Game_s *current_game = currentGame();

    if (appState.retroarch_gone) {
        // Nothing to resume or close: runtime.sh's GameSwitcher follows.
    }
    else if (appState.exit_to_menu) {
        print_debug("Exiting to menu");
        remove("/mnt/SDCARD/.tmp_update/.runGameSwitcher");
        // A shutdown with a game paused under the overlay: cmd_to_run.sh is
        // still that game's, and the next boot resumes it from there (as
        // after a shutdown in the game itself).
        if (!(gs_terminated && appState.is_overlay))
            remove("/mnt/SDCARD/.tmp_update/cmd_to_run.sh");
        overlay_exit();
        // From the menu and back to it: the last page stays until the menu
        // draws. Over a game the screen is still cleared.
        if (appState.is_overlay) {
            SDL_FillRect(screen, NULL, 0);
            render();
        }
    }
    else if (current_game == NULL) {
        // The history is empty (its last entry was removed), but over a
        // game that game is still paused and .runGameSwitcher still set:
        // left as it was, the game stayed frozen and keymon ignored MENU.
        // overlay_resume() gives it back (it does nothing without
        // --overlay).
        print_debug("No current game; resuming the game under the overlay");
        overlay_resume();
    }
    else if (current_game->is_running) {
        if (appState.current_bg != NULL) {
            SDL_FillRect(screen, NULL, 0);
            renderCentered(appState.current_bg, VIEW_FULLSCREEN, NULL, NULL);
        }
        overlay_resume();
    }
    else {
        printf_debug("Resuming game - current_game : %i - index: %i\n", appState.current_game, current_game->index);
        if (!resumeGameItem(current_game))
            resumeGame(current_game->index);
        // resumeGame() only flags a quick switch when the game is not
        // already on the first line. After removing the running entry
        // (#233) it is, so without the flag runtime.sh deleted
        // cmd_to_run.sh on RetroArch exit and returned to MainUI.
        if (appState.is_overlay)
            temp_flag_set("quick_switch", true);
        // Finish the state save first so SAVING (if shown) is replaced by
        // LOADING, not the other way round. overlay_exit() then skips it.
        overlay_waitForAutosave();
        render_showFullscreenMessage("LOADING", true);
        overlay_exit();
    }

    // Every path (including "no current game" and SIGTERM -> quit) must not
    // return while a state save or romscreen PNG is still being written.
    overlay_finishWorkers();

#ifndef PLATFORM_MIYOOMINI
    msleep(200);
#endif

    if (appState.custom_header != NULL)
        SDL_FreeSurface(appState.custom_header);
    if (appState.custom_footer != NULL)
        SDL_FreeSurface(appState.custom_footer);
    if (appState.surfaceGameName != NULL)
        SDL_FreeSurface(appState.surfaceGameName);
    if (appState.transparent_bg != NULL)
        SDL_FreeSurface(appState.transparent_bg);

    theme_renderHeader_cleanup();
    theme_renderStandardHint_cleanup();
    theme_renderDialog_cleanup();
    resources_free();

    freeRomScreens();
    ra_freeHistory();

    deinit();

    return EXIT_SUCCESS;
}
