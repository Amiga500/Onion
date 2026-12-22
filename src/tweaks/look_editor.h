#ifndef TWEAKS_LOOK_EDITOR_H__
#define TWEAKS_LOOK_EDITOR_H__

// The Look editor (4.6.2, Amiga500: the preview in Look was too small): the
// home screen, or the game list with Y, over the whole screen, as Open
// MainUI will draw it, and a panel with one part of the look at a time.
// UP and DOWN choose the part, LEFT and RIGHT change it, SELECT hides the
// panel, L held shows the look saved, START goes back to it, A saves, B
// leaves without saving, R is a surprise: another value for the part, on
// Looks a whole look. X has more on the part: on the bars, the row and a
// picture their details (color, fill, opacity; how dark), a page as this
// one; on Accent color the Custom color palette; on Looks (look_looks.h)
// it keeps the look as one of the user's, or removes it; on Icons they are
// chosen one by one, LEFT and RIGHT the tab, UP and DOWN its icon.
// The parts are in look_parts.h, the drawing of the home
// screen in look_preview.h.

#include "./look_looks.h"
#include "./look_parts.h"
#include "./look_preview.h"

static LookEdit look_edit, look_edit_saved;
static int look_edit_part = LOOK_LOOKS;
static bool look_edit_list = false;   // the game list, not the home screen
static bool look_edit_hidden = false; // the panel
static bool look_edit_before = false; // L held: the look saved
static uint32_t look_edit_saved_rgb;  // and its Custom color
static Look look_edit_own;            // the look made, while others are looked at
static bool look_edit_has_own = false;
static int look_edit_mix[LOOK_TABS];          // the icons mixed, while the sets are looked at
static int look_edit_tab = -1;                // the tab whose icon is chosen (X on Icons)
static int look_edit_icons_before[LOOK_TABS]; // B there goes back to these
static int look_edit_detail = -1;             // the detail shown (X on a bar...)
static LookEdit look_edit_detail_before;      // B there goes back to this
static uint32_t look_edit_seed;               // R's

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

static bool look_readMine(int i, Look *out)
{
    char key[32], line[LOOK_LINE_MAX + 32];
    look_mineKey(i, key, sizeof(key));
    return config_getString(key, line, sizeof(line)) && look_parseMine(line, ACCENT_COUNT, out);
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
        look_edit_own = now;
        look_edit_has_own = true;
        at = l->count;
    }
    if (look_edit_has_own && look_listFind(l, &look_edit_own, LOOK_CUSTOM_ACCENT) < 0)
        look_listAdd(l, &look_edit_own, -1);
    return at;
}

