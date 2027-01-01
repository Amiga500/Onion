#ifndef TWEAKS_SETTINGS_SEARCH_H__
#define TWEAKS_SETTINGS_SEARCH_H__

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

// X on the first page: a word typed on RedOnion's keyboard
// (bin/kbinput, as the Search app and Rename ROM) finds the rows whose
// name or page has it; A on a result opens its page on that row.
//
// Lists are made when their page opens, some with side effects (network
// state, card scans, icon lists), so the search reads this table instead
// of the menus. Each row: its label as Tweaks shows it, the path shown
// under it in the results, the pages to open from the tiles, and what
// the device needs to have it. test_tweaks_search checks that every label
// is still a label in the sources.

enum {
    SEARCH_PAGE_NONE = 0,
    SEARCH_PAGE_HOME,
    SEARCH_PAGE_TABS_MENUS,
    SEARCH_PAGE_TABS,
    SEARCH_PAGE_MANAGE_APPS,
    SEARCH_PAGE_CONSOLE_PAGE,
    SEARCH_PAGE_CAROUSEL_LOOK,
    SEARCH_PAGE_CAROUSEL_MOVE,
    SEARCH_PAGE_SELECT_MENU,
    SEARCH_PAGE_STARTUP,
    SEARCH_PAGE_GAME_LISTS,
    SEARCH_PAGE_GL_LAYOUT,
    SEARCH_PAGE_GL_SCROLLING,
    SEARCH_PAGE_GL_PREVIEWS,
    SEARCH_PAGE_COVER_LOOK,
    SEARCH_PAGE_LIST_MENUS,
    SEARCH_PAGE_GAME_INFO_MENU,
    SEARCH_PAGE_SAVED_GAMES,
    SEARCH_PAGE_BUTTONS,
    SEARCH_PAGE_BUTTONS_MORE,
    SEARCH_PAGE_LOOK,
    SEARCH_PAGE_HINTS_NOTES,
    SEARCH_PAGE_EFFECTS,
    SEARCH_PAGE_SCREEN_SAVER,
    SEARCH_PAGE_ICONS,
    SEARCH_PAGE_SCREEN,
    SEARCH_PAGE_BLUE_LIGHT,
    SEARCH_PAGE_SYSTEM,
    SEARCH_PAGE_DATE_TIME,
    SEARCH_PAGE_BATTERY,
    SEARCH_PAGE_NETWORK,
    SEARCH_PAGE_TOOLS,
    SEARCH_PAGE_SCREEN_RECORDER,
    SEARCH_PAGE_GUEST,
    SEARCH_PAGE_ADVANCED,
    SEARCH_PAGE_DIAGNOSTICS,
    SEARCH_PAGE_COUNT
};

enum {
    SEARCH_NEEDS_NOTHING = 0,
    SEARCH_NEEDS_WIFI, // Mini Plus, Flip
    SEARCH_NEEDS_283,  // Mini v2/v3
    SEARCH_NEEDS_285,  // Flip
    SEARCH_NEEDS_354,  // Mini Plus
    SEARCH_NEEDS_RESET, // the reset pak (System > Reset settings...)
    SEARCH_NEEDS_GUEST, // a Guest profile on the card
    SEARCH_NEEDS_REC_ICON // a 640x480 panel, not the Flip (the recorder's icon)
};

#define SEARCH_DEPTH 3

typedef struct {
    const char *label;
    const char *path;
    int pages[SEARCH_DEPTH];
    int needs;
    const char *before; // its name up to 4.6.1, or NULL: found by it too
} SearchRow;

