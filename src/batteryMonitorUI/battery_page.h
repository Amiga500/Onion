#ifndef BATTERY_PAGE_H__
#define BATTERY_PAGE_H__

// Battery Monitor's two pages, in the look of the other apps: the chart with
// its four boxes, and the battery's settings (SELECT). Part of
// batteryMonitorUI.c, whose figures they show; the confirmations and the
// battery test are drawn there, over them.

#include "theme/render/canvas_ui.h"

#include "battery_chart.h"

static uint32_t page_px[CUI_W * CUI_H];
static CuiCanvas page_canvas = {page_px, CUI_W}, *const pc = &page_canvas;

static void page_foot(const char *const *h)
{
    int x = 20;
    cui_rect(pc, 0, 432, CUI_W, CUI_H - 432, CUI_HEAD);
    for (; *h; h += 2)
        x += cui_hint(pc, x, 456, h[0], h[1], 20);
}
#define PAGE_FOOT(...) page_foot((const char *const[]){__VA_ARGS__, NULL})

// To the app's surface, which the dialogs are drawn on
static void page_done(void)
{
    SDL_Surface *s = SDL_CreateRGBSurfaceFrom(page_px, CUI_W, CUI_H, 32, CUI_W * 4, 0xFF0000, 0xFF00, 0xFF, 0);
    if (s) {
        SDL_BlitSurface(s, NULL, screen, NULL);
        SDL_FreeSurface(s);
    }
}

// Straight to the screen, turned as SDL's copy to it does: the page with no
// dialog over it
static bool page_shown(void)
{
    if (SDL_MUSTLOCK(video) && SDL_LockSurface(video) != 0)
        return false;
    for (int y = 0; y < CUI_H; y++) {
        const uint32_t *from = page_px + (CUI_H - 1 - y) * CUI_W;
        uint32_t *to = (uint32_t *)((uint8_t *)video->pixels + y * video->pitch);
        for (int x = 0; x < CUI_W; x++)
            to[x] = from[CUI_W - 1 - x];
    }
    if (SDL_MUSTLOCK(video))
        SDL_UnlockSurface(video);
    SDL_Flip(video);
    return true;
}

// ---- The chart ----

#define CHART_X 76
#define CHART_W 528
#define CHART_Y 118
#define CHART_H 156

static bool accent_is_green(void)
{
    const int r = ACCENT_R(ACCENT_MAIN), g = ACCENT_G(ACCENT_MAIN), b = ACCENT_B(ACCENT_MAIN);
    return g > r * 5 / 4 && g > b * 5 / 4;
}

