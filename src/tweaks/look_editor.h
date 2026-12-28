#ifndef TWEAKS_LOOK_EDITOR_H__
#define TWEAKS_LOOK_EDITOR_H__

// The Look editor (4.6.2, Amiga500: the preview in Look was too small, and
// one part at a time did not show what could be chosen): on the left the
// parts of the look and what each is, on the right the home screen as Open
// MainUI will draw it (or the game list, with Y and on Selected row), and
// under it the choice before and the one after.
// UP and DOWN choose the part, LEFT and RIGHT change it, SELECT shows the
// look on the whole screen, L held the look saved, START goes back to it, A
// saves, B leaves without saving, R is a surprise: another value for the
// part, on Looks a whole look. X has more on the part: on the bars, the row
// and a picture their details (color, fill, opacity; how dark, how strong), a page as
// this one; on Icons a page with the tabs one by one; on Background all of
// them, small, and X there for its details; on Accent color the
// Custom color palette; on Looks (look_looks.h) it keeps the look as one of
// the user's, or removes it.
// The parts are in look_parts.h, the drawing of the home
// screen in look_preview.h, done by a second process (look_drawer.h).

#include "./look_drawer.h"
#include "./look_looks.h"
#include "./look_parts.h"
#include "./look_preview.h"

static LookEdit look_edit, look_edit_saved;
static int look_edit_part = LOOK_LOOKS;
static bool look_edit_list = false;   // the game list, not the home screen
static bool look_edit_hidden = false; // the look alone, on the whole screen
static bool look_edit_before = false; // L held: the look saved
static uint32_t look_edit_saved_rgb;  // and its Custom color
static Look look_edit_own;            // the look made, while others are looked at
static bool look_edit_has_own = false;
static int look_edit_mix[LOOK_TABS];          // the icons mixed, while the sets are looked at
static int look_edit_tab = -1;                // the tab whose icon is chosen (X on Icons)
static int look_edit_icons_before[LOOK_TABS]; // B there goes back to these
static int look_edit_detail = -1;             // the row chosen on a part's page (X on a bar...)
static uint32_t look_edit_key_at = 0;         // when a key was last pressed
static int look_edit_row_dir = 1;             // the row DOWN goes to is drawn first, or UP's
static bool look_edit_prepared = false;        // the choices round it are drawn (lookEditor_prepare)
static bool look_edit_failed = false;          // one could not be drawn: no more asked for until a key is pressed
static int look_edit_dir = 1;                 // the last way gone: that choice is drawn first
static LookEdit look_edit_detail_before;      // B there goes back to this
static uint32_t look_edit_seed;               // R's
static int look_edit_grid = -1;               // all the backgrounds shown (X on Background): the one B goes back to
static int look_edit_grid_top = 0;            // and the first row on the screen

#define LOOK_CUSTOM_ACCENT (ACCENT_COUNT - 1)

static Look lookEditor_current(void)
{
    return (Look){look_edit, accent_customColour()->rgb};
}

static bool lookEditor_changed(void)
{
    Look now = lookEditor_current(), saved = {look_edit_saved, look_edit_saved_rgb};
    return !look_same(&now, &saved, LOOK_CUSTOM_ACCENT) ||
           look_edit.value[LOOK_STYLE] != look_edit_saved.value[LOOK_STYLE] ||
           look_edit.value[LOOK_LABELS] != look_edit_saved.value[LOOK_LABELS];
}

static void lookEditor_undo(void)
{
    look_edit = look_edit_saved;
    accentCustom_set(accent_customColour(), look_edit_saved_rgb);
}

static void look_mineKey(int i, char *out, size_t size)
{
    snprintf(out, size, "display/myLook%d", i + 1);
}

// Read once: the list is made several times at every key
static Look look_mine[LOOK_MINE];
static int look_mine_there[LOOK_MINE]; // 0 not read, 1 there, -1 not
static bool look_readMine(int i, Look *out)
{
    char key[32], line[LOOK_LINE_MAX + 32];
    if (look_mine_there[i] == 0) {
        look_mineKey(i, key, sizeof(key));
        look_mine_there[i] = config_getString(key, line, sizeof(line)) && look_parseMine(line, &look_mine[i]) ? 1 : -1;
    }
    *out = look_mine[i];
    return look_mine_there[i] > 0;
}

static void look_writeMine(int i, const char *line)
{
    char key[32];
    look_mineKey(i, key, sizeof(key));
    config_setString(key, line);
    look_mine_there[i] = 0;
}

// The looks, and which one is shown: -1 never, the one made is the last
static int lookEditor_list(LookList *l)
{
    Look now = lookEditor_current(), look;
    l->count = 0;
    for (int i = 0; i < LOOK_READY; i++) {
        look_ready(i, &look);
        look_listAdd(l, &look, -1);
    }
    for (int i = 0; i < LOOK_MINE; i++)
        if (look_readMine(i, &look))
            look_listAdd(l, &look, i);
    int at = look_listFind(l, &now, LOOK_CUSTOM_ACCENT);
    if (at < 0) {
        at = l->count;
        if (look_edit_before) // L held: the look saved, not one being made
            look_listAdd(l, &now, -1);
        else {
            look_edit_own = now;
            look_edit_has_own = true;
        }
    }
    if (look_edit_has_own && look_listFind(l, &look_edit_own, LOOK_CUSTOM_ACCENT) < 0)
        look_listAdd(l, &look_edit_own, -1);
    return at;
}

static void lookEditor_stepLook(int steps)
{
    static LookList l;
    int at = lookEditor_list(&l), labels = look_edit.value[LOOK_LABELS];
    const Look *to = &l.look[look_listStep(&l, at, steps)];
    look_edit = to->edit;
    look_edit.value[LOOK_LABELS] = labels;
    if (to->edit.value[LOOK_ACCENT] == LOOK_CUSTOM_ACCENT)
        accentCustom_set(accent_customColour(), to->rgb);
}

// X on Looks: the look made is kept in the first free place, one of the
// user's is removed (it stays on the screen as Custom)
static void lookEditor_keep(void)
{
    static LookList l;
    int at = lookEditor_list(&l);
    char line[LOOK_LINE_MAX + 32];
    if (l.mine[at] >= 0) {
        look_writeMine(l.mine[at], "");
        return;
    }
    if (at < LOOK_READY)
        return;
    for (int i = 0; i < LOOK_MINE; i++) {
        Look other;
        if (look_readMine(i, &other))
            continue;
        Look now = lookEditor_current();
        look_formatMine(&now, line, sizeof(line));
        look_writeMine(i, line);
        return;
    }
    __showInfoDialogButton("Looks", "My look 1, 2 and 3 are in use.\n"
                                    "Go to one of them and press X to\n"
                                    "remove it, then keep this one.");
}

// The page that shows the part chosen
static void lookEditor_showPart(void)
{
    if (look_edit_part == LOOK_ROW)
        look_edit_list = true;
    else if (look_edit_part == LOOK_CARDS || look_edit_part == LOOK_ICONS || look_edit_part == LOOK_LABELS)
        look_edit_list = false;
}

static int look_savedAccent(void)
{
    int index = 0;
    config_get("display/accentColor", CONFIG_INT, &index);
    return accent_listPosition(index);
}

void menu_lookEditor(void *_)
{
    (void)_;
    if (!accent_themeIsSilky() || menu_level + 1 >= (int)(sizeof(menu_stack) / sizeof(menu_stack[0])))
        return;
    if (!_menu_look_editor._created) {
        _menu_look_editor = list_createWithTitle(1, LIST_SMALL, "Look editor");
        list_addItem(&_menu_look_editor, (ListItem){.label = "Look editor"});
    }
    int style = 0;
    config_get("display/themeStyle", CONFIG_INT, &style);
    // left by a Tweaks killed with the editor open: /tmp is memory
    remove(LOOK_PICTURE_TMP);
    look_forgetFiles();
    look_findPictures();
    look_readParts(&look_edit, style);
    look_edit.value[LOOK_ACCENT] = look_savedAccent();
    look_edit_saved = look_edit;
    accent_customChosen = false;
    look_edit_saved_rgb = accent_customColour()->rgb;
    look_edit_part = LOOK_LOOKS;
    look_edit_list = look_edit_hidden = look_edit_before = look_edit_has_own = false;
    look_edit_tab = look_edit_detail = look_edit_grid = -1;
    look_edit_seed = SDL_GetTicks() | 1;
    memset(look_edit_mix, 0, sizeof(look_edit_mix));
    menu_stack[++menu_level] = &_menu_look_editor;
    all_changed = true;
}

// Tweaks started on a page (--page: script/look_editor.sh from the home
// screen's SELECT menu, Y in Themes): the level it is on, where leaving it
// closes Tweaks. 0: none, or a page not known. The Look editor is for Silky
// RedOnion: with another theme the Look page.
static int tweaks_openPage(const char *page)
{
    if (page == NULL || strcmp(page, "look-editor") != 0)
        return 0;
    menu_lookEditor(NULL);
    if (menu_level == 0)
        menu_look(NULL);
    return menu_level;
}

static bool lookEditor_shown(void)
{
    return isMenu(&_menu_look_editor);
}

// Open, or under the Custom color's pages: the menus are not made again
// meanwhile (the blue light filter's schedule), the look not saved was lost
static bool lookEditor_isOpen(void)
{
    for (int i = 0; i <= menu_level; i++)
        if (menu_stack[i] == &_menu_look_editor)
            return true;
    return false;
}

