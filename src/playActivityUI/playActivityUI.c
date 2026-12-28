// Activity Tracker: the week's play time day by day with the games played,
// week by week or in all, and a page for each game.
#define _GNU_SOURCE
#include <SDL/SDL.h>

#include "theme/render/canvas_app.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 16384
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../pngresize/stb_image.h"
#pragma GCC diagnostic pop
#include "theme/render/canvas_picture.h"
#include "theme/render/round_aa.h"
#include "utils/file.h"
#include "utils/json.h"
#include "utils/log.h"
#include "utils/str.h"

#include "../playActivity/playActivityDB.h"
#include "activity_view.h"
#include "activity_week.h"

#ifndef ACTIVITY_EMU
#define ACTIVITY_EMU "/mnt/SDCARD/Emu"
#endif
#ifndef ACTIVITY_NO_PICTURE
#define ACTIVITY_NO_PICTURE "/mnt/SDCARD/miyoo/app/skin/thumb-default.png"
#endif
#define SHOWN 4
#define BARS 7
#define MAX_CONSOLES 128
#define PICTURE 220

static PlayActivities *plays;
static ActivityKey *keys;     // the games, with their time in the week shown
static ActivityStats *counts; // and their plays in it
static int *list, listed;
static int *days; // of each row
static int today, oldest;
static int week; // or AW_ALL
static ActivityOrder order = ACTIVITY_MOST_PLAYED;
static bool raw_names;
static char consoles[MAX_CONSOLES][ACTIVITY_CONSOLE_LEN];
static char labels[MAX_CONSOLES][64]; // as in the menu, read when needed
static int console_count, console_at = -1; // -1: all of them
static int at, first;
static int bars[BARS], total, before; // seconds: before is the week before's

// The console's name as in the menu; its folder when it has none
static const char *console_label(const char *folder)
{
    static char other[ACTIVITY_CONSOLE_LEN];
    int i = 0;
    while (i < console_count && strcasecmp(consoles[i], folder) != 0)
        i++;
    if (i == console_count)
        return snprintf(other, sizeof(other), "%s", folder), other;
    if (!labels[i][0]) {
        char path[STR_MAX], label[STR_MAX] = "";
        snprintf(path, sizeof(path), ACTIVITY_EMU "/%s/config.json", consoles[i]);
        if (is_file(path)) {
            cJSON *config = json_load(path);
            json_getString(config, "label", label);
            cJSON_Delete(config);
        }
        fit(label[0] ? label : consoles[i], 21, 330, labels[i], sizeof(labels[i])); // the menu's room
    }
    return labels[i];
}

static PlayActivity *game(int i)
{
    return plays->play_activity[list[i]];
}

static void game_name(const PlayActivity *g, char *out) // STR_MAX
{
    if (raw_names)
        snprintf(out, STR_MAX, "%s", g->rom->name);
    else
        file_cleanName(out, g->rom->name);
}

static void draw_head(void)
{
    cui_rect(c, 0, 0, W, H, CUI_BG);
    char s[64] = "";
    if (console_at >= 0)
        fit(console_label(consoles[console_at]), CUI_CHIP_SIZE, 170, s, sizeof(s));
    cui_header(c, "chart", "Activity Tracker", s[0] ? s : NULL, cui_batteryLevel());
}

// ---- What is shown ----

static bool of_console(int entry)
{
    char name[ACTIVITY_CONSOLE_LEN];
    if (console_at < 0)
        return true;
    activityView_console(keys[entry].file_path, name);
    return strcasecmp(name, consoles[console_at]) == 0;
}

// The time of a week, of the console chosen
static int week_time(int w)
{
    int s = 0;
    for (int i = 0; i < plays->row_count; i++)
        if (aw_week(days[i], today) == w && of_console(plays->rows[i].entry))
            s += plays->rows[i].play_time;
    return s;
}