static const SearchRow search_rows[] = {
    {"Tabs...", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Manage consoles...", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Manage apps...", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Settings order...", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Console view...", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING, "Console page"},
    {"SELECT menu...", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Quick Menu", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING},
    {"START opens", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Recents", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Favorites", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Games", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Expert", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Apps", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Settings", "Home > Tabs and menus > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Apps view", "Home > Manage apps", {SEARCH_PAGE_HOME, SEARCH_PAGE_MANAGE_APPS}, SEARCH_NEEDS_NOTHING},
    {"Games tab view", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Expert tab view", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Remember last console", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Game count", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"SELECT menu on consoles...", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING, "Refresh entries, Console page menu, Restore hidden items"},
    {"Wrap around", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Grid navigation", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Grid: long names", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Console pictures", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"List: row icons", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Vertical position", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Carousel look...", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Carousel movement...", "Home > Console view", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Console names", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection box", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection box padding", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Nearby consoles", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Console size", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Nearby consoles size", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Space between consoles", "Home > Console view > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Animation", "Home > Console view > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Slide motion", "Home > Console view > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Slide time", "Home > Console view > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Holding: time per move", "Home > Console view > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"VSync", "Home > Console view > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"L+R+L2+R2 shows all entries", "Home > Tabs and menus > SELECT menu", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS, SEARCH_PAGE_SELECT_MENU}, SEARCH_NEEDS_NOTHING},
    {"Startup...", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Open at startup", "Home > Startup", {SEARCH_PAGE_HOME, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Home screen tab", "Home > Startup", {SEARCH_PAGE_HOME, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Fast boot", "Home > Startup", {SEARCH_PAGE_HOME, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Tabs and menus...", "Home", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Tweaks first page", "Home > Tabs and menus", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS_MENUS}, SEARCH_NEEDS_NOTHING, "All settings"},
    {"List layout...", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING, "Layout"},
    {"Previews...", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Game Info menu...", "Games > Menus", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Saved Games...", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Rows per page", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Resize theme icons to fit", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Fixed favorite star", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Font size", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Sorting", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Show letter on jump", "Games > List layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Long names: delay", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING, "Long names: start after"},
    {"Long names: style", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING},
    {"Long names: speed", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING},
    {"Preview pane", "Games > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Video preview", "Games > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Video preview size", "Games > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Game Info: auto scroll", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING, "Game Info text: auto scroll"},
    {"Game Info: speed", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING, "Game Info text: speed"},
    {"Game Info: text size", "Games > Text and scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING, "Game Info text: size"},
    {"Cover from screenshot", "Games > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING, "Screenshot as missing cover"},
    {"Cover look...", "Games > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Preview style", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Preview width", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Vertical alignment", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Preview position", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selected row on top", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection background", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Corner radius", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Padding", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Background color", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Background opacity", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Restore defaults", "Games > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"GLO (game options)...", "Games > Menus", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Game Info layout", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING, "Play activity, cover"},
    {"Gallery", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Game Maps", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Walkthrough", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Manual", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"RIGHT opens the gallery", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Enlarge small images", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Lighter manuals (PDF)", "Games > Menus > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"LEFT opens Saved Games", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Show the Auto Save", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Enlarge small pictures", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Console screen shape", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Arcade games", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Loading an older save", "Games > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING, "Playing an older save"},
    {"Resume the last game", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Menus...", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING, "List menus"},
    {"Text and scrolling...", "Games", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING, "Scrolling, Game Info text"},
    {"MENU in game...", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"MENU in menus...", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING, "MENU in MainUI"},
    {"X in menus", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING, "X in MainUI"},
    {"Y in menus", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING, "Y in MainUI"},
    {"POWER (short press)", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Vibration strength", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Vibrate on MENU", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Swap L/L2 and R/R2", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Swap A/B in menus", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Held button: delay", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Held button: repeat", "Buttons > Vibration and swaps", {SEARCH_PAGE_BUTTONS, SEARCH_PAGE_BUTTONS_MORE}, SEARCH_NEEDS_NOTHING},
    {"Vibration and swaps...", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Accent color", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Custom color...", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Theme style", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Look editor...", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Icons...", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Bottom bar layout", "Look > Hints and notes", {SEARCH_PAGE_LOOK, SEARCH_PAGE_HINTS_NOTES}, SEARCH_NEEDS_NOTHING, "Button hints at the bottom"},
    {"Long menu labels", "Look > Hints and notes", {SEARCH_PAGE_LOOK, SEARCH_PAGE_HINTS_NOTES}, SEARCH_NEEDS_NOTHING, "Long SELECT menu labels"},
    {"SELECT INFO in the footer", "Look > Hints and notes", {SEARCH_PAGE_LOOK, SEARCH_PAGE_HINTS_NOTES}, SEARCH_NEEDS_NOTHING},
    {"Notes under the list", "Look > Hints and notes", {SEARCH_PAGE_LOOK, SEARCH_PAGE_HINTS_NOTES}, SEARCH_NEEDS_NOTHING},
    {"Effects and sounds...", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Screen saver...", "Look > Effects and sounds", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS}, SEARCH_NEEDS_NOTHING},
    {"Moving backgrounds", "Look > Effects and sounds", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS}, SEARCH_NEEDS_NOTHING},
    {"Theme sound effects", "Look > Effects and sounds", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS}, SEARCH_NEEDS_NOTHING},
    {"Music for each section", "Look > Effects and sounds", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS}, SEARCH_NEEDS_NOTHING},
    {"Mute background music", "Look > Effects and sounds", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS}, SEARCH_NEEDS_NOTHING, "Hints and notes"},
    {"Screen saver", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Start after", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Show", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Clock", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Pictures from", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Time per picture", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Fade between pictures", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Speed of the cover", "Look > Effects and sounds > Screen saver", {SEARCH_PAGE_LOOK, SEARCH_PAGE_EFFECTS, SEARCH_PAGE_SCREEN_SAVER}, SEARCH_NEEDS_NOTHING},
    {"Hide icon labels", "Look > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Hide button hints", "Look > Hints and notes", {SEARCH_PAGE_LOOK, SEARCH_PAGE_HINTS_NOTES}, SEARCH_NEEDS_NOTHING},
    {"Apply icon pack...", "Look > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit console icon...", "Look > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit app icon...", "Look > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit expert icon...", "Look > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Hints and notes...", "Look", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING, "Look and feel, Theme tweaks"},
    {"Brightness keys", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_283},
    {"Loading/saving screen", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"Blue light filter...", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"On-screen bar", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING, "Volume/brightness indicator"},
    {"On-screen bar width", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING, "Volume/brightness bar width"},
    {"Volume color", "Screen", {SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING, "Volume bar color"},
    {"Blue light filter", "Screen > Blue light filter", {SEARCH_PAGE_SCREEN, SEARCH_PAGE_BLUE_LIGHT}, SEARCH_NEEDS_NOTHING},
    {"Strength", "Screen > Blue light filter", {SEARCH_PAGE_SCREEN, SEARCH_PAGE_BLUE_LIGHT}, SEARCH_NEEDS_NOTHING},
    {"Battery percentage...", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_NOTHING},
    {"Date and time...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Low battery warning", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_NOTHING},
    {"Save and quit at", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_NOTHING, "Low battery: save and quit"},
    {"Battery saver", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_NOTHING},
    {"Battery saver at", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_NOTHING, "Battery saver: turn on at"},
    {"Lid close", "System > Battery and power", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_BATTERY}, SEARCH_NEEDS_285},
    {"Show clock", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_NOTHING},
    {"12-hour format", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_NOTHING},
    {"Set automatically via internet", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Wait for sync on startup", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Enable Wi-Fi temporarily", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Get time zone via IP address", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Select time zone", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Add hours at startup", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_NOTHING, "Emulated time skip"},
    {"Wi-Fi hotspot and WPS...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"File sharing (Samba)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Web file manager (HTTP)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Terminal access (SSH)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"File transfer (FTP)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Remote shell (Telnet)", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Screen sharing (VNC)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Folder sync (Syncthing)...", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Pause services in game", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI, "Pause these while playing"},
    {"Wi-Fi power save", "System > Network", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Make CUE files for BIN games", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Make M3U files for multi-disc games...", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Show full arcade names", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING, "Make game list for short-name ROMs"},
    {"Clean up game names", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING, "Make miyoogamelist with digest names"},
    {"Screen recorder...", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Restore play times", "System > Tools", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING, "Restore removed games"},
    {"Start/stop recorder", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Profile", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Frame rate", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"CPU boost", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Countdown (seconds)", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Hotkey", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Indicator icon", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_REC_ICON},
    {"Reset screen recorder", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Delete all recordings", "System > Tools > Screen recorder", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Guest profile...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_GUEST},
    {"Copy main settings to Guest", "System > Guest profile", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_GUEST}, SEARCH_NEEDS_GUEST},
    {"Guest follows main settings", "System > Guest profile", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_GUEST}, SEARCH_NEEDS_GUEST},
    {"Fast forward speed", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"CPU speed keys", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING, "CPU speed keys (SELECT+START+L/R)"},
    {"Volume", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"Screen PWM frequency", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"LCD undervolt", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_354},
    {"Diagnostics...", "System > Advanced", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"Reset settings...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_RESET},
    {"Enable logging", "System > Advanced > Diagnostics", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED, SEARCH_PAGE_DIAGNOSTICS}, SEARCH_NEEDS_NOTHING},
    {"BIOS check...", "System > Advanced > Diagnostics", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_ADVANCED, SEARCH_PAGE_DIAGNOSTICS}, SEARCH_NEEDS_NOTHING},
    {"Network...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_WIFI},
    {"Battery and power...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Tools...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Advanced...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
};

#define SEARCH_ROW_COUNT ((int)(sizeof(search_rows) / sizeof(search_rows[0])))

// text contains word, letters in any case, hyphens left out of both
// ("wifi" finds Wi-Fi: "-" is on the keyboard's symbols page). A word of
// hyphens only is looked for as it is.
static inline bool search_hasWord(const char *text, const char *word, size_t len)
{
    if (len == 0)
        return true;
    const bool skip = strspn(word, "-") < len;
    for (const char *start = text; *start; start++) {
        const char *t = start;
        size_t i = 0;
        while (i < len) {
            if (skip && word[i] == '-')
                i++;
            else if (skip && *t == '-')
                t++;
            else if (*t && tolower((unsigned char)*t) == tolower((unsigned char)word[i]))
                t++, i++;
            else
                break;
        }
        if (i == len)
            return true;
    }
    return false;
}

// The word in the row's name, or in the one it had before
static inline bool search_named(const SearchRow *row, const char *word, size_t len)
{
    return search_hasWord(row->label, word, len) ||
           (row->before != NULL && search_hasWord(row->before, word, len));
}

// Every word of the query in the row's name or path
static inline bool search_matches(const SearchRow *row, const char *query)
{
    bool any = false;
    const char *q = query;
    while (*q) {
        while (*q == ' ')
            q++;
        size_t len = 0;
        while (q[len] && q[len] != ' ')
            len++;
        if (len == 0)
            break;
        any = true;
        if (!search_named(row, q, len) && !search_hasWord(row->path, q, len))
            return false;
        q += len;
    }
    return any;
}

// The rows found for query on this device (has(needs) says whether it has
// what a row needs), at most max, in results: those whose label has the
// words first, then those found by their page. Returns how many.
static inline int search_find(const char *query, bool (*has)(int needs),
                              int *results, int max)
{
    int n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < SEARCH_ROW_COUNT && n < max; i++) {
            const SearchRow *row = &search_rows[i];
            if (!search_matches(row, query) || (has != NULL && !has(row->needs)))
                continue;
            SearchRow label_only = {row->label, "", {0}, 0, row->before};
            bool by_label = search_matches(&label_only, query);
            if (by_label == (pass == 0))
                results[n++] = i;
        }
    return n;
}

// Something to look for: a query of spaces only, or empty (START on an
// empty keyboard), is a search cancelled
static inline bool search_hasWords(const char *query)
{
    for (const char *q = query; q && *q; q++)
        if (*q != ' ')
            return true;
    return false;
}

// The page a row is on: the last part of its path
static inline const char *search_pageName(const SearchRow *row)
{
    const char *last = row->path;
    for (const char *p = row->path; (p = strstr(p, " > ")) != NULL; p += 3)
        last = p + 3;
    return last;
}

// text between single quotes for sh, in out (size n): false when it does
// not fit
static inline bool search_shellQuote(const char *text, char *out, size_t n)
{
    size_t o = 0;
    if (n < 3)
        return false;
    out[o++] = '\'';
    for (const char *t = text; *t; t++) {
        const char *put = *t == '\'' ? "'\\''" : NULL;
        size_t len = put ? 4 : 1;
        if (o + len + 2 > n)
            return false;
        if (put)
            memcpy(out + o, put, len);
        else
            out[o] = *t;
        o += len;
    }
    out[o++] = '\'';
    out[o] = '\0';
    return true;
}

// What the keyboard (bin/kbinput) printed: the line after "RESULT:", in
// out (size n). False when there is none (cancelled with B).
static inline bool search_keyboardResult(const char *printed, char *out, size_t n)
{
    const char *r = printed;
    while ((r = strstr(r, "RESULT:")) != NULL) {
        if ((r == printed || r[-1] == '\n') && (r[7] == '\n' || (r[7] == '\r' && r[8] == '\n')))
            break;
        r += 7;
    }
    if (r == NULL || n == 0)
        return false;
    r = strchr(r, '\n') + 1;
    size_t len = strcspn(r, "\r\n");
    if (len >= n)
        len = n - 1;
    memcpy(out, r, len);
    out[len] = '\0';
    return true;
}

#endif // TWEAKS_SETTINGS_SEARCH_H__
