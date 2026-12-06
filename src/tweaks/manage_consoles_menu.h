#ifndef TWEAKS_MANAGE_CONSOLES_MENU_H__
#define TWEAKS_MANAGE_CONSOLES_MENU_H__

#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>
#include <stdio.h>
#include <string.h>

#include "components/list.h"

#include "./all_games_menu.h"
#include "./appstate.h"
#include "./info_dialog.h"
#include "./manage_consoles.h"
#include "./reset.h"

// Tweaks > Home screen > Manage consoles (robcodedev's plan, Amiga500 4.6.0-b3):
// Games and Expert, each console a row with its icon and a switch, hidden
// ones too. A shows or hides it ("hide" in its config.json, manage_
// consoles.h). All games is one of the rows: shown the first time, its list
// is made (all_games.sh); "Refresh All games" makes it again. Moving and
// renaming consoles come with Open MainUI's "order".

#define MC_EMU "/mnt/SDCARD/Emu"
#define MC_RAPP "/mnt/SDCARD/RApp"
#define MC_ALL_GAMES_DIR MC_EMU "/AllGames"
#define MC_ALL_GAMES_TEMPLATE "/mnt/SDCARD/.tmp_update/res/all_games"
#define MC_ICON_SIZE 34

static ManagedConsole _mc_items[MC_MAX];
static int _mc_count = 0;
static bool _mc_expert = false;

static bool _mc_isAllGames(const ManagedConsole *mc)
{
    return strcmp(mc->dir, MC_ALL_GAMES_DIR) == 0;
}

// The console's icon, as high as a row's line icon allows.
static void *_mc_icon(const char *path)
{
    if (!path[0])
        return NULL;
    SDL_Surface *icon = IMG_Load(path);
    if (icon == NULL || icon->h <= 0)
        return icon;
    double z = MC_ICON_SIZE * g_scale / icon->h;
    SDL_Surface *scaled = zoomSurface(icon, z, z, SMOOTHING_ON);
    if (scaled == NULL)
        return icon;
    SDL_FreeSurface(icon);
    return scaled;
}

// A console shown or hidden from its row's switch.
static void _mc_action_toggle(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int i = item->action_id;
    if (i < 0 || i >= _mc_count)
        return;
    bool hidden = item->value == 0;
    if (mc_setHidden(_mc_items[i].config, hidden))
        _mc_items[i].hidden = hidden;
    else {
        item->value = _mc_items[i].hidden ? 0 : 1;
        __showInfoDialogButton("Manage consoles", "Could not save the change:\nthe SD card could not be written.");
    }
    all_changed = true;
}

// All games: made the first time it is shown (all_games_menu.h).
static void _mc_action_allGames(void *pt)
{
    ListItem *item = (ListItem *)pt;
    action_setAllGames(pt);
    int i = item->action_id;
    if (i >= 0 && i < _mc_count)
        _mc_items[i].hidden = item->value == 0;
}

static void _mc_build(bool expert);

// Every console of the page shown, All games aside (it needs its list).
static void _mc_action_showAll(void *pt)
{
    (void)pt;
    if (!_confirmReset("Manage consoles", "Show every console\nof this page again?"))
        return;
    bool failed = false;
    for (int i = 0; i < _mc_count; i++) {
        if (!_mc_items[i].hidden || _mc_isAllGames(&_mc_items[i]))
            continue;
        if (mc_setHidden(_mc_items[i].config, false))
            _mc_items[i].hidden = false;
        else
            failed = true;
    }
    // _confirmReset() turned the keys off: "Done", and the keys on again
    _notifyResetDone("Manage consoles");
    int active = _menu_manage_list.active_pos;
    _mc_build(_mc_expert);
    _menu_manage_list.active_pos = active < _menu_manage_list.item_count ? active : 0;
    list_scroll(&_menu_manage_list);
    if (failed)
        __showInfoDialogButton("Manage consoles", "Some consoles could not be saved:\nthe SD card could not be written.");
    all_changed = true;
}