static void update(void)
{
    const int month = today == AW_NO_DAY ? 0 : aw_month(today);
    memset(bars, 0, sizeof(bars));
    memset(counts, 0, sizeof(ActivityStats) * (plays->count + 1));
    total = before = 0;
    for (int i = 0; i < plays->count; i++)
        keys[i].seconds = keys[i].last_row = 0;
    for (int i = 0; i < plays->row_count; i++) {
        const ActivityRow *r = &plays->rows[i];
        if (week != AW_ALL && aw_week(days[i], today) != week)
            continue;
        activityStats_add(&counts[r->entry], r->play_time, r->resumed, r->created_at == 0);
        if (r->play_time <= 0)
            continue;
        keys[r->entry].seconds += r->play_time;
        keys[r->entry].last_row = r->rowid;
        if (!of_console(r->entry))
            continue;
        total += r->play_time;
        if (week != AW_ALL)
            bars[aw_place(days[i], today)] += r->play_time;
        else if (days[i] != AW_NO_DAY && days[i] <= today && month - aw_month(days[i]) < BARS)
            bars[BARS - 1 - (month - aw_month(days[i]))] += r->play_time;
    }
    for (int i = 0; i < plays->count; i++)
        activityStats_end(&counts[i]);
    if (week != AW_ALL)
        before = week_time(week + 1);
    listed = activityView_build(keys, plays->count, order, console_at < 0 ? NULL : consoles[console_at], list);
    at = at < listed ? at : listed ? listed - 1 : 0;
}

// The games from the database. False without memory.
static bool read_plays(void)
{
    char was[ACTIVITY_CONSOLE_LEN] = "";
    if (console_at >= 0)
        strcpy(was, consoles[console_at]);
    free_play_activities(plays);
    free(keys);
    free(counts);
    free(list);
    free(days);
    keys = NULL, counts = NULL, list = NULL, days = NULL;
    plays = play_activity_find_all();
    if (!plays)
        return false;
    keys = calloc(plays->count + 1, sizeof(*keys));
    counts = calloc(plays->count + 1, sizeof(*counts));
    list = calloc(plays->count + 1, sizeof(*list));
    days = calloc(plays->row_count + 1, sizeof(*days));
    if (!keys || !counts || !list || !days)
        return false;
    int newest = AW_NO_DAY;
    for (int i = 0; i < plays->count; i++)
        keys[i].file_path = plays->play_activity[i]->rom->file_path;
    for (int i = 0; i < plays->row_count; i++) {
        days[i] = aw_day(plays->rows[i].created_at);
        newest = days[i] > newest ? days[i] : newest;
    }
    today = aw_today(time(NULL), newest);
    oldest = AW_NO_DAY; // no play has a day: there are no weeks
    for (int i = 0; i < plays->row_count; i++)
        if (days[i] != AW_NO_DAY && days[i] <= today && (oldest == AW_NO_DAY || days[i] < oldest))
            oldest = days[i];
    memset(labels, 0, sizeof(labels));
    console_count = activityView_consoles(keys, plays->count, consoles, MAX_CONSOLES);
    console_at = -1; // the same as before, or all when it has no games left
    for (int i = 0; i < console_count && was[0]; i++)
        if (strcasecmp(consoles[i], was) == 0)
            console_at = i;
    return true;
}

// The next week with plays: d 1 before it, -1 after it. After this week
// comes the whole time. false: there is no other.
static bool go_week(int d)
{
    if (week == AW_ALL) {
        if (d < 0 || oldest == AW_NO_DAY)
            return false;
        week = 0;
    }
    else {
        const int last = aw_week(oldest, today);
        int w = week + d;
        while (w > 0 && w <= last && week_time(w) == 0)
            w += d;
        if (w > last)
            return false;
        week = w; // below 0: AW_ALL
    }
    at = first = 0;
    update();
    return true;
}

// ---- The first page ----

static void draw_bars(void)
{
    char t[2] = "";
    int most = 1;
    for (int i = 0; i < BARS; i++)
        most = bars[i] > most ? bars[i] : most;
    for (int i = 0; i < BARS; i++) {
        const int x = 306 + i * 43;
        const bool now = i == BARS - 1 && week <= 0;
        cui_rrect(c, x, 92, 26, 100, 7, CUI_TRACK);
        if (bars[i] > 0)
            cui_rrect(c, x, 192 - fmaxf(14, 100.0f * bars[i] / most), 26, fmaxf(14, 100.0f * bars[i] / most), 7, now ? CUI_ACCENT_LIGHT : CUI_ACCENT);
        if (today == AW_NO_DAY)
            continue;
        t[0] = week == AW_ALL ? aw_month_letter(aw_month(today) - BARS + 1 + i) : aw_letter(today - week * 7 - BARS + 1 + i);
        cui_text(c, x + 13, 208, t, 16, now ? CUI_WHITE : CUI_GREY, CUI_CENTER);
    }
}