static void lookEditor_stepLook(int dir)
{
    static LookList l;
    int at = lookEditor_list(&l), labels = look_edit.value[LOOK_LABELS];
    const Look *to = &l.look[(at + (dir > 0 ? 1 : l.count - 1)) % l.count];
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
    char key[32], line[LOOK_LINE_MAX + 32];
    if (l.mine[at] >= 0) {
        look_mineKey(l.mine[at], key, sizeof(key));
        config_setString(key, "");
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
        look_mineKey(i, key, sizeof(key));
        config_setString(key, line);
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
    look_findPictures();
    look_readParts(&look_edit, style);
    look_edit.value[LOOK_ACCENT] = look_savedAccent();
    look_edit_saved = look_edit;
    accent_customChosen = false;
    look_edit_saved_rgb = accent_customColour()->rgb;
    look_edit_part = LOOK_LOOKS;
    look_edit_list = look_edit_hidden = look_edit_before = look_edit_has_own = false;
    look_edit_tab = look_edit_detail = -1;
    look_edit_seed = SDL_GetTicks() | 1;
    memset(look_edit_mix, 0, sizeof(look_edit_mix));
    menu_stack[++menu_level] = &_menu_look_editor;
    all_changed = true;
}

static bool lookEditor_shown(void)
{
    return isMenu(&_menu_look_editor);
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

static void lookEditor_leave(void)
{
    menu_stack[menu_level--] = NULL;
    all_changed = true;
}

// X on Icons: from Games, the tab the home screen is shown on
static void lookEditor_oneByOne(void)
{
    memcpy(look_edit_icons_before, look_edit.icon, sizeof(look_edit.icon));
    look_edit_tab = 2;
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

// Every key but MENU is the editor's
static bool lookEditor_key(KeyState *ks, SDLKey changed_key, bool *changed)
{
    if (ks[SW_BTN_MENU] >= PRESSED || changed_key == SW_BTN_MENU)
        return false;
    bool before = ks[SW_BTN_L1] >= PRESSED;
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
    if (look_edit_hidden) { // any key brings the panel back
        look_edit_hidden = false;
        return true;
    }
    if (look_edit_tab >= 0) {
        if (left || right)
            lookEditor_stepTab(right ? 1 : -1);
        else if (up || down)
            look_stepIcon(&look_edit, look_edit_tab, down ? 1 : -1);
        else if (x)
            look_edit.icon[look_edit_tab] = 0;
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
        int count = 0, first = look_details(&look_edit, look_edit_part, &count);
        if (up || down)
            look_edit_detail = first + (look_edit_detail - first + (down ? 1 : count - 1)) % count;
        else if (left || right)
            look_step(&look_edit, look_edit_detail, right ? 1 : -1, ACCENT_COUNT);
        else if (r)
            look_surprise(&look_edit, look_edit_detail, ACCENT_COUNT, &look_edit_seed);
        else if (x) // the details as the style has them
            for (int i = first; i < first + count; i++)
                look_edit.value[i] = 0;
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
    else if (x && lookEditor_hasDetails()) {
        int count;
        look_edit_detail_before = look_edit;
        look_edit_detail = look_details(&look_edit, look_edit_part, &count);
    }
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
    TTF_Font *title_font = TTF_OpenFont(theme()->title.font, theme()->title.size > 0 ? theme()->title.size : 25);
    SDL_Surface *title = TTF_RenderUTF8_Blended(title_font != NULL ? title_font : resource_getFont(TITLE), "Super Nintendo", theme()->title.color);
    if (title_font != NULL)
        TTF_CloseFont(title_font);
    if (title != NULL)
        look_put(full, title, 20, (60 - title->h) / 2);
    SDL_Surface *row = look_load(theme_path, colour, look_baseStyle(e->value[LOOK_BACKGROUND]), "skin/bg-list-s.png");
    if (!look_isOwn(e, LOOK_ROW))
        row = look_makeShape(row, LOOKGEN_ROW, look_bar(e, LOOK_ROW), accent);
    static const char *const games[6] = {"Adventure Island", "Bubble Quest", "Castle Run", "Dragon Valley", "Final Lap", "Galaxy Patrol"};
    TTF_Font *font = TTF_OpenFont(theme()->list.font, theme()->list.size > 0 ? theme()->list.size : 25);
    for (int i = 0; i < 6; i++) {
        if (i == 1 && row != NULL) {
            SDL_Rect at = {0, 60 + 60 * i, 0, 0};
            SDL_BlitSurface(row, NULL, full, &at);
        }
        SDL_Surface *text = font ? TTF_RenderUTF8_Blended(font, games[i], theme()->list.color) : NULL;
        if (text != NULL)
            look_put(full, text, 20, 60 + 60 * i + (60 - text->h) / 2);
    }
    if (font != NULL)
        TTF_CloseFont(font);
    if (row != NULL)
        SDL_FreeSurface(row);
    return full;
}

// A key and what it does, from x; returns where the next one starts
static int lookEditor_hint(SDL_Surface *screen, TTF_Font *font, const char *key, const char *text,
                           SDL_Color accent, int x)
{
    const int cy = 450 * g_scale, d = 28 * g_scale;
    int kw = 0;
    TTF_SizeUTF8(font, key, &kw, NULL);
    int w = kw + 14 * g_scale > d ? kw + 14 * g_scale : d;
    ui_fillRoundRect(screen, (SDL_Rect){x, cy - d / 2, w, d}, d / 2, ui_map(screen, accent));
    accentPal_text(screen, font, key, (SDL_Color){255, 255, 255}, x + (w - kw) / 2, cy, w, false);
    x += w + 6 * g_scale;
    return x + accentPal_text(screen, font, text, (SDL_Color){255, 255, 255}, x, cy, 200 * g_scale, false) + 14 * g_scale;
}

// One of the theme's arrows, as beside a value in Tweaks' lists; UP and
// DOWN are the left one turned
static void lookEditor_arrow(SDL_Surface *screen, int button, int cx, int cy)
{
    SDL_Surface *arrow = resource_getSurface(button == SW_BTN_RIGHT ? RIGHT_ARROW : LEFT_ARROW);
    if (arrow == NULL)
        return;
    SDL_Surface *turned = NULL;
    if (button == SW_BTN_UP || button == SW_BTN_DOWN) {
        turned = rotozoomSurface(arrow, button == SW_BTN_UP ? -90 : 90, 1.0, SMOOTHING_ON);
        if (turned == NULL)
            return;
        arrow = turned;
    }
    SDL_Rect at = {cx - arrow->w / 2, cy - arrow->h / 2, 0, 0};
    SDL_BlitSurface(arrow, NULL, screen, &at);
    if (turned != NULL)
        SDL_FreeSurface(turned);
}

static void lookEditor_draw(SDL_Surface *screen, int battery)
{
    int index = ACCENT_ORDER[look_edit.value[LOOK_ACCENT]];
    SDL_Surface *full = look_edit_list ? look_makeList(screen->format, index, &look_edit)
                                       : look_makeHome(screen->format, index, &look_edit, look_edit_tab);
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

    SDL_Color accent = {158, 44, 69};
    char name[32];
    accent_paletteColour(index, &accent, name);
    static TTF_Font *hint = NULL;
    if (hint == NULL)
        hint = theme_loadFont(theme()->path, theme()->hint.font, 19);
    if (hint == NULL)
        hint = resource_getReadableHintFont();
    int x = 20 * g_scale;
    if (look_edit_hidden) {
        lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), "SELECT", accent, x);
        return;
    }
    static LookList looks;
    int look = -1;
    if (look_edit_before)
        x = lookEditor_hint(screen, hint, "L", "THE LOOK SAVED", accent, x);
    else if (look_edit_tab >= 0) {
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), "DONE", accent, x);
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_B), "CANCEL", accent, x);
        if (look_edit.icon[look_edit_tab] > 0)
            lookEditor_hint(screen, hint, "X", "ORIGINAL", accent, x);
    }
    else if (look_edit_detail >= 0) {
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), "DONE", accent, x);
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_B), "CANCEL", accent, x);
        x = lookEditor_hint(screen, hint, "X", "RESET", accent, x);
        lookEditor_hint(screen, hint, "Y", look_edit_list ? "HOME" : "LIST", accent, x);
    }
    else {
        if (look_edit_part == LOOK_LOOKS)
            look = lookEditor_list(&looks);
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_A), "SAVE", accent, x);
        x = lookEditor_hint(screen, hint, swapab_letter(SW_BTN_B), "BACK", accent, x);
        if (look_edit_part == LOOK_ACCENT)
            x = lookEditor_hint(screen, hint, "X", "CUSTOM", accent, x);
        else if (look_edit_part == LOOK_ICONS)
            x = lookEditor_hint(screen, hint, "X", "ONE BY ONE", accent, x);
        else if (lookEditor_hasDetails())
            x = lookEditor_hint(screen, hint, "X", "MORE", accent, x);
        else if (look >= LOOK_READY)
            x = lookEditor_hint(screen, hint, "X", looks.mine[look] >= 0 ? "REMOVE" : "KEEP", accent, x);
        x = lookEditor_hint(screen, hint, "Y", look_edit_list ? "HOME" : "LIST", accent, x);
        lookEditor_hint(screen, hint, "SELECT", "HIDE", accent, x);
    }
    if (look_edit_before)
        return; // the panel away too: the look as it is

    // the panel: the part between UP and DOWN, its value between LEFT and
    // RIGHT, which part it is
    const SDL_Color white = {255, 255, 255};
    SDL_Rect box = {20 * g_scale, 348 * g_scale, 600 * g_scale, 64 * g_scale};
    ui_fillRoundRect(screen, box, 14 * g_scale, SDL_MapRGB(screen->format, 24, 23, 27));
    ui_strokeRoundRect(screen, box, 14 * g_scale, 1, SDL_MapRGB(screen->format, 84, 84, 90));
    TTF_Font *font = resource_getFont(TITLE);
    const int cy = box.y + 25 * g_scale, pad = 18 * g_scale, arrow = 32 * g_scale;
    const int part_x = box.x + pad + arrow, part_w = 200 * g_scale;
    if (look_edit_tab >= 0) { // the arrows as the keys: the tab, then its icon
        const char *icon = LOOK_ICON_NAMES[look_edit_tab][look_edit.icon[look_edit_tab]];
        const int mid = box.y + box.h / 2, icon_w = 150 * g_scale, icon_x = box.x + box.w - pad - icon_w;
        lookEditor_arrow(screen, SW_BTN_LEFT, box.x + pad + 8 * g_scale, mid);
        lookEditor_arrow(screen, SW_BTN_RIGHT, box.x + pad + 34 * g_scale, mid);
        accentPal_text(screen, font, LOOK_TAB_NAMES[look_edit_tab], white, box.x + pad + 56 * g_scale, mid, part_w, false);
        lookEditor_arrow(screen, SW_BTN_UP, icon_x - 22 * g_scale, mid - 12 * g_scale);
        lookEditor_arrow(screen, SW_BTN_DOWN, icon_x - 22 * g_scale, mid + 12 * g_scale);
        accentPal_text(screen, font, icon, white, icon_x, mid, icon_w, false);
        return;
    }
    lookEditor_arrow(screen, SW_BTN_UP, box.x + pad + 8 * g_scale, box.y + 20 * g_scale);
    lookEditor_arrow(screen, SW_BTN_DOWN, box.x + pad + 8 * g_scale, box.y + 44 * g_scale);
    // a detail as a part of the look: "Top bar: Color"
    const int shown = look_edit_detail >= 0 ? look_edit_detail : look_edit_part;
    char part[64];
    snprintf(part, sizeof(part), look_edit_detail >= 0 ? "%s: %s" : "%s", LOOK_PART_NAMES[look_edit_part], LOOK_PART_NAMES[shown]);
    accentPal_text(screen, font, part, white, part_x, cy, look_edit_detail >= 0 ? 280 * g_scale : part_w, false);
    int value = look_edit.value[shown];
    char text[LOOK_PICTURE_NAME];
    SDL_Color swatch = accent;
    bool has_swatch = shown == LOOK_ACCENT;
    if (shown == LOOK_LOOKS)
        look_name(&looks, look, text, sizeof(text));
    else if (shown == LOOK_ICONS) {
        const int set = look_iconSet(look_edit.icon);
        snprintf(text, sizeof(text), "%s", set < 0 ? "Mixed" : LOOK_ICON_SET_NAMES[set]);
    }
    else if (shown == LOOK_ACCENT || ((shown == LOOK_TOP_COLOUR || shown == LOOK_BOTTOM_COLOUR || shown == LOOK_ROW_COLOUR) &&
                                      value >= LOOKGEN_PALETTE)) {
        if (shown != LOOK_ACCENT)
            has_swatch = accent_paletteColour(value - LOOKGEN_PALETTE, &swatch, name);
        snprintf(text, sizeof(text), "%s", name);
        if (text[0] >= 'a' && text[0] <= 'z')
            text[0] -= 32;
    }
    else
        snprintf(text, sizeof(text), "%s", look_valueName(shown, value));
    if (shown == LOOK_BACKGROUND && look_isPicture(&look_edit)) { // without .png, and cut when long
        *strrchr(text, '.') = '\0';
        int w = 0;
        for (size_t len = strlen(text); len > 4 && TTF_SizeUTF8(font, text, &w, NULL) == 0 && w > 250 * g_scale; len--) {
            while (len > 4 && ((unsigned char)text[len - 4] & 0xC0) == 0x80)
                len--;
            strcpy(text + len - 4, "...");
        }
    }
    // the arrows stay where they are from value to value, as in a list
    int right = box.x + box.w - pad, w = 0;
    TTF_SizeUTF8(font, text, &w, NULL);
    int value_w = 160 * g_scale;
    if (w > value_w)
        value_w = w;
    int left = right - arrow - value_w - arrow;
    lookEditor_arrow(screen, SW_BTN_LEFT, left + 12 * g_scale, cy);
    lookEditor_arrow(screen, SW_BTN_RIGHT, right - 12 * g_scale, cy);
    accentPal_text(screen, font, text, white, left + arrow + (value_w - w) / 2, cy, value_w, false);
    if (has_swatch) {
        int d = 20 * g_scale;
        ui_fillRoundRect(screen, (SDL_Rect){left - d - 10 * g_scale, cy - d / 2, d, d}, 5 * g_scale, ui_map(screen, swatch));
    }
    static TTF_Font *small = NULL;
    if (small == NULL)
        small = theme_loadFont(theme()->path, theme()->hint.font, 15);
    const SDL_Color grey = {170, 170, 176};
    const int y = box.y + box.h - 14 * g_scale;
    char count[16];
    int count_w = 0;
    if (look_edit_detail >= 0) {
        int details = 0, first = look_details(&look_edit, look_edit_part, &details);
        snprintf(count, sizeof(count), "%d/%d", look_edit_detail - first + 1, details);
    }
    else
        snprintf(count, sizeof(count), "%d/%d", look_edit_part + 1, LOOK_PARTS);
    TTF_SizeUTF8(small, count, &count_w, NULL);
    accentPal_text(screen, small, count, grey, box.x + (box.w - count_w) / 2, y, box.w / 3, false);
    const bool changed = lookEditor_changed();
    accentPal_text(screen, small, changed ? "R: surprise   L: before" : "R: surprise", grey, part_x, y, box.w * 2 / 5, false);
    if (look_edit_part == LOOK_BACKGROUND && look_picture_failed != 0)
        accentPal_text(screen, small, look_picture_failed == 3 ? "Too large: 8 megapixels at most" : "Picture not readable",
                       (SDL_Color){255, 170, 90}, right, y, box.w * 2 / 5, true);
    else if (look_edit_part == LOOK_BACKGROUND && look_edit_detail < 0 && look_pictures.count == 0)
        accentPal_text(screen, small, "Yours: Backgrounds folder", grey, right, y, box.w * 2 / 5, true);
    else if (changed && look_edit_detail < 0)
        accentPal_text(screen, small, "START: undo", grey, right, y, box.w / 3, true);
}

void lookEditor_render(SDL_Surface *screen, int battery)
{
    // No row of a list scrolls here (as theme_renderTiles)
    theme_listValueScrolling = false;

    // L held: the look saved, with its Custom color
    const LookEdit edited = look_edit;
    const uint32_t edited_rgb = accent_customColour()->rgb;
    if (look_edit_before)
        lookEditor_undo();
    lookEditor_draw(screen, battery);
    if (look_edit_before) {
        look_edit = edited;
        accentCustom_set(accent_customColour(), edited_rgb);
    }
}

#endif // TWEAKS_LOOK_EDITOR_H__
