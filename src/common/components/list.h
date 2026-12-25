#ifndef MENU_H__
#define MENU_H__

#include <SDL/SDL.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "system/lang.h"
#include "utils/str.h"

#define MAX_NUM_VALUES 100

typedef enum list_type { LIST_SMALL,
                         LIST_LARGE } ListType;
typedef enum item_type { ACTION,
                         TOGGLE,
                         MULTIVALUE } ListItemType;

typedef struct ListItem {
    int _id;
    ListItemType item_type;
    bool disabled;
    bool show_opaque;
    bool disable_arrows;
    bool disable_a_btn;
    bool alternative_arrow_action;
    char label[STR_MAX];
    char description[STR_MAX];
    char payload[STR_MAX];
    void *payload_ptr;
    int value;
    int value_min;
    int value_max;
    char value_labels[MAX_NUM_VALUES][STR_MAX];
    void (*value_formatter)(void *self, char *out_label);
    // The value written in another colour than usual (the row's own text
    // colour): true with it in out (Tweaks' Accent color, accent_shade.h)
    bool (*value_colour)(void *self, SDL_Color usual, SDL_Color *out);
    void (*action)(void *self);
    void (*arrow_action)(void *self);
    int action_id;
    int _reset_value;
    void *icon_ptr;
    void *preview_ptr;
    char preview_path[4096];
    char sticky_note[STR_MAX];
    bool sticky_status; // sticky_note written while the page is open
    bool plain_description; // description at the right, without the chevron of a page
    char info_note[STR_MAX];
    void *_label_cache;          // Cached TTF surface for label (internal)
    uint32_t _label_hash;        // Hash of label text for cache invalidation
    void *_value_cache;          // Cached TTF surface for value label (internal)
    uint32_t _cached_value_hash; // Hash of the rendered value label (invalidation)
    uint32_t _cached_color;      // Packed RGBA color for value label invalidation
    void *_scaled_preview;       // Cached scaled preview surface (internal)
    int _scaled_preview_w;       // Width the preview was scaled to (for invalidation)
    bool _preview_missing;       // preview_path did not exist at last render (internal)
} ListItem;

typedef struct List {
    char title[STR_MAX];
    int _id;
    int item_count;
    int max_items;
    int active_pos;
    int scroll_pos;
    int scroll_height;
    ListType list_type;
    ListItem *items;
    bool has_sticky;
    bool _created;
} List;

static int list_id_incr = 0;

// An empty list (n == 0) has no position: 0. "x % 0" traps on a PC and
// gives x on the console's CPU (no exception), a position outside the list.
int _list_modulo(int x, int n) { return n > 0 ? (x % n + n) % n : 0; }

int list_countVisible(List *list)
{
    int n = 0, i;
    for (i = 0; i < list->item_count; i++) {
        if (!list->items[i].disabled)
            n++;
    }
    return n;
}

void _list_ensureVisible(List *list, int direction, int items_left)
{
    if (list->items[list->active_pos].disabled) {
        list->active_pos = _list_modulo(list->active_pos + direction, list->item_count);
        if (items_left > 0) {
            _list_ensureVisible(list, direction, items_left - 1);
        }
    }
}

void list_ensureVisible(List *list, int direction)
{
    _list_ensureVisible(list, direction, list->item_count);
}

bool _list_did_wraparound(int before, int after, int direction)
{
    int offset = after - before;
    return offset != 0 && (direction > 0) != (offset > 0);
}

ListItem *list_getVisibleItemAt(List *list, int index)
{
    while (index < list->item_count && list->items[index].disabled) {
        index++;
    }
    return index < list->item_count ? &list->items[index] : NULL;
}

void list_hideAllExcept(List *list, ListItem *item, bool disabled)
{
    for (int i = 0; i < list->item_count; i++) {
        if (i == item->_id)
            continue;
        list->items[i].disabled = disabled;
    }
}

List list_create(int max_items, ListType list_type)
{
    return (List){.scroll_height = list_type == LIST_SMALL ? 6 : 4,
                  .list_type = list_type,
                  .max_items = max_items,
                  .items = (ListItem *)calloc(max_items, sizeof(ListItem)),
                  ._created = true,
                  ._id = list_id_incr++};
}

List list_createWithTitle(int max_items, ListType list_type, const char *title)
{
    List list = list_create(max_items, list_type);
    strncpy(list.title, title, STR_MAX - 1);
    list.title[STR_MAX - 1] = '\0';
    return list;
}