static void draw_list_row(int i, int y)
{
    const PlayActivity *g = game(i);
    const bool sel = i == at;
    const int seconds = keys[list[i]].seconds;
    int most = 1;
    char s[STR_MAX], t[STR_MAX], folder[ACTIVITY_CONSOLE_LEN], label[64];
    for (int k = 0; k < listed; k++)
        most = keys[list[k]].seconds > most ? keys[list[k]].seconds : most;
    if (sel)
        cui_rrect(c, 24, y, 592, 45, 10, CUI_ACCENT);
    cui_text(c, 600, y + 23, aw_time(seconds, t, sizeof(t)), 20, CUI_WHITE, CUI_RIGHT);
    game_name(g, s);
    cui_text(c, 42, y + 14, fit(s, 20, 330, t, sizeof(t)), 20, CUI_WHITE, CUI_LEFT);
    activityView_console(g->rom->file_path, folder);
    fit(console_label(folder), 16, 130, label, sizeof(label));
    activityView_details(s, sizeof(s), label, counts[list[i]].plays);
    cui_text(c, 42, y + 34, s, 16, sel ? CUI_WHITE : CUI_GREY, CUI_LEFT);
    cui_rrect(c, 384, y + 18, 116, 9, 4.5f, sel ? cui_mix(CUI_ACCENT, CUI_BG, 0.35f) : CUI_TRACK);
    cui_rrect(c, 384, y + 18, fmaxf(9, 116.0f * seconds / most), 9, 4.5f, sel ? CUI_WHITE : CUI_ACCENT);
}

static void draw_first(void)
{
    char s[80], t[32];
    draw_head();
    cui_rrect(c, 20, 72, 600, 150, 14, CUI_PANEL);
    cui_text(c, 40, 98, aw_title(week, today, s, sizeof(s)), 18, CUI_GREY, CUI_LEFT);
    cui_text(c, 40, 132, aw_time(total, s, sizeof(s)), 34, CUI_WHITE, CUI_LEFT);
    if (week == AW_ALL) {
        snprintf(s, sizeof(s), "%d %s", listed, listed == 1 ? "game" : "games");
        cui_text(c, 40, 168, s, 17, CUI_GREY, CUI_LEFT);
        if (oldest != AW_NO_DAY) {
            const time_t from = (time_t)oldest * 86400;
            struct tm d;
            gmtime_r(&from, &d);
            strftime(s, sizeof(s), "Since %b %Y", &d);
            cui_text(c, 40, 196, s, 17, CUI_GREY, CUI_LEFT);
        }
    }
    else {
        snprintf(s, sizeof(s), "%s a day", aw_time(total / 7, t, sizeof(t)));
        cui_text(c, 40, 168, s, 17, CUI_GREY, CUI_LEFT);
        const bool more = aw_change(total, before, week == 0, s, sizeof(s));
        cui_text(c, 40, 196, fit(s, 17, 252, t, sizeof(t)), 17, more ? CUI_GOOD : CUI_GREY, CUI_LEFT);
    }
    draw_bars();

    cui_rrect(c, 20, 234, 600, 188, 14, CUI_PANEL);
    if (!listed) {
        const bool none = plays->count == 0;
        cui_text(c, 320, 312, none ? "No games played yet" : week == 0 ? "Nothing played this week" : "No game played for a minute", 22, CUI_WHITE, CUI_CENTER);
        cui_text(c, 320, 346, none ? "They are here once played for a minute" : "L and R go to the other weeks", 17, CUI_GREY, CUI_CENTER);
    }
    scroll_to(at, &first, SHOWN, listed);
    for (int i = 0; i < SHOWN && first + i < listed; i++)
        draw_list_row(first + i, 238 + i * 45);
    draw_scroll(first, SHOWN, listed, 240, 176);
    if (!plays->count)
        FOOT("B", "Exit");
    else if (!listed)
        FOOT("L/R", "Week", "X", "Actions", "B", "Exit");
    else if (oldest == AW_NO_DAY)
        FOOT("A", "Game", "Y", order == ACTIVITY_MOST_PLAYED ? "Recent" : "By time", "X", "Actions", "B", "Exit");
    else
        FOOT("A", "Game", "L/R", "Week", "Y", order == ACTIVITY_MOST_PLAYED ? "Recent" : "By time", "X", "Actions", "B", "Exit");
}

// ---- The page of a game ----

