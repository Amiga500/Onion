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

// Tweaks > Home > Manage consoles (robcodedev's plan, Amiga500 4.6.0-b3):
// Games and Expert, each console a row with its icon and a switch, hidden
// ones too. A shows or hides it ("hide" in its config.json, manage_
// consoles.h). All games is one of the rows: shown the first time, its list
// is made (all_games.sh); Refresh "All games" collection makes it again. So
// is Collections, the games by genre (collections.sh). Moving and
// renaming consoles come with Open MainUI's "order".
// Tweaks > Home > Manage apps (robcodedev, Open MainUI 1.2.1): the
// same pages for the apps of App, which Open MainUI 1.2.1 sorts as Games.

#define MC_EMU "/mnt/SDCARD/Emu"
#define MC_RAPP "/mnt/SDCARD/RApp"
#define MC_APP "/mnt/SDCARD/App"
#define MC_ALL_GAMES_DIR MC_EMU "/AllGames"
#define MC_ALL_GAMES_TEMPLATE "/mnt/SDCARD/.tmp_update/res/all_games"
#define MC_COLLECTIONS_DIR MC_EMU "/Collections"
#define MC_COLLECTIONS_TEMPLATE "/mnt/SDCARD/.tmp_update/res/collections"
#define MC_ICON_SIZE 34

static ManagedConsole _mc_items[MC_MAX];
static int _mc_count = 0;
static int _mc_kind = MC_GAMES;

static const char *_mc_root(int kind)
{
    return kind == MC_APPS ? MC_APP : kind == MC_EXPERT ? MC_RAPP : MC_EMU;
}

// The title of its messages
static const char *_mc_title(void)
{
    return _mc_kind == MC_APPS ? "Manage apps" : "Manage consoles";
}

static bool _mc_isAllGames(const ManagedConsole *mc)
{
    return strcmp(mc->dir, MC_ALL_GAMES_DIR) == 0;
}

static bool _mc_isCollections(const ManagedConsole *mc)
{
    return strcmp(mc->dir, MC_COLLECTIONS_DIR) == 0;
}

// Shown only with a list, which its script makes
static bool _mc_isMadeList(const ManagedConsole *mc)
{
    return _mc_isAllGames(mc) || _mc_isCollections(mc);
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
    if (hidden && !mc_mayHide(&_mc_items[i], _mc_kind)) {
        item->value = 1;
        __showInfoDialogButton(_mc_title(), "Tweaks stays in Apps:\nit is a way back to these settings.");
        return;
    }
    if (mc_setHidden(_mc_items[i].config, hidden))
        _mc_items[i].hidden = hidden;
    else {
        item->value = _mc_items[i].hidden ? 0 : 1;
        __showInfoDialogButton(_mc_title(), "Could not save the change:\nthe SD card could not be written.");
    }
    all_changed = true;
}

// All games and Collections: made the first time they are shown
// (all_games_menu.h).
static void _mc_action_madeList(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int i = item->action_id;
    if (i < 0 || i >= _mc_count)
        return;
    if (_mc_isCollections(&_mc_items[i]))
        action_setCollections(pt);
    else
        action_setAllGames(pt);
    _mc_items[i].hidden = item->value == 0;
}

static void _mc_build(int kind);
static bool _mc_rebuild_pending = false;

// After an action that changed the page: it made again, the cursor kept.
// Returns true when it was made again (the screen is drawn again).
static bool mc_rebuildIfPending(void)
{
    if (!_mc_rebuild_pending)
        return false;
    _mc_rebuild_pending = false;
    int active = _menu_manage_list.active_pos;
    _mc_build(_mc_kind);
    _menu_manage_list.active_pos = active < _menu_manage_list.item_count ? active : 0;
    list_scroll(&_menu_manage_list);
    return true;
}