List list_createWithSticky(int max_items, const char *title)
{
    List list = list_createWithTitle(max_items, LIST_SMALL, title);
    list.scroll_height = 5;
    list.has_sticky = true;
    return list;
}

ListItem *list_addItem(List *list, ListItem item)
{
    if (list->items == NULL || list->item_count >= list->max_items)
        return NULL;
    item._reset_value = item.value;
    item._id = list->item_count;
    memset(item.info_note, 0, STR_MAX);
    list->items[item._id] = item;
    list->item_count++;
    if (item.disabled && list->active_pos == item._id) {
        list->active_pos = item._id + 1;
    }
    return &(list->items[item._id]);
}

ListItem *list_addItemWithInfoNote(List *list, ListItem item, const char *info_note)
{
    ListItem *_item = list_addItem(list, item);
    if (_item == NULL)
        return NULL;
    strncpy(_item->info_note, info_note, sizeof(_item->info_note) - 1);
    _item->info_note[sizeof(_item->info_note) - 1] = '\0';
    return _item;
}

ListItem *list_addItemWithLang(List *list, ListItem item, const lang_hash key)
{
    ListItem *_item = list_addItem(list, item);
    if (_item == NULL)
        return NULL;
    if (lang_list && lang_list[key]) {
        strncpy(_item->label, lang_list[key], sizeof(_item->label) - 1);
        _item->label[sizeof(_item->label) - 1] = '\0';
    }
    return _item;
}

ListItem *list_currentItem(List *list)
{
    if (list->active_pos < 0 || list->active_pos >= list->item_count)
        return NULL;
    return &list->items[list->active_pos];
}

void list_updateStickyNote(ListItem *item, const char *message)
{
    strncpy(item->sticky_note, message, STR_MAX - 1);
    item->sticky_note[STR_MAX - 1] = '\0';
    item->sticky_status = true;
}

// The sticky note back to a fixed text, not a status (Diagnostics' "Idle:
// ..." 5 s after a script): with the note box, the box shows the row's note
// again, not that text until Tweaks closes (Fable review).
void list_resetStickyNote(ListItem *item, const char *message)
{
    strncpy(item->sticky_note, message, STR_MAX - 1);
    item->sticky_note[STR_MAX - 1] = '\0';
    item->sticky_status = false;
}

// Whether the sticky note line is drawn: only without the note box under
// the list. With it, a row's fixed sticky note said the same as its note
// (zazzagone: the text twice), and with no status the row kept for it
// stayed empty (zazzagone); a status goes in the box (list_noteText).
static inline bool list_stickyShown(const ListItem *item, bool with_note_box)
{
    return item != NULL && !with_note_box;
}

const char *list_getStickyNote(ListItem *item)
{
    return item->sticky_note;
}

void _list_scroll(List *list, int pos)
{
    pos = _list_modulo(pos, list->item_count);

    // Scroll up
    if (pos < list->scroll_pos)
        list->scroll_pos = pos;
    // Scroll down
    else if (pos >= list->scroll_pos + list->scroll_height)
        list->scroll_pos = pos - list->scroll_height + 1;

    // No scrolling if not enough items
    if (list->item_count <= list->scroll_height)
        list->scroll_pos = 0;
    // Max scroll to last item
    else if (list->scroll_pos + list->scroll_height > list->item_count)
        list->scroll_pos = list->item_count - list->scroll_height;
}

void list_scroll(List *list)
{
    _list_scroll(list, list->active_pos);
}

// A list with a sticky note keeps a row for its line (5 rows, the line
// under or over them); with the note box (with_note_box) there is no line
// (list_stickyShown) and it shows 6 rows as the others. The scroll follows,
// so the selected row stays on screen. Called by the renderer each time.
void list_stickyRows(List *list, bool with_note_box)
{
    if (!list->has_sticky)
        return;
    int rows = with_note_box ? 6 : 5;
    if (list->scroll_height == rows)
        return;
    list->scroll_height = rows;
    if (list->item_count > 0)
        list_scroll(list);
}

// The note box's text: a status written while the page is open ("Status:
// Now recording...", list_updateStickyNote) in a list with a sticky note,
// otherwise the row's note; a row with no note, its sticky note (Samba's
// shares have their path only there: with the box it was shown nowhere,
// Fable review).
static inline const char *list_noteText(const List *list, const ListItem *item)
{
    if (item == NULL)
        return "";
    if (list->has_sticky && item->sticky_status)
        return item->sticky_note;
    if (list->has_sticky && item->info_note[0] == '\0')
        return item->sticky_note;
    return item->info_note;
}