static void draw_picture(const char *path)
{
    enum { RADIUS = 8 };
    static uint32_t px[PICTURE * PICTURE];
    static int w, h;
    static char of[STR_MAX];
    if (!path || !is_file(path))
        path = ACTIVITY_NO_PICTURE;
    if (strcmp(of, path) != 0) {
        const char *why;
        int pw, ph;
        snprintf(of, sizeof(of), "%s", path);
        w = h = 0;
        unsigned char *p = picture_read(path, CUI_PANEL, &pw, &ph, &why);
        if (p) {
            picture_size(pw, ph, PICTURE, PICTURE, &w, &h);
            picture_scale(p, pw, ph, px, PICTURE, w, h);
            stbi_image_free(p);
        }
    }
    if (!w)
        return;
    uint32_t corners[4 * RADIUS * RADIUS], *to = page + (72 + (236 - h) / 2) * W + 16 + (236 - w) / 2;
    const bool round = w >= 2 * RADIUS && h >= 2 * RADIUS;
    if (round)
        roundAA_saveCorners(to, W, w, h, RADIUS, corners);
    for (int y = 0; y < h; y++)
        memcpy(to + y * W, px + y * PICTURE, w * 4);
    if (round)
        roundAA_putCornersBack(to, W, w, h, RADIUS, corners);
}

static void draw_number(int column, int row, const char *name, const char *value)
{
    const int x = 272 + column * 178, y = 176 + row * 58;
    cui_text(c, x, y, name, CUI_LABEL_SIZE, CUI_GREY, CUI_LEFT);
    cui_text(c, x, y + 25, value, 24, CUI_WHITE, CUI_LEFT);
}

static const char *length(int seconds, char *out)
{
    if (seconds > 0)
        str_serializeTime(out, seconds);
    else
        strcpy(out, "-");
    return out;
}

/* The picture, its numbers and its last plays as bars, all the time it was
 * played. No dates: a console without a clock of its own starts from an old
 * time, and would show the wrong ones. */
static void draw_game(void)
{
    const PlayActivity *g = game(at);
    const ActivityStats *s = &g->stats;
    char v[STR_MAX], name[STR_MAX], folder[ACTIVITY_CONSOLE_LEN], lines[2][128];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    snprintf(v, sizeof(v), "%d of %d", at + 1, listed);
    cui_header(c, "chart", "Activity Tracker", v, cui_batteryLevel());
    cui_rrect(c, 16, 72, 236, 236, 12, CUI_PANEL);
    draw_picture(g->rom->image_path);

    game_name(g, name);
    clean(name, 0, v, sizeof(v));
    const int n = cui_wrap(v, 24, 352, lines, 2);
    for (int i = 0; i < n; i++)
        cui_text(c, 272, (n == 1 ? 98 : 86) + i * 28, lines[i], 24, CUI_WHITE, CUI_LEFT);
    activityView_console(g->rom->file_path, folder);
    cui_text(c, 272, 142, fit(console_label(folder), CUI_DETAIL_SIZE, 352, v, sizeof(v)), CUI_DETAIL_SIZE, CUI_ACCENT_LIGHT, CUI_LEFT);

    draw_number(0, 0, "TOTAL TIME", length(g->play_time_total, v));
    const double share = plays->play_time_total > 0 ? 100.0 * g->play_time_total / plays->play_time_total : 0;
    if (share < 1)
        strcpy(v, "under 1%");
    else
        snprintf(v, sizeof(v), "%.0f%%", share);
    draw_number(1, 0, "OF ALL PLAY TIME", v);
    snprintf(v, sizeof(v), s->plays > 0 ? "%d" : "-", s->plays);
    draw_number(0, 1, "PLAYS", v);
    draw_number(1, 1, "AVERAGE PLAY", length(s->plays > 0 ? g->play_time_average : 0, v));
    draw_number(0, 2, "LONGEST PLAY", length(s->longest, v));
    draw_number(1, 2, "LAST PLAY", length(s->last, v));

    // the last plays, the newest on the right, as tall as they were long
    cui_rrect(c, 16, 352, 608, 66, 12, CUI_PANEL);
    cui_text(c, 32, 376, "LAST PLAYS", CUI_LABEL_SIZE, CUI_GREY, CUI_LEFT);
    int most = 1;
    for (int i = 0; i < s->recent_count; i++)
        most = s->recent[i] > most ? s->recent[i] : most;
    if (s->recent_count)
        snprintf(name, sizeof(name), "up to %s", length(most, v));
    else
        strcpy(name, "None over a minute");
    cui_text(c, 32, 398, name, CUI_DETAIL_SIZE, s->recent_count ? CUI_WHITE : CUI_GREY, CUI_LEFT);
    for (int i = 0; i < s->recent_count; i++) {
        const float h = fmaxf(6, 46.0f * s->recent[i] / most);
        cui_rrect(c, 608 - (s->recent_count - i) * 34, 410 - h, 26, h, 3, i == s->recent_count - 1 ? CUI_ACCENT : CUI_TRACK);
    }
    if (listed > 1)
        FOOT("L/R", "Game", "Y", raw_names ? "Clean names" : "File names", "X", "Remove", "B", "Back");
    else
        FOOT("Y", raw_names ? "Clean names" : "File names", "X", "Remove", "B", "Back");
}