// Every console of the page shown, All games and Collections aside (they
// need their list).
static void _mc_action_showAll(void *pt)
{
    (void)pt;
    if (!_confirmReset(_mc_title(), _mc_kind == MC_APPS ? "Show every app again?"
                                                         : "Show every console\nof this page again?"))
        return;
    bool failed = false;
    for (int i = 0; i < _mc_count; i++) {
        if (!_mc_items[i].hidden || _mc_isMadeList(&_mc_items[i]))
            continue;
        if (mc_setHidden(_mc_items[i].config, false))
            _mc_items[i].hidden = false;
        else
            failed = true;
    }
    // _confirmReset() turned the keys off: "Done", and the keys on again
    _notifyResetDone(_mc_title());
    // The page is made again once list_activateItem() is done with this
    // row (mc_rebuildIfPending, tweaks.c): made here, it freed the row
    // list_activateItem() still read, and Tweaks crashed (error 139).
    _mc_rebuild_pending = true;
    if (failed)
        __showInfoDialogButton(_mc_title(), _mc_kind == MC_APPS
                                                ? "Some apps could not be saved:\nthe SD card could not be written."
                                                : "Some consoles could not be saved:\nthe SD card could not be written.");
    all_changed = true;
}

// All games or Collections before it was ever shown: no folder in Emu yet,
// its row from the template (its script makes the folder when it is turned on)
static void _mc_addTemplate(const char *dir, const char *template_dir)
{
    if (_mc_count >= MC_MAX)
        return;
    for (int i = 0; i < _mc_count; i++)
        if (strcmp(_mc_items[i].dir, dir) == 0)
            return;
    ManagedConsole *mc = &_mc_items[_mc_count];
    if (!mc_load(mc, template_dir, false))
        return;
    // its icon from where the entry will be
    if (mc->icon_rel[0])
        mc_join(mc->icon, sizeof(mc->icon), dir, mc->icon_rel);
    snprintf(mc->dir, sizeof(mc->dir), "%s", dir);
    snprintf(mc->config, sizeof(mc->config), "%s/config.json", dir);
    mc->hidden = true;
    mc->missing = true;
    _mc_count++;
    mc_sort(_mc_items, _mc_count);
}

static void _mc_build(int kind)
{
    _mc_kind = kind;
    _mc_count = mc_scan(_mc_root(kind), kind, _mc_items, MC_MAX);
    if (kind == MC_GAMES) {
        _mc_addTemplate(MC_ALL_GAMES_DIR, MC_ALL_GAMES_TEMPLATE);
        _mc_addTemplate(MC_COLLECTIONS_DIR, MC_COLLECTIONS_TEMPLATE);
    }

    list_free(&_menu_manage_list);
    ui_tintedForget(); // its rows' icons went with it (a copy kept by address)
    _menu_manage_list = list_createWithTitle(_mc_count + 3, LIST_SMALL,
                                             kind == MC_APPS     ? "Apps"
                                             : kind == MC_EXPERT ? "Expert"
                                                                 : "Games");
    // first the rows for the whole page, then the consoles (Amiga500)
    if (kind == MC_GAMES) {
        list_addItemWithInfoNote(&_menu_manage_list,
                                 (ListItem){.label = "Refresh \"All games\" collection",
                                            .action = action_rebuildAllGames},
                                 "Make the All games list again, after\n"
                                 "adding games, showing or hiding a\n"
                                 "console, or opening one the first time.");
        list_addItemWithInfoNote(&_menu_manage_list,
                                 (ListItem){.label = "Refresh \"Collections\"",
                                            .action = action_rebuildCollections},
                                 "Make the Collections again, after\n"
                                 "adding games, downloading their info,\n"
                                 "showing or hiding a console, or\n"
                                 "opening one the first time.");
    }
    if (kind == MC_APPS)
        list_addItemWithInfoNote(&_menu_manage_list,
                                 (ListItem){.label = "Show all apps",
                                            .action = _mc_action_showAll},
                                 "Every app shown again.");
    else
        list_addItemWithInfoNote(&_menu_manage_list,
                                 (ListItem){.label = "Show all consoles",
                                            .action = _mc_action_showAll},
                                 "Every console of this page shown again\n"
                                 "(All games and Collections aside:\n"
                                 "they need their list).");
    for (int i = 0; i < _mc_count; i++) {
        ManagedConsole *mc = &_mc_items[i];
        ListItem item = {.item_type = TOGGLE,
                         .value = mc->hidden ? 0 : 1,
                         .action_id = i,
                         .icon_ptr = _mc_icon(mc->icon)};
        snprintf(item.label, sizeof(item.label), "%s", mc->shown);
        if (_mc_isAllGames(mc)) {
            item.action = _mc_action_madeList;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "The games of every console in one\n"
                                     "list, made from the consoles shown\n"
                                     "and opened at least once. Shown the\n"
                                     "first time, its list is made.");
        }
        else if (_mc_isCollections(mc)) {
            item.action = _mc_action_madeList;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "The games of every console in folders:\n"
                                     "by genre, for 2 players and never\n"
                                     "played. From the consoles shown and\n"
                                     "opened at least once. The first time\n"
                                     "can take a minute.");
        }
        else if (!mc_mayHide(mc, kind)) {
            item.action = _mc_action_toggle;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "Tweaks stays in Apps: it is a way\n"
                                     "back to these settings.");
        }
        else if (kind == MC_APPS) {
            item.action = _mc_action_toggle;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "Shown or hidden in Apps. Nothing is\n"
                                     "removed: the app and its settings\n"
                                     "stay. Seen when Tweaks closes.");
        }
        else {
            item.action = _mc_action_toggle;
            list_addItemWithInfoNote(&_menu_manage_list, item,
                                     "Shown or hidden in MainUI. Nothing is\n"
                                     "removed: games, saves and settings\n"
                                     "stay. Seen when Tweaks closes.");
        }
    }
}

