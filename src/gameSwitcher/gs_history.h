#ifndef GAME_SWITCHER_HISTORY_H
#define GAME_SWITCHER_HISTORY_H

#include <SDL/SDL.h>
#include <pthread.h>
#include <stdbool.h>

#include "SDL/SDL_rotozoom.h"
#include "system/display.h"
#include "system/screenshot.h"
#include "system/state.h"
#include "utils/file.h"
#include "utils/json.h"
#include "utils/log.h"
#include "utils/str.h"

#include "../playActivity/cacheDB.h"
#include "../playActivity/playActivityDB.h"

#include "gs_model.h"
#include "gs_retroarch.h"
#include "gs_romscreen.h"

/**
 * @brief History extraction
 *
 */
void readHistory()
{
    FILE *file;
    int numRecents = 0;

    const char *recentFilePath = getMiyooRecentFilePath();

    file = fopen(recentFilePath, "r");
    if (file == NULL) {
        print_debug("Error opening file");
        return;
    }

    // Duplicates are collected and removed in ONE rewrite after the scan
    // (was: a full rewrite of the recent list per duplicate). Line numbers
    // stored in each entry already account for the lines deleted before it.
    int dup_lines[MAX_HISTORY * 2];
    int dup_count = 0;
    int orig_line_no = 0;

    char *line = NULL;
    size_t line_cap = 0;

    while (numRecents < MAX_HISTORY && getline(&line, &line_cap, file) != -1) {
        ++orig_line_no;
        int lineNo = orig_line_no - dup_count;

        if (!parseJsonToRecentItem(line, &game_list[numRecents].recentItem, lineNo)) {
            continue;
        }

        // Check for duplicates by looping over the list
        bool isDuplicate = false;
        for (int i = 0; i < numRecents; i++) {
            if (strcmp(game_list[i].recentItem.rompath, game_list[numRecents].recentItem.rompath) == 0) {
                isDuplicate = true;
                break;
            }
        }

        if (isDuplicate) {
            // Only count it as deleted if it will really be deleted, so the
            // numbering of the following entries stays correct.
            if (dup_count < (int)(sizeof(dup_lines) / sizeof(dup_lines[0])))
                dup_lines[dup_count++] = orig_line_no;
            continue;
        }

        if (!exists(game_list[numRecents].recentItem.rompath) || !exists(game_list[numRecents].recentItem.launch)) {
            continue;
        }

        if (!game_list[numRecents].processed) {
            setEntryDefaultValues(&game_list[numRecents], numRecents);
        }

        numRecents++;
    }

    free(line);
    fclose(file);

    if (dup_count > 0)
        file_delete_lines(recentFilePath, dup_lines, dup_count);

    game_list_len = numRecents;
}

bool getGameName(char *name_out, const char *rom_path)
{
    CacheDBItem *cache_item = cache_db_find(rom_path);
    if (cache_item != NULL) {
        strcpy(name_out, cache_item->name);
        free(cache_item);
        return true;
    }
    return false;
}

// Name/core lookup for one entry. Runs under meta_mutex (see
// gs_romscreen.h), either on the UI thread or on the prefetch worker.
void processItemMetaWork(Game_s *game)
{
    char *rom_name = file_removeExtension(file_basename(game->recentItem.rompath));
    if (rom_name != NULL) {
        snprintf(game->rom_name, sizeof(game->rom_name), "%s", rom_name);
        free(rom_name);
    }
    else {
        game->rom_name[0] = '\0';
    }

    if (!getGameName(game->name, game->recentItem.rompath)) {
        snprintf(game->name, sizeof(game->name), "%s", game->rom_name);
    }

    file_cleanName(game->shortname, game->name);

    if (ra_findItemInRetroArchHistory(game)) {
        ra_getCoreNameFromInfo(game);
    }

    // Play time shown in the header: computed here (prefetch worker, under
    // meta_mutex) so the UI thread does not open the database on the SD card
    // the first time each game is shown. renderHeader() still computes it if
    // it is missing (e.g. the time display was switched on later).
    if (romscreen_prefetch_play_time && game->totalTime[0] == '\0')
        str_serializeTime(game->totalTime, play_activity_get_play_time(game->recentItem.rompath));
}

