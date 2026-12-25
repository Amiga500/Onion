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

// Tweaks > Home > Manage consoles: the All games and the Collections row
// (on/off), Refresh "All games" collection and Refresh "Collections"
// (manage_consoles_menu.h). script/all_games.sh and collections.sh do the
// work in a thread, under the dialog with the dots (tools.h); the result is
// shown until A or B.

typedef struct {
    const char *title;
    const char *script;
    const char *config;
    const char *result;
} MadeList;

static const MadeList _all_games = {"All games", ALL_GAMES_SCRIPT, ALL_GAMES_CONFIG, ALL_GAMES_RESULT};
static const MadeList _collections = {"Collections", COLLECTIONS_SCRIPT, COLLECTIONS_CONFIG, COLLECTIONS_RESULT};

static volatile bool _allGames_running = false;
static int _allGames_status = 1;

static void *_allGames_thread(void *cmd)
{
    int ret = system((const char *)cmd);
    _allGames_status = (ret == -1 || !WIFEXITED(ret)) ? 1 : WEXITSTATUS(ret);
    _allGames_running = false;
    return NULL;
}

// Runs the list's script with <arg> under "busy", then shows its result.
// Returns the script's exit status.
static int _allGames_run(const MadeList *list, const char *arg, const char *busy)
{
    static char cmd[256];
    snprintf(cmd, sizeof(cmd), "%s %s", list->script, arg);
    remove(list->result);

    keys_enabled = false;
    theme_clearDialogProgress();
    _toolDialog(list->title, busy, true); // its box as tall as with dots

    pthread_t thread;
    _allGames_running = true;
    if (pthread_create(&thread, NULL, _allGames_thread, cmd) != 0) {
        _allGames_thread(cmd);
    }
    else {
        while (_allGames_running) {
            msleep(300);
            if (_allGames_running && video != NULL)
                _toolDialog(list->title, busy, true);
        }
        pthread_join(thread, NULL);
    }
    int status = _allGames_status;

    char result[1024] = "";
    FILE *fp = fopen(list->result, "r");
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
        __showInfoDialogButton(list->title, message);
    keys_enabled = true;
    all_changed = true;
    return status;
}

static void _allGames_set(const MadeList *list, ListItem *item)
{
    if (item->value == 1) {
        if (_allGames_run(list, "on", ALL_GAMES_BUSY) != 0)
            item->value = 0; // still hidden: no list, or it failed
    }
    else {
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "%s off", list->script);
        int ret = system(cmd);
        if (ret == -1 || !WIFEXITED(ret) || WEXITSTATUS(ret) != 0)
            item->value = 1;
    }
    all_changed = true;
}

static void _allGames_rebuild(const MadeList *list)
{
    if (!allGames_isShown(list->config)) {
        char message[64];
        snprintf(message, sizeof(message), "Show %s first.", list->title);
        __showInfoDialogButton(list->title, message);
        return;
    }
    _allGames_run(list, "refresh", ALL_GAMES_BUSY);
}

void action_setAllGames(void *pt)
{
    _allGames_set(&_all_games, (ListItem *)pt);
}

void action_rebuildAllGames(void *pt)
{
    (void)pt;
    _allGames_rebuild(&_all_games);
}

void action_setCollections(void *pt)
{
    _allGames_set(&_collections, (ListItem *)pt);
}

void action_rebuildCollections(void *pt)
{
    (void)pt;
    _allGames_rebuild(&_collections);
}

#endif // TWEAKS_ALL_GAMES_MENU_H__