// Order: each console a row, its place as the value; Left and Right move it
// up and down one place (Settings order's way), written at once as "order"
// in the config.json of the consoles whose place changed (manage_
// consoles.h). All games before it is made has no file yet: left out.
// Default order is the first row, then Sort A to Z and Sort Z to A
// (robcodedev, Open MainUI 1.2.1), the consoles after them (Andy, 6/12):
// console i is row MC_ORDER_TOP + i, the cursor on a console.
#define MC_ORDER_TOP 3

static void _mc_order_show(int active)
{
    for (int i = 0; i < _mc_count && MC_ORDER_TOP + i < _menu_manage_order.item_count; i++) {
        ListItem *row = &_menu_manage_order.items[MC_ORDER_TOP + i];
        snprintf(row->label, STR_MAX, "%s", _mc_items[i].shown);
        row->value = i;
    }
    if (active >= 0 && active < _mc_count) {
        _menu_manage_order.active_pos = MC_ORDER_TOP + active;
        list_scroll(&_menu_manage_order);
    }
}

// Pick up (robcodedev, 6/12): A on a console picks it up, Up and Down
// carry it, L1 and R1 to the top and the bottom (Open MainUI 1.2.1), A puts
// it down and saves, B puts it back where it was.
static int _mc_pick = -1;    // the place it was picked up from, -1 none
static int _mc_pick_at = -1; // where it is now
static void *_mc_pick_icons[MC_MAX];

static void _mc_order_value(void *pt, char *out_label)
{
    ListItem *row = (ListItem *)pt;
    if (_mc_pick >= 0 && row - _menu_manage_order.items == MC_ORDER_TOP + _mc_pick_at)
        snprintf(out_label, STR_MAX, "[%d]", row->value + 1);
    else
        snprintf(out_label, STR_MAX, "%d", row->value + 1);
}

static void _mc_order_scan(int kind)
{
    _mc_kind = kind;
    _mc_count = mc_scan(_mc_root(kind), kind, _mc_items, MC_MAX);
}

// The consoles read again, each row with its own name and icon (after a
// failed write, or Default order).
static void _mc_order_reload(int active)
{
    _mc_order_scan(_mc_kind);
    for (int i = 0; i < _mc_count && MC_ORDER_TOP + i < _menu_manage_order.item_count; i++) {
        ListItem *row = &_menu_manage_order.items[MC_ORDER_TOP + i];
        if (row->icon_ptr != NULL)
            SDL_FreeSurface((SDL_Surface *)row->icon_ptr);
        row->icon_ptr = _mc_icon(_mc_items[i].icon);
    }
    ui_tintedForget(); // the old icons were freed (a copy kept by address)
    _mc_order_show(active);
}

