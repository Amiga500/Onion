#ifndef THEME_STORE_VIEW_H__
#define THEME_STORE_VIEW_H__

// The store's screens, by robcodedev. Nothing here reads a key or a file, so
// each screen can be drawn and looked at alone. On canvas_app.h.

#include "catalog.h"
#include "theme/render/round_aa.h"

#define CARD CUI_RGB(38, 38, 41)
enum { GRID_COLUMNS = 3,
       GRID_ROWS = 2,
       GRID_PAGE = GRID_COLUMNS * GRID_ROWS,
       THUMB_W = 176,
       THUMB_H = 132,
       BIG_W = 360,
       BIG_H = 270,
       SMALL_W = 140,
       SMALL_H = 105 };

typedef struct {
    int w, h;
    uint32_t *px;
} Picture;

static int battery = -1;
static bool offline;

// A picture with rounded corners, or a quiet box while it is on its way
static void view_picture(const Picture *p, bool none, int x, int y, int w, int h, int radius)
{
    cui_rrect(c, x, y, w, h, radius, CUI_PANEL);
    if (!p || !p->px || p->w != w || p->h != h) {
        if (none)
            cui_text(c, x + w / 2, y + h / 2, "No picture", 17, CUI_DIM, CUI_CENTER);
        for (int i = -1; i <= 1 && !none; i++)
            cui_disc(c, x + w / 2 + i * 14, y + h / 2, 3.5f, i ? CUI_DIM : CUI_GREY);
        return;
    }
    uint32_t corners[4 * 12 * 12], *at = page + y * W + x;
    roundAA_saveCorners(at, W, w, h, radius, corners);
    for (int row = 0; row < h; row++)
        memcpy(at + row * W, p->px + row * w, w * 4);
    roundAA_putCornersBack(at, W, w, h, radius, corners);
}

static int view_pill(int x, float cy, const char *s, uint32_t back, uint32_t color)
{
    int w = cui_text_width(s, 16) + 18;
    cui_rrect(c, x, cy - 12, w, 24, 12, back);
    cui_text(c, x + w / 2, cy, s, 16, color, CUI_CENTER);
    return w;
}

// On a picture: a check when it is on the card, an arrow for a newer one
static void view_mark(const StoreTheme *t, int right, int top)
{
    if (t->state == NOT_INSTALLED)
        return;
    float cx = right - 17, cy = top + 17;
    cui_disc(c, cx, cy, 14, CUI_BG);
    cui_disc(c, cx, cy, 11.5f, t->newer ? CUI_WARN : t->state == IN_USE ? CUI_ACCENT
                                                                       : CUI_GOOD);
    if (t->newer) {
        cui_line(c, cx, cy - 5, cx, cy + 5, 2.4f, CUI_BG);
        cui_line(c, cx, cy + 5, cx - 4.5f, cy + 0.5f, 2.4f, CUI_BG);
        cui_line(c, cx, cy + 5, cx + 4.5f, cy + 0.5f, 2.4f, CUI_BG);
        return;
    }
    uint32_t ink = t->state == IN_USE ? CUI_WHITE : CUI_BG;
    cui_line(c, cx - 5, cy, cx - 1.5f, cy + 4, 2.4f, ink);
    cui_line(c, cx - 1.5f, cy + 4, cx + 5, cy - 4, 2.4f, ink);
}

static void view_tabs(const Catalog *l, Category chosen)
{
    int widths[CAT_COUNT], total = 0, n = 0;
    const int right = 640 - 16 - 28;
    for (int i = 0; i < CAT_COUNT; i++)
        if (category_shown(l, i)) {
            total += widths[i] = cui_text_width(category_names[i], 17) + 18;
            n++;
        }
    int gap = n > 1 ? (right - 8 - 52 - total) / (n - 1) : 0, x = 52;
    if (gap > 24)
        gap = 24;
    cui_rrect(c, 16, 67, 28, 24, 8, CUI_TRACK);
    cui_text(c, 30, 79, "L", 16, CUI_WHITE, CUI_CENTER);
    cui_rrect(c, right, 67, 28, 24, 8, CUI_TRACK);
    cui_text(c, right + 14, 79, "R", 16, CUI_WHITE, CUI_CENTER);
    for (int i = 0; i < CAT_COUNT; i++) {
        if (!category_shown(l, i))
            continue;
        if (i == (int)chosen)
            cui_rrect(c, x, 66, widths[i], 26, 13, CUI_ACCENT);
        cui_text(c, x + widths[i] / 2, 79, category_names[i], 17, i == (int)chosen ? CUI_WHITE : CUI_GREY, CUI_CENTER);
        x += widths[i] + gap;
    }
}