// A: what changed is written, and applied by the page the editor was
// opened from (accent_applyPending)
static void lookEditor_save(void)
{
    const int *v = look_edit.value;
    char line[LOOK_LINE_MAX], saved[LOOK_LINE_MAX];
    look_formatParts(&look_edit, line, sizeof(line));
    look_formatParts(&look_edit_saved, saved, sizeof(saved));
    const uint32_t rgb = accent_customColour()->rgb;
    const bool custom = v[LOOK_ACCENT] == LOOK_CUSTOM_ACCENT && rgb != look_edit_saved_rgb;
    if (custom) {
        char hex[8];
        snprintf(hex, sizeof(hex), "%06X", (unsigned int)rgb);
        config_setString("display/accentCustom", hex);
    }
    else // looked at in another look, not chosen
        accentCustom_set(accent_customColour(), look_edit_saved_rgb);
    if (custom || v[LOOK_ACCENT] != look_edit_saved.value[LOOK_ACCENT])
        action_setAccentColor(&(ListItem){.value = v[LOOK_ACCENT]});
    if (v[LOOK_STYLE] != look_edit_saved.value[LOOK_STYLE])
        action_setThemeStyle(&(ListItem){.value = v[LOOK_STYLE]});
    if (v[LOOK_STYLE] != look_edit_saved.value[LOOK_STYLE] || strcmp(line, saved) != 0) {
        config_setString(LOOK_PARTS_CONFIG, line);
        accent_pending = true;
        accent_pending_page = menu_stack[menu_level];
    }
    int hide = v[LOOK_LABELS] ? 1 : 2;
    bool labels = v[LOOK_LABELS] != look_edit_saved.value[LOOK_LABELS];
    if (labels)
        action_hideLabelsIcons(&(ListItem){.value = hide});
    // the rows with the same options, on the pages already made
    List *pages[] = {&_menu_look, &_menu_icons};
    for (size_t p = 0; p < sizeof(pages) / sizeof(pages[0]); p++)
        for (int i = 0; pages[p]->_created && i < pages[p]->item_count; i++) {
            ListItem *item = &pages[p]->items[i];
            if (item->action == action_setAccentColor)
                item->value = v[LOOK_ACCENT];
            else if (item->action == action_setThemeStyle)
                item->value = v[LOOK_STYLE];
            else if (labels && item->action == action_hideLabelsIcons)
                item->value = hide;
        }
}

static void lookEditor_forget(void);
static void lookEditor_leave(void)
{
    lookEditor_forget();
    menu_stack[menu_level--] = NULL;
    all_changed = true;
}

// X on Icons: from Games, the tab the home screen is shown on (look_firstTab)
static void lookEditor_oneByOne(void)
{
    memcpy(look_edit_icons_before, look_edit.icon, sizeof(look_edit.icon));
    int tabs[LOOK_TABS], n = mainmenu_tabsShown(tabs);
    look_edit_tab = look_firstTab(tabs, n);
    look_edit_list = false;
}

static void lookEditor_stepTab(int dir)
{
    int tabs[LOOK_TABS], n = mainmenu_tabsShown(tabs), at = 0;
    for (int i = 0; i < n; i++)
        if (tabs[i] == look_edit_tab)
            at = i;
    look_edit_tab = tabs[(at + (dir > 0 ? 1 : n - 1)) % n];
}

static bool lookEditor_hasDetails(void)
{
    int count;
    return look_details(&look_edit, look_edit_part, &count) >= 0;
}

static void lookEditor_openDetails(void)
{
    int count;
    look_edit_detail_before = look_edit;
    look_edit_detail = look_details(&look_edit, look_edit_part, &count);
}

// Every key but MENU is the editor's; with MENU down they do nothing (B left
// the page with the Custom color of the look it was on)
static bool lookEditor_key(KeyState *ks, SDLKey changed_key, bool *changed)
{
    if (changed_key == SW_BTN_MENU)
        return false;
    if (ks[SW_BTN_MENU] >= PRESSED)
        return true;
    bool before = ks[SW_BTN_L1] >= PRESSED && look_edit_grid < 0;
    if (before != look_edit_before) {
        look_edit_before = before;
        *changed = lookEditor_changed();
        return true;
    }
    if (before)
        return true;
    int up = ks[SW_BTN_UP] >= PRESSED, down = ks[SW_BTN_DOWN] >= PRESSED;
    int left = ks[SW_BTN_LEFT] >= PRESSED, right = ks[SW_BTN_RIGHT] >= PRESSED;
    bool a = ks[SW_BTN_A] == PRESSED && changed_key == SW_BTN_A;
    bool b = ks[SW_BTN_B] == PRESSED && changed_key == SW_BTN_B;
    bool x = ks[SW_BTN_X] == PRESSED && changed_key == SW_BTN_X;
    bool y = ks[SW_BTN_Y] == PRESSED && changed_key == SW_BTN_Y;
    bool select = ks[SW_BTN_SELECT] == PRESSED && changed_key == SW_BTN_SELECT;
    bool start = ks[SW_BTN_START] == PRESSED && changed_key == SW_BTN_START;
    bool r = ks[SW_BTN_R1] == PRESSED && changed_key == SW_BTN_R1;
    if (!(up || down || left || right || a || b || x || y || select || start || r))
        return true;
    *changed = true;
    look_edit_key_at = SDL_GetTicks();
    look_edit_failed = false;
    if (left || right)
        look_edit_dir = right ? 1 : -1;
    if (up || down)
        look_edit_row_dir = down ? 1 : -1;
    if (look_edit_hidden) { // any key brings the page back
        look_edit_hidden = false;
        return true;
    }
    if (look_edit_grid >= 0) {
        int *at = &look_edit.value[LOOK_BACKGROUND];
        if (up || down || left || right) {
            const int place = look_gridMove(look_backgroundPlace(*at), look_partCount(LOOK_BACKGROUND, 0) - 1, right - left, down - up);
            *at = look_backgroundAt(place);
            look_edit_grid_top = look_gridTop(look_edit_grid_top, place);
        }
        else if (select)
            look_edit_hidden = true;
        else if (a || b || (x && lookEditor_hasDetails())) {
            if (b)
                *at = look_edit_grid;
            else
                look_chooseBackground(&look_edit, look_edit_grid);
            look_edit_grid = -1;
            if (x)
                lookEditor_openDetails();
        }
        else
            *changed = false;
        return true;
    }
    if (look_edit_tab >= 0) {
        if (up || down)
            lookEditor_stepTab(down ? 1 : -1);
        else if (left || right)
            look_stepIcon(&look_edit, look_edit_tab, right ? 1 : -1);
        else if (x)
            look_edit.icon[look_edit_tab] = 0;
        else if (r)
            look_edit.icon[look_edit_tab] = (look_edit.icon[look_edit_tab] + 1 + (int)look_random(&look_edit_seed, LOOK_ICON_SETS)) % (LOOK_ICON_SETS + 1);
        else if (select)
            look_edit_hidden = true;
        else if (a || b) {
            if (b)
                memcpy(look_edit.icon, look_edit_icons_before, sizeof(look_edit.icon));
            look_edit_tab = -1;
        }
        else
            *changed = false;
        return true;
    }
    if (look_edit_detail >= 0) {
        int rows[LOOK_ROWS_MAX], at = 0;
        const int count = look_detailRows(&look_edit, look_edit_part, rows);
        for (int i = 0; i < count; i++)
            if (rows[i] == look_edit_detail)
                at = i;
        if (up || down)
            look_edit_detail = rows[(at + (down ? 1 : count - 1)) % count];
        else if (left || right)
            look_step(&look_edit, look_edit_detail, right ? 1 : -1, ACCENT_COUNT);
        else if (r)
            look_surprise(&look_edit, look_edit_detail, ACCENT_COUNT, &look_edit_seed);
        else if (x) // the details as the style has them
            for (int i = 1; i < count; i++)
                look_edit.value[rows[i]] = 0;
        else if (y)
            look_edit_list = !look_edit_list;
        else if (select)
            look_edit_hidden = true;
        else if (a || b) {
            if (b)
                look_edit = look_edit_detail_before;
            look_edit_detail = -1;
        }
        else
            *changed = false;
        return true;
    }
    if (up || down) {
        look_edit_part = (look_edit_part + (down ? 1 : LOOK_PARTS - 1)) % LOOK_PARTS;
        lookEditor_showPart();
    }
    else if (start) {
        *changed = lookEditor_changed();
        lookEditor_undo();
    }
    else if ((left || right) && look_edit_part == LOOK_LOOKS)
        lookEditor_stepLook(right ? 1 : -1);
    else if ((left || right) && look_edit_part == LOOK_ICONS)
        look_stepIcons(&look_edit, look_edit_mix, right ? 1 : -1);
    else if (left || right)
        look_step(&look_edit, look_edit_part, right ? 1 : -1, ACCENT_COUNT);
    else if (r)
        look_surprise(&look_edit, look_edit_part, ACCENT_COUNT, &look_edit_seed);
    else if (y)
        look_edit_list = !look_edit_list;
    else if (select)
        look_edit_hidden = true;
    else if (x && look_edit_part == LOOK_BACKGROUND) {
        look_edit_grid = look_edit.value[LOOK_BACKGROUND];
        look_edit_grid_top = look_gridTop(0, look_backgroundPlace(look_edit_grid));
    }
    else if (x && lookEditor_hasDetails())
        lookEditor_openDetails();
    else if (x && look_edit_part == LOOK_ACCENT)
        menu_accentCustom(NULL);
    else if (x && look_edit_part == LOOK_LOOKS)
        lookEditor_keep();
    else if (x && look_edit_part == LOOK_ICONS)
        lookEditor_oneByOne();
    else if (a || b) {
        if (a)
            lookEditor_save();
        else
            lookEditor_undo();
        lookEditor_leave();
    }
    else
        *changed = false;
    return true;
}

