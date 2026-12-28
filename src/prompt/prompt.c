#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_ttf.h>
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
#include "system/display.h"
#include "system/keymap_hw.h"
#include "system/keymap_sw.h"
#include "system/lang.h"
#include "system/settings.h"
#include "theme/background.h"
#include "theme/sound.h"
#include "theme/theme.h"
#include "utils/input_wait.h"
#include "utils/keystate.h"
#include "utils/log.h"
#include "utils/sdl_init.h"
#include "utils/signal_handler.h"
#include "utils/sdl_keymaps.h"

#include "prompt_dialog.h"
#include "prompt_colour.h"
#include "prompt_args.h"
#include "prompt_checks.h"
#include "prompt_cards_render.h"

#define FRAMES_PER_SECOND 60
#define SHUTDOWN_TIMEOUT 500

#define MAX_ELEMENTS 1000 // the file lists of the PDF Reader and Video Player (new UI)

static bool quit = false;
static KeyState keystate[320] = {(KeyState)0};

void __showInfoDialog(const char *title, const char *message)
{
    bool confirm_quit = false;
    SDLKey changed_key = SDLK_UNKNOWN;

    SDL_Surface *background_surface = SDL_CreateRGBSurface(SDL_HWSURFACE, 640, 480, 32, 0, 0, 0, 0);
    SDL_BlitSurface(screen, NULL, background_surface, NULL);

    theme_renderDialogWrapped(screen, title, message);
    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);

    while (!confirm_quit) {
        if (updateKeystate(keystate, &confirm_quit, true, &changed_key)) {
            if ((changed_key == SW_BTN_A || changed_key == SW_BTN_B || changed_key == SW_BTN_SELECT) && keystate[changed_key] == PRESSED) {
                confirm_quit = true;
                sound_change();
            }
        }
        input_wait(15); // wait for input without spinning
    }
    SDL_FreeSurface(background_surface);
}

void showInfoDialog(List *list)
{
    ListItem *item = list_currentItem(list);
    __showInfoDialog(item->label, item->info_note);
}

static void sigHandler(int sig)
{
    signal_handler_quit(&quit, sig);
}