// ---- What can be done ----

// true: it is no longer in the list
static bool remove_game(void)
{
    char name[STR_MAX], title[STR_MAX], s[STR_MAX];
    game_name(game(at), name);
    snprintf(title, sizeof(title), "Remove %.200s?", fit(name, 24, 360, s, 200));
    if (!ask(title, "Play time is kept. Tweaks > System > Tools brings it back.", "Remove"))
        return false;
    play_activity_hide(game(at)->rom->id);
    if (read_plays())
        update();
    else
        quit = 1;
    return true;
}

static void choose_console(void)
{
    static Choice l[MAX_CONSOLES + 1];
    l[0] = (Choice){.label = "All"};
    for (int i = 0; i < console_count; i++)
        l[i + 1] = (Choice){.label = console_label(consoles[i])};
    const int a = menu("Console", NULL, l, console_count + 1, console_at + 1);
    if (a < 0)
        return;
    console_at = a - 1;
    at = first = 0;
    update();
}

static void actions(void)
{
    char name[STR_MAX] = "Activity Tracker", of[64] = "All";
    if (console_at >= 0)
        fit(console_label(consoles[console_at]), 17, 170, of, sizeof(of));
    if (listed)
        game_name(game(at), name);
    const Choice l[] = {{.label = "Console", .right = of, .off = console_count < 2}, {.label = "Names", .right = raw_names ? "Of the files" : "Clean"}, {.label = "Remove from the list", .off = !listed, .bad = true}};
    const int a = menu(name, NULL, l, 3, 0);
    if (a == 0)
        choose_console();
    else if (a == 1)
        raw_names = !raw_names;
    else if (a == 2)
        remove_game();
}

static void game_page(void)
{
    while (!quit && listed) {
        draw_game();
        show();
        const SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_A)
            break;
        if (k == SW_BTN_MENU)
            quit = 1;
        else if (k == SW_BTN_Y)
            raw_names = !raw_names;
        else if (k == SW_BTN_X) {
            if (remove_game())
                break;
        }
        else if (k == SW_BTN_DOWN || k == SW_BTN_RIGHT || k == SW_BTN_R1)
            at = (at + 1) % listed;
        else if (k == SW_BTN_UP || k == SW_BTN_LEFT || k == SW_BTN_L1)
            at = (at + listed - 1) % listed;
    }
}

int main(void)
{
    log_setName("playActivityUI");
    if (!app_open())
        return EXIT_FAILURE;
    if (!read_plays()) {
        SDL_Quit();
        return EXIT_FAILURE;
    }
    week = oldest == AW_NO_DAY || week_time(0) < ACTIVITY_SHOWN_S ? AW_ALL : 0;
    update();
    while (!quit) {
        draw_first();
        show();
        const SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (!plays->count)
            continue;
        if (k == SW_BTN_L1 || k == SW_BTN_R1)
            go_week(k == SW_BTN_L1 ? 1 : -1);
        else if (k == SW_BTN_A && listed)
            game_page();
        else if (k == SW_BTN_X)
            actions();
        else if (k == SW_BTN_Y && listed) {
            order = order == ACTIVITY_MOST_PLAYED ? ACTIVITY_LAST_PLAYED : ACTIVITY_MOST_PLAYED;
            at = first = 0;
            update();
        }
        else
            move(k, &at, listed, SHOWN);
    }
    free_play_activities(plays);
    free(keys);
    free(counts);
    free(list);
    free(days);
    SDL_Quit();
    return EXIT_SUCCESS;
}