static void draw_chart(const session_mark *sel)
{
    static float raw[CHART_W], val[CHART_W];
    static unsigned char kind[CHART_W];
    static bool chosen[CHART_W];
    // With a green accent the charges are amber, not to be taken for the rest
    const uint32_t charge = accent_is_green() ? CUI_WARN : CUI_GOOD, use = CUI_ACCENT_LIGHT;
    const int level = zoom_to_level(current_zoom), hours = 4 * level;
    const int units = GRAPH_VIEW_UNITS * level;
    const int now = now_index();
    char s[160];

    for (int x = 0; x < CHART_W; x++) {
        const int i = current_index + x * units / CHART_W;
        const graph_spot *g = i >= 0 && i < graph_max_size ? &graphic[i] : NULL;
        kind[x] = !g || g->pixel_height < GRAPH_DISPLAY_START_Y ? BC_NONE : g->is_estimated ? BC_LEFT : g->is_charging ? BC_CHARGE : BC_USE;
        raw[x] = kind[x] ? (g->pixel_height - GRAPH_DISPLAY_START_Y) * (float)CHART_H / GRAPH_DISPLAY_SIZE_Y : 0;
        chosen[x] = !sel || (kind[x] && kind[x] != BC_LEFT && g->is_charging == sel->is_charge && i >= sel->start_index && i <= sel->end_index);
    }
    bc_smooth(raw, kind, val, CHART_W, 6);

    cui_rrect(pc, 20, 72, 600, 232, 14, CUI_PANEL);
    for (int i = 0; i <= 4; i++) {
        const int y = CHART_Y + i * CHART_H / 4;
        cui_rect(pc, CHART_X, y, CHART_W, 1, CUI_TRACK);
        snprintf(s, sizeof(s), "%d", 100 - i * 25);
        cui_text(pc, 66, y, s, 16, CUI_GREY, CUI_RIGHT);
    }
    // The hours from now
    const float px_hour = CHART_W * 3600.0f * GRAPH_DISPLAY_SIZE_X / GRAPH_DISPLAY_DURATION / units;
    const float now_x = CHART_X + (now - current_index) * (float)CHART_W / units;
    const int step = hours / 4;
    for (int h = -400 * step; h <= 24 * step; h += step) {
        const float x = now_x + h * px_hour;
        if (x < CHART_X - 1 || x > CHART_X + CHART_W + 1)
            continue;
        snprintf(s, sizeof(s), h ? "%+d h" : "Now", h);
        cui_rect(pc, (int)x, CHART_Y, 1, CHART_H, CUI_TRACK);
        const int half = cui_text_width(s, 16) / 2, cx = (int)x + half > 608 ? 608 - half : (int)x;
        cui_text(pc, cx, CHART_Y + CHART_H + 16, s, 16, h ? CUI_GREY : CUI_WHITE, CUI_CENTER);
    }
    // Line by line: along one the colour changes only at the grid and where
    // the charging starts or ends, so it is worked out a few times, not 60,000
    for (int y = 0; y < CHART_H; y++) {
        uint32_t *px = page_px + (CHART_Y + y) * CUI_W + CHART_X, from = 0, to = 0;
        const float a = 0.10f + 0.42f * (CHART_H - y) / CHART_H;
        int last = -1;
        for (int x = 0; x < CHART_W; x++) {
            if (y < CHART_H - (int)val[x] || kind[x] == BC_NONE || kind[x] == BC_LEFT)
                continue;
            const int what = kind[x] * 2 + chosen[x];
            if (what != last || px[x] != from) {
                last = what;
                from = px[x];
                to = cui_mix(from, kind[x] == BC_CHARGE ? charge : use, (chosen[x] ? 1.0f : 0.35f) * a);
            }
            px[x] = to;
        }
    }
    for (int x = 1; x < CHART_W; x++) {
        if (!kind[x] || !kind[x - 1] || (kind[x] != kind[x - 1] && (kind[x] == BC_LEFT || kind[x - 1] == BC_LEFT)))
            continue;
        if (kind[x] == BC_LEFT && x % 14 > 7) // dashes: not measured
            continue;
        uint32_t color = kind[x] == BC_CHARGE ? charge : use;
        if (!chosen[x])
            color = cui_mix(color, CUI_PANEL, 0.6f);
        cui_line(pc, CHART_X + x - 1, CHART_Y + CHART_H - val[x - 1], CHART_X + x, CHART_Y + CHART_H - val[x], 2.4f, color);
    }

    if (sel) {
        BcSession b = {.charge = sel->is_charge, .now = sel->is_current, .from = sel->start_level, .to = !sel->is_charge && sel->after_level >= 0 ? sel->after_level : sel->end_level, .length = sel->length - sel->tail, .tail = sel->tail, .tail_level = sel->end_level};
        // batmon counts awake time only; with clock times a charge is timed
        // on the clock, so charging while asleep counts too
        if (sel->has_times && sel->is_charge) {
            const bool tail = sel->tail > 0 && sel->tail_time >= sel->start_time && sel->tail_time <= sel->end_time;
            b.length = (int)((tail ? sel->tail_time : sel->end_time) - sel->start_time);
            b.tail = tail ? (int)(sel->end_time - sel->tail_time) : 0;
        }
        if (b.tail < SESSION_MARK_MIN_LENGTH)
            b.tail = 0;
        if (sel->is_charge && !sel->has_times) {
            b.off_from = sel->off_from;
            b.off_to = sel->off_to;
        }
        // From the log a sleep and a console switched off look the same, but
        // the clock mostly stops while it is off
        if (!sel->is_charge && sel->sleep >= SLEEP_MIN_SHOWN) {
            b.sleep = (int)sel->sleep;
            b.drop = sel->sleep_drop;
        }
        char line[160];
        bc_say(&b, line, sizeof(line));
        const int size = cui_text_width(line, 18) <= 560 ? 18 : 16;
        cui_fit(line, size, 564, s, sizeof(s));
        cui_text(pc, 40, 94, s, size, sel->is_charge ? charge : cui_mix(CUI_ACCENT_LIGHT, CUI_WHITE, 0.5f), CUI_LEFT);
    }
    else {
        snprintf(s, sizeof(s), current_page || estimation_line_size > 0 ? "%d hours" : "Last %d hours", hours);
        cui_text(pc, 40, 94, s, 18, CUI_WHITE, CUI_LEFT);
        int x = 600 - cui_text(pc, 600, 94, "Charging", 17, CUI_GREY, CUI_RIGHT) - 14;
        cui_disc(pc, x, 94, 5, charge);
        x -= 24;
        x -= cui_text(pc, x, 94, "In use", 17, CUI_GREY, CUI_RIGHT) + 14;
        cui_disc(pc, x, 94, 5, use);
    }
}

