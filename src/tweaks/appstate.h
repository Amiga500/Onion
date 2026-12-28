#ifndef TWEAKS_APPSTATE_H__
#define TWEAKS_APPSTATE_H__

#include "components/list.h"
#include "utils/keystate.h"
#include "utils/sdl_init.h"
#include "utils/signal_handler.h"

static int menu_level = 0;
static List *menu_stack[5];

bool isMenu(List *target)
{
    return menu_stack[menu_level]->_created && target->_created && menu_stack[menu_level]->_id == target->_id;
}

static List _menu_network;
static List _menu_wifi;
static List _menu_telnet;
static List _menu_ftp;
static List _menu_wps;
static List _menu_http;
static List _menu_ssh;
static List _menu_smbd;
static List _menu_vnc;
static List _menu_syncthing;

void menu_network_free_all(void)
{
    list_free(&_menu_network);
    list_free(&_menu_wifi);
    list_free(&_menu_telnet);
    list_free(&_menu_ftp);
    list_free(&_menu_wps);
    list_free(&_menu_http);
    list_free(&_menu_ssh);
    list_free(&_menu_smbd);
    list_free(&_menu_vnc);
    list_free(&_menu_syncthing);
}

static List _menu_icons;
static List _menu_icon_packs;
static List _menu_console_icons;
static List _menu_app_icons;
static List _menu_expert_icons;
static List _menu_temp;

// One entry per row of the console, app and Expert icon lists (icons.h):
// the rows point into it.
typedef struct IconInfo {
    char name[STR_MAX];
    char path[STR_MAX];
    char config_path[STR_MAX];
} IconInfo_t;

#define ICON_INFOS_MAX 500
static IconInfo_t icon_infos[ICON_INFOS_MAX];
static int icon_infos_len = 0;

void menu_icons_free_all(void)
{
    list_free(&_menu_icons);
    list_free(&_menu_icon_packs);
    list_free(&_menu_console_icons);
    list_free(&_menu_app_icons);
    list_free(&_menu_expert_icons);
    list_free(&_menu_temp);
    // No list points into the table any more. It was never emptied: each
    // rebuild of the lists (after every icon saved) took a new set of
    // entries, and after about eight changes in one visit the table was
    // full and written past its end.
    icon_infos_len = 0;
}

static List _menu_look;
static List _menu_hints_notes;
static List _menu_effects;
static List _menu_screen_saver;
static List _menu_system;
static List _menu_battery_power;
static List _menu_date_time;
static List _menu_system_display;
static List _menu_user_blue_light;
static List _menu_system_startup;
static List _menu_button_action;
static List _menu_button_more;
static List _menu_button_action_mainui_menu;
static List _menu_button_action_ingame_menu;
static List _menu_game_lists;
static List _menu_game_lists_layout;
static List _menu_game_lists_scrolling;
static List _menu_game_lists_previews;
static List _menu_cover_look;
static List _menu_home_screen;
static List _menu_tabs_menus;
static List _menu_main_menu_items;
static List _menu_console_view;
static List _menu_carousel_look;
static List _menu_carousel_movement;
static List _menu_game_menus;
static List _menu_list_section;
static List _menu_glo;
static List _menu_game_info_menu;
static List _menu_saved_games;
static List _menu_main_context_items;
static List _menu_settings_order;
static List _menu_manage_consoles;
static List _menu_manage_apps;
static List _menu_manage_list;
static List _menu_manage_order;
static List _menu_manage_flat;
static List _menu_battery_percentage;
static List _menu_advanced;
static List _menu_guest_profile;
static List _menu_reset_settings;
static List _menu_tools;
static List _menu_tools_m3uGenerator;
static List _menu_diagnostics;
static List _menu_bios_check;
static List _menu_screen_recorder;
static List _menu_user_blue_light;
// The first page (simple_mode.h)
static List _menu_tiles;
// X on the first page: the rows found
static List _menu_search;
// Look > Custom color... (4.6.2)
static List _menu_accent_palette;
static List _menu_accent_custom; // its Fine tune page (X)
static List _menu_look_editor;

void menu_free_all(void)
{
    list_free(&_menu_tiles);
    list_free(&_menu_search);
    list_free(&_menu_accent_palette);
    list_free(&_menu_accent_custom);
    list_free(&_menu_look_editor);
    list_free(&_menu_look);
    list_free(&_menu_hints_notes);
    list_free(&_menu_effects);
    list_free(&_menu_screen_saver);
    list_free(&_menu_system);
    list_free(&_menu_battery_power);
    list_free(&_menu_date_time);
    list_free(&_menu_system_display);
    list_free(&_menu_system_startup);
    list_free(&_menu_button_action);
    list_free(&_menu_button_more);
    list_free(&_menu_button_action_mainui_menu);
    list_free(&_menu_button_action_ingame_menu);
    list_free(&_menu_game_lists);
    list_free(&_menu_game_lists_layout);
    list_free(&_menu_game_lists_scrolling);
    list_free(&_menu_game_lists_previews);
    list_free(&_menu_cover_look);
    list_free(&_menu_home_screen);
    list_free(&_menu_tabs_menus);
    list_free(&_menu_main_menu_items);
    list_free(&_menu_settings_order);
    list_free(&_menu_manage_consoles);
    list_free(&_menu_manage_apps);
    list_free(&_menu_manage_list);
    list_free(&_menu_manage_order);
    list_free(&_menu_manage_flat);
    list_free(&_menu_console_view);
    list_free(&_menu_carousel_look);
    list_free(&_menu_carousel_movement);
    list_free(&_menu_game_menus);
    list_free(&_menu_list_section);
    list_free(&_menu_glo);
    list_free(&_menu_game_info_menu);
    list_free(&_menu_saved_games);
    list_free(&_menu_main_context_items);
    list_free(&_menu_battery_percentage);
    list_free(&_menu_advanced);
    list_free(&_menu_guest_profile);
    list_free(&_menu_reset_settings);
    list_free(&_menu_tools);
    list_free(&_menu_tools_m3uGenerator);
    list_free(&_menu_diagnostics);
    list_free(&_menu_bios_check);
    list_free(&_menu_screen_recorder);
    list_free(&_menu_user_blue_light);

    menu_icons_free_all();
    menu_network_free_all();
}

static bool quit = false;
static bool all_changed = true;
static bool header_changed = true;
static bool list_changed = true;
static bool footer_changed = true;
static bool battery_changed = true;
static KeyState keystate[320] = {(KeyState)0};
static bool keys_enabled = true;
static bool reset_menus = false;
static bool network_forget = false; // the network flags are to be read again
static bool skip_next_change = false;
static bool blf_changing = false;
static bool prev_blf_changing = false;

// Rows written to retroarch.cfg when Tweaks closes (values.h), if changed
static int stored_value_frame_throttle = 0;
static bool stored_value_frame_throttle_changed = false;

static int stored_value_swap_triggers = 0;
static bool stored_value_swap_triggers_changed = false;

static bool _disable_confirm = false;
static SDL_Surface *background_cache = NULL;

static char ip_address_label[STR_MAX];

static void sigHandler(int sig)
{
    signal_handler_quit(&quit, sig);
}

#endif // TWEAKS_APPSTATE_H__