void processItem(Game_s *game)
{
    // Usually already done by the prefetch worker; otherwise done here.
    romscreen_ensureMeta(game);

    if (game->romScreen == NULL) {
        loadRomScreen(game->index);
    }
}

/**
 * @brief Read the first entry from the history file
 *
 * with_picture: also decode its saved picture. Not for the overlay, where
 * overlay_init() puts the game's own screen in its place at once: the PNG
 * was read and decoded only to be freed, before the overlay showed.
 */
void readFirstEntry(bool with_picture)
{
    FILE *file;
    char *line = NULL;
    size_t line_cap = 0;

    file = fopen(getMiyooRecentFilePath(), "r");
    if (file == NULL) {
        print_debug("Error opening file");
        return;
    }

    int lineNo = 0; // 1-based, as readHistory() counts
    bool found = false;

    while (recent_nextItem(file, &line, &line_cap, &lineNo, &game_list[0].recentItem)) {
        // The same rule as readHistory(): a game whose ROM or launcher is
        // gone is skipped. Shown first, it kept its name and picture while
        // readHistory() put the next game's path under it (entry 0 is
        // already processed there), so A started another game.
        if (exists(game_list[0].recentItem.rompath) &&
            exists(game_list[0].recentItem.launch)) {
            found = true;
            break;
        }
    }

    if (found) {
        Game_s *game = &game_list[0];
        setEntryDefaultValues(game, 0);
        if (with_picture)
            processItem(game);
        else
            romscreen_ensureMeta(game);
        game_list_len = 1;
    }

    free(line);
    fclose(file);
}

void getLaunchCommand(Game_s *game, char *launchCommand)
{
    snprintf(launchCommand, 4096, "LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"%s\" \"%s\"", game->recentItem.launch, game->recentItem.rompath);
}

// Fast handoff: GameSwitcher already has the launch paths and physical line
// number. Check the line still matches before moving it: history may have
// been edited while the overlay was open.
static bool resumeGameItem(Game_s *game)
{
    if (game == NULL || game->recentItem.lineNo < 1 ||
        !exists(game->recentItem.rompath) || !exists(game->recentItem.launch))
        return false;

    const char *recentPath = getMiyooRecentFilePath();
    char *line = file_read_lineN(recentPath, game->recentItem.lineNo);
    if (line == NULL)
        return false;

    RecentItem verified = {0};
    bool same = parseJsonToRecentItem(line, &verified, game->recentItem.lineNo) &&
                strcmp(verified.rompath, game->recentItem.rompath) == 0 &&
                strcmp(verified.launch, game->recentItem.launch) == 0;
    free(line);
    if (!same)
        return false;

    // Write the launch command first, atomically (temp + fsync + rename +
    // directory fsync). If it fails nothing has been changed yet, so the
    // caller's resumeGame() fallback starts from a clean state.
    char launchCommand[4096];
    getLaunchCommand(game, launchCommand);
    if (!file_atomic_write(CMD_TO_RUN_PATH, launchCommand, strlen(launchCommand))) {
        print_debug("resumeGameItem: could not write cmd_to_run.sh");
        return false;
    }

    // Reuse OnionPlus' atomic one-pass mover; don't reimplement history I/O.
    // The game is already set to launch, so a failed move only costs the
    // history order: log it rather than undo the launch.
    if (game->recentItem.lineNo > 1) {
        temp_flag_set("quick_switch", true);
        if (!file_move_line_to_top(recentPath, game->recentItem.lineNo))
            print_debug("resumeGameItem: could not move history entry to top");
    }

    remove("/mnt/SDCARD/.tmp_update/.runGameSwitcher");
    file_sync_dir("/mnt/SDCARD/.tmp_update"); // persist the removal
    printf_debug("resume game (direct): %s\n", launchCommand);
    temp_flag_set("force_auto_load_state", true);
    return true;
}

#endif // GAME_SWITCHER_HISTORY_H