static void _mc_action_move(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int from = item->action_id, to = item->value;
    if (from < 0 || from >= _mc_count)
        return;
    int last = mc_move(_mc_items, _mc_count, from, to);
    if (last < 0) { // held at the top or the bottom: nothing moves
        item->value = from;
        return;
    }
    bool failed = false;
    for (int i = 0; i <= last; i++)
        if (!mc_setOrder(_mc_items[i].config, mc_orderAt(i)))
            failed = true;
    if (failed) {
        // as they are on the card now
        _mc_order_reload(from);
        if (failed)
            __showInfoDialogButton("Order", "Could not save the change:\nthe SD card could not be written.");
        return;
    }
    // each row's icon goes with its console
    void *icons[MC_MAX];
    for (int i = 0; i < _mc_count; i++)
        icons[i] = _menu_manage_order.items[MC_ORDER_TOP + i].icon_ptr;
    void *moved = icons[from];
    if (from < to)
        memmove(&icons[from], &icons[from + 1], (size_t)(to - from) * sizeof(void *));
    else
        memmove(&icons[to + 1], &icons[to], (size_t)(from - to) * sizeof(void *));
    icons[to] = moved;
    for (int i = 0; i < _mc_count; i++)
        _menu_manage_order.items[MC_ORDER_TOP + i].icon_ptr = icons[i];
    _mc_order_show(to);
    all_changed = true;
}

// The rows as they will be once it is put down; nothing written
static void _mc_pick_preview(void)
{
    for (int i = 0; i < _mc_count && MC_ORDER_TOP + i < _menu_manage_order.item_count; i++) {
        int src = mc_pickSource(_mc_pick, _mc_pick_at, i);
        ListItem *row = &_menu_manage_order.items[MC_ORDER_TOP + i];
        snprintf(row->label, STR_MAX, "%s", _mc_items[src].shown);
        row->icon_ptr = _mc_pick_icons[src];
        row->value = i;
    }
    _menu_manage_order.active_pos = MC_ORDER_TOP + _mc_pick_at;
    list_scroll(&_menu_manage_order);
}

// Each row its own console and icon again, as before it was picked up
static int _mc_pick_end(void)
{
    int from = _mc_pick;
    for (int i = 0; i < _mc_count && MC_ORDER_TOP + i < _menu_manage_order.item_count; i++)
        _menu_manage_order.items[MC_ORDER_TOP + i].icon_ptr = _mc_pick_icons[i];
    _mc_pick = _mc_pick_at = -1;
    _mc_order_show(from);
    return from;
}

// Keys on the order page, before Tweaks' own (tweaks.c): true when used
static bool mc_orderKeys(KeyState *ks, SDLKey key, bool *changed)
{
    if (menu_level < 0 || menu_stack[menu_level] != &_menu_manage_order)
        return false;
    List *list = &_menu_manage_order;
    if (_mc_pick < 0) {
        int at = list->active_pos - MC_ORDER_TOP; // a console, not Default order
        if (at < 0 || at >= _mc_count)
            return false;
        // Left on the first console or Right on the last went round to the
        // other end, every console renumbered and written: it stays
        if ((at == 0 && ks[SW_BTN_LEFT] >= PRESSED) ||
            (at == _mc_count - 1 && ks[SW_BTN_RIGHT] >= PRESSED))
            return true;
        if (ks[SW_BTN_A] != PRESSED)
            return false;
        for (int i = 0; i < _mc_count && MC_ORDER_TOP + i < list->item_count; i++)
            _mc_pick_icons[i] = list->items[MC_ORDER_TOP + i].icon_ptr;
        _mc_pick = _mc_pick_at = at;
        _mc_pick_preview();
        *changed = true;
        return true;
    }
    if (ks[SW_BTN_L1] == PRESSED || ks[SW_BTN_R1] == PRESSED) {
        int at = ks[SW_BTN_L1] == PRESSED ? 0 : _mc_count - 1;
        if (_mc_pick_at != at) {
            _mc_pick_at = at;
            _mc_pick_preview();
            *changed = true;
        }
    }
    else if (ks[SW_BTN_UP] >= PRESSED) {
        if (_mc_pick_at > 0) {
            _mc_pick_at--;
            _mc_pick_preview();
            *changed = true;
        }
    }
    else if (ks[SW_BTN_DOWN] >= PRESSED) {
        if (_mc_pick_at < _mc_count - 1) {
            _mc_pick_at++;
            _mc_pick_preview();
            *changed = true;
        }
    }
    else if (ks[SW_BTN_A] == PRESSED) {
        int to = _mc_pick_at;
        int from = _mc_pick_end();
        if (from != to) {
            ListItem *row = &list->items[MC_ORDER_TOP + from];
            row->value = to;
            _mc_action_move(row); // written as with Left and Right
            ks[SW_BTN_A] = keystate_resync(SW_BTN_A);
        }
        *changed = true;
    }
    else if (ks[SW_BTN_B] == PRESSED) {
        _mc_pick_end();
        *changed = true;
    }
    else if (key == SW_BTN_MENU) {
        return false; // Tweaks closes: nothing was written
    }
    return true; // other keys wait until it is put down
}