bool list_scrollTo(List *list, int active_pos)
{
    list->active_pos = _list_modulo(active_pos, list->item_count);
    list_ensureVisible(list, 1);
    list_scroll(list);
    return true;
}

bool list_keyUp(List *list, bool key_repeat)
{
    // Nothing to move to (an empty menu): UP set the position to -1 and
    // read the item 31 KB before the list
    if (list->item_count <= 0)
        return false;

    int old_pos = list->active_pos;

    // Wrap-around (move to bottom)
    if (list->active_pos == 0) {
        if (key_repeat)
            return false;
        list->active_pos = list->item_count - 1;
    }
    // Decrease selection (move up)
    else
        list->active_pos -= 1;

    list_ensureVisible(list, -1);

    if (_list_did_wraparound(old_pos, list->active_pos, -1)) {
        if (list->scroll_pos > 0) {
            _list_scroll(list, list->scroll_pos - 1);
            list->active_pos = old_pos;
        }
        else {
            _list_scroll(list, list->item_count - 1);
        }
    }
    else {
        list_scroll(list);
    }

    return true;
}

bool list_keyDown(List *list, bool key_repeat)
{
    if (list->item_count <= 0)
        return false;

    int old_pos = list->active_pos;

    // Wrap-around (move to top)
    if (list->active_pos == list->item_count - 1) {
        if (key_repeat)
            return false;
        list->active_pos = 0;
    }
    // Increase selection (move down)
    else
        list->active_pos += 1;

    list_ensureVisible(list, 1);

    if (_list_did_wraparound(old_pos, list->active_pos, 1)) {
        if (list->scroll_pos < list->item_count - list->scroll_height) {
            _list_scroll(list, list->scroll_pos + list->scroll_height);
            list->active_pos = old_pos;
        }
        else {
            _list_scroll(list, 0);
        }
    }
    else {
        list_scroll(list);
    }

    return true;
}

bool list_keyLeft(List *list, bool key_repeat)
{
    bool apply_action = false;
    ListItem *item = list_currentItem(list);

    if (item == NULL || item->disable_arrows)
        return false;

    int old_value = item->value;

    switch (item->item_type) {
    case TOGGLE:
        if (item->value != 0) {
            item->value = 0;
            apply_action = true;
        }
        break;
    case MULTIVALUE:
        if (item->value == item->value_min) {
            if (!key_repeat)
                item->value = item->value_max;
        }
        else
            item->value--;
        apply_action = true;
        break;
    default:
        break;
    }

    if (apply_action) {
        if (item->alternative_arrow_action)
            item->arrow_action((void *)item);
        else if (item->action != NULL)
            item->action((void *)item);
    }

    return old_value != item->value;
}

bool list_keyRight(List *list, bool key_repeat)
{
    bool apply_action = false;
    ListItem *item = list_currentItem(list);

    if (item == NULL || item->disable_arrows)
        return false;

    int old_value = item->value;

    switch (item->item_type) {
    case TOGGLE:
        if (item->value != 1) {
            item->value = 1;
            apply_action = true;
        }
        break;
    case MULTIVALUE:
        if (item->value == item->value_max) {
            if (!key_repeat)
                item->value = item->value_min;
        }
        else
            item->value++;
        apply_action = true;
        break;
    default:
        break;
    }

    if (apply_action) {
        if (item->alternative_arrow_action)
            item->arrow_action((void *)item);
        else if (item->action != NULL)
            item->action((void *)item);
    }

    return old_value != item->value;
}

bool list_activateItem(List *list)
{
    ListItem *item = list_currentItem(list);

    if (item == NULL || item->disable_a_btn)
        return false;

    int old_value = item->value;

    switch (item->item_type) {
    case TOGGLE:
        item->value = !item->value;
        break;
    case MULTIVALUE:
        if (item->value == item->value_max)
            item->value = item->value_min;
        else
            item->value++;
        break;
    default:
        break;
    }

    if (item->action != NULL)
        item->action((void *)item);

    return old_value != item->value;
}

bool list_hasInfoNote(List *list)
{
    ListItem *item = list_currentItem(list);

    if (item == NULL || strlen(item->info_note) == 0)
        return false;

    return true;
}

