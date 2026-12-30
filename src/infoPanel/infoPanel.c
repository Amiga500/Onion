#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>

#include "appstate.h"
#include "card.h"
#include "dialog_mode.h"
#include "imagesBrowser.h"
#include "imagesCache.h"
#include "system/battery.h"
#include "system/keymap_sw.h"
#include "system/lang.h"
#include "system/settings.h"
#include "system/state.h"
#include "theme/background.h"
#include "theme/theme.h"
#include "utils/file.h"
#include "utils/json.h"
#include "utils/log.h"
#include "utils/msleep.h"
#include "utils/sdl_direct_fb.h"
#include "utils/str.h"

#define FRAMES_PER_SECOND 60

static char **g_images_paths;
static char **g_images_titles;
static int g_images_paths_count = 0;
static int g_image_index = -1;
static bool g_show_theme_controls = false;

static bool loadImagesPathsFromJson(const char *config_path,
                                    char ***images_paths,
                                    int *images_paths_count,
                                    char ***images_titles)
{
    char *json_str = NULL;

    if (!(json_str = file_read(config_path))) {
        return false;
    }

    // Get JSON objects
    cJSON *json_root = cJSON_Parse(json_str);
    free(json_str);
    if (json_root == NULL) {
        return false;
    }
    cJSON *json_images_array = cJSON_GetObjectItem(json_root, "images");
    if (json_images_array == NULL) {
        cJSON_Delete(json_root);
        return false;
    }
    int total = cJSON_GetArraySize(json_images_array);
    if (total <= 0) {
        cJSON_Delete(json_root);
        return false;
    }
    *images_paths = NULL;
    *images_titles = NULL;
    *images_paths = (char **)malloc(total * sizeof(char *));
    *images_titles = (char **)malloc(total * sizeof(char *));
    if (*images_paths == NULL || *images_titles == NULL) {
        free(*images_paths);
        free(*images_titles);
        *images_paths = NULL;
        *images_titles = NULL;
        cJSON_Delete(json_root);
        return false;
    }

    static const int g_title_max_length = 50;
    char *temp_path = file_dirname(config_path);
    if (temp_path == NULL) {
        free(*images_paths);
        free(*images_titles);
        *images_paths = NULL;
        *images_titles = NULL;
        cJSON_Delete(json_root);
        return false;
    }
    int valid = 0;
    for (int i = 0; i < total; i++) {
        const cJSON *json_image_item = cJSON_GetArrayItem(json_images_array, i);
        if (!json_image_item)
            continue;
        const cJSON *json_image_path =
            cJSON_GetObjectItem(json_image_item, "path");
        if (!json_image_path)
            continue;

        (*images_paths)[valid] = (char *)malloc((STR_MAX * 2 + 2) * sizeof(char));
        (*images_titles)[valid] = (char *)malloc(g_title_max_length * sizeof(char));
        if ((*images_paths)[valid] == NULL || (*images_titles)[valid] == NULL) {
            free((*images_paths)[valid]);
            free((*images_titles)[valid]);
            (*images_paths)[valid] = NULL;
            (*images_titles)[valid] = NULL;
            fprintf(stderr, "loadImagesPathsFromJson: allocation failed at index %d\n", valid);
            break;
        }

        const char *image_path = cJSON_GetStringValue(json_image_path);
        snprintf((*images_paths)[valid], STR_MAX * 2 + 1, "%s/%s", temp_path,
                 image_path);

        (*images_titles)[valid][0] = '\0';
        cJSON *json_image_title = cJSON_GetObjectItem(json_image_item, "title");
        if (json_image_title) {
            char *image_title = cJSON_GetStringValue(json_image_title);
            if (image_title)
                snprintf((*images_titles)[valid], g_title_max_length, "%s", image_title);
        }
        valid++;
    }
    *images_paths_count = valid;

    free(temp_path);
    cJSON_Delete(json_root);

    return true;
}

const SDL_Rect *getControlsAwareFrame(const SDL_Rect *frame)
{
    if (g_show_theme_controls) {
        return frame;
    }
    return NULL;
}

