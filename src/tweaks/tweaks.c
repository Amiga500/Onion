#include <dirent.h>
#include <linux/input.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "components/list.h"
#include "system/battery.h"
#include "system/device_model.h"
#include "system/display.h"
#include "system/keymap_sw.h"
#include "system/lang.h"
#include "system/settings.h"
#include "theme/background.h"
#include "theme/sound.h"
#include "theme/theme.h"
#include "utils/file.h"
#include "utils/keystate.h"
#include "utils/log.h"
#include "utils/sdl_init.h"
#include "utils/sdl_keymaps.h"

#include "./appstate.h"
#include "./info_dialog.h"
#include "./menus.h"
#include "./tiles_render.h"
#include "./accent_palette_render.h"
#include "./accent_finetune_render.h"
#include "./look_preview.h"
#include "./look_editor.h"
#include "./code_rain.h"

// The key of an order page's pick-up (main_menu.h), in mc_orderKeys' order
static int order_key(KeyState *ks, SDLKey changed)
{
    if (ks[SW_BTN_UP] >= PRESSED)
        return ORDER_KEY_UP;
    if (ks[SW_BTN_DOWN] >= PRESSED)
        return ORDER_KEY_DOWN;
    if (ks[SW_BTN_LEFT] >= PRESSED)
        return ORDER_KEY_LEFT;
    if (ks[SW_BTN_RIGHT] >= PRESSED)
        return ORDER_KEY_RIGHT;
    if (ks[SW_BTN_A] == PRESSED)
        return ORDER_KEY_A;
    if (ks[SW_BTN_B] == PRESSED)
        return ORDER_KEY_B;
    if (changed == SW_BTN_MENU)
        return ORDER_KEY_MENU;
    return ORDER_KEY_OTHER;
}

// The tile the selection left since the page was last drawn, -1 for none
static int tiles_moved_from = -1;

// UP, DOWN, LEFT and RIGHT on the tiles (simple_mode.h): false for
// another key.
static bool tiles_key(KeyState *ks, bool *changed)
{
    int dir;
    if (ks[SW_BTN_UP] >= PRESSED)
        dir = TILES_UP;
    else if (ks[SW_BTN_DOWN] >= PRESSED)
        dir = TILES_DOWN;
    else if (ks[SW_BTN_LEFT] >= PRESSED)
        dir = TILES_LEFT;
    else if (ks[SW_BTN_RIGHT] >= PRESSED)
        dir = TILES_RIGHT;
    else
        return false;
    List *list = menu_stack[menu_level];
    int to = tiles_move(list->active_pos, list->item_count, dir);
    *changed = to != list->active_pos;
    if (*changed && tiles_moved_from < 0)
        tiles_moved_from = list->active_pos;
    list->active_pos = to;
    return true;
}

// The keys of the Custom accent's two pages, the palette
// (accent_palette.h) and Fine tune (accent_custom.h): false for the others
// (B, SELECT, MENU, UP and DOWN between the bars), which do what they do on
// every page.
static bool accentCustom_key(KeyState *ks, SDLKey changed_key, bool *changed)
{
    bool palette = accentPalette_shown();
    int dir;
    if (!palette && (ks[SW_BTN_UP] >= PRESSED || ks[SW_BTN_DOWN] >= PRESSED))
        return false;
    if (ks[SW_BTN_UP] >= PRESSED)
        dir = ACCENT_PAL_UP;
    else if (ks[SW_BTN_DOWN] >= PRESSED)
        dir = ACCENT_PAL_DOWN;
    else if (ks[SW_BTN_LEFT] >= PRESSED)
        dir = ACCENT_PAL_LEFT;
    else if (ks[SW_BTN_RIGHT] >= PRESSED)
        dir = ACCENT_PAL_RIGHT;
    else if (ks[SW_BTN_A] == PRESSED && changed_key == SW_BTN_A) {
        accentCustom_save();
        header_changed = true;
        *changed = true;
        return true;
    }
    else if (ks[SW_BTN_X] == PRESSED && changed_key == SW_BTN_X) {
        if (palette)
            accentPalette_fineTune();
        else
            accentCustom_balance(accent_customColour());
        *changed = true;
        return true;
    }
    else
        return ks[SW_BTN_A] >= PRESSED || ks[SW_BTN_X] >= PRESSED || ks[SW_BTN_Y] >= PRESSED;
    if (palette)
        *changed = accentPal_move(&accent_palette, dir);
    else
        *changed = accentCustom_step(accent_customColour(), _menu_accent_custom.active_pos,
                                     dir == ACCENT_PAL_RIGHT ? 1 : -1);
    return true;
}