// Three by two pictures, moved a row at a time
static void view_browse(const Catalog *l, const int *list, int count, int selected, int top_row, Category category,
                        const char *query, const Picture *(*thumb)(int theme, bool *none))
{
    char chip[32], title[80] = "Get more themes", s[200];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    snprintf(chip, sizeof(chip), "%d theme%s", count, count == 1 ? "" : "s");
    if (*query)
        snprintf(title, sizeof(title), "\"%s\"", query);
    cui_header(c, *query ? "search" : "palette", fit(title, 25, 330, s, sizeof(s)), offline ? "Offline" : chip, battery);
    view_tabs(l, category);
    for (int k = 0; k < GRID_PAGE; k++) {
        const int i = top_row * GRID_COLUMNS + k;
        if (i >= count)
            break;
        const StoreTheme *t = &l->all[list[i]];
        const int x = 18 + k % GRID_COLUMNS * 202, y = 99 + k / GRID_COLUMNS * 164;
        const bool on = i == selected;
        bool none = false;
        const Picture *p = thumb(list[i], &none);
        cui_rrect(c, x, y, THUMB_W + 14, 160, 12, on ? CUI_ACCENT : CARD);
        view_picture(p, none, x + 7, y + 4, THUMB_W, THUMB_H, 8);
        view_mark(t, x + 7 + THUMB_W, y + 5);
        cui_text(c, x + 9, y + 148, fit(t->name, 17, THUMB_W, s, sizeof(s)), 17, on ? CUI_WHITE : CUI_GREY, CUI_LEFT);
    }
    const int rows = (count + GRID_COLUMNS - 1) / GRID_COLUMNS;
    if (rows > GRID_ROWS) {
        float h = 322.0f * GRID_ROWS / rows;
        h = h < 24 ? 24 : h;
        cui_rrect(c, 627, 100, 5, 322, 2.5f, CUI_PANEL);
        cui_rrect(c, 627, 100 + (322 - h) * top_row / (rows - GRID_ROWS), 5, h, 2.5f, CUI_ACCENT_LIGHT);
    }
    if (!count) {
        const bool mine = category == CAT_INSTALLED;
        cui_text(c, 320, 240, mine ? "None of these themes is on the card" : "Nothing here", 22, CUI_WHITE, CUI_CENTER);
        cui_text(c, 320, 270, mine ? "Choose one under All" : "Try other words", 17, CUI_GREY, CUI_CENTER);
    }
    FOOT("A", "OPEN", "B", *query ? "ALL" : "BACK", "X", "SEARCH", "Y", "SORT");
    if (count) {
        snprintf(s, sizeof(s), "%d/%d", selected + 1, count);
        cui_text(c, 624, 456, s, 18, CUI_GREY, CUI_RIGHT);
    }
}

// Before there is a list to show
static void view_empty(const char *title, const char *text, bool again)
{
    char lines[4][128];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "palette", "Get more themes", NULL, battery);
    cui_text(c, 320, 210, title, 24, CUI_WHITE, CUI_CENTER);
    const int n = cui_wrap(text, 18, 480, lines, 4);
    for (int i = 0; i < n; i++)
        cui_text(c, 320, 246 + i * 26, lines[i], 18, CUI_GREY, CUI_CENTER);
    if (again)
        FOOT("A", "TRY AGAIN", "B", "BACK");
    else
        FOOT("B", "BACK");
}

static void view_size(long bytes, char *out, size_t size)
{
    if (bytes < 1000000)
        snprintf(out, size, "%ld KB", (bytes + 999) / 1000);
    else if (bytes < 1000000000)
        snprintf(out, size, "%.1f MB", bytes / 1e6);
    else
        snprintf(out, size, "%.1f GB", bytes / 1e9);
}

// One theme, laid out as the Themes app
static void view_detail(const StoreTheme *t, const Picture *big, bool none, int at, int count, int free_mb)
{
    static const char *const chips[] = {NULL, "Downloaded", "Update", "In use"};
    static const char *const act[] = {"DOWNLOAD", "USE", "UPDATE"};
    char s[200], author[160], size[24], room[24], about[400];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "palette", "Get more themes", t->state == NOT_INSTALLED && offline ? "Offline" : chips[t->state], battery);
    view_picture(big, none, 16, 76, BIG_W, BIG_H, 10);

    const int x = 396, w = 228;
    int px = x;
    cui_text(c, x, 92, fit(t->name, 24, w, s, sizeof(s)), 24, CUI_WHITE, CUI_LEFT);
    if (*t->author) {
        snprintf(author, sizeof(author), "by %s", t->author);
        cui_text(c, x, 120, fit(author, 17, w, s, sizeof(s)), 17, CUI_GREY, CUI_LEFT);
    }
    static const Category pills[] = {CAT_ANIMATED, CAT_MUSIC, CAT_ICONS};
    for (int i = 0; i < 3; i++)
        if (t->tags & category_tags[pills[i]])
            px += view_pill(px, 150, category_names[pills[i]], CUI_TRACK, CUI_WHITE) + 6;

    cui_rrect(c, x - 4, 174, w + 8, 100, 10, CARD);
    view_size(t->size, size, sizeof(size));
    snprintf(room, sizeof(room), free_mb < 1000 ? "%.0f MB" : "%.1f GB", free_mb < 1000 ? free_mb : free_mb / 1000.0);
    const char *const rows[3][2] = {{"Download", size}, {"Updated", *t->updated ? t->updated : "-"}, {"Free on card", room}};
    for (int i = 0; i < 3; i++) {
        cui_text(c, x + 8, 196 + i * 28, rows[i][0], CUI_DETAIL_SIZE, CUI_GREY, CUI_LEFT);
        cui_text(c, x + w - 8, 196 + i * 28, fit(rows[i][1], CUI_DETAIL_SIZE, 110, s, sizeof(s)), CUI_DETAIL_SIZE, CUI_WHITE, CUI_RIGHT);
    }
    char lines[4][128];
    const int n = cui_wrap(clean(t->about, 0, about, sizeof(about)), 17, w, lines, 4);
    for (int i = 0; i < n; i++)
        cui_text(c, x, 296 + i * 24, lines[i], 17, CUI_WHITE, CUI_LEFT);

    snprintf(s, sizeof(s), "%d of %d", at + 1, count);
    cui_text(c, 196, 374, s, 17, CUI_GREY, CUI_CENTER);
    if (at > 0)
        cui_chevron(c, 130, 374, -1, CUI_WHITE);
    if (at < count - 1)
        cui_chevron(c, 262, 374, 1, CUI_WHITE);

    const char *hints[11];
    int h = 0;
    if (t->state != IN_USE || t->newer)
        hints[h++] = "A", hints[h++] = t->state == IN_USE ? act[UPDATE] : act[t->state];
    hints[h++] = "B", hints[h++] = "BACK", hints[h++] = "X", hints[h++] = "FULL SCREEN";
    if (t->ours && t->state != IN_USE)
        hints[h++] = "Y", hints[h++] = "REMOVE";
    hints[h] = NULL;
    draw_foot(hints);
}

