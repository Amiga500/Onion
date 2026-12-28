#ifndef GAME_SWITCHER_KEY_STATE_H__
#define GAME_SWITCHER_KEY_STATE_H__

#include "components/list.h"
#include "system/keymap_sw.h"
#include "system/settings.h"
#include "theme/render/dialog.h"
#include "utils/config.h"
#include "utils/input_wait.h"
#include "utils/keystate.h"

#include "gs_appState.h"
#include "gs_longpress.h"
#include "gs_menu_a.h"
#include "gs_model.h"
#include "gs_popMenu.h"
#include "gs_romscreen.h"

typedef struct {
    KeyState keystate[320];
    bool btn_a_pressed;
    bool menu_pressed;
    bool combo_key;
    bool select_pressed;
    bool select_combo_key;
    SDLKey changed_key;
    LongPress_s button_y;
    GsMenuA menu_a; // MENU+A, the recorder's hotkey: not a resume
} AppKeyState_s;

static AppKeyState_s _gs_keystate = {
    .keystate = {RELEASED},
    .btn_a_pressed = false,
    .menu_pressed = false,
    .combo_key = false,
    .select_pressed = false,
    .select_combo_key = false,
    .changed_key = SDLK_UNKNOWN,
    .button_y = {false, false, 0},
};

void removeCurrentItem()
{
    // The save state scan reads game_list, so let it finish before the
    // entries below the current one are shifted up.
    popMenu_finishScan(false);

    // Same for the romscreen prefetch worker (released at the end).
    romscreen_lockForUpdate();

    Game_s *game = &game_list[appState.current_game];

    printf_debug("removing: %s\n", game->name);
    printf_debug("linenumber: %i\n", game->recentItem.lineNo);

    if (game->romScreen != NULL) {
        SDL_FreeSurface(game->romScreen);
        game->romScreen = NULL;
    }

    file_delete_line(getMiyooRecentFilePath(), game->recentItem.lineNo);

    if (strlen(game->recentItem.imgpath) > 0 && is_file(game->recentItem.imgpath)) {
        if (strncmp(game->recentItem.imgpath, ROM_SCREENS_DIR, strlen(ROM_SCREENS_DIR)) == 0) {
            remove(game->recentItem.imgpath);
        }
    }

    // Copy next element value to current element
    for (int i = appState.current_game; i < game_list_len - 1; i++) {
        game_list[i] = game_list[i + 1];
        game_list[i].recentItem.lineNo -= 1;
        game_list[i].index -= 1;
    }

    game_list_len--;

    romscreen_unlock();
}

int checkQuitAction(void)
{
    FILE *fp;
    char prev_state[10] = "";
    file_get(fp, "/tmp/prev_state", "%9s", prev_state);
    if (strncmp(prev_state, "mainui", 6) == 0)
        return 1;
    return 0;
}

void action_confirmRemove(AppState *state)
{
    theme_renderDialog(
        screen, "Remove from history",
        "Are you sure you want to\nremove game from history?",
        true);
    render();

    KeyState *keystate = _gs_keystate.keystate;

    while (!state->quit) {
        if (_updateKeystate(keystate, &state->quit, true, NULL)) {
            if (keystate[SW_BTN_A] == PRESSED) {
                removeCurrentItem();
                if (state->current_game > 0)
                    state->current_game--;
                state->current_game_changed = true;
                loadRomScreen(state->current_game);
                state->changed = true;
                break;
            }
            if (keystate[SW_BTN_B] == PRESSED) {
                state->changed = true;
                break;
            }
        }
        keystate_rest(15); // wait for input without spinning
    }
}

void action_toggleHeader(AppState *state)
{
    state->show_legend = true;
    state->legend_start = state->last_ticks;

    if (!state->show_time && !state->show_total)
        state->show_time = true, state->show_total = false;
    else if (state->show_time && !state->show_total)
        state->show_time = true, state->show_total = true;
    else
        state->show_time = false, state->show_total = false;

    config_flag_set("gameSwitcher/showTime", state->show_time);
    pthread_mutex_lock(&meta_mutex); // read by the prefetch worker
    romscreen_prefetch_play_time = state->show_time;
    pthread_mutex_unlock(&meta_mutex);
    config_flag_set("gameSwitcher/hideTotal", !state->show_total);

    state->changed = true;
}

// The key's state in its own event, RELEASED in another key's: the direct
// input has no repeats, so a held key stays PRESSED and acted again with
// every press or release of another key.
static KeyState _gs_key(SDLKey key)
{
    return _gs_keystate.changed_key == key ? _gs_keystate.keystate[key] : RELEASED;
}