// The palette opened from here saved a Custom color: it is the accent now
static void lookEditor_followCustom(void)
{
    if (!accent_customChosen || !lookEditor_shown())
        return;
    accent_customChosen = false;
    look_edit.value[LOOK_ACCENT] = look_edit_saved.value[LOOK_ACCENT] = LOOK_CUSTOM_ACCENT;
    look_edit_saved_rgb = accent_customColour()->rgb;
}

// The game list: the six rows of a page
static SDL_Surface *look_makeList(SDL_PixelFormat *f, int palette_index, const LookEdit *e)
{
    SDL_Color accent;
    char colour[32], theme_path[STR_MAX];
    if (!look_sources(palette_index, &accent, colour, theme_path, sizeof(theme_path)))
        return NULL;
    SDL_Surface *full = look_makeScreen(f, e, theme_path, colour, accent);
    if (full == NULL)
        return NULL;
    // at the theme's size, as the rows: the whole picture is enlarged on the
    // Mini v4, resource_getFont's is already
    if (look_title_font == NULL)
        look_title_font = TTF_OpenFont(theme()->title.font, theme()->title.size > 0 ? theme()->title.size : 25);
    SDL_Surface *title = !look_isDrawn(0, 0, 640, 60) ? NULL : TTF_RenderUTF8_Blended(look_title_font != NULL ? look_title_font : resource_getFont(TITLE), "Super Nintendo", theme()->title.color);
    if (title != NULL)
        look_put(full, title, 20, (60 - title->h) / 2);
    SDL_Surface *row = look_load(theme_path, colour, look_baseStyle(e->value[LOOK_BACKGROUND]), "skin/bg-list-s.png");
    if (!look_isOwn(e, LOOK_ROW))
        row = look_makeShape(row, LOOKGEN_ROW, look_bar(e, LOOK_ROW), accent);
    static const char *const games[6] = {"Adventure Island", "Bubble Quest", "Castle Run", "Dragon Valley", "Final Lap", "Galaxy Patrol"};
    if (look_list_font == NULL)
        look_list_font = TTF_OpenFont(theme()->list.font, theme()->list.size > 0 ? theme()->list.size : 25);
    for (int i = 0; i < 6; i++) {
        if (!look_isDrawn(0, 60 + 60 * i, 640, 60))
            continue;
        if (i == 1 && row != NULL) {
            row->refcount++; // look_put takes one
            look_put(full, row, 0, 60 + 60 * i);
        }
        SDL_Surface *text = look_list_font ? TTF_RenderUTF8_Blended(look_list_font, games[i], theme()->list.color) : NULL;
        if (text != NULL)
            look_put(full, text, 20, 60 + 60 * i + (60 - text->h) / 2);
    }
    if (row != NULL)
        SDL_FreeSurface(row);
    return full;
}

// A key and what it does, from x; returns where the next one starts
static int lookEditor_hint(SDL_Surface *screen, TTF_Font *font, const char *key, const char *text,
                           SDL_Color accent, int x)
{
    const int cy = 458 * g_scale, d = 28 * g_scale;
    int kw = 0;
    TTF_SizeUTF8(font, key, &kw, NULL);
    int w = kw + 14 * g_scale > d ? kw + 14 * g_scale : d;
    ui_fillRoundRect(screen, (SDL_Rect){x, cy - d / 2, w, d}, d / 2, ui_map(screen, accent));
    accentPal_text(screen, font, key, (SDL_Color){255, 255, 255}, x + (w - kw) / 2, cy, w, false);
    x += w + 6 * g_scale;
    return x + accentPal_text(screen, font, text, (SDL_Color){255, 255, 255}, x, cy, 200 * g_scale, false) + 14 * g_scale;
}

// The part of the look LEFT and RIGHT change: a detail, or the part
static int lookEditor_shownPart(void)
{
    return look_edit_detail >= 0 ? look_edit_detail : look_edit_part;
}

// What a part of look_edit is, and its color when it is one
static void lookEditor_valueText(int part, char *out, size_t size, SDL_Color *swatch, bool *has_swatch)
{
    static LookList looks;
    const int value = look_edit.value[part];
    *has_swatch = false;
    if (part == LOOK_LOOKS) {
        int at = lookEditor_list(&looks);
        look_name(&looks, at, out, size);
    }
    else if (part == LOOK_ICONS && look_edit_tab >= 0)
        snprintf(out, size, "%s", LOOK_ICON_NAMES[look_edit_tab][look_edit.icon[look_edit_tab]]);
    else if (part == LOOK_ICONS) {
        const int set = look_iconSet(look_edit.icon);
        snprintf(out, size, "%s", set < 0 ? "Mixed" : LOOK_ICON_SET_NAMES[set]);
    }
    else if (part == LOOK_ACCENT || (look_isColour(part) && value >= LOOKGEN_PALETTE)) {
        char name[32] = "";
        *has_swatch = accent_paletteColour(part == LOOK_ACCENT ? ACCENT_ORDER[value] : value - LOOKGEN_PALETTE, swatch, name);
        if (name[0] >= 'a' && name[0] <= 'z')
            name[0] -= 32;
        snprintf(out, size, "%s", name);
    }
    else
        snprintf(out, size, "%s", look_valueName(part, value));
    if (part == LOOK_BACKGROUND && look_isPicture(&look_edit) && strrchr(out, '.') != NULL)
        *strrchr(out, '.') = '\0';
}

// The color a value of a color row stands for, as the bar will have it (the
// style's own cannot be told without the bar: grey)
static SDL_Color lookEditor_colourOf(int part, int value, SDL_Color accent)
{
    SDL_Color c = accent;
    char name[32];
    if (value >= LOOKGEN_PALETTE) {
        accent_paletteColour(value - LOOKGEN_PALETTE, &c, name);
        return c;
    }
    const uint8_t grey[4] = {92, 92, 100, 255};
    uint8_t out[4];
    LookgenBar bar = {LOOKGEN_FULL, value, 0, 1, 0};
    if (value == LOOKGEN_STYLE && part == LOOK_ROW_COLOUR)
        return accent;
    lookgen_colour(&bar, part == LOOK_ROW_COLOUR ? LOOKGEN_ROW : LOOKGEN_BOTTOM, 0,
                   (uint32_t)accent.r << 16 | (uint32_t)accent.g << 8 | accent.b, grey, out);
    return (SDL_Color){out[0], out[1], out[2]};
}

// look_edit goes some choices on or back (steps below 0), as the keys do;
// what it was is put back by lookEditor_swapBack
typedef struct {
    LookEdit edit;
    uint32_t rgb;
} LookKept;

static LookKept lookEditor_swap(int steps)
{
    const LookKept kept = {look_edit, accent_customColour()->rgb};
    const int part = lookEditor_shownPart(), dir = steps > 0 ? 1 : -1;
    int mix[LOOK_TABS];
    if (part == LOOK_LOOKS && look_edit_tab < 0) {
        if (steps != 0)
            lookEditor_stepLook(steps);
        return kept;
    }
    memcpy(mix, look_edit_mix, sizeof(mix));
    for (int n = steps > 0 ? steps : -steps; n > 0; n--) {
        if (look_edit_tab >= 0)
            look_stepIcon(&look_edit, look_edit_tab, dir);
        else if (part == LOOK_ICONS)
            look_stepIcons(&look_edit, mix, dir);
        else
            look_step(&look_edit, part, dir, ACCENT_COUNT);
    }
    return kept;
}

static void lookEditor_swapBack(const LookKept *kept)
{
    look_edit = kept->edit;
    accentCustom_set(accent_customColour(), kept->rgb);
}

// look_edit's screen, 640x480
static SDL_Surface *lookEditor_compose(SDL_PixelFormat *f)
{
    const int index = ACCENT_ORDER[look_edit.value[LOOK_ACCENT]];
    return look_edit_list ? look_makeList(f, index, &look_edit) : look_makeHome(f, index, &look_edit, look_edit_tab);
}

// Which pixels each of n new ones covers along one side, and how much of
// each: shares of 256, LOOK_SHARES at most (640 pixels made 88 need 9)
#define LOOK_SHARES 12
typedef struct {
    int first, count;
    uint32_t share[LOOK_SHARES];
} LookCover;