#define FRAMES_PER_SECOND 60

bool check_menuHasChanges(List *menu)
{
    bool modified = false;
    if (menu->_created) {
        for (int i = 0; i < menu->item_count; i++) {
            ListItem *item = &menu->items[i];
            if (item->item_type != ACTION) {
                modified |= item->value != item->_reset_value;
            }
        }
    }
    return modified;
}

void check_networkChanged(void)
{
    bool modified = temp_flag_get("network_changed");
    modified |= check_menuHasChanges(&_menu_network);
    modified |= check_menuHasChanges(&_menu_telnet);
    modified |= check_menuHasChanges(&_menu_ftp);
    modified |= check_menuHasChanges(&_menu_http);
    modified |= check_menuHasChanges(&_menu_ssh);
    modified |= check_menuHasChanges(&_menu_date_time);
    temp_flag_set("network_changed", modified);
}

// The scrolling row's pixels from the picture to the screen, copied in
// memory. On the Mini+ the screen's memory is the panel's, turned 180
// degrees: the console's SDL turns the picture when it copies it there.
// Its hardware copy of the row's rectangle alone put it 6 px off (a row at
// y 212, 50 high, went to 480 - 212 - 50 = 218 turned): a line of the
// selection stayed above it (Amiga500's video). The whole picture is right but
// slow (33 frames a second against 50); a plain copy of the row came out
// upside down.
//
// So the first time, the screen's memory as the last frame left it (copied
// the usual way, long done: the hardware copy runs on its own, read at
// once it was not there yet, Amiga500's log) is compared with the picture at
// 256 points outside the row, straight and turned: the way that matches
// them all is used for the rows from then on (each pixel (x, y) to (x, y),
// or to (w-1-x, h-1-y)). Neither for sure (another panel, other formats
// or sizes, or no answer in a few frames): always the whole picture, as
// before. With the measure on (config/.tweaksFps), /tmp/tweaks_fps.log
// says which.
enum { PUTROW_UNKNOWN = -1, PUTROW_STRAIGHT, PUTROW_TURNED, PUTROW_WHOLE };
static int putrow_mode = PUTROW_UNKNOWN;
static int putrow_straight = 0, putrow_turned = 0, putrow_points = 0, putrow_tries = 0;
#define PUTROW_MAX_TRIES 8

static bool tweaks_lockBoth(void)
{
    if (SDL_LockSurface(screen) != 0)
        return false;
    if (SDL_LockSurface(video) != 0) {
        SDL_UnlockSurface(screen);
        return false;
    }
    return true;
}

static void tweaks_unlockBoth(void)
{
    SDL_UnlockSurface(video);
    SDL_UnlockSurface(screen);
}

static Uint32 tweaks_pixel(SDL_Surface *s, int x, int y)
{
    return ((Uint32 *)((Uint8 *)s->pixels + y * s->pitch))[x] & 0xFFFFFF;
}