void handleUpdateKeystateMain(AppState *state)
{
    KeyState *keystate = _gs_keystate.keystate;

    if (_gs_key(SW_BTN_RIGHT) >= PRESSED) {
        if (state->current_game < game_list_len - 1) {
            state->current_game++;
            state->current_game_changed = true;
            state->changed = true;
        }
    }

    if (_gs_key(SW_BTN_LEFT) >= PRESSED) {
        if (state->current_game > 0) {
            state->current_game--;
            state->current_game_changed = true;
            state->changed = true;
        }
    }

    if (_gs_key(SW_BTN_A) == PRESSED) {
        _gs_keystate.btn_a_pressed = true;
    }
    else if (keystate[SW_BTN_A] == RELEASED && _gs_keystate.btn_a_pressed) {
        _gs_keystate.btn_a_pressed = false;
        state->quit = true;
        return;
    }

    if (_gs_key(SW_BTN_B) == PRESSED) {
        state->exit_to_menu = true;
        state->quit = true;
        return;
    }

    if (keystate[_gs_keystate.changed_key] == PRESSED && _gs_keystate.changed_key != SW_BTN_UP && _gs_keystate.changed_key != SW_BTN_DOWN)
        state->brightness_changed = false;

    if (_gs_key(SW_BTN_UP) >= PRESSED) {
        // Change brightness
        if (settings.brightness < 10) {
            settings_setBrightness(settings.brightness + 1, true, true);
        }
        state->brightness_changed = true;
        state->brightness_start = state->last_ticks;
        state->changed = true;
    }

    if (_gs_key(SW_BTN_DOWN) >= PRESSED) {
        // Change brightness
        if (settings.brightness > 0) {
            settings_setBrightness(settings.brightness - 1, true, true);
        }
        state->brightness_changed = true;
        state->brightness_start = state->last_ticks;
        state->changed = true;
    }

    if (_gs_keystate.combo_key ||
        (_gs_keystate.select_pressed && ((_gs_keystate.changed_key == SW_BTN_L2 &&
                                          keystate[SW_BTN_L2] == RELEASED) ||
                                         (_gs_keystate.changed_key == SW_BTN_R2 &&
                                          keystate[SW_BTN_R2] == RELEASED)))) {
        settings_load();
        state->brightness_changed = false;
        state->changed = true;
    }

    if (_gs_keystate.changed_key == SW_BTN_Y && keystate[SW_BTN_Y] == RELEASED) {
        if (longPress_release(&_gs_keystate.button_y)) {
            state->view_mode = state->view_mode == VIEW_FULLSCREEN ? state->view_restore : !state->view_mode;
            config_flag_set("gameSwitcher/minimal", state->view_mode == VIEW_MINIMAL);
            state->changed = true;
        }
    }

    if (_gs_key(SW_BTN_X) == PRESSED) {
        if (game_list_len != 0) {
            action_confirmRemove(state);
        }
    }

    if (state->current_game_changed) {
        popMenu_destroy();
    }
}

void handleUpdateKeystatePopMenu(AppState *state)
{
    KeyState *keystate = _gs_keystate.keystate;

    if (!state->pop_menu_list._created) {
        return;
    }

    if (_gs_key(SW_BTN_B) == PRESSED) {
        state->pop_menu_open = false;
        state->changed = true;
        return;
    }

    if (_gs_key(SW_BTN_A) == PRESSED) {
        _gs_keystate.btn_a_pressed = true;
    }
    else if (keystate[SW_BTN_A] == RELEASED && _gs_keystate.btn_a_pressed) {
        _gs_keystate.btn_a_pressed = false;
        list_activateItem(&state->pop_menu_list);

        // Actions that need a new menu (Save) only ask for it; free it now
        // that list_activateItem() is done with the item.
        if (popMenu_rebuildIfRequested()) {
            state->changed = true;
            return;
        }

        // An action may close or destroy the popup. Do not keep using the
        // ListItem pointer or list storage after the callback returns.
        if (state->quit || !state->pop_menu_open || !state->pop_menu_list._created) {
            return;
        }
    }

    if (_gs_key(SW_BTN_DOWN) >= PRESSED) {
        if (list_keyDown(&state->pop_menu_list, keystate[SW_BTN_DOWN] == REPEATING))
            state->changed = true;
    }
    else if (_gs_key(SW_BTN_UP) >= PRESSED) {
        if (list_keyUp(&state->pop_menu_list, keystate[SW_BTN_UP] == REPEATING))
            state->changed = true;
    }

    // Navigation or an action can change the active item, so reacquire it.
    ListItem *item = list_currentItem(&state->pop_menu_list);
    if (item != NULL && item->action_id == POP_MENU_ACTION_LOAD) {
        popMenu_finishScan(true);

        if (_gs_key(SW_BTN_LEFT) >= PRESSED) {
            if (g_save_state_info.selected_slot > 0) {
                g_save_state_info.selected_slot--;
                setLoadPreview();
                state->changed = true;
            }
        }
        else if (_gs_key(SW_BTN_RIGHT) >= PRESSED) {
            if (g_save_state_info.selected_slot < g_save_state_info.slot_count - 1) {
                g_save_state_info.selected_slot++;
                setLoadPreview();
                state->changed = true;
            }
        }
        else if (_gs_key(SW_BTN_X) == PRESSED) {
            popMenu_deleteSaveState();
            keystate[SW_BTN_X] = RELEASED;
        }
    }
}

