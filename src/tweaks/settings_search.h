#ifndef TWEAKS_SETTINGS_SEARCH_H__
#define TWEAKS_SETTINGS_SEARCH_H__

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

// All settings > Search settings...: a word typed on RedOnion's keyboard
// (bin/kbinput, as the Search app and Rename ROM) finds the rows whose
// name or page has it; A on a result opens its page on that row.
//
// Lists are made when their page opens, some with side effects (network
// state, card scans, icon lists), so the search reads this table instead
// of the menus. Each row: its label as Tweaks shows it, the path shown
// under it in the results, the pages to open from All settings, and what
// the device needs to have it. test_tweaks_search checks that every label
// is still a label in the sources.

enum {
    SEARCH_PAGE_NONE = 0,
    SEARCH_PAGE_HOME,
    SEARCH_PAGE_TABS,
    SEARCH_PAGE_MANAGE_APPS,
    SEARCH_PAGE_CONSOLE_PAGE,
    SEARCH_PAGE_CAROUSEL_LOOK,
    SEARCH_PAGE_CAROUSEL_MOVE,
    SEARCH_PAGE_SELECT_MENU,
    SEARCH_PAGE_GAME_LISTS,
    SEARCH_PAGE_GL_LAYOUT,
    SEARCH_PAGE_GL_SCROLLING,
    SEARCH_PAGE_GL_PREVIEWS,
    SEARCH_PAGE_COVER_LOOK,
    SEARCH_PAGE_GAME_INFO_TEXT,
    SEARCH_PAGE_LIST_MENUS,
    SEARCH_PAGE_GAME_INFO_MENU,
    SEARCH_PAGE_SAVED_GAMES,
    SEARCH_PAGE_BUTTONS,
    SEARCH_PAGE_LOOK,
    SEARCH_PAGE_THEME_TWEAKS,
    SEARCH_PAGE_ICONS,
    SEARCH_PAGE_SYSTEM,
    SEARCH_PAGE_STARTUP,
    SEARCH_PAGE_DATE_TIME,
    SEARCH_PAGE_SCREEN,
    SEARCH_PAGE_BLUE_LIGHT,
    SEARCH_PAGE_NETWORK,
    SEARCH_PAGE_TOOLS,
    SEARCH_PAGE_SCREEN_RECORDER,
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
    SEARCH_NEEDS_RESET, // the reset pak (Advanced > Reset settings...)
    SEARCH_NEEDS_REC_ICON // a 640x480 panel, not the Flip (the recorder's icon)
};

#define SEARCH_DEPTH 3

typedef struct {
    const char *label;
    const char *path;
    int pages[SEARCH_DEPTH];
    int needs;
} SearchRow;