static int tweaks_putRowMode(const SDL_Rect *row)
{
    if (screen->format->BytesPerPixel != 4 || video->format->BytesPerPixel != 4 ||
        screen->format->Rmask != video->format->Rmask ||
        screen->format->Gmask != video->format->Gmask ||
        screen->format->Bmask != video->format->Bmask ||
        video->w != screen->w || video->h != screen->h || !tweaks_lockBoth())
        return PUTROW_WHOLE;
    const int w = screen->w, h = screen->h;
    putrow_straight = putrow_turned = putrow_points = 0;
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) {
            int x = w * (2 * i + 1) / 32 + i % 3, y = h * (2 * j + 1) / 32 + j % 3;
            // not the row just drawn, nor where it is turned
            if ((y >= row->y && y < row->y + row->h) ||
                (h - 1 - y >= row->y && h - 1 - y < row->y + row->h))
                continue;
            Uint32 p = tweaks_pixel(screen, x, y);
            putrow_straight += tweaks_pixel(video, x, y) == p;
            putrow_turned += tweaks_pixel(video, w - 1 - x, h - 1 - y) == p;
            putrow_points++;
        }
    tweaks_unlockBoth();
    if (putrow_points > 0 && putrow_straight == putrow_points && putrow_turned < putrow_points)
        return PUTROW_STRAIGHT;
    if (putrow_points > 0 && putrow_turned == putrow_points && putrow_straight < putrow_points)
        return PUTROW_TURNED;
    // Neither: maybe the last frame's copy had not landed yet (frames
    // run back to back after a slow step); asked again next time
    return PUTROW_UNKNOWN;
}

static void tweaks_putRow(SDL_Rect *row)
{
    SDL_Rect r = *row;
    if (r.x < 0 || r.y < 0 || r.w <= 0 || r.h <= 0 ||
        r.x + r.w > screen->w || r.y + r.h > screen->h) {
        SDL_BlitSurface(screen, NULL, video, NULL);
        return;
    }
    // A few tries: decided once for all on the first frame, a copy still
    // on its way left the whole picture for the session (review,
    // 4.5.1). Each frame without an answer puts out the whole picture.
    if (putrow_mode == PUTROW_UNKNOWN) {
        putrow_mode = tweaks_putRowMode(&r);
        if (putrow_mode == PUTROW_UNKNOWN && ++putrow_tries >= PUTROW_MAX_TRIES)
            putrow_mode = PUTROW_WHOLE;
    }
    if (putrow_mode == PUTROW_UNKNOWN || putrow_mode == PUTROW_WHOLE || !tweaks_lockBoth()) {
        SDL_BlitSurface(screen, NULL, video, NULL);
        return;
    }
    for (int y = r.y; y < r.y + r.h; y++) {
        const Uint32 *src = (const Uint32 *)((Uint8 *)screen->pixels + y * screen->pitch);
        if (putrow_mode == PUTROW_TURNED) {
            Uint32 *dst = (Uint32 *)((Uint8 *)video->pixels + (video->h - 1 - y) * video->pitch);
            for (int x = r.x; x < r.x + r.w; x++)
                dst[video->w - 1 - x] = src[x];
        }
        else
            memcpy((Uint32 *)((Uint8 *)video->pixels + y * video->pitch) + r.x, src + r.x, r.w * 4);
    }
    tweaks_unlockBoth();
}

// Games > Layout: "Resizing icons..." while a row change makes the icons again
// (game_lists.h), over the menu being left.
static void tweaks_rescaleBusy(bool shown)
{
    if (shown) {
        theme_clearDialogProgress();
        _toolDialog("Games", "Resizing icons...", false);
        return;
    }
    SDL_FreeSurface(_tool_bg_cache);
    _tool_bg_cache = NULL;
    all_changed = true;
}