// The keyboard follows Open MainUI's: A types, X is a space, Y erases, B
// cancels and START is done. The results are there while typing.
static const char *const key_rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm'.&"};
static void view_search(const Catalog *l, const char *query, int key_x, int key_y, const int *list, int count,
                        const Picture *(*small)(int theme, bool *none))
{
    char s[200];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    snprintf(s, sizeof(s), "%d found", count);
    cui_header(c, "search", "Search themes", *query ? s : NULL, battery);
    cui_rrect(c, 16, 68, 608, 38, 10, CUI_ACCENT);
    cui_rrect(c, 18, 70, 604, 34, 8, CUI_PANEL);
    const int w = cui_text(c, 30, 87, *query ? query : "Name, author or kind", 20, *query ? CUI_WHITE : CUI_DIM, CUI_LEFT);
    cui_rect(c, *query ? 32 + w : 28, 77, 2, 20, CUI_ACCENT_LIGHT);
    for (int i = 0; i < 4 && i < count; i++) {
        const int x = 16 + i * 156;
        bool none = false;
        const Picture *p = small(list[i], &none);
        view_picture(p, none, x, 116, SMALL_W, SMALL_H, 8);
        cui_text(c, x + 2, 234, fit(l->all[list[i]].name, 16, SMALL_W, s, sizeof(s)), 16, CUI_GREY, CUI_LEFT);
    }
    if (!count) {
        cui_text(c, 320, 160, "No themes found", 20, CUI_WHITE, CUI_CENTER);
        cui_text(c, 320, 188, "Fewer letters often find more", 17, CUI_GREY, CUI_CENTER);
    }
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 10; k++) {
            const int x = 16 + k * 61, y = 252 + r * 43;
            const char key[2] = {key_rows[r][k], 0};
            cui_rrect(c, x, y, 57, 39, 8, r == key_y && k == key_x ? CUI_ACCENT : CUI_PANEL);
            cui_text(c, x + 28, y + 19, key, 20, CUI_WHITE, CUI_CENTER);
        }
    FOOT("A", "TYPE", "Y", "DELETE", "X", "SPACE", "B", "CANCEL", "START", "SHOW");
}

// Over the theme's page: what it is doing, and how far it is
static void view_download(const char *name, const char *doing, long part, long all, bool can_cancel)
{
    char s[200], done[24], total[24];
    memcpy(page, under, sizeof(page));
    cui_rrect(c, 90, 142, 460, 190, 16, CUI_PANEL);
    cui_text(c, 114, 176, doing, 24, CUI_WHITE, CUI_LEFT);
    cui_text(c, 114, 208, fit(name, 18, 412, s, sizeof(s)), 18, CUI_RGB(200, 200, 206), CUI_LEFT);
    part = part > all ? all : part;
    cui_progress(c, 114, 234, 412, 14, all ? (float)part / all : 0);
    view_size(part, done, sizeof(done));
    view_size(all, total, sizeof(total));
    snprintf(s, sizeof(s), "%s of %s", done, total);
    cui_text(c, 114, 270, s, 17, CUI_GREY, CUI_LEFT);
    snprintf(s, sizeof(s), "%d%%", all ? (int)(100.0 * part / all) : 0);
    cui_text(c, 526, 270, s, 17, CUI_WHITE, CUI_RIGHT);
    if (can_cancel)
        cui_hint(c, 114, 304, "B", "CANCEL", 18);
}

#endif // THEME_STORE_VIEW_H__