void drawBackground(void)
{
    if (g_show_theme_controls) {
        SDL_BlitSurface(theme_background(), NULL, screen, NULL);
    }
    else {
        SDL_FillRect(screen, NULL, 0);
    }
}

// The last game screenshot, scaled to the screen; false when there is none.
static bool drawRomscreen(SDL_Surface **out)
{
    char romscreen_path[STR_MAX];
    *out = NULL;
    if (!history_getRomscreenPath(romscreen_path))
        return false;
    SDL_Surface *romscreen = IMG_Load(romscreen_path);
    if (!romscreen)
        return false;
    SDL_Surface *scaled_romscreen = scaleImageIfNecessary(romscreen, screen->clip_rect, true);
    if (scaled_romscreen) {
        SDL_FreeSurface(romscreen);
        romscreen = scaled_romscreen;
    }
    drawImage(romscreen, screen, NULL);
    *out = romscreen;
    return true;
}

int main(int argc, char *argv[])
{
    char title_str[STR_MAX] = "";
    char message_str[STR_MAX] = "";
    char image_path[STR_MAX] = "";
    char images_json_path[STR_MAX] = "";
    char images_dir_path[STR_MAX] = "";
    bool wait_confirm = true;
    bool is_persistent = false;
    bool info_panel_mode = false;
    bool no_footer = false;
    bool show_romscreen = false;
    bool card = false;
    char a_label[STR_MAX] = "";
    char x_label[STR_MAX] = "";
    bool ok_only = false;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-') {
            if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--title") == 0) {
                if (i + 1 < argc)
                    strncpy(title_str, argv[++i], STR_MAX - 1);
            }
            else if (strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--message") == 0) {
                if (i + 1 < argc)
                    strncpy(message_str, argv[++i], STR_MAX - 1);
            }
            else if (strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--image") == 0) {
                if (i + 1 < argc)
                    strncpy(image_path, argv[++i], STR_MAX - 1);
            }
            else if (strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "--images-json") == 0) {
                if (i + 1 < argc)
                    strncpy(images_json_path, argv[++i], STR_MAX - 1);
            }
            else if (strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--directory") == 0) {
                if (i + 1 < argc)
                    strncpy(images_dir_path, argv[++i], STR_MAX - 1);
            }
            // --card: the image and the message side by side (card.h);
            // --a-label/--x-label: its A and X hints (X exits with 2)
            else if (strcmp(argv[i], "--card") == 0)
                card = true;
            else if (strcmp(argv[i], "--a-label") == 0) {
                if (i + 1 < argc)
                    strncpy(a_label, argv[++i], STR_MAX - 1);
            }
            else if (strcmp(argv[i], "--x-label") == 0) {
                if (i + 1 < argc)
                    strncpy(x_label, argv[++i], STR_MAX - 1);
            }
            // --ok: a notice, A's button alone (dialog_mode.h)
            else if (strcmp(argv[i], "--ok") == 0)
                ok_only = true;
            else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--show-theme-controls") == 0)
                g_show_theme_controls = true;
            else if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--auto") == 0)
                wait_confirm = false;
            else if (strcmp(argv[i], "-r") == 0 || strcmp(argv[i], "--romscreen") == 0) {
                no_footer = true;
                show_romscreen = true;
            }
            else if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--persistent") == 0) {
                wait_confirm = false;
                is_persistent = true;
                // No button to press: no button bar either. The LOADING and
                // SAVING screen (Loading/saving screen: Message only) was
                // the background with a lighter empty bar at the bottom;
                // it is now one colour (4.5.1, Amiga500).
                no_footer = true;
            }
        }
    }

    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    // A plain message in the dialog box, over the screen shown now (read
    // before init(), which pans back to page 0): dialog_mode.h.
    bool dialog_mode = !card && image_path[0] == '\0' && images_json_path[0] == '\0' &&
                       images_dir_path[0] == '\0' && !show_romscreen &&
                       infoPanel_useDialog(title_str, message_str, is_persistent);
    int shown_w = 0, shown_h = 0;
    uint32_t *shown_page = dialog_mode ? infoPanel_captureShownPage(&shown_w, &shown_h) : NULL;

    init(INIT_ALL);

    SDL_Surface *dialog_bg = NULL;
    if (dialog_mode) {
        no_footer = true;
        infoPanel_unescapeNewlines(message_str);
        if (shown_page != NULL && shown_w == g_display.width && shown_h == g_display.height &&
            !infoPanel_allBlack(shown_page, (size_t)shown_w * (size_t)shown_h)) {
            dialog_bg = SDL_CreateRGBSurface(SDL_SWSURFACE, shown_w, shown_h, 32,
                                             0x00FF0000, 0x0000FF00, 0x000000FF, 0);
            if (dialog_bg != NULL) {
                SDL_LockSurface(dialog_bg);
                for (int y = 0; y < shown_h; y++)
                    memcpy((uint8_t *)dialog_bg->pixels + (size_t)y * (size_t)dialog_bg->pitch,
                           shown_page + (size_t)y * (size_t)shown_w, (size_t)shown_w * sizeof(uint32_t));
                SDL_UnlockSurface(dialog_bg);
            }
        }
    }
    free(shown_page);

    settings_load();
    lang_load();

    if (card) {
        int code = card_run(title_str, image_path, message_str,
                            a_label[0] ? a_label : lang_get(LANG_OK, LANG_FALLBACK_OK),
                            x_label[0] ? x_label : NULL);
        lang_free();
        theme_renderHeader_cleanup();
        theme_renderStandardHint_cleanup();
        resources_free();
        deinit();
        return code;
    }

    int battery_percentage = battery_getPercentage();

    uint32_t last_ticks = 0;
    uint32_t time_step = 1000 / FRAMES_PER_SECOND;
    // The first page at once: --persistent and --auto look here only once,
    // and drew nothing when all was ready within a frame's time
    uint32_t acc_ticks = time_step;

    bool cache_used = false;

    const SDL_Rect themedFrame = {
        theme()->frame.border_left, 60,
        640 - theme()->frame.border_left - theme()->frame.border_right, 360};

    SDL_Surface *static_image = NULL;

    if (exists(image_path)) {
        g_images_paths_count = 1;
        g_image_index = 0;

        drawBackground();

        static_image = IMG_Load(image_path);
        drawImage(static_image, screen, NULL);
    }
    else if (exists(images_json_path)) {
        if (loadImagesPathsFromJson(images_json_path, &g_images_paths, &g_images_paths_count, &g_images_titles) &&
            g_images_paths_count > 0) {
            g_image_index = 0;
            drawBackground();
            drawImageByIndex(0, g_image_index, g_images_paths,
                             g_images_paths_count, screen,
                             getControlsAwareFrame(&themedFrame), &cache_used);
        }
        else {
            deinit();
            return EXIT_FAILURE;
        }
    }
    else if (exists(images_dir_path)) {
        if (loadImagesPathsFromDir(images_dir_path, &g_images_paths,
                                   &g_images_paths_count) &&
            g_images_paths_count > 0) {
            g_image_index = 0;
            drawBackground();
            drawImageByIndex(0, g_image_index, g_images_paths,
                             g_images_paths_count, screen,
                             getControlsAwareFrame(&themedFrame), &cache_used);
        }
        else {
            deinit();
            return EXIT_FAILURE;
        }
    }
    else if (strlen(title_str) > 0 || strlen(message_str) > 0) {
        info_panel_mode = true;
        g_show_theme_controls = true;
    }
    else if (is_persistent) {
        // --romscreen without a message: the screenshot alone, full screen
        // (Tweaks > Look and feel > Loading/saving screen: Full screen).
        if (show_romscreen) {
            SDL_Surface *romscreen = NULL;
            SDL_FillRect(screen, NULL, 0);
            drawRomscreen(&romscreen);
            render();
            if (romscreen)
                SDL_FreeSurface(romscreen);
        }
        while (!temp_flag_get("dismiss_info_panel")) {
            msleep(15);
        }
        temp_flag_set("dismiss_info_panel", false);
        deinit();
        return EXIT_SUCCESS;
    }
    else {
        deinit();
        return EXIT_FAILURE;
    }

    SDL_Surface *romscreen = NULL;
    if (show_romscreen)
        drawRomscreen(&romscreen);

    KeyState keystate[320] = {(KeyState)0};
    bool canceled = false;

    while (!quit) {
        uint32_t ticks = SDL_GetTicks();
        acc_ticks += ticks - last_ticks;
        last_ticks = ticks;

        SDLKey changed_key = SDLK_UNKNOWN;
        if (_updateKeystate(keystate, &quit, true, &changed_key)) {
            if (keystate[changed_key] == PRESSED) {
                bool navigation_pressed = true;
                bool navigating_forward = true;

                switch (changed_key) {
                case SW_BTN_A:
                case SW_BTN_RIGHT:
                    navigating_forward = true;
                    break;
                case SW_BTN_B:
                case SW_BTN_LEFT:
                    navigating_forward = false;
                    break;
                case SW_BTN_MENU:
                    // a question left with MENU is not a yes; an image
                    // viewer closed with it still ends as before
                    canceled = info_panel_mode;
                    quit = true;
                    continue;
                    break;
                case SW_BTN_Y:
                    // the dialog has no header or footer to hide; not
                    // "break": it answered as A (exit code 0)
                    if (dialog_mode)
                        continue;
                    g_show_theme_controls = !g_show_theme_controls;
                    drawBackground();

                    if (g_images_paths) {
                        drawImageByIndex(
                            g_image_index, g_image_index, g_images_paths,
                            g_images_paths_count, screen,
                            getControlsAwareFrame(&themedFrame), &cache_used);
                    }
                    else if (static_image != NULL) {
                        drawImage(static_image, screen, NULL);
                    }
                    else {
                        g_show_theme_controls = true;
                    }

                    all_changed = true;
                    continue;
                    break;
                default:
                    navigation_pressed = false;
                    break;
                }

                if (!navigation_pressed) {
                    continue;
                }

                if ((navigating_forward && changed_key == SW_BTN_RIGHT && g_image_index == g_images_paths_count - 1) ||
                    (!navigating_forward && changed_key == SW_BTN_LEFT && g_image_index == 0) ||
                    (info_panel_mode && (changed_key == SW_BTN_RIGHT || changed_key == SW_BTN_LEFT))) {
                    continue;
                }

                if (info_panel_mode                                                      // drawing info panel
                    || (navigating_forward && g_image_index == g_images_paths_count - 1) // exit after last image
                    || (!navigating_forward && g_image_index == 0))                      // or when navigating backwards from the first image
                {
                    if (changed_key == SW_BTN_B || changed_key == SW_BTN_MENU)
                        canceled = true;
                    quit = true;
                    continue;
                }

                const int current_index = g_image_index;
                navigating_forward ? g_image_index++ : g_image_index--;
                drawBackground();
                drawImageByIndex(g_image_index, current_index, g_images_paths, g_images_paths_count, screen,
                                 getControlsAwareFrame(&themedFrame), &cache_used);

                all_changed = true;
            }
        }

        if (g_show_theme_controls && all_changed) {
            header_changed = true;
            footer_changed = true;
            battery_changed = true;

            if (strlen(message_str) > 0 && !romscreen) {
                SDL_BlitSurface(dialog_bg ? dialog_bg : theme_background(), NULL, screen, NULL);
            }
        }

        if (quit)
            break;

        if (acc_ticks >= time_step) {
            // No battery in the dialog (each redraw would darken it again)
            if (g_show_theme_controls && !dialog_mode && battery_hasChanged(ticks, &battery_percentage))
                battery_changed = true;

            if (all_changed || header_changed || footer_changed || battery_changed) {
                if (g_show_theme_controls) {
                    if (header_changed || battery_changed) {
                        if (dialog_mode) {
                            // waiting for A (OK) or B (Cancel): its two
                            // buttons, or A's alone for a notice (--ok)
                            int dlg_buttons = infoPanel_dialogButtons(wait_confirm, ok_only);
                            if (dlg_buttons == INFOPANEL_BUTTONS_A)
                                theme_renderDialogOk(screen, title_str[0] ? title_str : NULL, message_str);
                            else
                                theme_renderDialog(screen, title_str[0] ? title_str : NULL, message_str,
                                                   dlg_buttons == INFOPANEL_BUTTONS_B_A);
                        }
                        else if (strlen(message_str) > 0) {
                            theme_renderInfoPanel(screen, title_str, message_str, show_romscreen);
                        }
                        else if (g_images_titles) {
                            const char *title = g_images_titles[g_image_index];
                            theme_renderHeader(screen, title, !title);
                        }
                        else {
                            char *current_image_path = image_path;
                            if (g_images_paths_count > 0 && g_images_paths && g_image_index >= 0) {
                                current_image_path = g_images_paths[g_image_index];
                            }
                            char *no_extension = file_removeExtension(file_basename(current_image_path));
                            theme_renderHeader(screen, no_extension, false);
                            free(no_extension);
                        }
                    }

                    // --auto with one page: no button to press, so no
                    // button bar, as --persistent ("Unlocked! Returning to
                    // RedOnion." of Kids Mode was over an empty grey bar,
                    // Amiga500). Several pages keep it for their number.
                    if (footer_changed && !no_footer &&
                        (wait_confirm || g_images_paths_count > 1)) {
                        theme_renderFooter(screen);

                        const char *a_btn_text = lang_get(LANG_NEXT, LANG_FALLBACK_NEXT);
                        const char *b_btn_text = lang_get(LANG_BACK, LANG_FALLBACK_BACK);

                        if (info_panel_mode || g_images_paths_count == 1) {
                            a_btn_text = lang_get(LANG_OK, LANG_FALLBACK_OK);
                            b_btn_text = lang_get(LANG_CANCEL, LANG_FALLBACK_CANCEL);
                        }
                        else if (g_image_index == g_images_paths_count - 1) {
                            a_btn_text = lang_get(LANG_EXIT, LANG_FALLBACK_EXIT);
                        }
                        else if (g_image_index == 0) {
                            b_btn_text = lang_get(LANG_EXIT, LANG_FALLBACK_EXIT);
                        }

                        // Several pages (Quick Guide): LEFT/RIGHT turn them
                        // too, shown as "< > PAGE" like Themes and Activity
                        // Tracker.
                        if (wait_confirm && !info_panel_mode && g_images_paths_count > 1)
                            theme_renderStandardHintNav(screen, a_btn_text, b_btn_text, "PAGE");
                        else if (wait_confirm)
                            theme_renderStandardHint(screen, a_btn_text, b_btn_text);
                    }

                    if (footer_changed && !info_panel_mode && g_images_paths_count > 1)
                        theme_renderFooterStatus(screen, g_image_index + 1, g_images_paths_count);

                    if ((header_changed || battery_changed) && !show_romscreen && !dialog_mode &&
                        battery_levelKnown())
                        theme_renderHeaderBattery(screen, battery_percentage);

                    if (header_changed || footer_changed || battery_changed) {
                        render();
                    }
                }
                else {
                    render();
                }

                header_changed = false;
                footer_changed = false;
                battery_changed = false;
                all_changed = false;
            }

            acc_ticks -= time_step;
        }
        if (!wait_confirm)
            break;

        // Nothing moves here: until the next key, then drawn at once
        keystate_rest(4);
        last_ticks = SDL_GetTicks();
        acc_ticks = time_step;
    }

    if (g_images_paths != NULL) {
        for (int i = 0; i < g_images_paths_count; i++)
            free(g_images_paths[i]);
        free(g_images_paths);
    }
    if (g_images_titles != NULL) {
        for (int i = 0; i < g_images_paths_count; i++)
            free(g_images_titles[i]);
        free(g_images_titles);
    }

    if (is_persistent) {
        while (!temp_flag_get("dismiss_info_panel")) {
            msleep(15);
        }
        temp_flag_set("dismiss_info_panel", false);
    }
    else if (!wait_confirm)
        msleep(2000);

    cleanImagesCache();

    if (static_image != NULL) {
        SDL_FreeSurface(static_image);
    }

    lang_free();
    theme_renderHeader_cleanup();
    theme_renderStandardHint_cleanup();
    theme_renderDialog_cleanup();
    resources_free();
    if (dialog_bg != NULL)
        SDL_FreeSurface(dialog_bg);

#ifndef PLATFORM_MIYOOMINI
    msleep(200); // to clear SDL input on quit
#endif

    deinit();

    return canceled ? 255 : EXIT_SUCCESS;
}