static LookCover *lookEditor_cover(int from, int length, int limit, int n)
{
    LookCover *all = calloc(n, sizeof(LookCover));
    const int step = (length << 8) / n;
    for (int i = 0; all != NULL && i < n; i++) {
        LookCover *c = &all[i];
        const int begin = (from << 8) + i * step, end = begin + (step > 256 ? step : 256);
        uint32_t covered[LOOK_SHARES], total = 0, given = 0;
        c->first = begin >> 8;
        for (int p = c->first; p << 8 < end && p < limit && c->count < LOOK_SHARES; p++) {
            const int a = p << 8 > begin ? p << 8 : begin, b = (p + 1) << 8 < end ? (p + 1) << 8 : end;
            covered[c->count++] = b - a;
            total += b - a;
        }
        int most = 0;
        for (int k = 0; k < c->count; k++) {
            c->share[k] = covered[k] * 256 / total;
            given += c->share[k];
            if (covered[k] > covered[most])
                most = k;
        }
        c->share[most] += 256 - given;
    }
    return all;
}

// A part of a 32-bit surface as a w x h one, each pixel the mean of those
// it covers: down the columns first, then along the row (blend_shrink.h)
static SDL_Surface *lookEditor_resize(SDL_Surface *src, SDL_Rect from, int w, int h)
{
    SDL_Surface *out = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, src->format->Rmask, src->format->Gmask, src->format->Bmask, 0);
    LookCover *across = lookEditor_cover(from.x, from.w, src->w, w), *down = lookEditor_cover(from.y, from.h, src->h, h);
    uint32_t *line = malloc(src->w * sizeof(uint32_t));
    const bool ready = out != NULL && across != NULL && down != NULL && line != NULL && src->format->BytesPerPixel == 4;
    const int x1 = from.x + from.w < src->w ? from.x + from.w + 1 : src->w;
    for (int y = 0; ready && y < h; y++) {
        shrink_down(line + from.x, (const uint8_t *)src->pixels + down[y].first * src->pitch + from.x * 4, src->pitch, down[y].share, down[y].count, x1 - from.x);
        uint32_t *to = (uint32_t *)((uint8_t *)out->pixels + y * out->pitch);
        for (int x = 0; x < w; x++)
            shrink_across(to + x, line + across[x].first, across[x].share, across[x].count);
    }
    free(across);
    free(down);
    free(line);
    return out;
}

// Where on a 640x480 screen the small pictures of a part are from: its own
// place (look_partArea), or the card of the tab chosen, where look_makeHome
// puts it
static void lookEditor_area(int part, int tab, int a[4])
{
    look_partArea(part, a);
    if (tab < 0)
        return;
    int tabs[LOOK_TABS], n = mainmenu_tabsShown(tabs), at = 0;
    for (int i = 0; i < n; i++)
        if (tabs[i] == tab)
            at = i;
    const int x = 10 + (at > 3 ? 3 : at) * 155 - 22;
    a[0] = x < 0 ? 0 : x > 440 ? 440 : x, a[1] = 105, a[2] = 200, a[3] = 150;
}

// A job's picture, by the second process or, without it, here: what is being
// edited is put back
#define LOOK_BIG_W 362
#define LOOK_BIG_H 271
#define LOOK_THUMB_W 132
#define LOOK_THUMB_H 99
#define LOOK_SIDE_W 80
#define LOOK_SIDE_H 60
static SDL_Surface *lookEditor_drawJob(SDL_PixelFormat *f, const LookJob *job)
{
    const LookKept kept = {look_edit, accent_customColour()->rgb};
    const bool list = look_edit_list;
    const int tab = look_edit_tab;
    look_edit = job->edit;
    accentCustom_set(accent_customColour(), job->rgb);
    look_edit_list = job->key.page == -2;
    look_edit_tab = job->key.page == -2 ? -1 : job->key.page;
    look_picture_failed = 0;
    SDL_Surface *full = NULL, *out = NULL;
    if (job->key.kind == LOOK_JOB_SIDE) {
        int a[4];
        lookEditor_area(job->key.part, look_edit_tab, a);
        look_drawn = (SDL_Rect){a[0], a[1], a[2], a[3]};
    }
    if (job->key.kind != LOOK_JOB_SMALL)
        full = lookEditor_compose(f);
    else {
        SDL_Color accent;
        char colour[32], theme_path[STR_MAX];
        SDL_Surface *page = NULL;
        if (look_sources(ACCENT_ORDER[look_edit.value[LOOK_ACCENT]], &accent, colour, theme_path, sizeof(theme_path)))
            page = look_page(f, &look_edit, theme_path, colour, accent, true);
        if (page != NULL && look_picture_failed == 0)
            out = lookEditor_resize(page, (SDL_Rect){0, 0, 640, 480}, LOOK_THUMB_W * g_scale, LOOK_THUMB_H * g_scale);
        if (out != NULL && !look_isPicture(&look_edit)) // the user's are shown as they are
            look_thumbLight(out->pixels, out->pitch / 4 * out->h);
    }
    if (job->key.kind == LOOK_JOB_FULL)
        out = full;
    else if (full != NULL) {
        const bool side = job->key.kind == LOOK_JOB_SIDE;
        out = lookEditor_resize(full, look_drawn, (side ? LOOK_SIDE_W : LOOK_BIG_W) * g_scale, (side ? LOOK_SIDE_H : LOOK_BIG_H) * g_scale);
        SDL_FreeSurface(full);
    }
    look_drawn = (SDL_Rect){0, 0, 640, 480};
    lookEditor_swapBack(&kept);
    look_edit_list = list;
    look_edit_tab = tab;
    return out;
}

// The second process: its own fonts (a file open in both has one position)
static SDL_PixelFormat look_drawer_format;
static void lookEditor_drawSheet(const LookJob *job, LookSheet *sheet)
{
    if (look_stop_at == NULL)
        look_home_font = look_title_font = look_list_font = NULL;
    look_stop_at = &sheet->stop;
    SDL_Surface *s = lookEditor_drawJob(&look_drawer_format, job);
    sheet->failed = look_picture_failed;
    if (s != NULL && s->w * s->h <= LOOK_SHEET_PIXELS) {
        for (int y = 0; y < s->h; y++)
            memcpy(sheet->pixels + y * s->w, (const uint8_t *)s->pixels + y * s->pitch, s->w * 4);
        sheet->w = s->w;
        sheet->h = s->h;
    }
    if (s != NULL)
        SDL_FreeSurface(s);
}

static bool lookEditor_hasDrawer(SDL_PixelFormat *f)
{
    if (look_drawer.pid == 0) {
        look_drawer_format = *f;
        look_drawer_format.palette = NULL;
    }
    return lookDrawer_start(lookEditor_drawSheet);
}

static SDL_Surface *lookEditor_fromSheet(SDL_PixelFormat *f)
{
    const LookSheet *sheet = look_drawer.sheet;
    if (sheet->w <= 0)
        return NULL;
    SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, sheet->w, sheet->h, 32, f->Rmask, f->Gmask, f->Bmask, 0);
    for (int y = 0; s != NULL && y < s->h; y++)
        memcpy((uint8_t *)s->pixels + y * s->pitch, sheet->pixels + y * s->w, s->w * 4);
    return s;
}

// look_edit's job, as it is shown
static LookJob lookEditor_job(LookJobKind kind)
{
    LookJob job;
    memset(&job, 0, sizeof(job));
    job.edit = job.key.edit = look_edit;
    job.rgb = accent_customColour()->rgb;
    // what does not change the picture
    job.key.edit.value[LOOK_STYLE] = job.key.edit.value[LOOK_LOOKS] = 0;
    if (look_edit.value[LOOK_ACCENT] == LOOK_CUSTOM_ACCENT)
        job.key.rgb = job.rgb;
    job.key.page = look_edit_list ? -2 : look_edit_tab;
    job.key.kind = kind;
    job.key.part = kind == LOOK_JOB_SIDE ? lookEditor_shownPart() : 0;
    return job;
}

static void lookEditor_take(SDL_PixelFormat *f);

// A picture needed now: waited for, or drawn here
static SDL_Surface *lookEditor_now(SDL_PixelFormat *f, const LookJob *job, int *failed)
{
    SDL_Surface *s = NULL;
    if (lookEditor_hasDrawer(f)) {
        lookDrawer_stop();
        while (look_drawer.busy)
            if (lookDrawer_done(1000))
                lookEditor_take(f);
        lookDrawer_send(job);
        while (look_drawer.busy)
            if (lookDrawer_done(1000)) {
                *failed = look_drawer.sheet->failed;
                return lookEditor_fromSheet(f);
            }
    }
    s = lookEditor_drawJob(f, job);
    *failed = look_picture_failed;
    return s;
}

// All the backgrounds, small: the page alone, without cards and rows. Each is
// drawn once for a color and a strength, and kept until the editor is left.
typedef struct {
    SDL_Surface *image;
    uint32_t rgb;
    int strength;
    int failed; // look_picture_failed, or -1 for one that is not there
} LookThumb;
static LookThumb look_thumbs[LOOK_BACKGROUNDS + LOOK_PICTURES_MAX];

static void lookGrid_forget(void)
{
    for (int i = 0; i < LOOK_BACKGROUNDS + LOOK_PICTURES_MAX; i++)
        if (look_thumbs[i].image != NULL)
            SDL_FreeSurface(look_thumbs[i].image);
    memset(look_thumbs, 0, sizeof(look_thumbs));
}

static bool lookGrid_isMade(int i, SDL_Color accent)
{
    LookEdit e = look_edit;
    e.value[LOOK_BACKGROUND] = i;
    const LookThumb *t = &look_thumbs[i];
    const bool picture = look_isPicture(&e);
    return (t->image != NULL || t->failed != 0) && (picture || t->rgb == accent_toRgb(accent)) &&
           t->strength == (picture ? e.value[LOOK_DARKEN] : look_isScene(&e) ? e.value[LOOK_INTENSITY] : 0);
}