void handleKeystate(AppState *state)
{
    KeyState *keystate = _gs_keystate.keystate;

    if (_updateKeystate(keystate, &state->quit, true, &_gs_keystate.changed_key)) {
        // Swap A/B: the recorder hotkey's A (keymon, physical keys) is B
        // here: with MENU held it does not go back.
        if (swapab_on() && keystate[SW_BTN_MENU] != RELEASED && keystate[SW_BTN_B] == PRESSED)
            keystate[SW_BTN_B] = REPEATING;

        if (_gs_keystate.menu_pressed && _gs_keystate.changed_key != SW_BTN_MENU)
            _gs_keystate.combo_key = true;
        if (_gs_keystate.select_pressed && _gs_keystate.changed_key != SW_BTN_SELECT)
            _gs_keystate.select_combo_key = true;

        // MENU+A starts or stops the recorder (keymon): A's release must
        // not resume the game, nor MENU's close the GameSwitcher. Read
        // from the keys' state: changed_key is only the last of the events
        // read together, and MENU and A can come in the same read.
        gsMenuA_key(&_gs_keystate.menu_a, true, keystate[SW_BTN_MENU] != RELEASED);
        gsMenuA_key(&_gs_keystate.menu_a, false, keystate[SW_BTN_A] != RELEASED);
        if (keystate[SW_BTN_A] == RELEASED && _gs_keystate.menu_a.a_with_menu &&
            !gsMenuA_aActs(&_gs_keystate.menu_a))
            _gs_keystate.btn_a_pressed = false;

        if (keystate[SW_BTN_MENU] == PRESSED)
            _gs_keystate.menu_pressed = true;

        if (_gs_keystate.menu_pressed && keystate[SW_BTN_MENU] == RELEASED) {
            if (!_gs_keystate.combo_key && !gsMenuA_menuWasCombo(&_gs_keystate.menu_a)) {
                state->quit = true;
                return;
            }
            _gs_keystate.menu_pressed = false;
            _gs_keystate.combo_key = false;
        }

        if (_gs_keystate.changed_key == SW_BTN_SELECT) {
            if (keystate[SW_BTN_SELECT] == PRESSED)
                _gs_keystate.select_pressed = true;
            if (keystate[SW_BTN_SELECT] == RELEASED) {
                if (!_gs_keystate.select_combo_key) {
                    action_toggleHeader(state);
                }
                _gs_keystate.select_pressed = false;
                _gs_keystate.select_combo_key = false;
            }
        }

        if (_gs_key(SW_BTN_START) == PRESSED) {
            state->pop_menu_open = !state->pop_menu_open;
            state->changed = true;
        }

        if (state->pop_menu_open) {
            handleUpdateKeystatePopMenu(state);
        }
        else {
            handleUpdateKeystateMain(state);
        }
    }

    // A release handled elsewhere (pop menu, confirmation dialog) never
    // reaches the release check in handleUpdateKeystateMain: reset the long
    // press here, or the next tap would count from the old press time.
    if (keystate[SW_BTN_Y] == RELEASED)
        longPress_release(&_gs_keystate.button_y);

    if (keystate[SW_BTN_Y] == PRESSED && state->view_mode != VIEW_FULLSCREEN && !state->pop_menu_open) {
        if (longPress_held(&_gs_keystate.button_y, SDL_GetTicks(), GS_LONG_PRESS_MS)) {
            state->view_restore = state->view_mode;
            state->view_mode = VIEW_FULLSCREEN;
            state->changed = true;
        }
    }
}

#endif // GAME_SWITCHER_KEY_STATE_H__