static void _mc_action_defaultOrder(void *pt)
{
    (void)pt;
    if (!_confirmReset("Order", _mc_kind == MC_APPS ? "Apps back in order\nby name?"
                                                    : "Consoles back in order\nby name?"))
        return;
    bool failed = false;
    for (int i = 0; i < _mc_count; i++) {
        // All games first, as when it is made (its template's 20)
        int order = _mc_isAllGames(&_mc_items[i]) ? 20 : -1;
        if (!mc_setOrder(_mc_items[i].config, order))
            failed = true;
    }
    _notifyResetDone("Order");
    _mc_order_reload(0);
    if (failed)
        __showInfoDialogButton("Order", _mc_kind == MC_APPS
                                            ? "Some apps could not be saved:\nthe SD card could not be written."
                                            : "Some consoles could not be saved:\nthe SD card could not be written.");
}

// Sort A to Z or Z to A: every one, hidden ones too, numbered by name
static void _mc_sortByName(bool descending)
{
    const char *ask = _mc_kind == MC_APPS ? (descending ? "Apps in order\nfrom Z to A?" : "Apps in order\nfrom A to Z?")
                                          : (descending ? "Consoles in order\nfrom Z to A?" : "Consoles in order\nfrom A to Z?");
    if (!_confirmReset("Order", ask))
        return;
    mc_numberByName(_mc_items, _mc_count, descending);
    bool failed = false;
    for (int i = 0; i < _mc_count; i++)
        if (!mc_setOrder(_mc_items[i].config, _mc_items[i].order))
            failed = true;
    _notifyResetDone("Order");
    _mc_order_reload(0);
    if (failed)
        __showInfoDialogButton("Order", _mc_kind == MC_APPS
                                            ? "Some apps could not be saved:\nthe SD card could not be written."
                                            : "Some consoles could not be saved:\nthe SD card could not be written.");
    all_changed = true;
}

static void _mc_action_sortAZ(void *pt)
{
    (void)pt;
    _mc_sortByName(false);
}

static void _mc_action_sortZA(void *pt)
{
    (void)pt;
    _mc_sortByName(true);
}