// The one of a job done
static void lookGrid_keep(const LookJob *job, SDL_Surface *image, int failed)
{
    SDL_Color accent = {0, 0, 0};
    char name[32];
    const LookEdit *e = &job->edit;
    const uint32_t rgb = accent_customColour()->rgb;
    accentCustom_set(accent_customColour(), job->rgb);
    accent_paletteColour(ACCENT_ORDER[e->value[LOOK_ACCENT]], &accent, name);
    accentCustom_set(accent_customColour(), rgb);
    LookThumb *t = &look_thumbs[e->value[LOOK_BACKGROUND]];
    if (t->image != NULL)
        SDL_FreeSurface(t->image);
    *t = (LookThumb){.image = image, .rgb = accent_toRgb(accent), .strength = look_isPicture(e) ? e->value[LOOK_DARKEN] : look_isScene(e) ? e->value[LOOK_INTENSITY] : 0};
    if (image == NULL)
        t->failed = failed != 0 ? failed : -1;
}

// The next small one still to be drawn, those on the screen first; the
// user's pictures, slow to read, only when on the screen. False: none left
static bool lookGrid_next(LookJob *job)
{
    const int count = look_partCount(LOOK_BACKGROUND, 0) - 1, first = look_edit_grid_top * LOOK_GRID_COLUMNS;
    SDL_Color accent = {0, 0, 0};
    char name[32];
    accent_paletteColour(ACCENT_ORDER[look_edit.value[LOOK_ACCENT]], &accent, name);
    for (int n = 0; n < count; n++) {
        const int place = (first + n) % count, i = look_backgroundAt(place);
        const bool shown = place >= first && place < first + LOOK_GRID_COLUMNS * LOOK_GRID_ROWS;
        if (lookGrid_isMade(i, accent) || (i >= LOOK_BACKGROUNDS && !shown))
            continue;
        const int was = look_edit.value[LOOK_BACKGROUND];
        look_edit.value[LOOK_BACKGROUND] = i;
        *job = lookEditor_job(LOOK_JOB_SMALL);
        look_edit.value[LOOK_BACKGROUND] = was;
        return true;
    }
    return false;
}

// The previews made, kept: the choice LEFT or RIGHT goes to is drawn before
// the key is pressed, so that it is there at once. The small one in the middle
// is taken from it, so another part of the same look needs nothing drawn again.
#define LOOK_SMALL_W 96
#define LOOK_SMALL_H 72
#define LOOK_KEPT (LOOK_AHEAD_MAX + LOOK_AHEAD_OTHERS + 1) // and the one still shown
typedef struct {
    LookKey key;
    int failed; // why its picture is not there (look_picture_failed)
    SDL_Surface *big;
    SDL_Surface *small; // the last small one taken from it
    int from[4];        // and the place it is of
    uint32_t used;
} LookPreview;
static LookPreview look_kept[LOOK_KEPT];
static LookPreview *look_shown = NULL; // the last on the screen, until the one asked for is drawn
static uint32_t look_kept_clock = 0;

static void look_freePreview(LookPreview *p)
{
    SDL_Surface *s[] = {p->big, p->small};
    for (int i = 0; i < 2; i++)
        if (s[i] != NULL)
            SDL_FreeSurface(s[i]);
}

static void lookEditor_forgetSides(void);
static void lookEditor_forget(void)
{
    lookDrawer_end(0); // before its files go
    remove(LOOK_PICTURE_TMP);
    look_edit_failed = false;
    for (int i = 0; i < LOOK_KEPT; i++)
        look_freePreview(&look_kept[i]);
    memset(look_mine_there, 0, sizeof(look_mine_there));
    memset(look_kept, 0, sizeof(look_kept));
    lookEditor_forgetSides();
    look_shown = NULL;
    lookGrid_forget();
    look_forgetPages();
    look_forgetFiles();
}

static LookPreview *lookEditor_find(const LookKey *key)
{
    for (int i = 0; i < LOOK_KEPT; i++)
        if (look_kept[i].big != NULL && memcmp(&look_kept[i].key, key, sizeof(*key)) == 0) {
            look_kept[i].used = ++look_kept_clock;
            return &look_kept[i];
        }
    return NULL;
}

static LookPreview *lookEditor_keepPreview(const LookKey *key, SDL_Surface *big, int failed)
{
    if (big == NULL)
        return NULL;
    LookPreview *to = NULL;
    for (int i = 0; i < LOOK_KEPT; i++)
        if (&look_kept[i] != look_shown && (to == NULL || look_kept[i].used < to->used))
            to = &look_kept[i];
    look_freePreview(to);
    memset(to, 0, sizeof(*to));
    to->key = *key;
    to->big = big;
    to->failed = failed;
    to->used = ++look_kept_clock;
    return to;
}

static void lookEditor_keepSide(const LookKey *key, SDL_Surface *image);
// What the second process has just drawn; left in the middle, nothing
static void lookEditor_take(SDL_PixelFormat *f)
{
    const LookJob *job = &look_drawer.job;
    SDL_Surface *s = lookEditor_fromSheet(f);
    if (job->key.kind == LOOK_JOB_SMALL)
        lookGrid_keep(job, s, look_drawer.sheet->failed);
    else if (job->key.kind == LOOK_JOB_SIDE && s != NULL)
        lookEditor_keepSide(&job->key, s);
    else if (job->key.kind == LOOK_JOB_SIDE)
        look_edit_failed = look_edit_failed || look_drawer.sheet->stop == 0;
    else if (job->key.kind == LOOK_JOB_BIG) {
        LookPreview *p = lookEditor_keepPreview(&job->key, s, look_drawer.sheet->failed);
        if (p != NULL && !job->ahead) // asked for, though the keys may have gone on
            look_shown = p;
        if (s == NULL && look_drawer.sheet->stop == 0)
            look_edit_failed = true;
    }
    else if (s != NULL)
        SDL_FreeSurface(s);
}

// The small picture in the middle: the part changed of the preview shown.
// The preview's: not to be freed
static SDL_Surface *lookEditor_small(LookPreview *p)
{
    int a[4];
    lookEditor_area(lookEditor_shownPart(), look_edit_tab, a);
    if (p->small == NULL || memcmp(p->from, a, sizeof(a)) != 0) {
        const int bw = p->big->w, bh = p->big->h;
        if (p->small != NULL)
            SDL_FreeSurface(p->small);
        p->small = lookEditor_resize(p->big, (SDL_Rect){a[0] * bw / 640, a[1] * bh / 480, a[2] * bw / 640, a[3] * bh / 480},
                                     LOOK_SMALL_W * g_scale, LOOK_SMALL_H * g_scale);
        memcpy(p->from, a, sizeof(a));
    }
    return p->small;
}

// The small ones beside it, of every row: UP and DOWN show them at once.
// Each is drawn by itself, only the part it shows: a few ms, where the whole
// screen takes 20 to 150.
#define LOOK_SIDES (4 * LOOK_PARTS)
static struct {
    LookKey key;
    SDL_Surface *image;
    uint32_t used;
} look_sides[LOOK_SIDES];

static SDL_Surface *lookEditor_side(const LookKey *key)
{
    for (int i = 0; i < LOOK_SIDES; i++)
        if (look_sides[i].image != NULL && memcmp(&look_sides[i].key, key, sizeof(*key)) == 0) {
            look_sides[i].used = ++look_kept_clock;
            return look_sides[i].image;
        }
    return NULL;
}

static void lookEditor_keepSide(const LookKey *key, SDL_Surface *image)
{
    int to = 0;
    for (int i = 1; i < LOOK_SIDES; i++)
        if (look_sides[i].used < look_sides[to].used)
            to = i;
    if (look_sides[to].image != NULL)
        SDL_FreeSurface(look_sides[to].image);
    look_sides[to].key = *key;
    look_sides[to].image = image;
    look_sides[to].used = ++look_kept_clock;
}

static void lookEditor_forgetSides(void)
{
    for (int i = 0; i < LOOK_SIDES; i++)
        if (look_sides[i].image != NULL)
            SDL_FreeSurface(look_sides[i].image);
    memset(look_sides, 0, sizeof(look_sides));
}

static bool lookEditor_isDrawn(const LookKey *key)
{
    return key->kind == LOOK_JOB_SIDE ? lookEditor_side(key) != NULL : lookEditor_find(key) != NULL;
}

// What other keys lead to: the number of them, and the k-th
static int lookEditor_others(void)
{
    return look_edit_tab >= 0 || look_edit_detail < 0 ? 2 : 1;
}

static LookJob lookEditor_other(int k)
{
    const LookEdit was = look_edit;
    const int tab = look_edit_tab;
    const bool list = look_edit_list;
    uint32_t seed = look_edit_seed; // R's stays where it is
    if (look_edit_tab >= 0)
        lookEditor_stepTab(k == 0 ? look_edit_row_dir : -look_edit_row_dir);
    else if (k == 0)
        look_surprise(&look_edit, look_edit_detail >= 0 ? look_edit_detail : look_edit_part, ACCENT_COUNT, &seed);
    else
        look_edit_list = !look_edit_list;
    const LookJob job = lookEditor_job(LOOK_JOB_BIG);
    look_edit = was;
    look_edit_tab = tab;
    look_edit_list = list;
    return job;
}