int main(int argc, char *argv[])
{
    log_setName("tweaks");
    print_debug("Debug logging enabled");

    getDeviceModel();

    char apply_tool[STR_MAX] = "";
    bool use_display = true;
    const char *search_answer = NULL; // Search settings: the keyboard's answer (launch.sh)
    const char *start_page = NULL;    // --page look-editor: see tweaks_openPage

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--apply_tool") == 0)
            strncpy(apply_tool, argv[++i], STR_MAX - 1);
        else if (strcmp(argv[i], "--no_display") == 0)
            use_display = false;
        else if (strcmp(argv[i], "--search") == 0 && i + 1 < argc)
            search_answer = argv[++i];
        else if (strcmp(argv[i], "--page") == 0 && i + 1 < argc)
            start_page = argv[++i];
    }

    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    if (use_display || strlen(apply_tool) == 0)
        SDL_InitDefault();

    settings_load();

    lang_load();

    // Apply tool via command line
    if (strlen(apply_tool) > 0) {
        for (int i = 0; i < NUM_TOOLS; i++) {
            if (strncmp(tools_short_names[i], apply_tool, STR_MAX - 1) == 0) {
                printf("Tool '%s':\n", tools_short_names[i]);
                (*tools_pt[i])(NULL);
                break;
            }
        }
        return 0;
    }

    codeRain_open();

    int battery_percentage = battery_getPercentage();
    int footer_info_shown = -1; // the SELECT hint as last drawn (-1: never)
    int footer_x_shown = -1;    // the X hint as last drawn: 0 none, 1 SEARCH, 2 FINE TUNE, 3 BALANCE
    bool footer_preview_shown = false; // the preview-bg under the footer, as last drawn

    menu_root();
    search_resume(search_answer);
    const int start_level = tweaks_openPage(start_page); // 0: the first page, as usual
    gamelists_busy = tweaks_rescaleBusy;

    uint32_t acc_ticks = 0, last_ticks = SDL_GetTicks(),
             time_step = 1000 / FRAMES_PER_SECOND;

    bool menu_combo_pressed = false;
    bool key_changed = false;
    SDLKey changed_key = SDLK_UNKNOWN;

    bool show_help_tooltip = start_level == 0 && !config_flag_get(".tweaksHelpCompleted");
    bool show_tiles_intro = start_level == 0 && tiles_introDue(!show_help_tooltip, config_flag_get(TWEAKS_TILES_INTRO_FLAG));
    if (start_level == 0 && !config_flag_get(TWEAKS_TILES_INTRO_FLAG))
        config_flag_set(TWEAKS_TILES_INTRO_FLAG, true);
    theme_listCanScroll = true; // redrawn below while a row scrolls
    theme_listArrowsAlways = true;
    theme_listDefaultBriefly = true;
    // Look > Hints and notes > Notes under the list
    theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));

    // Measure (config/.tweaksFps): while a row scrolls, one line a second in
    // /tmp/tweaks_fps.log, the frames drawn (only the row, or everything).
    const bool fps_log = config_flag_get(".tweaksFps");
    uint32_t fps_at = SDL_GetTicks();
    int fps_row = 0, fps_full = 0;

    while (!quit) {
        uint32_t ticks = SDL_GetTicks();
        acc_ticks += ticks - last_ticks;
        last_ticks = ticks;

        if (updateKeystate(keystate, &quit, keys_enabled, &changed_key)) {
            if (keystate[SW_BTN_MENU] >= PRESSED && changed_key != SW_BTN_MENU)
                menu_combo_pressed = true;

            // Games order: a console picked up with A (manage_consoles_menu.h)
            if (mc_orderKeys(keystate, changed_key, &key_changed)) {
            }
            // Settings order: the same with a setting (main_menu.h)
            else if (setorder_pickKey(order_key(keystate, changed_key), &key_changed)) {
            }
            // The first page's tiles (simple_mode.h)
            else if (tweaks_onTiles() && tiles_key(keystate, &key_changed)) {
            }
            // The Custom accent's palette and Fine tune
            else if ((accentPalette_shown() || accentFineTune_shown()) && accentCustom_key(keystate, changed_key, &key_changed)) {
            }
            else if (lookEditor_shown() && lookEditor_key(keystate, changed_key, &key_changed)) {
            }
            else if (keystate[SW_BTN_UP] >= PRESSED) {
                key_changed = list_keyUp(menu_stack[menu_level], keystate[SW_BTN_UP] == REPEATING);
            }
            else if (keystate[SW_BTN_DOWN] >= PRESSED) {
                key_changed = list_keyDown(menu_stack[menu_level], keystate[SW_BTN_DOWN] == REPEATING);
            }
            else if (keystate[SW_BTN_LEFT] >= PRESSED) {
                key_changed = list_keyLeft(menu_stack[menu_level], keystate[SW_BTN_LEFT] == REPEATING);
            }
            else if (keystate[SW_BTN_RIGHT] >= PRESSED) {
                key_changed = list_keyRight(menu_stack[menu_level], keystate[SW_BTN_RIGHT] == REPEATING);
            }
            else if (keystate[SW_BTN_Y] == PRESSED) {
                key_changed = list_resetCurrentItem(menu_stack[menu_level]);
            }
            // X on the first page: search (settings_search.h), on its own
            // press only (another key while X is down did it again)
            else if (keystate[SW_BTN_X] == PRESSED && changed_key == SW_BTN_X && menu_level == 0) {
                sound_change();
                menu_search(NULL);
            }
            else if (keystate[SW_BTN_SELECT] == PRESSED) {
                // Always, even when the note box under the list shows the
                // note whole: the window has it in larger text.
                if (list_hasInfoNote(menu_stack[menu_level])) {
                    sound_change();
                    showInfoDialog(menu_stack[menu_level]);
                }
            }
            else if (keystate[SW_BTN_A] == PRESSED) {
                // An empty menu has no current item ("Edit app icon" for an
                // app no icon pack has an icon for, "Edit expert icon" with
                // no Expert system): A crashed Tweaks there
                ListItem *current = list_currentItem(menu_stack[menu_level]);
                bool has_action = current != NULL && current->action != NULL;
                if (has_action) {
                    sound_change();
                    skip_next_change = true;
                }
                key_changed = list_activateItem(menu_stack[menu_level]) || header_changed;
                // Manage consoles > Show all consoles: its page made again now
                if (mc_rebuildIfPending())
                    key_changed = true;
                // The action may have read the release itself (a dialog). A
                // plain RELEASED here turned every key repeat of a held A
                // into a new press, running the action again and again.
                if (has_action)
                    keystate[SW_BTN_A] = keystate_resync(SW_BTN_A);
            }
            else if (changed_key == SW_BTN_MENU && keystate[SW_BTN_MENU] == RELEASED) {
                if (!menu_combo_pressed)
                    quit = true;
                menu_combo_pressed = false;
            }
            else if (keystate[SW_BTN_B] == PRESSED) {
                if (menu_level == 0)
                    quit = true;
                else {
                    if (menu_stack[menu_level] == &_menu_game_lists_layout)
                        gamelists_on_menu_exit();
                    if (menu_stack[menu_level] == &_menu_cover_look)
                        coverlook_on_menu_exit(true);
                    accentCustom_onBack();
                    menu_stack[menu_level] = NULL;
                    menu_level--;
                    header_changed = true;
                    key_changed = true;
                }
            }

            if (!skip_next_change) {
                if (key_changed)
                    sound_change();
            }
            else
                skip_next_change = false;

            list_changed = list_changed || key_changed;
            key_changed = false;
        }

        // Opened on a page of its own (--page): left, Tweaks closes, and what
        // was chosen there is applied below, as when MENU closes it
        if (menu_level < start_level)
            break;

        // The accent colour chosen, once its page is left (actions.h).
        // Before all_changed is read below: applied after it, the redraw
        // it asks for was dropped (robcodedev, 4.5.1 beta 6).
        accent_applyPending(false);
        lookEditor_followCustom();
        // Swap A/B in menus changed: from now on here too
        if (swapab_applyPending(keystate))
            all_changed = true;

        // A search result chosen: its page, on its row (menus.h)
        if (search_open_pending >= 0)
            menu_searchOpen();

        if (reset_menus && !lookEditor_isOpen())
            menu_resetAll();

        if (all_changed) {
            header_changed = true;
            list_changed = true;
            footer_changed = true;
            battery_changed = true;
        }

        if (quit)
            break;

        if (show_tiles_intro) {
            show_tiles_intro = false;
            // the button under it, A or B as the keys are set (not in the text)
            __showInfoDialogButton("Tweaks has a new menu",
                                   "Every option is now under one\n"
                                   "of the six tiles.\n"
                                   " \n"
                                   "To find one, press X and type\n"
                                   "its name.");
        }

        if (show_help_tooltip) {
            show_help_tooltip = false;
            config_flag_set(".tweaksHelpCompleted", true);
            __showInfoDialogButton("Welcome to Tweaks!",
                                   ":: TOOLTIPS ::\n"
                                   " \n"
                                   "The selected option is described\n"
                                   "at the bottom. Press SELECT to\n"
                                   "read it in larger text.");
        }

        if (battery_hasChanged(ticks, &battery_percentage))
            battery_changed = true;

        blf_changing = exists("/tmp/blue_light_script.lock");

        if (acc_ticks >= time_step) {
            // A volume or brightness key during a bar preview (osd_follow.h)
            if (tweaks_followKeymon(ticks)) {
                header_changed = true;
                list_changed = true;
                footer_changed = true;
                battery_changed = true;
            }
            // A long value or label on the selected row scrolls: redrawn
            // every frame while it does (2-3 px each, list.h), none
            // otherwise. Every 33 ms it was slow or jerky (robcodedev).
            // When nothing else changed, only that row is drawn and only its
            // lines are put on the screen (below): the whole list at every
            // frame was too much work for 60 a second (robcodedev).
            // In the rests at each end the text does not move: no redraw.
            bool scroll_frame = theme_listValueScrolling && theme_listScrollMoves();
            // "(default)" on the selected row goes after a moment
            if (theme_listDefaultMarkEnds())
                list_changed = true;
            if (isMenu(&_menu_date_time) || isMenu(&_menu_user_blue_light)) {
                if (isMenu(&_menu_date_time)) {
                    if (_writeDateString(_menu_date_time.items[0].label)) {
                        list_changed = true;
                    }
                }
                if (IS_MIYOO_PLUS_OR_FLIP()) {
                    if (isMenu(&_menu_user_blue_light)) {
                        if (_writeDateString(_menu_user_blue_light.items[0].label)) {
                            list_changed = true;
                        }
                    }
                }
            }
            if (isMenu(&_menu_network) || isMenu(&_menu_wifi)) {
                network_loadState();
                if (netinfo_getIpAddress(ip_address_label, network_state.hotspot ? "wlan1" : "wlan0")) {
                    if (_menu_network._created)
                        strcpy(_menu_network.items[0].label, ip_address_label);
                    if (_menu_wifi._created)
                        strcpy(_menu_wifi.items[0].label, ip_address_label);
                    list_changed = true;
                }
            }

            if (scroll_frame && !list_changed && !header_changed && !footer_changed && !battery_changed) {
                SDL_Rect row;
                bool row_drawn = false;
                for (int pass = codeRain_first(false); pass >= 0; pass = codeRain_next(pass))
                    row_drawn = theme_renderListActiveRow(screen, menu_stack[menu_level], &row);
                if (row_drawn) {
                    codeRain_page(row.y < 0 ? 0 : row.y, row.y + row.h > 480 ? 480 : row.y + row.h);
                    tweaks_putRow(&row);
                    SDL_Flip(video);
                    fps_row++;
                }
                else
                    list_changed = true;
            }
            else if (scroll_frame)
                list_changed = true;
            if (scroll_frame && list_changed)
                fps_full++;
            if (fps_log && ticks - fps_at >= 1000) {
                if (fps_row + fps_full > 0) {
                    FILE *fp = fopen("/tmp/tweaks_fps.log", "a");
                    if (fp) {
                        fprintf(fp, "%d frames/s while scrolling: %d the row only, %d all; row copy %s (straight %d, turned %d of %d)\n",
                                (fps_row + fps_full) * 1000 / (int)(ticks - fps_at), fps_row, fps_full,
                                putrow_mode == PUTROW_STRAIGHT ? "straight" : putrow_mode == PUTROW_TURNED ? "turned" : putrow_mode == PUTROW_WHOLE ? "whole picture" : "not yet",
                                putrow_straight, putrow_turned, putrow_points);
                        fclose(fp);
                    }
                }
                fps_at = ticks;
                fps_row = fps_full = 0;
            }

            const bool editor = lookEditor_shown();
            // the preview asked for, before the page is drawn; then the
            // choices round it, one at a time
            if (editor && lookEditor_next(screen, header_changed || list_changed || footer_changed || battery_changed))
                list_changed = true;
            if (editor && (header_changed || list_changed || footer_changed || battery_changed)) {
                lookEditor_render(screen, battery_percentage);
                SDL_BlitSurface(screen, NULL, video, NULL);
                SDL_Flip(video);
                header_changed = list_changed = footer_changed = battery_changed = false;
            }

            const bool page_changed = header_changed || list_changed || footer_changed || battery_changed;
            for (int pass = page_changed || !code_rain.on ? codeRain_first(all_changed) : -1; pass >= 0; pass = codeRain_next(pass)) {
                if (header_changed || battery_changed) {
                    /* Test branch (unified look): the path to this page. */
                    const char *path[5];
                    int levels = 0;
                    for (int i = 0; i <= menu_level && levels < 5; i++)
                        if (menu_stack[i] != NULL && menu_stack[i]->title[0])
                            path[levels++] = menu_stack[i]->title;
                    theme_renderHeaderPath(screen, path, levels);
                }

                if (list_changed) {
                    if (tweaks_onTiles())
                        theme_renderTiles(screen, menu_stack[menu_level],
                                          all_changed || header_changed || footer_changed ? -1 : tiles_moved_from);
                    else if (accentPalette_shown())
                        theme_renderAccentPalette(screen, &accent_palette);
                    else if (accentFineTune_shown())
                        theme_renderAccentFineTune(screen, menu_stack[menu_level], accent_customColour());
                    else
                        theme_renderList(screen, menu_stack[menu_level]);
                }

                // SELECT opens the selected item's info box (the first-run
                // tooltip says so once): its hint is in the footer whenever the
                // item has one, so the footer is drawn again when that changes.
                // It was left out when the box under the list showed the note
                // whole, but SELECT opens the window then too (in larger text):
                // the hint came and went from row to row (4.5.1, Amiga500).
                // Look > Hints and notes > SELECT INFO in the footer: off, never shown;
                // SELECT still opens the note (a tester, zazzagone).
                int info_now = list_hasInfoNote(menu_stack[menu_level]) &&
                                       !config_flag_get(".tweaksInfoHintOff")
                                   ? 1
                                   : 0;
                if (info_now != footer_info_shown && !editor)
                    footer_changed = true;
                // A list with a preview-bg taller than the list: the footer
                // draws the rest of it beneath its bar (render/footer.h), so it
                // is drawn again when that comes or goes.
                if (footer_preview_bg != footer_preview_shown && !editor)
                    footer_changed = true;

                // X's hint: search on the first page, or the Custom accent's keys
                int x_now = accentPalette_shown() ? 2 : accentFineTune_shown() ? 3 : tweaks_onFirstPage() ? 1 : 0;
                if (x_now != footer_x_shown && !editor)
                    footer_changed = true;

                if (footer_changed) {
                    footer_info_shown = info_now;
                    footer_x_shown = x_now;
                    footer_preview_shown = footer_preview_bg;
                    theme_renderFooter(screen);
                    if (x_now >= 2)
                        theme_renderStandardHintX(screen, "SAVE", lang_get(LANG_BACK, LANG_FALLBACK_BACK),
                                                  x_now == 2 ? "FINE TUNE" : "BALANCE");
                    else if (x_now == 1)
                        theme_renderStandardHintX(screen, lang_get(LANG_SELECT, LANG_FALLBACK_SELECT),
                                                  lang_get(LANG_BACK, LANG_FALLBACK_BACK), "SEARCH");
                    else
                        theme_renderStandardHintSelect(screen, lang_get(LANG_SELECT, LANG_FALLBACK_SELECT),
                                                       lang_get(LANG_BACK, LANG_FALLBACK_BACK),
                                                       info_now ? "INFO" : NULL);
                }

                // The tiles have no page number
                if ((footer_changed || list_changed) && x_now == 0)
                    theme_renderFooterStatus(screen, menu_stack[menu_level]->active_pos + 1, menu_stack[menu_level]->item_count);

                if (header_changed || battery_changed)
                    theme_renderHeaderBattery(screen, battery_percentage);
            }

            const bool page_drawn = header_changed || list_changed || footer_changed || battery_changed;
            if (page_drawn) {
                const int top = header_changed || battery_changed ? 0 : (list_changed ? 60 : 420);
                codeRain_page(top, list_changed || footer_changed ? 480 : 60);
            }
            // Still in the Look editor, and while a bar is shown over the page
            const bool rain_moved = !editor && !osd_thread_active && codeRain_frame(ticks);
            if (page_drawn || rain_moved) {
                SDL_BlitSurface(screen, NULL, video, NULL);
                SDL_Flip(video);
            }

            if (blf_changing != prev_blf_changing) {
                reset_menus = true;
                prev_blf_changing = blf_changing;
            }

            header_changed = false;
            footer_changed = false;
            list_changed = false;
            battery_changed = false;
            all_changed = false;
            tiles_moved_from = -1;

            acc_ticks -= time_step;
        }

        // Idle until the next frame instead of spinning on a CPU core
        if (acc_ticks < time_step)
            SDL_Delay(time_step - acc_ticks);
    }

    // Tweaks closed with MENU from the Look editor: its second process, and a
    // picture it was having read, end before MainUI starts
    lookEditor_forget();

    // A colour chosen just before leaving (actions.h)
    accent_applyPending(true);

    // Cover look changes, Tweaks closed with MENU from its page: written
    // now, with the error shown while the screen is still there.
    coverlook_on_menu_exit(true);

    // Clear the screen when exiting
    SDL_FillRect(video, NULL, 0);
    SDL_Flip(video);

    // Rows changed and Tweaks closed with MENU, without going back from
    // Layout with B: resize the theme's list icons now. Does nothing
    // when no resize is pending. No message: the screen is cleared already.
    gamelists_busy = NULL;
    gamelists_on_menu_exit();

    settings_save();
    value_setFrameThrottle();
    value_setSwapTriggers();

    if (DEVICE_ID == MIYOO354) {
        value_setLcdVoltage();
    }
    if (HAS_WIFI()) {
        check_networkChanged();
    }

    Mix_CloseAudio();

    network_freeSmbShares();
    diags_freeEntries();

    // A bar's preview (width, style, volume color) draws on the screen for
    // 2 s from its own thread: stopped before the screen's memory goes, or
    // leaving Tweaks within those 2 s crashed it ("Fatal error occurred",
    // Amiga500, trying the volume colors).
    osd_hideBar();

    display_close();

    lang_free();
    codeRain_close();
    menu_free_all();
    theme_renderHeader_cleanup();
    theme_renderStandardHint_cleanup();
    theme_renderDialog_cleanup();
    resources_free();
    SDL_FreeSurface(screen);
    SDL_FreeSurface(video);

#ifndef PLATFORM_MIYOOMINI
    msleep(200); // to clear SDL input on quit
#endif

    SDL_Quit();

    return EXIT_SUCCESS;
}