bool list_resetCurrentItem(List *list)
{
    ListItem *item = list_currentItem(list);

    if (item == NULL || item->value == item->_reset_value)
        return false;

    item->value = item->_reset_value;

    if (item->action != NULL)
        item->action((void *)item);

    return true;
}

void list_getItemValueLabel(ListItem *item, char *out_label)
{
    if (item->value_formatter != NULL)
        item->value_formatter(item, out_label);
    else if (item->value_labels[0][0] != '\0')
        snprintf(out_label, STR_MAX, "%s", item->value_labels[item->value]);
    else
        snprintf(out_label, STR_MAX, "%d", item->value);
}

// Release a preview image together with its cached scaled copy, and forget
// that the file was missing. Call it whenever preview_path or preview_ptr is
// replaced: the scaled copy is keyed on width only, so leaving it behind makes
// the renderer show the previous image again (GameSwitcher load-state popup,
// which stretches every slot's preview to the same width).
void list_item_clearPreview(ListItem *item)
{
    if (item == NULL)
        return;
    if (item->preview_ptr != NULL) {
        SDL_FreeSurface((SDL_Surface *)item->preview_ptr);
        item->preview_ptr = NULL;
    }
    if (item->_scaled_preview != NULL) {
        SDL_FreeSurface((SDL_Surface *)item->_scaled_preview);
        item->_scaled_preview = NULL;
    }
    item->_scaled_preview_w = 0;
    item->_preview_missing = false;
}

// True when the renderer may reuse the cached scaled preview at this width.
bool list_item_hasScaledPreview(const ListItem *item, int width)
{
    return item != NULL && item->_scaled_preview != NULL &&
           item->_scaled_preview_w == width;
}

// True when the renderer should try to load preview_path: there is a path,
// nothing is loaded yet, and the file was not already found missing. The
// "missing" mark is cleared by list_item_clearPreview(), so a preview file
// that appears later (e.g. a state PNG written after the save) is picked up
// once the owner points the item at it again.
bool list_item_wantsPreviewLoad(const ListItem *item)
{
    return item != NULL && item->preview_ptr == NULL &&
           item->preview_path[0] != '\0' && !item->_preview_missing;
}

// How the arrows of a row with a choice of values are drawn. always: the
// program shows them on every row (Tweaks), faint where the row is not the
// selected one, so that a value to change is told from a page to open.
// Never on a row switched off, which has nothing to choose.
typedef enum {
    LIST_ARROWS_NONE,
    LIST_ARROWS_FULL,
    LIST_ARROWS_FAINT,
    LIST_ARROWS_HIDDEN // the selected row, switched off: very faint
} ListArrows;

ListArrows list_arrows(bool selected, bool disabled, bool always)
{
    if (selected)
        return disabled ? LIST_ARROWS_HIDDEN : LIST_ARROWS_FULL;
    return always && !disabled ? LIST_ARROWS_FAINT : LIST_ARROWS_NONE;
}

// "(default)" after a value, shown for a moment only (Tweaks): when its row is
// selected or its value changes, then the value alone.
#define LIST_DEFAULT_MARK " (default)"
#define LIST_DEFAULT_SHOWN_MS 2000

typedef struct {
    const ListItem *item;
    uint32_t hash; // of the value
    uint32_t start;
} ListDefaultMark;

// Whether the mark of the selected row shows now. Another row or another value
// than at the last call starts its time over.
bool list_defaultMarkShown(ListDefaultMark *mark, const ListItem *item, uint32_t value_hash, uint32_t now)
{
    if (mark->item != item || mark->hash != value_hash) {
        mark->item = item;
        mark->hash = value_hash;
        mark->start = now;
    }
    return now - mark->start < LIST_DEFAULT_SHOWN_MS;
}

// Takes the mark off the end of a value; false when it has none.
bool list_cutDefaultMark(char *value)
{
    size_t length = strlen(value), mark = strlen(LIST_DEFAULT_MARK);
    if (length <= mark || strcmp(value + length - mark, LIST_DEFAULT_MARK) != 0)
        return false;
    value[length - mark] = '\0';
    return true;
}

// The width given to a row's value: the usual one, or up to what the row's
// name leaves (free, beyond the usual) for one a little too wide, which then
// shows whole and does not scroll ("Unlimited (default)", 4.6.2).
int list_valueWidth(int text, int usual, int free)
{
    return text > usual && text - usual <= free ? text : usual;
}