static void _mc_build(bool expert)
{
    _mc_expert = expert;
    _mc_count = mc_scan(expert ? MC_RAPP : MC_EMU, expert, _mc_items, MC_MAX);
    // All games before it was ever shown: no Emu/AllGames yet, its row from
    // the template (all_games.sh makes the folder when it is turned on)
    if (!expert && _mc_count < MC_MAX) {
        bool found = false;
        for (int i = 0; i < _mc_count; i++)
            found = found || _mc_isAllGames(&_mc_items[i]);
        ManagedConsole *mc = &_mc_items[_mc_count];
        if (!found && mc_load(mc, MC_ALL_GAMES_TEMPLATE, false)) {
            // its icon from where the entry will be
            if (mc->icon_rel[0])
                mc_join(mc->icon, sizeof(mc->icon), MC_ALL_GAMES_DIR, mc->icon_rel);
            snprintf(mc->dir, sizeof(mc->dir), "%s", MC_ALL_GAMES_DIR);
            snprintf(mc->config, sizeof(mc->config), "%s/config.json", MC_ALL_GAMES_DIR);
            mc->hidden = true;
            _mc_count++;
            mc_sort(_mc_items, _mc_count);
        }
    }

    list_free(&_menu_manage_list);
    _menu_manage_list = list_createWithTitle(_mc_count + 2, LIST_SMALL, expert ? "Expert" : "Games");
    for (int i = 0; i < _mc_count; i++) {
        ManagedConsole *mc = &_mc_items[i];
        ListItem item = {.item_type = TOGGLE,
                         .value = mc->hidden ? 0 : 1,
                         .action_id = i,
                         .icon_ptr = _mc_icon(mc->icon)};
        snprintf(item.label, sizeof(item.label), "%s", mc->shown);
        if (_mc_isAllGames(mc)) {
            item.action = _mc_action_allGames;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "The games of every console in one\n"
                                     "list, made from the consoles shown\n"
                                     "and opened at least once. Shown the\n"
                                     "first time, its list is made.");
        }
        else {
            item.action = _mc_action_toggle;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "Shown or hidden in MainUI. Nothing is\n"
                                     "removed: games, saves and settings\n"
                                     "stay. Seen when Tweaks closes.");
        }
    }
    if (!expert)
        list_addItemWithInfoNote(&_menu_manage_list,
                                 (ListItem){.label = "Refresh All games",
                                            .action = action_rebuildAllGames},
                                 "Make the All games list again, after\n"
                                 "adding games, showing or hiding a\n"
                                 "console, or opening one the first time.");
    list_addItemWithInfoNote(&_menu_manage_list,
                             (ListItem){.label = "Show all consoles",
                                        .action = _mc_action_showAll},
                             "Every console of this page shown again\n"
                             "(All games aside: it needs its list).");
}

static void _mc_open(bool expert)
{
    _mc_build(expert);
    menu_stack[++menu_level] = &_menu_manage_list;
    header_changed = true;
}

static void menu_manageGames(void *_)
{
    (void)_;
    _mc_open(false);
}

static void menu_manageExpert(void *_)
{
    (void)_;
    _mc_open(true);
}

void menu_manageConsoles(void *_)
{
    (void)_;
    if (!_menu_manage_consoles._created) {
        _menu_manage_consoles = list_createWithTitle(2, LIST_SMALL, "Manage consoles");
        list_addItemWithInfoNote(&_menu_manage_consoles,
                                 (ListItem){.label = "Games...", .action = menu_manageGames},
                                 "Show or hide the consoles of Games,\n"
                                 "Search and All games included.");
        // Expert only with a system in it (no RApp folder on most cards)
        if (mc_scan(MC_RAPP, true, _mc_items, MC_MAX) > 0)
            list_addItemWithInfoNote(&_menu_manage_consoles,
                                     (ListItem){.label = "Expert...", .action = menu_manageExpert},
                                     "Show or hide the systems of Expert.");
    }
    menu_stack[++menu_level] = &_menu_manage_consoles;
    header_changed = true;
}

#endif // TWEAKS_MANAGE_CONSOLES_MENU_H__