// The n-th whole one of look_aheadAt and look_aheadOther; false: no more
static bool lookEditor_aheadWhole(int n, LookJob *job, bool *seen, bool *slow)
{
    static LookList looks;
    const int part = lookEditor_shownPart(), was = look_edit_part;
    // colors are shown as squares: only those the keys go to
    const bool squares = part == LOOK_ACCENT || look_isColour(part), list = look_edit_list, rows = look_edit_tab < 0 && look_edit_detail < 0;
    if (part != LOOK_LOOKS || look_edit_tab >= 0)
        looks.count = 0;
    else if (n == 0)
        lookEditor_list(&looks);
    int row, step;
    const int background = look_edit.value[LOOK_BACKGROUND], other = look_aheadOther(&n, rows, lookEditor_others());
    if (other >= 0) {
        *job = lookEditor_other(other);
        job->ahead = true;
        *seen = false;
        *slow = look_isPicture(&job->edit) && job->edit.value[LOOK_BACKGROUND] != background;
        return true;
    }
    if (!look_aheadAt(n, look_edit_dir, squares, looks.count, rows, &row, &step))
        return false;
    if (row != 0) {
        look_edit_part = (look_edit_part + row * look_edit_row_dir + LOOK_PARTS) % LOOK_PARTS;
        lookEditor_showPart();
    }
    const LookKept kept = lookEditor_swap(step);
    *job = lookEditor_job(LOOK_JOB_BIG);
    job->ahead = n > 0;
    *seen = n == 0 || (!squares && row == 0 && (step == 1 || step == -1));
    *slow = n > 0 && look_isPicture(&look_edit) && look_edit.value[LOOK_BACKGROUND] != background;
    lookEditor_swapBack(&kept);
    look_edit_part = was;
    look_edit_list = list;
    return true;
}

// The rows of the page: how many, and look_edit moved to the k-th (its part,
// its detail or its tab). at: the one it is on
static int lookEditor_rows(int *at)
{
    int rows[LOOK_ROWS_MAX > LOOK_TABS ? LOOK_ROWS_MAX : LOOK_TABS], count;
    if (look_edit_tab < 0 && look_edit_detail < 0) {
        *at = look_edit_part;
        return LOOK_PARTS;
    }
    count = look_edit_tab >= 0 ? mainmenu_tabsShown(rows) : look_detailRows(&look_edit, look_edit_part, rows);
    *at = 0;
    for (int i = 0; i < count; i++)
        if (rows[i] == (look_edit_tab >= 0 ? look_edit_tab : look_edit_detail))
            *at = i;
    return count;
}

static void lookEditor_toRow(int k)
{
    int rows[LOOK_ROWS_MAX > LOOK_TABS ? LOOK_ROWS_MAX : LOOK_TABS];
    if (look_edit_tab >= 0) {
        mainmenu_tabsShown(rows);
        look_edit_tab = rows[k];
    }
    else if (look_edit_detail >= 0) {
        look_detailRows(&look_edit, look_edit_part, rows);
        look_edit_detail = rows[k];
    }
    else { // one by one, as UP or DOWN: the page shown follows
        const int way = (k - look_edit_part + LOOK_PARTS) % LOOK_PARTS <= LOOK_PARTS / 2 ? 1 : LOOK_PARTS - 1;
        while (look_edit_part != k) {
            look_edit_part = (look_edit_part + way) % LOOK_PARTS;
            lookEditor_showPart();
        }
    }
}

// The k-th small one beside a choice: those of the row shown (k 0 and 1),
// then of the others, the nearest first. False: no more; a row of colors has
// none, *none then
static bool lookEditor_aheadSide(int k, LookJob *job, bool *none, bool *slow)
{
    int at;
    const int rows = lookEditor_rows(&at), row = look_sideRow(k / 2, rows, at, look_edit_row_dir);
    if (row < 0)
        return false;
    const int part = look_edit_part, detail = look_edit_detail, tab = look_edit_tab, background = look_edit.value[LOOK_BACKGROUND];
    const bool list = look_edit_list;
    if (row != at) // the row shown may have the other page (Y)
        lookEditor_toRow(row);
    const int shown = lookEditor_shownPart();
    *none = look_edit_tab < 0 && (shown == LOOK_ACCENT || look_isColour(shown));
    if (!*none) {
        const LookKept kept = lookEditor_swap(k % 2 == 0 ? look_edit_dir : -look_edit_dir);
        *job = lookEditor_job(LOOK_JOB_SIDE);
        job->ahead = true;
        *slow = look_isPicture(&look_edit) && look_edit.value[LOOK_BACKGROUND] != background;
        lookEditor_swapBack(&kept);
    }
    look_edit_part = part;
    look_edit_detail = detail;
    look_edit_tab = tab;
    look_edit_list = list;
    return true;
}

// All of them in order: the one asked for; beside it the small ones, then the
// whole ones LEFT and RIGHT go to; the small ones of the other rows; the
// others. seen: on the page as it is. False: no more
static bool lookEditor_ahead(int n, LookJob *job, bool *none, bool *seen, bool *slow)
{
    int at;
    const int sides = 2 * (lookEditor_rows(&at) - 1);
    *none = false;
    if (n == 1 || n == 2 || (n >= 5 && n < 5 + sides)) {
        *seen = n < 3;
        return lookEditor_aheadSide(n < 3 ? n - 1 : n - 3, job, none, slow) || (*none = true);
    }
    const int whole = n < 3 ? n : n < 5 ? n - 2 : n - 2 - sides;
    if (lookEditor_aheadWhole(whole, job, seen, slow))
        return true;
    return whole < 3 && (*none = true);
}

// With no key to answer: what the second process has drawn is taken, and the
// next picture given to it. True when there is something new to show.
static bool lookEditor_prepare(SDL_Surface *screen)
{
    if ((look_edit_prepared && !look_drawer.busy) || look_edit_before)
        return false;
    bool fresh = false, none, seen, slow, wait = false;
    LookJob job, was;
    if (!lookEditor_hasDrawer(screen->format)) { // the page with all of them, one at a time
        look_edit_prepared = look_edit_grid < 0 || look_edit_hidden || !lookGrid_next(&job);
        if (look_edit_prepared)
            return false;
        SDL_Surface *small = lookEditor_drawJob(screen->format, &job);
        lookGrid_keep(&job, small, look_picture_failed);
        return true;
    }
    was.key.kind = -1;
    if (look_drawer.busy) {
        if (lookDrawer_done(0)) {
            was = look_drawer.job;
            lookEditor_take(screen->format);
        }
        else if (!look_drawer.busy)
            return true; // gone: the page as it is drawn without it
    }
    if (look_edit_hidden)
        return false;
    if (look_edit_grid >= 0) {
        if (look_drawer.busy)
            lookDrawer_stop();
        else if (lookGrid_next(&job))
            lookDrawer_send(&job);
        else
            look_edit_prepared = true;
        const int row = look_backgroundPlace(was.edit.value[LOOK_BACKGROUND]) / LOOK_GRID_COLUMNS;
        return was.key.kind == LOOK_JOB_SMALL && row >= look_edit_grid_top && row < look_edit_grid_top + LOOK_GRID_ROWS;
    }
    if (look_edit_failed && !look_drawer.busy) {
        look_edit_prepared = true;
        return was.key.kind == LOOK_JOB_BIG && !was.ahead;
    }
    bool needed = false; // the one it is at is still for the screen
    for (int n = 0; lookEditor_ahead(n, &job, &none, &seen, &slow); n++) {
        if (none)
            continue;
        if (n < 3 && was.key.kind == job.key.kind && memcmp(&was.key, &job.key, sizeof(job.key)) == 0)
            fresh = true;
        if (look_drawer.busy) { // left for one the screen waits for
            if (!seen)
                break;
            needed = needed || lookDrawer_is(&job.key);
            wait = wait || !lookEditor_isDrawn(&job.key);
            continue;
        }
        if (lookEditor_isDrawn(&job.key))
            continue;
        // a picture of the user's may take long to read: those beside only,
        // and once the keys have been left alone
        if (slow && (!seen || SDL_GetTicks() - look_edit_key_at < 600)) {
            wait = wait || seen;
            continue;
        }
        lookDrawer_send(&job); // gone meanwhile: the page as it is drawn without it
        return !look_drawer.busy || fresh || (was.key.kind == LOOK_JOB_BIG && !was.ahead);
    }
    if (look_drawer.busy) {
        if (wait && !needed)
            lookDrawer_stop();
        return false;
    }
    fresh = fresh || (was.key.kind == LOOK_JOB_BIG && !was.ahead);
    if (lookEditor_shownPart() == LOOK_BACKGROUND && look_edit_detail < 0 && !wait) {
        // then the page X opens
        look_edit_grid_top = look_gridTop(0, look_backgroundPlace(look_edit.value[LOOK_BACKGROUND]));
        if (lookGrid_next(&job)) {
            lookDrawer_send(&job);
            return fresh;
        }
    }
    look_edit_prepared = !wait;
    return fresh;
}

// Where the second process says that a picture is done, for input_wait_also;
// -1: none is waited for
static int lookEditor_waitsFor(void)
{
    return look_drawer.busy && !look_edit_before ? look_drawer.from : -1;
}