// Whether a value with its mark shows whole: with the wide fonts of some
// themes "Unlimited (default)" does not, and the mark was cut (Onion Boy,
// TechDweeb); the value goes without it there.
bool list_defaultMarkFits(int text, int usual, int free)
{
    return text <= list_valueWidth(text, usual, free);
}

// Scroll of a MULTIVALUE value too wide for its place (Tweaks: long app
// names such as "RedOnion OTA update"): how many pixels of its start are
// hidden, elapsed_ms after it was first shown. It rests at the start, slides
// to the end, rests, slides back, and so on (LIST_VALUE_SCROLL_*). 0 when
// it fits.
//
// 150 px/s, drawn by Tweaks at every frame (60 a second): 2-3 px each, at
// most LIST_VALUE_SCROLL_MAX_STEP (list_valueScrollStep). It was redrawn
// every 33 ms: at 40 px/s it moved 1, 1, then 2 px, jerky; at 28 px/s, one
// pixel at a time, smooth but far too slow (robcodedev, 4.5.1 beta 6).
#define LIST_VALUE_SCROLL_PAUSE_MS 1500
#define LIST_VALUE_SCROLL_SPEED 150 // px/s
#define LIST_VALUE_SCROLL_MAX_STEP 3 // px per redraw

int list_valueScrollOffset(uint32_t elapsed_ms, int overflow)
{
    if (overflow <= 0)
        return 0;
    const uint32_t pause = LIST_VALUE_SCROLL_PAUSE_MS;
    const uint32_t travel = (uint32_t)overflow * 1000u / LIST_VALUE_SCROLL_SPEED;
    const uint32_t t = elapsed_ms % (2u * (pause + travel));
    if (t < pause)
        return 0;
    if (t < pause + travel)
        return (int)((uint64_t)(t - pause) * (uint32_t)overflow / travel);
    if (t < 2u * pause + travel)
        return overflow;
    return overflow - (int)((uint64_t)(t - 2u * pause - travel) * (uint32_t)overflow / travel);
}

// The offset to draw, from the one drawn last (drawn) toward the one for
// the time (target), LIST_VALUE_SCROLL_MAX_STEP pixels at most: a redraw
// that comes late (a slow frame) does not make the text jump. It catches
// up during the pause at each end.
int list_valueScrollStep(int drawn, int target)
{
    int d = target - drawn;
    if (d > LIST_VALUE_SCROLL_MAX_STEP)
        d = LIST_VALUE_SCROLL_MAX_STEP;
    if (d < -LIST_VALUE_SCROLL_MAX_STEP)
        d = -LIST_VALUE_SCROLL_MAX_STEP;
    return drawn + d;
}

// True when a redraw now would move the text: list_valueScrollStep from the
// offset drawn last toward the one for the time. False in the rests at each
// end once the text is there: nothing on screen would change. Tweaks
// redrew the same row 60 times a second through them, 3 s of every cycle,
// for as long as the cursor stayed on the row.
bool list_valueScrollMoves(int drawn, uint32_t elapsed_ms, int overflow)
{
    return overflow > 0 &&
           list_valueScrollStep(drawn, list_valueScrollOffset(elapsed_ms, overflow)) != drawn;
}

// FNV-1a over a rendered label: cache key for the MULTIVALUE value surface.
// Keyed on the text itself, not on item->value, because a formatter can
// render a different string for the same value.
uint32_t list_labelHash(const char *str)
{
    uint32_t hash = 2166136261u;
    if (str == NULL)
        return hash;
    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        hash ^= *p;
        hash *= 16777619u;
    }
    return hash;
}

void list_free(List *list)
{
    if (!list->_created)
        return;
    if (list->items != NULL) {
        for (int i = 0; i < list->item_count; i++) {
            ListItem *item = &list->items[i];
            if (item->icon_ptr != NULL)
                SDL_FreeSurface((SDL_Surface *)item->icon_ptr);
            list_item_clearPreview(item);
            if (item->_label_cache != NULL)
                SDL_FreeSurface((SDL_Surface *)item->_label_cache);
            if (item->_value_cache != NULL)
                SDL_FreeSurface((SDL_Surface *)item->_value_cache);
        }
        free(list->items);
    }
    list->_created = false;
}

int _list_comp_labels(const void *a, const void *b)
{
    return strcasecmp(((ListItem *)a)->label, ((ListItem *)b)->label);
}

void list_sortByLabel(List *list)
{
    qsort(list->items, list->item_count, sizeof(ListItem), _list_comp_labels);
}

#endif // MENU_H__