static const SearchRow search_rows[] = {
    {"Tabs...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Manage consoles...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Manage apps...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Settings order...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Console page...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"SELECT menu...", "Home screen", {SEARCH_PAGE_HOME}, SEARCH_NEEDS_NOTHING},
    {"Recents", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Favorites", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Games", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Expert", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Apps", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Settings", "Home screen > Tabs", {SEARCH_PAGE_HOME, SEARCH_PAGE_TABS}, SEARCH_NEEDS_NOTHING},
    {"Apps view", "Home screen > Manage apps", {SEARCH_PAGE_HOME, SEARCH_PAGE_MANAGE_APPS}, SEARCH_NEEDS_NOTHING},
    {"Games tab view", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Expert tab view", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Remember last console", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Game count", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Console page menu", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Wrap around", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Grid navigation", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Console pictures", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"List: row icons", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Vertical position", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Carousel look...", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Carousel movement...", "Home screen > Console page", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE}, SEARCH_NEEDS_NOTHING},
    {"Console names", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection box", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection box padding", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Nearby consoles", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Console size", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Nearby consoles size", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Space between consoles", "Home screen > Console page > Carousel look", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Animation", "Home screen > Console page > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Slide motion", "Home screen > Console page > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Slide time", "Home screen > Console page > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"Holding: time per move", "Home screen > Console page > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"VSync", "Home screen > Console page > Carousel movement", {SEARCH_PAGE_HOME, SEARCH_PAGE_CONSOLE_PAGE, SEARCH_PAGE_CAROUSEL_MOVE}, SEARCH_NEEDS_NOTHING},
    {"L+R+L2+R2 shows all entries", "Home screen > SELECT menu", {SEARCH_PAGE_HOME, SEARCH_PAGE_SELECT_MENU}, SEARCH_NEEDS_NOTHING},
    {"Layout...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Scrolling...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Previews...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Game Info text...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"List menus...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Game Info menu...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Saved Games...", "Game lists", {SEARCH_PAGE_GAME_LISTS}, SEARCH_NEEDS_NOTHING},
    {"Rows per page", "Game lists > Layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Resize theme icons to fit", "Game lists > Layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Fixed favorite star", "Game lists > Layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Font size", "Game lists > Layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Sorting", "Game lists > Layout", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_LAYOUT}, SEARCH_NEEDS_NOTHING},
    {"Long names: start after", "Game lists > Scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING},
    {"Long names: style", "Game lists > Scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING},
    {"Long names: speed", "Game lists > Scrolling", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_SCROLLING}, SEARCH_NEEDS_NOTHING},
    {"Preview pane", "Game lists > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Video preview", "Game lists > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Video preview size", "Game lists > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Game Info text: auto scroll", "Game lists > Game Info text", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_TEXT}, SEARCH_NEEDS_NOTHING},
    {"Game Info text: speed", "Game lists > Game Info text", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_TEXT}, SEARCH_NEEDS_NOTHING},
    {"Game Info text: size", "Game lists > Game Info text", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_TEXT}, SEARCH_NEEDS_NOTHING},
    {"Screenshot as missing cover", "Game lists > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Cover look...", "Game lists > Previews", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS}, SEARCH_NEEDS_NOTHING},
    {"Preview style", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Preview width", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Vertical alignment", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selected row on top", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Selection background", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Corner radius", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Padding", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Background color", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Background opacity", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Restore defaults", "Game lists > Previews > Cover look", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GL_PREVIEWS, SEARCH_PAGE_COVER_LOOK}, SEARCH_NEEDS_NOTHING},
    {"GLO (game options)...", "Game lists > List menus", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_LIST_MENUS}, SEARCH_NEEDS_NOTHING},
    {"Gallery", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Game Maps", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Walkthrough", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Manual", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"RIGHT opens the gallery", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Enlarge small images", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"Lighter manuals (PDF)", "Game lists > Game Info menu", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_GAME_INFO_MENU}, SEARCH_NEEDS_NOTHING},
    {"LEFT opens Saved Games", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Show the Auto Save", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Enlarge small pictures", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Console screen shape", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Arcade games", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"Playing an older save", "Game lists > Saved Games", {SEARCH_PAGE_GAME_LISTS, SEARCH_PAGE_SAVED_GAMES}, SEARCH_NEEDS_NOTHING},
    {"MENU in game...", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"MENU in MainUI...", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"X in MainUI", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Y in MainUI", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"POWER (short press)", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Brightness keys", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_283},
    {"Vibration strength", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Vibrate on MENU", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Swap L/L2 and R/R2", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Swap A/B in menus", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Held button: delay", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Held button: repeat", "Buttons", {SEARCH_PAGE_BUTTONS}, SEARCH_NEEDS_NOTHING},
    {"Accent color", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Custom color...", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Theme style", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Look editor...", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Theme tweaks...", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Icons...", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Loading/saving screen", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Button hints at the bottom", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Long SELECT menu labels", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"SELECT INFO in the footer", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Notes under the list", "Look and feel", {SEARCH_PAGE_LOOK}, SEARCH_NEEDS_NOTHING},
    {"Battery percentage...", "Look and feel > Theme tweaks", {SEARCH_PAGE_LOOK, SEARCH_PAGE_THEME_TWEAKS}, SEARCH_NEEDS_NOTHING},
    {"Mute background music", "Look and feel > Theme tweaks", {SEARCH_PAGE_LOOK, SEARCH_PAGE_THEME_TWEAKS}, SEARCH_NEEDS_NOTHING},
    {"Hide icon labels", "Look and feel > Theme tweaks", {SEARCH_PAGE_LOOK, SEARCH_PAGE_THEME_TWEAKS}, SEARCH_NEEDS_NOTHING},
    {"Hide button hints", "Look and feel > Theme tweaks", {SEARCH_PAGE_LOOK, SEARCH_PAGE_THEME_TWEAKS}, SEARCH_NEEDS_NOTHING},
    {"Apply icon pack...", "Look and feel > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit console icon...", "Look and feel > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit app icon...", "Look and feel > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Edit expert icon...", "Look and feel > Icons", {SEARCH_PAGE_LOOK, SEARCH_PAGE_ICONS}, SEARCH_NEEDS_NOTHING},
    {"Startup...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Date and time...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Screen...", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Low battery warning", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Low battery: save and quit", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Battery saver", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_NOTHING},
    {"Lid close", "System", {SEARCH_PAGE_SYSTEM}, SEARCH_NEEDS_285},
    {"Resume the last game", "System > Startup", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Open at startup", "System > Startup", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Home screen tab", "System > Startup", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_STARTUP}, SEARCH_NEEDS_NOTHING},
    {"Set automatically via internet", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Wait for sync on startup", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Enable Wi-Fi temporarily", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Get time zone via IP address", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Select time zone", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_WIFI},
    {"Emulated time skip", "System > Date and time", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_DATE_TIME}, SEARCH_NEEDS_NOTHING},
    {"Blue light filter...", "System > Screen", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"Volume/brightness indicator", "System > Screen", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"Volume/brightness bar width", "System > Screen", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"Volume bar color", "System > Screen", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN}, SEARCH_NEEDS_NOTHING},
    {"Blue light filter", "System > Screen > Blue light filter", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN, SEARCH_PAGE_BLUE_LIGHT}, SEARCH_NEEDS_NOTHING},
    {"Strength", "System > Screen > Blue light filter", {SEARCH_PAGE_SYSTEM, SEARCH_PAGE_SCREEN, SEARCH_PAGE_BLUE_LIGHT}, SEARCH_NEEDS_NOTHING},
    {"Wi-Fi hotspot and WPS...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"File sharing (Samba)...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Web file manager (HTTP)...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Terminal access (SSH)...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"File transfer (FTP)...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Remote shell (Telnet)", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Screen sharing (VNC)...", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Folder sync (Syncthing)", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Pause these while playing", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Wi-Fi power save", "Network", {SEARCH_PAGE_NETWORK}, SEARCH_NEEDS_WIFI},
    {"Make CUE files for BIN games", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Make M3U files for multi-disc games...", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Make game list for short-name ROMs", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Make miyoogamelist with digest names", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Screen recorder...", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Restore removed games", "Tools", {SEARCH_PAGE_TOOLS}, SEARCH_NEEDS_NOTHING},
    {"Start/stop recorder", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Profile", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Frame rate", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"CPU boost", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Countdown (seconds)", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Hotkey", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Indicator icon", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_REC_ICON},
    {"Reset screen recorder", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Delete all recordings", "Tools > Screen recorder", {SEARCH_PAGE_TOOLS, SEARCH_PAGE_SCREEN_RECORDER}, SEARCH_NEEDS_NOTHING},
    {"Fast forward speed", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"CPU speed keys (SELECT+START+L/R)", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"Volume", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"Screen PWM frequency", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"LCD undervolt", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_354},
    {"Diagnostics...", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_NOTHING},
    {"Reset settings...", "Advanced", {SEARCH_PAGE_ADVANCED}, SEARCH_NEEDS_RESET},
    {"Enable logging", "Advanced > Diagnostics", {SEARCH_PAGE_ADVANCED, SEARCH_PAGE_DIAGNOSTICS}, SEARCH_NEEDS_NOTHING},
    {"BIOS check...", "Advanced > Diagnostics", {SEARCH_PAGE_ADVANCED, SEARCH_PAGE_DIAGNOSTICS}, SEARCH_NEEDS_NOTHING},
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

// Every word of the query in the row's label or path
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
        if (!search_hasWord(row->label, q, len) && !search_hasWord(row->path, q, len))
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
            SearchRow label_only = {row->label, "", {0}, 0};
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