static void _mc_order_open(int kind)
{
    _mc_order_scan(kind);
    _mc_pick = _mc_pick_at = -1;
    list_free(&_menu_manage_order);
    ui_tintedForget(); // its rows' icons went with it (a copy kept by address)
    _menu_manage_order = list_createWithTitle(MC_ORDER_TOP + _mc_count, LIST_SMALL,
                                              kind == MC_APPS     ? "Apps order"
                                              : kind == MC_EXPERT ? "Expert order"
                                                                  : "Games order");
    list_addItemWithInfoNote(&_menu_manage_order,
                             (ListItem){.label = "Default order",
                                        .action = _mc_action_defaultOrder},
                             kind == MC_APPS ? "The apps in order by name again."
                                             : "The consoles in order by name again,\n"
                                               "All games first.");
    list_addItemWithInfoNote(&_menu_manage_order,
                             (ListItem){.label = "Sort A to Z",
                                        .action = _mc_action_sortAZ},
                             "Every one in order by name, hidden\n"
                             "ones too. Those added later come after.");
    list_addItemWithInfoNote(&_menu_manage_order,
                             (ListItem){.label = "Sort Z to A",
                                        .action = _mc_action_sortZA},
                             "Every one in reverse order by name,\n"
                             "hidden ones too. Those added later\n"
                             "come after.");
    for (int i = 0; i < _mc_count; i++) {
        ListItem item = {.item_type = MULTIVALUE,
                         .value = i,
                         .value_max = _mc_count - 1,
                         .value_formatter = _mc_order_value,
                         .action_id = i,
                         .action = _mc_action_move,
                         .icon_ptr = _mc_icon(_mc_items[i].icon)};
        snprintf(item.label, sizeof(item.label), "%s", _mc_items[i].shown);
        list_addItemWithInfoNote(&_menu_manage_order, item,
                                 "A picks it up, up and down carry it,\n"
                                 "L1 and R1 to the top and the bottom,\n"
                                 "A puts it down and saves, B puts it\n"
                                 "back. Left and right move it one place.");
    }
    _mc_order_show(0); // the cursor on the first console
    menu_stack[++menu_level] = &_menu_manage_order;
    header_changed = true;
}

static void menu_orderGames(void *_)
{
    (void)_;
    _mc_order_open(MC_GAMES);
}

static void menu_orderExpert(void *_)
{
    (void)_;
    _mc_order_open(MC_EXPERT);
}

// ROM lists (robcodedev, Open MainUI 1.2.1): each console with a ROM list
// a row, Folders or Flat, written at once as "flatlist" in its config.json
// (manage_consoles.h). Flat shows the games of its subfolders in one list,
// for games kept in their own folder (SNES MSU-1); nothing is moved.
static int _mc_flat_rows[MC_MAX]; // row -> console
static int _mc_flat_count = 0;

static void _mc_action_flat(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int i = item->action_id;
    if (i < 0 || i >= _mc_count)
        return;
    bool flat = item->value == 1;
    if (mc_setFlat(_mc_items[i].config, flat))
        _mc_items[i].flat = flat;
    else {
        item->value = _mc_items[i].flat ? 1 : 0;
        __showInfoDialogButton(_mc_title(), "Could not save the change:\nthe SD card could not be written.");
    }
    all_changed = true;
}

static void _mc_flat_open(int kind)
{
    _mc_kind = kind;
    _mc_count = mc_scan(_mc_root(kind), kind, _mc_items, MC_MAX);
    _mc_flat_count = 0;
    for (int i = 0; i < _mc_count; i++)
        if (mc_mayFlatten(&_mc_items[i]))
            _mc_flat_rows[_mc_flat_count++] = i;
    list_free(&_menu_manage_flat);
    ui_tintedForget(); // its rows' icons went with it (a copy kept by address)
    _menu_manage_flat = list_createWithTitle(_mc_flat_count > 0 ? _mc_flat_count : 1, LIST_SMALL,
                                             kind == MC_EXPERT ? "Expert ROM lists" : "Games ROM lists");
    for (int r = 0; r < _mc_flat_count; r++) {
        ManagedConsole *mc = &_mc_items[_mc_flat_rows[r]];
        ListItem item = {.item_type = MULTIVALUE,
                         .value = mc->flat ? 1 : 0,
                         .value_max = 1,
                         .value_labels = {"Folders", "Flat"},
                         .action_id = _mc_flat_rows[r],
                         .action = _mc_action_flat,
                         .icon_ptr = _mc_icon(mc->icon)};
        snprintf(item.label, sizeof(item.label), "%s", mc->shown);
        list_addItemWithInfoNote(&_menu_manage_flat, item,
                                 "Folders: its subfolders as folders.\n"
                                 "Flat: the games of every subfolder in\n"
                                 "one list. Nothing is moved. Seen when\n"
                                 "Tweaks closes.");
    }
    if (_mc_flat_count == 0)
        list_addItemWithInfoNote(&_menu_manage_flat,
                                 (ListItem){.label = "No ROM lists here"},
                                 "No console of this page has a ROM\nlist of its own.");
    menu_stack[++menu_level] = &_menu_manage_flat;
    header_changed = true;
}