int main(int argc, char *argv[])
{
    print_debug("Debug logging enabled, prompt v2!");

    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    int pargc = 0;
    char **pargs = NULL;
    char title_str[STR_MAX] = "";
    char parent_str[STR_MAX] = "";
    bool menu_code = false;
    /* New UI: the scraper's and the OTA's messages run to 14 lines (300+
     * bytes); STR_MAX cut them mid-word. */
    char message_str[2048] = "";
    char index_file[STR_MAX] = "";
    char checks[33] = ""; // the switches of --checks (prompt_checks.h)
    char checks_file[STR_MAX] = "";
    bool required = false;
    /* The message on the left, as the choices under it (centred lines of
     * different lengths made a ragged paragraph). --center for a window
     * that wants it centred; --left is kept for the scripts that pass it. */
    bool message_left = true;
    int selected = 0;
    bool has_info = false;
    bool dialog_asked = false;
    bool cards_asked = false;

    pargs = malloc(MAX_ELEMENTS * sizeof(char *));

    int i;
    for (i = 1; i < argc; i++) {
        if (argv[i][0] == '-') {
            if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--title") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(title_str, value, STR_MAX - 1);
                continue;
            }
            /* New UI: the app the question belongs to, shown before the
             * title as a path ("Scraper > Configuration"), with its icon. */
            if (strcmp(argv[i], "--menu-code") == 0) {
                menu_code = true;
                continue;
            }
            /* The chosen index, written to a file: the exit status holds
             * only 0-255, and 254/255 mean MENU and B, so a list longer
             * than 254 items needs this (shellect's native lists). */
            if (strcmp(argv[i], "--index-file") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(index_file, value, STR_MAX - 1);
                continue;
            }
            if (strcmp(argv[i], "--checks") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(checks, value, sizeof(checks) - 1);
                continue;
            }
            if (strcmp(argv[i], "--checks-file") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(checks_file, value, STR_MAX - 1);
                continue;
            }
            if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--parent") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(parent_str, value, STR_MAX - 1);
                continue;
            }
            if (strcmp(argv[i], "-m") == 0 ||
                strcmp(argv[i], "--message") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    strncpy(message_str, value, sizeof(message_str) - 1);
                continue;
            }
            /* The message on the left, as the choices under it (a list of
             * facts, like the update's summary, reads better so). */
            if (strcmp(argv[i], "--left") == 0) {
                message_left = true;
                continue;
            }
            if (strcmp(argv[i], "--center") == 0) {
                message_left = false;
                continue;
            }
            if (strcmp(argv[i], "-r") == 0 ||
                strcmp(argv[i], "--required") == 0) {
                required = true;
                continue;
            }
            if (strcmp(argv[i], "-i") == 0 ||
                strcmp(argv[i], "--info") == 0) {
                has_info = true;
                continue;
            }
            /* A message and two options as a dialog box: A is the first
             * option, B the second (prompt_dialog.h) */
            if (strcmp(argv[i], "--dialog") == 0) {
                dialog_asked = true;
                continue;
            }
            /* Two large choices side by side and one below (prompt_cards.h) */
            if (strcmp(argv[i], "--cards") == 0) {
                cards_asked = true;
                continue;
            }
            if (strcmp(argv[i], "-s") == 0 ||
                strcmp(argv[i], "--selected") == 0) {
                const char *value = prompt_optionValue(argc, argv, &i);
                if (value != NULL)
                    selected = atoi(value);
                continue;
            }
        }
        if (pargc < MAX_ELEMENTS && strlen(argv[i]) > 0) {
            pargs[pargc] = prompt_argCopy(argv[i], STR_MAX);
            if (pargs[pargc] != NULL)
                pargc++;
        }
    }

    printf_debug(LOG_SUCCESS, "parsed command line arguments");

    SDL_InitDefault();

    settings_load();
    lang_load();
    // Tweaks > Look and feel > Notes under the list: the game options
    // (game_list_options.sh) and the other lists with notes follow it, as
    // Tweaks does; off, SELECT shows the note (Amiga500)
    theme_listSetNoteBox(!config_flag_get(".tweaksNoteBoxOff"));

    int battery_percentage = battery_getPercentage();

    // No choices given: OK and Cancel, copied as the others are, since all
    // of them are freed at the end (the language's own strings, freed
    // by lang_free() first, or the fallbacks, never allocated, crashed it
    // there and the script got a crash instead of the choice).
    if (pargc == 0) {
        pargs[pargc] = prompt_argCopy(lang_get(LANG_OK, LANG_FALLBACK_OK), STR_MAX);
        if (pargs[pargc] != NULL)
            pargc++;
        pargs[pargc] = prompt_argCopy(lang_get(LANG_CANCEL, LANG_FALLBACK_CANCEL), STR_MAX);
        if (pargs[pargc] != NULL)
            pargc++;
    }

    List list = list_create(pargc, LIST_SMALL);
    if (has_info) {
        for (i = 0; i < (pargc >> 1); i++) {
            ListItem item = {.action_id = i, .action = NULL};
            strncpy(item.label, pargs[i], STR_MAX - 1);
            item.plain_description = prompt_splitDetail(item.label, item.description, STR_MAX);
            strncpy(item.info_note, pargs[i + (pargc >> 1)], STR_MAX - 1);
            if (prompt_isCheck(checks, i)) {
                item.item_type = TOGGLE;
                item.value = prompt_checkOn(checks, i);
            }
            printf_debug("Adding list item: %s %s (%d)\n", item.label, item.info_note, item.action_id);
            list_addItemWithInfoNote(&list, item, item.info_note);
        }
    }
    else {
        for (i = 0; i < pargc; i++) {
            ListItem item = {.action_id = i, .action = NULL};
            strncpy(item.label, pargs[i], STR_MAX - 1);
            item.plain_description = prompt_splitDetail(item.label, item.description, STR_MAX);
            if (prompt_isCheck(checks, i)) {
                item.item_type = TOGGLE;
                item.value = prompt_checkOn(checks, i);
            }
            printf_debug("Adding list item: %s (%d)\n", item.label, item.action_id);
            list_addItem(&list, item);
        }
    }

    list_scrollTo(&list, selected);

    PromptCard card[PROMPT_CARDS];
    int last_card = 0;
    const bool cards = !has_info && !checks[0] && !message_str[0] &&
                       prompt_useCards(cards_asked, pargc, pargs, card);

    bool has_title = strlen(title_str) > 0;

    bool dialog = prompt_useDialog(dialog_asked, pargc, strlen(message_str) > 0, has_info, required);
    char *dialog_message = dialog ? str_replace(message_str, "\\n", "\n") : NULL;

    SDL_Surface *message = NULL;
    SDL_Rect message_rect;
    bool has_message = !dialog && strlen(message_str) > 0;

    if (has_message) {
        char *str = str_replace(message_str, "\\n", "\n");
        printf_debug("Message: %s\n", str);
        // The message fits the screen width, 20 px from each side, and
        // leaves room for at least one choice below it. Positions are for
        // 640x480 and scaled, as the list below it is.
        /* New UI: room for every choice (up to 3) under the message: the
         * message's font gets smaller instead (a question's Cancel was
         * scrolled off under a long message). */
        int shown = list.item_count < 3 ? list.item_count : 3;
        message = theme_textboxSurfaceFit(
            str ? str : message_str,
            prompt_messageUsesGrid(ui_luma(theme()->grid.color), ui_listBackgroundLuma())
                ? theme()->grid.color
                : theme()->list.color,
            message_left ? ALIGN_LEFT : ALIGN_CENTER,
            g_display.width - (int)(40.0 * g_scale),
            (int)((340.0 - shown * 60.0) * g_scale));
        free(str);

        if (message) {
            int max_scroll_height =
                (int)((360.0 * g_scale - (message->h + 20.0 * g_scale)) / (60.0 * g_scale));
            if (max_scroll_height < 1)
                max_scroll_height = 1;
            else if (max_scroll_height > 6)
                max_scroll_height = 6;
            if (list.item_count < max_scroll_height)
                list.scroll_height = list.item_count;
            else
                list.scroll_height = max_scroll_height;
            message_rect.x = message_left ? (int)(20.0 * g_scale) : g_display.width / 2 - message->w / 2;
            message_rect.y = (int)((60 + (6 - list.scroll_height) * 30) * g_scale) -
                             message->h / 2;
        }
        else {
            has_message = false;
        }
    }

    bool list_changed = true;
    bool header_changed = true;
    bool footer_changed = true;
    bool battery_changed = true;

    SDLKey changed_key = SDLK_UNKNOWN;
    bool key_changed = false;
    bool info_showned = false;
    int footer_info_shown = -1;
    bool footer_preview_shown = false; // the preview-bg under the footer, as last drawn
    bool menu_combo = false;
    /* MENU's press seen here: a release left over from the screen before
     * (MENU still held when this prompt opened) must not answer it. */
    bool menu_seen = false;