static void draw_box(int i, const char *name, const char *value, uint32_t color, const char *more)
{
    const int x = 20 + i * 152;
    char s[60];
    cui_rrect(pc, x, 314, 144, 106, 14, CUI_PANEL);
    cui_text(pc, x + 16, 336, name, 17, CUI_GREY, CUI_LEFT);
    cui_text(pc, x + 16, 367, value[0] ? value : "-", 25, value[0] ? color : CUI_GREY, CUI_LEFT);
    cui_fit(more, 16, 116, s, sizeof(s));
    cui_text(pc, x + 16, 397, s, 16, CUI_GREY, CUI_LEFT);
}

// "4h10" as compute_graph() writes it -> "4 h 10"
static const char *spaced(const char *t, char *s, size_t room)
{
    const char *h = strchr(t, 'h');
    s[0] = 0;
    if (h)
        snprintf(s, room, "%.*s h %s", (int)(h - t), t, h + 1);
    return s;
}

static void draw_graph_page(void)
{
    const session_mark *sel = selected_session >= 0 && selected_session < session_mark_count ? &session_marks[selected_session] : NULL;
    const bool charging = session_mark_count > 0 && session_marks[0].is_current && session_marks[0].is_charge;
    char a[32], more[60];

    cui_rect(pc, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_header(pc, "battery", "Battery Monitor", NULL, cui_batteryLevel());
    draw_chart(sel);
    draw_box(0, "Now", current_percentage, CUI_WHITE, battery_voltage);
    // The use since the last charge: what one asks first, with what it cost
    more[0] = '\0';
    if (!charging && session_mark_count > 0) {
        const int used = session_marks[0].start_level - session_marks[0].end_level;
        if (used > 0 && used <= 100)
            snprintf(more, sizeof(more), "%d%% used", used);
    }
    draw_box(1, "Since charge", charging ? "" : spaced(session_duration, a, sizeof(a)), CUI_WHITE, charging ? "Charging" : more);
    draw_box(2, "Time left", charging ? "" : spaced(session_left, a, sizeof(a)), cui_mix(CUI_ACCENT_LIGHT, CUI_WHITE, 0.3f), charging || !session_left[0] ? "" : "At this pace");
    char best[24];
    snprintf(more, sizeof(more), "Best %s", spaced(session_best, best, sizeof(best)));
    draw_box(3, "Average", spaced(session_avg, a, sizeof(a)), CUI_WHITE, session_best[0] ? more : "");
    PAGE_FOOT("L/R", "Sessions", "L2/R2", "Zoom", "SELECT", "Battery", "B", "Exit");
}

// ---- The battery's settings ----

static void draw_pair(int x, int row, const char *name, const char *value, uint32_t color)
{
    const int y = 86 + row * 26;
    cui_text(pc, x + 16, y, name, 17, CUI_GREY, CUI_LEFT);
    cui_text(pc, x + 279, y, value, 17, color, CUI_RIGHT);
}

static void draw_setting(int i, const char *name, const char *note, uint32_t note_color, const char *value, bool unsaved)
{
    const int y = 234 + i * 32, cy = y + 16;
    const bool sel = axp_menu_selected == i;
    if (sel)
        cui_rrect(pc, 26, y + 1, 588, 30, 9, CUI_ACCENT);
    const int w = cui_text(pc, 40, cy, name, 19, CUI_WHITE, CUI_LEFT);
    if (note)
        cui_text(pc, 40 + w + 16, cy, note, 16, sel ? CUI_WHITE : note_color, CUI_LEFT);
    if (!value) {
        cui_chevron(pc, 596, cy, 1, sel ? CUI_WHITE : CUI_GREY);
        return;
    }
    const uint32_t color = unsaved ? sel ? CUI_WHITE : CUI_WARN : sel ? CUI_WHITE : CUI_GREY;
    cui_text(pc, sel ? 580 : 598, cy, value, 19, color, CUI_RIGHT);
    if (sel) {
        cui_chevron(pc, 596, cy, 1, CUI_WHITE);
        cui_chevron(pc, 580 - cui_text_width(value, 19) - 16, cy, -1, CUI_WHITE);
    }
}

static void draw_battery_page(void)
{
    const axp_telemetry_t *t = &axp_status;
    char s[64], note[64];
    cui_rect(pc, 0, 0, CUI_W, CUI_H, CUI_BG);
    cui_header(pc, "battery", "Battery", NULL, cui_batteryLevel());
    if (!t->available) {
        cui_rrect(pc, 20, 72, 600, 150, 14, CUI_PANEL);
        cui_text(pc, 44, 104, "No battery chip to read", 22, CUI_WHITE, CUI_LEFT);
        cui_text(pc, 44, 142, "These settings are for the Mini Plus and the Mini Flip,", 18, CUI_GREY, CUI_LEFT);
        cui_text(pc, 44, 168, "whose battery chip counts the charge.", 18, CUI_GREY, CUI_LEFT);
        cui_text(pc, 44, 194, "The chart and its times work on every model.", 18, CUI_GREY, CUI_LEFT);
        PAGE_FOOT("B", "Back");
        page_done();
        return;
    }

    cui_rrect(pc, 20, 70, 295, 136, 14, CUI_PANEL);
    cui_rrect(pc, 325, 70, 295, 136, 14, CUI_PANEL);
    const bool charging = t->is_charging && t->current_ma > 0;
    // Saved while it charged, the counter starts too high; the sync corrects it
    const bool over = t->cap_set && t->cc_mah > t->capacity_mah + 50;
    snprintf(s, sizeof(s), "%.2f V", t->voltage_mv / 1000.0);
    draw_pair(20, 0, "Voltage", s, CUI_WHITE);
    snprintf(s, sizeof(s), charging ? "+%d mA" : "%d mA", t->current_ma);
    draw_pair(20, 1, charging ? "Charging at" : "In use", s, charging ? CUI_GOOD : CUI_WHITE);
    snprintf(s, sizeof(s), t->pct_valid ? "%d%%" : "about %d%%", t->battery_pct);
    draw_pair(20, 2, "Level", s, CUI_WHITE);
    snprintf(s, sizeof(s), "%d mAh", t->cc_mah);
    draw_pair(20, 3, "Energy left", t->cap_set ? s : "Not set", !t->cap_set ? CUI_GREY : over ? CUI_WARN : CUI_WHITE);
    snprintf(s, sizeof(s), "%d mAh", t->capacity_mah);
    draw_pair(20, 4, "Capacity", t->cap_set ? s : "Not set", t->cap_set ? CUI_WHITE : CUI_GREY);

    snprintf(s, sizeof(s), "%d%%", t->ocv_pct);
    draw_pair(325, 0, "Level by voltage", s, CUI_WHITE);
    snprintf(s, sizeof(s), "%d%%", t->cc_pct);
    draw_pair(325, 1, "Level by counter", t->cc_valid ? s : "-", t->cc_valid ? CUI_WHITE : CUI_GREY);
    const bool gauge = t->gauge_en && t->cc_en;
    draw_pair(325, 2, "Fuel gauge", gauge ? "On" : "Off", gauge ? CUI_GOOD : CUI_WARN);
    draw_pair(325, 3, "Capacity learning", t->cal_en ? "On" : "Off", t->cal_en ? CUI_GOOD : CUI_GREY);
    draw_pair(325, 4, "Correction", t->cal_active ? "In progress" : "Idle", t->cal_active ? CUI_WARN : CUI_GREY);

    // What was done, or what to do next
    const char *say = "Settings";
    uint32_t color = CUI_GREY;
    if (axp_feedback_until > 0 && axp_feedback_msg[0]) {
        say = axp_feedback_msg;
        color = CUI_GOOD;
    }
    else if (!t->cap_set) {
        // Full is a finished charge, not 99% after unplugging: without a
        // capacity the level comes from the voltage and drops under load
        say = !t->is_charging && t->battery_pct >= 100 ? "The battery is full: save its capacity now" : "Charge to 100%, then save the capacity";
        color = CUI_WARN;
    }
    else if (over) {
        say = t->is_charging ? "The counter is too high: set it when the charge ends" : "The counter is too high: set it at 100%";
        color = CUI_WARN;
    }
    char fitted[96];
    cui_fit(say, 17, 580, fitted, sizeof(fitted));
    cui_text(pc, 30, 218, fitted, 17, color, CUI_LEFT);
    cui_rrect(pc, 20, 230, 600, 200, 14, CUI_PANEL);

    bool unsaved = !t->cap_set || axp_edit_capacity != t->capacity_mah;
    if (!t->cap_set)
        strcpy(note, "Not saved");
    else
        snprintf(note, sizeof(note), "Now %d mAh", t->capacity_mah);
    snprintf(s, sizeof(s), "%d mAh", axp_edit_capacity);
    draw_setting(AXP_MENU_CAPACITY, "Capacity", unsaved ? note : NULL, CUI_WARN, s, unsaved);

    unsaved = t->voff_code >= 0 && axp_edit_voff != t->voff_code;
    snprintf(note, sizeof(note), "Now %.1f V", voff_code_to_mv(t->voff_code) / 1000.0);
    snprintf(s, sizeof(s), "%.1f V", voff_code_to_mv(axp_edit_voff) / 1000.0);
    draw_setting(AXP_MENU_VOFF, "Turns off at", axp_edit_voff > AXP_VOFF_CODE_DEFAULT ? "Risky: early power-off" : unsaved ? note : NULL, CUI_WARN, s, unsaved);

    unsaved = t->chgv_code >= 0 && axp_edit_chgv != t->chgv_code;
    snprintf(note, sizeof(note), "Now %.2f V", chgv_code_to_mv(t->chgv_code) / 1000.0);
    snprintf(s, sizeof(s), "%s, %.2f V", chgv_code_to_label(axp_edit_chgv), chgv_code_to_mv(axp_edit_chgv) / 1000.0);
    draw_setting(AXP_MENU_CHGV, "Charge up to", unsaved ? note : NULL, CUI_WARN, s, unsaved);

    draw_setting(AXP_MENU_SYNC, "Set the counter to 100%", "With a full battery", CUI_GREY, NULL, false);
    draw_setting(AXP_MENU_CALIB, t->cal_en ? "Stop learning the capacity" : "Learn the capacity", NULL, CUI_GREY, NULL, false);
    draw_setting(AXP_MENU_BTEST, "Battery test", NULL, CUI_GREY, NULL, false);

    if (axp_menu_selected <= AXP_MENU_CHGV)
        PAGE_FOOT("A", "Save", "<  >", "Change", "B", "Back");
    else
        PAGE_FOOT("A", "Select", "B", "Back");
    page_done();
}

#endif // BATTERY_PAGE_H__