static void menu_flatGames(void *_)
{
    (void)_;
    _mc_flat_open(MC_GAMES);
}

static void menu_flatExpert(void *_)
{
    (void)_;
    _mc_flat_open(MC_EXPERT);
}

static void _mc_open(int kind)
{
    _mc_build(kind);
    menu_stack[++menu_level] = &_menu_manage_list;
    header_changed = true;
}

static void menu_manageGames(void *_)
{
    (void)_;
    _mc_open(MC_GAMES);
}

static void menu_manageExpert(void *_)
{
    (void)_;
    _mc_open(MC_EXPERT);
}

void menu_manageConsoles(void *_)
{
    (void)_;
    if (!_menu_manage_consoles._created) {
        _menu_manage_consoles = list_createWithTitle(6, LIST_SMALL, "Manage consoles");
        list_addItemWithInfoNote(&_menu_manage_consoles,
                                 (ListItem){.label = "Games consoles...", .action = menu_manageGames},
                                 "Show or hide the consoles of Games,\n"
                                 "Search and All games included.");
        list_addItemWithInfoNote(&_menu_manage_consoles,
                                 (ListItem){.label = "Games order...", .action = menu_orderGames},
                                 "The order of the consoles in Games:\n"
                                 "move each one up or down.");
        list_addItemWithInfoNote(&_menu_manage_consoles,
                                 (ListItem){.label = "Games ROM lists...", .action = menu_flatGames},
                                 "Each console's games in folders, or\n"
                                 "every game in one flat list.");
        // Expert only with a system in it (no RApp folder on most cards)
        if (mc_scan(MC_RAPP, true, _mc_items, MC_MAX) > 0) {
            list_addItemWithInfoNote(&_menu_manage_consoles,
                                     (ListItem){.label = "Expert consoles...", .action = menu_manageExpert},
                                     "Show or hide the systems of Expert.");
            list_addItemWithInfoNote(&_menu_manage_consoles,
                                     (ListItem){.label = "Expert order...", .action = menu_orderExpert},
                                     "The order of the systems in Expert:\n"
                                     "move each one up or down.");
            list_addItemWithInfoNote(&_menu_manage_consoles,
                                     (ListItem){.label = "Expert ROM lists...", .action = menu_flatExpert},
                                     "Each system's games in folders, or\n"
                                     "every game in one flat list.");
        }
    }
    menu_stack[++menu_level] = &_menu_manage_consoles;
    header_changed = true;
}

static void menu_manageAppsList(void *_)
{
    (void)_;
    _mc_open(MC_APPS);
}

static void menu_orderApps(void *_)
{
    (void)_;
    _mc_order_open(MC_APPS);
}

void menu_manageApps(void *_)
{
    (void)_;
    if (!_menu_manage_apps._created) {
        _menu_manage_apps = list_createWithTitle(3, LIST_SMALL, "Manage apps");
        list_addItemWithInfoNote(&_menu_manage_apps,
                                 (ListItem){.label = "Apps...", .action = menu_manageAppsList},
                                 "Show or hide the apps of Apps.");
        list_addItemWithInfoNote(&_menu_manage_apps,
                                 (ListItem){.label = "Apps order...", .action = menu_orderApps},
                                 "The order of the apps in Apps:\n"
                                 "move each one up or down.");
        list_addItemWithInfoNote(&_menu_manage_apps,
                                 (ListItem){
                                     .label = "Apps view",
                                     .item_type = MULTIVALUE,
                                     .value_max = 1,
                                     .value_labels = {"List", "Grid (default)"},
                                     .value = consoleview_apps_view(),
                                     .action = consoleview_action_apps_view},
                                 "How Apps shows the apps: a list, or a\n"
                                 "grid of eight a page with each name\n"
                                 "under its icon. Wrap around and Grid\n"
                                 "navigation (Console view) apply to\n"
                                 "the grid too.");
    }
    menu_stack[++menu_level] = &_menu_manage_apps;
    header_changed = true;
}

#endif // TWEAKS_MANAGE_CONSOLES_MENU_H__