// Before the page is drawn. changed: it is drawn in any case, so what it
// needs is given to the second process first; without one, nothing is done.
static bool lookEditor_next(SDL_Surface *screen, bool changed)
{
    if (changed && look_drawer.pid < 0)
        return false;
    if (changed)
        look_edit_prepared = false;
    return lookEditor_prepare(screen);
}

static void lookEditor_arrow(SDL_Surface *screen, int button, int cx, int cy)
{
    SDL_Surface *arrow = resource_getSurface(button == SW_BTN_RIGHT ? RIGHT_ARROW : LEFT_ARROW);
    if (arrow == NULL)
        return;
    SDL_Rect at = {cx - arrow->w / 2, cy - arrow->h / 2, 0, 0};
    SDL_BlitSurface(arrow, NULL, screen, &at);
}

// Text in the middle of a place, cut with "..." when it is wider
static void lookEditor_textIn(SDL_Surface *screen, TTF_Font *font, const char *text, SDL_Color colour, int x, int cy,
                              int max_w, int align) // -1 from x, 0 round it, 1 up to it
{
    char cut[LOOK_PICTURE_NAME + 4];
    int w = 0;
    snprintf(cut, sizeof(cut), "%s", text);
    for (size_t len = strlen(cut); TTF_SizeUTF8(font, cut, &w, NULL) == 0 && w > max_w && len > 1; ) {
        do
            len--;
        while (len > 1 && ((unsigned char)text[len] & 0xC0) == 0x80);
        snprintf(cut, sizeof(cut), "%.*s...", (int)len, text);
    }
    accentPal_text(screen, font, cut, colour, align < 0 ? x : align > 0 ? x - w : x - w / 2, cy, max_w, false);
}

// The colors round the one chosen, as squares
static void lookEditor_drawColours(SDL_Surface *screen, int part, SDL_Color accent, SDL_Color ring)
{
    const int cy = 370 * g_scale;
    for (int i = -3; i <= 3; i++) {
        LookEdit e = look_edit; // stepped as the keys do: a row skips one
        for (int n = i < 0 ? -i : i; n > 0; n--)
            look_step(&e, part, i > 0 ? 1 : -1, ACCENT_COUNT);
        SDL_Color c = accent;
        char name[32];
        if (part == LOOK_ACCENT)
            accent_paletteColour(ACCENT_ORDER[e.value[part]], &c, name);
        else
            c = lookEditor_colourOf(part, e.value[part], accent);
        const int d = (i == 0 ? 52 : 34) * g_scale, cx = (446 + i * 43 + (i > 0 ? 9 : i < 0 ? -9 : 0)) * g_scale;
        const SDL_Rect box = {cx - d / 2, cy - d / 2, d, d};
        ui_fillRoundRect(screen, box, 9 * g_scale, ui_map(screen, c));
        ui_strokeRoundRect(screen, box, 9 * g_scale, 1, SDL_MapRGB(screen->format, 84, 84, 90));
        if (i == 0) {
            const int b = 4 * g_scale;
            ui_strokeRoundRect(screen, (SDL_Rect){box.x - b, box.y - b, d + 2 * b, d + 2 * b}, 12 * g_scale, 2, ui_map(screen, ring));
        }
    }
}

// All the backgrounds, X on Background
static void lookGrid_draw(SDL_Surface *screen, int battery, TTF_Font *hint, TTF_Font *small, SDL_Color accent)
{
    const SDL_Color white = {255, 255, 255}, grey = {165, 165, 174}, warm = {255, 170, 90};
    const int count = look_partCount(LOOK_BACKGROUND, 0) - 1, at = look_backgroundPlace(look_edit.value[LOOK_BACKGROUND]);
    const int rows = (count + LOOK_GRID_COLUMNS - 1) / LOOK_GRID_COLUMNS;
    accentPal_text(screen, resource_getFont(TITLE), "Background", white, 20 * g_scale, 28 * g_scale, 400 * g_scale, false);
    theme_renderHeaderBattery(screen, battery);
    SDL_Color ring = accent;
    for (int k = 0; k < 3; k++)
        ((uint8_t *)&ring)[k] += (255 - ((uint8_t *)&ring)[k]) * 38 / 100;
    for (int n = 0; n < LOOK_GRID_COLUMNS * LOOK_GRID_ROWS; n++) {
        const int place = look_edit_grid_top * LOOK_GRID_COLUMNS + n, i = look_backgroundAt(place);
        if (place >= count)
            break;
        const SDL_Rect box = {(20 + n % LOOK_GRID_COLUMNS * 153) * g_scale, (56 + n / LOOK_GRID_COLUMNS * 125) * g_scale,
                              LOOK_THUMB_W * g_scale, LOOK_THUMB_H * g_scale};
        const int middle = box.x + box.w / 2, b = 3 * g_scale;
        if (place == at)
            ui_fillRoundRect(screen, (SDL_Rect){box.x - b, box.y - b, box.w + 2 * b, box.h + 2 * b}, 11 * g_scale, ui_map(screen, ring));
        const bool made = lookGrid_isMade(i, accent);
        if (made && look_thumbs[i].image != NULL)
            ui_blitRounded(look_thumbs[i].image, screen, box, 8 * g_scale);
        else
            ui_fillRoundRect(screen, box, 8 * g_scale, SDL_MapRGB(screen->format, 38, 38, 44));
        if (made && look_thumbs[i].image == NULL)
            lookEditor_textIn(screen, small, look_thumbs[i].failed == 3 ? "Too large" : "Cannot be read", warm, middle,
                              box.y + box.h / 2, box.w - 2 * b, 0);
        char name[LOOK_PICTURE_NAME];
        snprintf(name, sizeof(name), "%s", look_valueName(LOOK_BACKGROUND, i));
        if (i >= LOOK_BACKGROUNDS && strrchr(name, '.') != NULL)
            *strrchr(name, '.') = '\0';
        lookEditor_textIn(screen, small, name, place == at ? white : grey, middle, box.y + box.h + 11 * g_scale, 148 * g_scale, 0);
    }
    if (rows > LOOK_GRID_ROWS) { // where the rows shown are
        const int y = 56 * g_scale, h = 349 * g_scale, bar = h * LOOK_GRID_ROWS / rows;
        ui_fillRoundRect(screen, (SDL_Rect){630 * g_scale, y, 4 * g_scale, h}, 2 * g_scale, SDL_MapRGB(screen->format, 44, 44, 50));
        ui_fillRoundRect(screen, (SDL_Rect){630 * g_scale, y + (h - bar) * look_edit_grid_top / (rows - LOOK_GRID_ROWS), 4 * g_scale, bar},
                         2 * g_scale, ui_map(screen, ring));
    }
    int x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), "CHOOSE", accent, 20 * g_scale);
    x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_B), "CANCEL", accent, x);
    if (lookEditor_hasDetails())
        x = lookEditor_hint(screen, hint, "X", "MORE", accent, x);
    lookEditor_hint(screen, hint, "SELECT", "FULL", accent, x);
    char place[24];
    snprintf(place, sizeof(place), "%d/%d", at + 1, count);
    lookEditor_textIn(screen, hint, place, white, 622 * g_scale, 458 * g_scale, 100 * g_scale, 1);
}