#ifdef PLATFORM_MIYOOMINI
    bool first_draw = true;
    int input_fd;
    input_fd = open("/dev/input/event0", O_RDONLY);
    struct input_event ev;
    uint32_t shutdown_timer = 0;
#endif

    int return_code = -1;
    bool menu_exit = false; // left with MENU (254 can also be an index)

    uint32_t acc_ticks = 0, last_ticks = SDL_GetTicks(),
             time_step = 1000 / FRAMES_PER_SECOND;

    while (!quit) {
        uint32_t ticks = SDL_GetTicks();
        acc_ticks += ticks - last_ticks;
        last_ticks = ticks;

#ifdef PLATFORM_MIYOOMINI
        if (!first_draw) {
            read(input_fd, &ev, sizeof(ev));
            int val = ev.value;

            if (ev.type == EV_KEY && val <= 2 && ev.code == HW_BTN_POWER) {
                if (val == 2 && (ticks - shutdown_timer) > SHUTDOWN_TIMEOUT)
                    quit = true;
                else if (val == 1)
                    shutdown_timer = ticks;
            }
        }
#endif

        if (updateKeystate(keystate, &quit, true, &changed_key)) {
            /* MENU leaves on release, unless another button was pressed
             * with it (MENU+UP/DOWN is the brightness) */
            if (changed_key == SW_BTN_MENU && keystate[SW_BTN_MENU] == PRESSED) {
                menu_combo = false;
                menu_seen = true;
            }
            else if (changed_key != SW_BTN_MENU && keystate[SW_BTN_MENU] >= PRESSED)
                menu_combo = true;
            if (dialog) {
                // A and B only: no list to move in
            }
            else if (cards) {
                const int dir = keystate[SW_BTN_DOWN] >= PRESSED    ? CARDS_DOWN
                                : keystate[SW_BTN_UP] >= PRESSED    ? CARDS_UP
                                : keystate[SW_BTN_LEFT] >= PRESSED  ? CARDS_LEFT
                                : keystate[SW_BTN_RIGHT] >= PRESSED ? CARDS_RIGHT
                                                                    : -1;
                const int to = dir < 0 ? list.active_pos : prompt_cardsMove(list.active_pos, dir, &last_card);
                if (to != list.active_pos) {
                    list.active_pos = to;
                    key_changed = list_changed = true;
                }
            }
            else if (keystate[SW_BTN_DOWN] >= PRESSED) {
                key_changed =
                    list_keyDown(&list, keystate[SW_BTN_DOWN] == REPEATING);
                list_changed = true;
            }
            else if (keystate[SW_BTN_UP] >= PRESSED) {
                key_changed =
                    list_keyUp(&list, keystate[SW_BTN_UP] == REPEATING);
                list_changed = true;
            }
            else if (checks[0] && keystate[SW_BTN_LEFT] >= PRESSED) {
                key_changed = list_keyLeft(&list, keystate[SW_BTN_LEFT] == REPEATING);
                list_changed = true;
            }
            else if (checks[0] && keystate[SW_BTN_RIGHT] >= PRESSED) {
                key_changed = list_keyRight(&list, keystate[SW_BTN_RIGHT] == REPEATING);
                list_changed = true;
            }

            if (!dialog && changed_key == SW_BTN_A && keystate[SW_BTN_A] == RELEASED &&
                prompt_isCheck(checks, list_currentItem(&list)->action_id)) {
                key_changed = list_activateItem(&list);
                list_changed = true;
            }
            else if (changed_key == SW_BTN_A && keystate[SW_BTN_A] == RELEASED) {
                return_code = dialog ? prompt_dialogCode(true) : list_currentItem(&list)->action_id;
                quit = true;
            }
            if (!dialog && changed_key == SW_BTN_SELECT && keystate[SW_BTN_SELECT] == PRESSED) {
                if (list_hasInfoNote(&list)) {
                    sound_change();
                    showInfoDialog(&list);
                }
                info_showned = true;
                key_changed = true;

                header_changed = true; // We need to do this because some themes will darken the more times you check the info
                footer_changed = true; // So we need to force it to reload
            }

            else if (!required && changed_key == SW_BTN_MENU && keystate[SW_BTN_MENU] == RELEASED &&
                     !menu_combo && menu_seen) {
                /* MENU leaves the app: with --menu-code it returns 254, so a
                 * script can tell it from B (255); otherwise it is B */
                return_code = menu_code ? 254 : -1;
                menu_exit = true;
                quit = true;
            }
            else if (!required && changed_key == SW_BTN_B && keystate[SW_BTN_B] == PRESSED) {
                if (dialog)
                    return_code = prompt_dialogCode(false);
                quit = true;
            }
        }

        if (key_changed || quit) {
            sound_change();
            key_changed = false;
        }

        if (quit)
            break;

        if (battery_hasChanged(ticks, &battery_percentage))
            battery_changed = true;

        if (dialog && acc_ticks >= time_step) {
            // The whole screen again: the dialog darkens what is under it
            if (header_changed || battery_changed) {
                theme_backgroundBlit(screen);
                if (parent_str[0])
                    theme_renderHeader(screen, parent_str, false);
                else
                    theme_renderHeader(screen, NULL, true);
                theme_renderHeaderBattery(screen, battery_getPercentage());
                theme_renderFooter(screen);
                // B's word on the left, A's on the right
                theme_renderDialogAsk(screen, has_title ? title_str : NULL,
                                      dialog_message ? dialog_message : message_str,
                                      pargs[1], pargs[0]);
                SDL_BlitSurface(screen, NULL, video, NULL);
                SDL_Flip(video);
            }
            header_changed = false;
            battery_changed = false;
#ifdef PLATFORM_MIYOOMINI
            first_draw = false;
#endif
            acc_ticks -= time_step;
        }
        else if (acc_ticks >= time_step) {
            if (header_changed || battery_changed) {
                if (parent_str[0] && has_title) {
                    const char *levels[] = {parent_str, title_str};
                    theme_renderHeaderPath(screen, levels, 2);
                }
                else
                    theme_renderHeader(screen, has_title ? title_str : NULL,
                                       !has_title);
            }
            if (list_changed || info_showned) {
                if (cards)
                    prompt_renderCards(screen, card, pargs[PROMPT_CARDS], list.active_pos);
                else
                    theme_renderList(screen, &list);

                if (has_message)
                    SDL_BlitSurface(message, NULL, screen, &message_rect);
            }

            // SELECT INFO in the footer whenever the selected option has a
            // note, as in Tweaks: Game options (GLO) and the other prompts
            // opened the note with SELECT without saying so (4.5.1,
            // Amiga500). Not with Tweaks > Look and feel > SELECT INFO in
            // the footer off, which only Tweaks followed.
            int info_now = list_hasInfoNote(&list) &&
                           !config_flag_get(".tweaksInfoHintOff");
            if (info_now != footer_info_shown)
                footer_changed = true;
            // A list with a preview-bg taller than the list: the footer
            // draws the rest of it beneath its bar (render/footer.h), so it
            // is drawn again when that comes or goes.
            if (footer_preview_bg != footer_preview_shown)
                footer_changed = true;

            if (footer_changed) {
                footer_info_shown = info_now;
                footer_preview_shown = footer_preview_bg;
                theme_renderFooter(screen);
                theme_renderStandardHintSelect(
                    screen, lang_get(LANG_SELECT, LANG_FALLBACK_SELECT),
                    required ? NULL : lang_get(LANG_BACK, LANG_FALLBACK_BACK),
                    info_now ? "INFO" : NULL);
            }

            if (footer_changed || list_changed)
                theme_renderFooterStatus(screen, list.active_pos + 1,
                                         list.item_count);

            if (header_changed || battery_changed)
                theme_renderHeaderBattery(screen, battery_getPercentage());

            footer_changed = false;
            header_changed = false;
            list_changed = false;
            battery_changed = false;
            info_showned = false;

#ifdef PLATFORM_MIYOOMINI
            first_draw = false;
#endif

            SDL_BlitSurface(screen, NULL, video, NULL);
            SDL_Flip(video);

            acc_ticks -= time_step;
        }

        // Idle until the next frame instead of spinning on a CPU core
        if (acc_ticks < time_step)
            SDL_Delay(time_step - acc_ticks);
    }

    // Clear the screen when exiting
    SDL_FillRect(video, NULL, 0);
    SDL_Flip(video);

    lang_free();

    if (pargs != NULL) {
        for (i = 0; i < pargc; i++) {
            free(pargs[i]);
        }
        free(pargs);
    }

#ifdef PLATFORM_MIYOOMINI
    close(input_fd);
#endif

    // A button was chosen (not B nor MENU): the switches as they are now
    if (checks_file[0] && return_code >= 0 && !menu_exit) {
        for (i = 0; checks[i] != '\0' && i < list.item_count; i++)
            checks[i] = list.items[i].value ? '1' : '0';
        prompt_writeChecks(checks_file, checks);
    }

    print_debug("Freeing list...");
    list_free(&list);
    printf_debug(LOG_SUCCESS, "freed list");

    if (has_message)
        SDL_FreeSurface(message);
    free(dialog_message);

    Mix_CloseAudio();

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

    if (index_file[0]) {
        FILE *fp = fopen(index_file, "w");
        if (fp) {
            if (menu_exit && menu_code)
                fprintf(fp, "menu\n");
            else
                fprintf(fp, "%d\n", return_code);
            fclose(fp);
        }
    }

    return return_code;
}
