#ifndef TWEAKS_ALL_GAMES_MENU_H__
#define TWEAKS_ALL_GAMES_MENU_H__

#include <pthread.h>
#include <stdio.h>
#include <sys/wait.h>

#include "components/list.h"
#include "utils/msleep.h"

#include "./all_games.h"
#include "./appstate.h"
#include "./info_dialog.h"
#include "./tools.h"

// Tweaks > Home screen > Manage consoles: the All games row (on/off) and
// Refresh "All games" collection (manage_consoles_menu.h).
// script/all_games.sh does the work in a thread, under the dialog with the
// dots (tools.h); its result is shown until A or B.

static volatile bool _allGames_running = false;
static int _allGames_status = 1;

static void *_allGames_thread(void *cmd)
{
    int ret = system((const char *)cmd);
    _allGames_status = (ret == -1 || !WIFEXITED(ret)) ? 1 : WEXITSTATUS(ret);
    _allGames_running = false;
    return NULL;
}

// Runs all_games.sh <arg> under "busy", then shows its result. Returns the
// script's exit status.
static int _allGames_run(const char *arg, const char *busy)
{
    static char cmd[256];
    snprintf(cmd, sizeof(cmd), "%s %s", ALL_GAMES_SCRIPT, arg);
    remove(ALL_GAMES_RESULT);

    keys_enabled = false;
    theme_clearDialogProgress();
    _toolDialog("All games", busy, true); // its box as tall as with dots

    pthread_t thread;
    _allGames_running = true;
    if (pthread_create(&thread, NULL, _allGames_thread, cmd) != 0) {
        _allGames_thread(cmd);
    }
    else {
        while (_allGames_running) {
            msleep(300);
            if (_allGames_running && video != NULL)
                _toolDialog("All games", busy, true);
        }
        pthread_join(thread, NULL);
    }
    int status = _allGames_status;

    char result[1024] = "";
    FILE *fp = fopen(ALL_GAMES_RESULT, "r");
    if (fp) {
        size_t n = fread(result, 1, sizeof(result) - 1, fp);
        result[n] = '\0';
        fclose(fp);
    }
    char message[512];
    allGames_message(status, result, message, sizeof(message));

    // the screen under the dialog, then the result over it
    if (_tool_bg_cache != NULL) {
        SDL_BlitSurface(_tool_bg_cache, NULL, screen, NULL);
        SDL_FreeSurface(_tool_bg_cache);
        _tool_bg_cache = NULL;
    }
    if (video != NULL)
        __showInfoDialogButton("All games", message);
    keys_enabled = true;
    all_changed = true;
    return status;
}

void action_setAllGames(void *pt)
{
    ListItem *item = (ListItem *)pt;
    if (item->value == 1) {
        if (_allGames_run("on", ALL_GAMES_BUSY) != 0)
            item->value = 0; // still hidden: no list, or it failed
    }
    else {
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "%s off", ALL_GAMES_SCRIPT);
        int ret = system(cmd);
        if (ret == -1 || !WIFEXITED(ret) || WEXITSTATUS(ret) != 0)
            item->value = 1;
    }
    all_changed = true;
}

void action_rebuildAllGames(void *pt)
{
    (void)pt;
    if (!allGames_isShown(ALL_GAMES_CONFIG)) {
        __showInfoDialogButton("All games", "Show All games first.");
        return;
    }
    _allGames_run("refresh", ALL_GAMES_BUSY);
}

#endif // TWEAKS_ALL_GAMES_MENU_H__