static void lookEditor_draw(SDL_Surface *screen, int battery)
{
    const SDL_Color white = {255, 255, 255}, soft = {215, 215, 220}, grey = {165, 165, 174}, warm = {255, 170, 90};
    SDL_Color accent = {158, 44, 69};
    char name[32];
    accent_paletteColour(ACCENT_ORDER[look_edit.value[LOOK_ACCENT]], &accent, name);
    static TTF_Font *hint = NULL, *value_font = NULL, *small = NULL;
    if (hint == NULL) {
        hint = theme_loadFont(theme()->path, theme()->hint.font, 19);
        value_font = theme_loadFont(theme()->path, theme()->hint.font, 17);
        small = theme_loadFont(theme()->path, theme()->hint.font, 15);
    }
    if (hint == NULL)
        hint = resource_getReadableHintFont();
    if (value_font == NULL)
        value_font = hint;
    if (small == NULL)
        small = value_font;

    int failed = 0;
    if (look_edit_hidden) { // the look alone
        const LookEdit was = look_edit;
        if (look_edit_grid >= 0) // as A would leave it
            look_chooseBackground(&look_edit, look_edit_grid);
        const LookJob job = lookEditor_job(LOOK_JOB_FULL);
        look_edit = was;
        SDL_Surface *full = lookEditor_now(screen->format, &job, &failed);
        if (full == NULL)
            return;
        if (full->w != screen->w) {
            SDL_Surface *scaled = zoomSurface(full, (double)screen->w / full->w, (double)screen->h / full->h, SMOOTHING_ON);
            if (scaled != NULL) {
                SDL_FreeSurface(full);
                full = scaled;
            }
        }
        SDL_BlitSurface(full, NULL, screen, NULL);
        SDL_FreeSurface(full);
        theme_renderHeaderBattery(screen, battery);
        return;
    }

    SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, 17, 17, 20));
    if (look_edit_grid >= 0) {
        lookGrid_draw(screen, battery, hint, small, accent);
        return;
    }
    accentPal_text(screen, resource_getFont(TITLE),
                   look_edit_tab >= 0 ? "Icons" : look_edit_detail >= 0 ? LOOK_PART_NAMES[look_edit_part] : "Look editor",
                   white, 20 * g_scale, 28 * g_scale, 400 * g_scale, false);
    theme_renderHeaderBattery(screen, battery);

    // the rows on the left: the parts, a part's details, or the tabs
    int rows[LOOK_PARTS > LOOK_TABS ? LOOK_PARTS : LOOK_TABS], count = 0;
    if (look_edit_tab >= 0)
        count = mainmenu_tabsShown(rows);
    else if (look_edit_detail >= 0)
        count = look_detailRows(&look_edit, look_edit_part, rows);
    else
        for (int i = 0; i < LOOK_PARTS; i++)
            rows[count++] = i;
    const int part = lookEditor_shownPart();
    for (int i = 0; i < count; i++) {
        const int cy = (76 + i * 37) * g_scale;
        const int tab = look_edit_tab;
        const bool on = rows[i] == (tab >= 0 ? tab : part);
        const char *label = tab >= 0 ? LOOK_TAB_NAMES[rows[i]] : look_edit_detail < 0 || i > 0 ? LOOK_PART_NAMES[rows[i]]
                                                             : look_edit_part == LOOK_BACKGROUND ? (look_isPicture(&look_edit) ? "Picture" : "Background")
                                                                                                 : "Shape";
        char text[LOOK_PICTURE_NAME];
        SDL_Color swatch = accent;
        bool has_swatch;
        if (tab >= 0)
            look_edit_tab = rows[i];
        lookEditor_valueText(tab >= 0 ? LOOK_ICONS : rows[i], text, sizeof(text), &swatch, &has_swatch);
        look_edit_tab = tab;
        if (on)
            ui_fillRoundRect(screen, (SDL_Rect){12 * g_scale, cy - 16 * g_scale, 238 * g_scale, 33 * g_scale}, 10 * g_scale, ui_map(screen, accent));
        int lw = accentPal_text(screen, hint, label, on ? white : soft, 22 * g_scale, cy, 150 * g_scale, false);
        const int right = 240 * g_scale, room = right - 22 * g_scale - lw - (has_swatch ? 34 : 12) * g_scale;
        lookEditor_textIn(screen, value_font, text, on ? white : grey, right, cy, room, 1);
        if (has_swatch) {
            int w = 0;
            const int d = 16 * g_scale;
            TTF_SizeUTF8(value_font, text, &w, NULL);
            const SDL_Rect box = {right - w - 8 * g_scale - d, cy - d / 2, d, d};
            ui_fillRoundRect(screen, box, 4 * g_scale, ui_map(screen, swatch));
            if (on)
                ui_strokeRoundRect(screen, box, 4 * g_scale, 1, ui_map(screen, white));
        }
    }

    // the preview
    const SDL_Rect frame = {262 * g_scale, 54 * g_scale, 366 * g_scale, 275 * g_scale};
    const LookJob job = lookEditor_job(LOOK_JOB_BIG);
    LookPreview *shown = lookEditor_find(&job.key);
    if (shown == NULL && (look_edit_before || !lookEditor_hasDrawer(screen->format))) {
        SDL_Surface *big = lookEditor_now(screen->format, &job, &failed);
        shown = lookEditor_keepPreview(&job.key, big, failed);
    }
    failed = shown != NULL ? shown->failed : 0;
    if (shown != NULL)
        look_shown = shown;
    else // the one before, until this is drawn (lookEditor_prepare)
        shown = look_shown;
    ui_fillRoundRect(screen, frame, 12 * g_scale, SDL_MapRGB(screen->format, 60, 60, 66));
    if (shown != NULL)
        ui_blitRounded(shown->big, screen, (SDL_Rect){frame.x + 2 * g_scale, frame.y + 2 * g_scale, 0, 0}, 10 * g_scale);

    const int mid = 446 * g_scale;
    int x = 20 * g_scale;
    if (look_edit_before) {
        lookEditor_textIn(screen, hint, "The look saved", white, mid, 380 * g_scale, 340 * g_scale, 0);
        lookEditor_hint(screen, hint, "L", "THE LOOK SAVED", accent, x);
        return;
    }

    // under it, the choice shown between the one before and the one after
    SDL_Color ring = accent;
    for (int k = 0; k < 3; k++)
        ((uint8_t *)&ring)[k] += (255 - ((uint8_t *)&ring)[k]) * 38 / 100;
    char text[LOOK_PICTURE_NAME];
    SDL_Color c;
    bool has;
    if (part == LOOK_ACCENT || look_isColour(part)) {
        lookEditor_drawColours(screen, part, accent, ring);
        lookEditor_valueText(part, text, sizeof(text), &c, &has);
        lookEditor_textIn(screen, value_font, text, white, mid, 412 * g_scale, 200 * g_scale, 0);
    }
    else
        for (int i = -1; i <= 1; i++) {
            const int w = (i == 0 ? LOOK_SMALL_W : LOOK_SIDE_W) * g_scale, h = (i == 0 ? LOOK_SMALL_H : LOOK_SIDE_H) * g_scale;
            const int cx = (446 + i * 114) * g_scale, cy = 371 * g_scale;
            const LookKept kept = lookEditor_swap(i);
            const LookJob beside = lookEditor_job(LOOK_JOB_SIDE);
            SDL_Surface *less = i != 0 ? lookEditor_side(&beside.key) : shown != NULL ? lookEditor_small(shown) : NULL;
            if (i != 0 && less == NULL && !lookEditor_hasDrawer(screen->format) &&
                (less = lookEditor_drawJob(screen->format, &beside)) != NULL)
                lookEditor_keepSide(&beside.key, less);
            lookEditor_valueText(part, text, sizeof(text), &c, &has);
            lookEditor_swapBack(&kept);
            const SDL_Rect at = {cx - w / 2, cy - h / 2, w, h};
            if (i == 0) {
                const int b = 3 * g_scale;
                ui_fillRoundRect(screen, (SDL_Rect){at.x - b, at.y - b, w + 2 * b, h + 2 * b}, 10 * g_scale, ui_map(screen, ring));
            }
            if (less == NULL) // drawn in a moment (lookEditor_prepare)
                ui_fillRoundRect(screen, at, 7 * g_scale, SDL_MapRGB(screen->format, 38, 38, 44));
            else
                ui_blitRounded(less, screen, at, 7 * g_scale);
            if (i != 0)
                lookEditor_textIn(screen, small, text, grey, cx, at.y + h + 10 * g_scale, 112 * g_scale, 0);
        }
    lookEditor_arrow(screen, SW_BTN_LEFT, 274 * g_scale, 371 * g_scale);
    lookEditor_arrow(screen, SW_BTN_RIGHT, 618 * g_scale, 371 * g_scale);
    if (part == LOOK_BACKGROUND && failed != 0)
        lookEditor_textIn(screen, small, failed == 3 ? "Too large: try a smaller picture" : "This picture cannot be read", warm,
                          mid, 431 * g_scale, 350 * g_scale, 0);
    else if (part == LOOK_BACKGROUND && look_edit_detail < 0 && look_pictures.count == 0)
        lookEditor_textIn(screen, small, "Your own: PNG or JPG in the Backgrounds folder", grey, mid, 431 * g_scale, 350 * g_scale, 0);
    else if (look_edit_detail < 0 && look_edit_tab < 0 && lookEditor_changed())
        lookEditor_textIn(screen, small, "L: before     START: undo     Y: home or list", grey, mid, 431 * g_scale, 350 * g_scale, 0);

    x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), look_edit_detail >= 0 || look_edit_tab >= 0 ? "DONE" : "SAVE", accent, x);
    x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_B), look_edit_detail >= 0 || look_edit_tab >= 0 ? "CANCEL" : "BACK", accent, x);
    const char *more = NULL;
    if (look_edit_tab >= 0)
        more = "ORIGINAL";
    else if (look_edit_detail >= 0)
        more = "RESET";
    else if (part == LOOK_ACCENT)
        more = "CUSTOM";
    else if (part == LOOK_ICONS)
        more = "ONE BY ONE";
    else if (part == LOOK_LOOKS) {
        static LookList looks;
        const int look = lookEditor_list(&looks);
        more = look < LOOK_READY ? NULL : looks.mine[look] >= 0 ? "REMOVE" : "KEEP";
    }
    else if (part == LOOK_BACKGROUND)
        more = "SHOW ALL";
    else if (lookEditor_hasDetails())
        more = "MORE";
    if (more != NULL)
        x = lookEditor_hint(screen, hint, "X", more, accent, x);
    x = lookEditor_hint(screen, hint, "R", "SURPRISE", accent, x);
    if (x < 490 * g_scale)
        lookEditor_hint(screen, hint, "SELECT", "FULL", accent, x);
}

void lookEditor_render(SDL_Surface *screen, int battery)
{
    // No row of a list scrolls here (as theme_renderTiles)
    theme_listValueScrolling = false;
    look_edit_prepared = false;

    // L held: the look saved, with its Custom color
    const LookKept edited = {look_edit, accent_customColour()->rgb};
    if (look_edit_before)
        lookEditor_undo();
    lookEditor_draw(screen, battery);
    if (look_edit_before)
        lookEditor_swapBack(&edited);
}

#endif // TWEAKS_LOOK_EDITOR_H__
