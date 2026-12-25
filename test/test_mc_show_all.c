/**
 * @file test_mc_show_all.c
 * @brief Tweaks > Home screen > Manage consoles > Show all consoles
 *
 * _mc_action_showAll() runs from list_activateItem(), which still reads the
 * row after the action. Making the page again inside the action freed that
 * row, and Tweaks crashed after "Done" (error 139, seen on a Mini Flip).
 * The real action and mc_rebuildIfPending() are cut from
 * manage_consoles_menu.h; the list is the real components/list.h, built
 * with AddressSanitizer, which stops on the read of the freed row.
 *
 * Build and run: make -f Makefile.unit test_mc_show_all
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SYSTEM_LANG_H__
typedef int lang_hash;
static char **lang_list = NULL;
#ifndef LANG_MAX
#define LANG_MAX 400
#endif
#include "components/list.h"
void SDL_FreeSurface(SDL_Surface *surface) { (void)surface; }

/* What the cut functions use from manage_consoles_menu.h and Tweaks */
#define MC_MAX 8
typedef struct {
    char config[64];
    bool hidden;
    bool made_list;
} ManagedConsole;
static ManagedConsole _mc_items[MC_MAX];
static int _mc_count = 0;
#define MC_GAMES 0
#define MC_APPS 2
static int _mc_kind = MC_GAMES;
static const char *_mc_title(void) { return "Manage consoles"; }
static List _menu_manage_list;
static bool all_changed = false;
static int builds = 0, saved = 0;

static bool _confirmReset(const char *t, const char *m)
{
    (void)t;
    (void)m;
    return true;
}
static void _notifyResetDone(const char *t) { (void)t; }
static void __showInfoDialogButton(const char *t, const char *m)
{
    (void)t;
    (void)m;
}
static bool _mc_isMadeList(ManagedConsole *mc) { return mc->made_list; }
static bool mc_setHidden(const char *config, bool hidden)
{
    (void)config;
    (void)hidden;
    saved++;
    return true;
}

static void _mc_action_showAll(void *pt);

/* The page: the two rows for the whole page, then one per console */
static void _mc_build(int kind)
{
    (void)kind;
    builds++;
    list_free(&_menu_manage_list);
    _menu_manage_list = list_createWithTitle(_mc_count + 2, LIST_SMALL, "Games");
    list_addItem(&_menu_manage_list, (ListItem){.label = "Refresh"});
    list_addItem(&_menu_manage_list, (ListItem){.label = "Show all consoles", .action = _mc_action_showAll});
    for (int i = 0; i < _mc_count; i++)
        list_addItem(&_menu_manage_list, (ListItem){.item_type = TOGGLE, .value = _mc_items[i].hidden ? 0 : 1, .action_id = i});
}

#include MC_SHOW_ALL_FNS

static void setup(void)
{
    _mc_count = 3;
    for (int i = 0; i < _mc_count; i++) {
        snprintf(_mc_items[i].config, sizeof(_mc_items[i].config), "c%d", i);
        _mc_items[i].hidden = true;
        _mc_items[i].made_list = i == 2;
    }
    builds = saved = 0;
    _menu_manage_list = (List){0};
    _mc_build(MC_GAMES);
    builds = 0;
    _menu_manage_list.active_pos = 1;
}

/* A on Show all consoles: no crash, the hidden consoles saved as shown
 * (the ones with a list to make aside), and the page made again afterwards with the cursor
 * where it was. */
TEST(show_all_consoles_does_not_free_the_row_in_use)
{
    setup();
    list_activateItem(&_menu_manage_list);
    ASSERT_EQ(saved, 2);
    ASSERT_TRUE(all_changed);
    ASSERT_TRUE(mc_rebuildIfPending());
    ASSERT_EQ(builds, 1);
    ASSERT_EQ(_menu_manage_list.active_pos, 1);
    ASSERT_EQ(_menu_manage_list.items[2].value, 1);
    ASSERT_EQ(_menu_manage_list.items[4].value, 0);
    /* once only */
    ASSERT_FALSE(mc_rebuildIfPending());
    ASSERT_EQ(builds, 1);
    list_free(&_menu_manage_list);
}

int main(void)
{
    RUN_TEST(show_all_consoles_does_not_free_the_row_in_use);
    TEST_REPORT();
    return test_failures;
}
