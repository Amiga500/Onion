// Guest Mode, made for RedOnion: who is playing, and the change between the
// main profile and the Guest. The change itself, and what puts it right after
// a power cut, is in script/profile_switch.sh.
#define _GNU_SOURCE
#include <stdlib.h>
#include <sys/wait.h>

#include "theme/render/canvas_app.h"

#include "profiles.h"

static Profile who[2];
static int at;

#define SWITCH "sh \"$SDCARD_ROOT/.tmp_update/script/profile_switch.sh\" "
#define COPY "SAVES_DIR=\"$SDCARD_ROOT/Saves\" sh \"$SDCARD_ROOT/.tmp_update/script/guest_copy_settings.sh\""

static void draw_face(int x, int y, int r, uint32_t bg, uint32_t fg)
{
    cui_disc(c, x, y, r, bg);
    cui_disc(c, x, y - r * 0.22f, r * 0.34f, fg);
    cui_rrect(c, x - r * 0.55f, y + r * 0.22f, r * 1.1f, r * 0.5f, r * 0.25f, fg);
}

static void draw_head(void)
{
    const uint32_t soft = cui_mix(CUI_WHITE, CUI_ACCENT, 0.3f);
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, "archive", "Guest Mode", NULL, cui_batteryLevel());
    cui_rrect(c, 16, 14, 32, 32, 8, CUI_ACCENT);
    cui_disc(c, 27, 25, 5, CUI_WHITE);
    cui_rrect(c, 20, 32, 14, 8, 4, CUI_WHITE);
    cui_disc(c, 38, 27, 4, soft);
    cui_rrect(c, 36, 33, 9, 6, 3, soft);
}

static void draw_card(int i)
{
    const Profile *p = &who[i];
    const bool sel = i == at;
    const int x = i ? 330 : 20, mid = x + 145;
    const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
    char s[160], t[160];
    cui_rrect(c, x, 112, 290, 300, 18, sel ? CUI_ACCENT : CUI_PANEL);
    draw_face(mid, 182, 44, sel ? CUI_WHITE : cui_mix(CUI_PANEL, CUI_WHITE, 0.16f), sel ? CUI_ACCENT : CUI_WHITE);
    cui_text(c, mid, 252, fit(p->name, 28, 260, s, sizeof(s)), 28, CUI_WHITE, CUI_CENTER);
    if (!p->there) {
        cui_text(c, mid, 342, "Not there yet", 17, soft, CUI_CENTER);
        return;
    }
    if (p->playing) {
        int w = cui_text_width("Playing now", 16) + 28;
        cui_rrect(c, mid - w / 2, 274, w, 28, 14, sel ? cui_mix(CUI_ACCENT, CUI_BG, 0.45f) : cui_mix(CUI_PANEL, CUI_ACCENT, 0.6f));
        cui_text(c, mid, 288, "Playing now", 16, CUI_WHITE, CUI_CENTER);
    }
    snprintf(s, sizeof(s), p->saves == 1 ? "%d save" : "%d saves", p->saves);
    cui_text(c, mid, 328, s, 17, soft, CUI_CENTER);
    snprintf(s, sizeof(s), p->favorites == 1 ? "%d favorite" : "%d favorites", p->favorites);
    cui_text(c, mid, 356, s, 17, soft, CUI_CENTER);
    if (p->theme[0]) {
        snprintf(t, sizeof(t), "Theme: %s", p->theme);
        cui_text(c, mid, 384, fit(t, 17, 262, s, sizeof(s)), 17, soft, CUI_CENTER);
    }
}

static void draw_page(void)
{
    char s[96];
    draw_head();
    cui_text(c, 20, 88, "Who is playing?", 22, CUI_WHITE, CUI_LEFT);
    draw_card(0);
    draw_card(1);
    snprintf(s, sizeof(s), "Play as %s", who[at].name);
    if (who[at].playing)
        FOOT("X", "Actions", "B", "Exit");
    else if (who[at].there)
        FOOT("A", s, "X", "Actions", "B", "Exit");
    else
        FOOT("A", "Make one", "B", "Exit");
}

static void read_all(void)
{
    pr_read(0, &who[0]);
    pr_read(1, &who[1]);
}

// ---- The change ----

static void draw_progress(const char *title, const char *step, int percent)
{
    char s[200];
    memcpy(page, under, sizeof(page));
    cui_rect(c, 0, FOOT_Y, W, H - FOOT_Y, CUI_HEAD);
    cui_rrect(c, 70, 166, 500, 150, 16, CUI_PANEL);
    cui_text(c, 96, 202, fit(title, 24, 448, s, sizeof(s)), 24, CUI_WHITE, CUI_LEFT);
    cui_progress(c, 96, 232, 448, 12, percent / 100.f);
    cui_text(c, 96, 280, step, 18, CUI_GREY, CUI_LEFT);
    show();
}

// The script's "PERCENT step" lines on the screen. Its exit status, or -1
static int run(const char *title, const char *command)
{
    char line[200], step[200];
    int percent = 0;
    dim();
    draw_progress(title, "", 0);
    FILE *f = popen(command, "r");
    if (!f)
        return -1;
    while (fgets(line, sizeof(line), f))
        if (sscanf(line, "%d %199[^\n]", &percent, step) == 2 && percent >= 0 && percent <= 100)
            draw_progress(title, step, percent);
    int status = pclose(f);
    return status != -1 && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// true: changed, back to the menu
static bool change(int to)
{
    char s[300], title[96];
    snprintf(title, sizeof(title), "Play as %s?", who[to].name);
    snprintf(s, sizeof(s), "%s keeps its saves, favorites, recent games and theme, and finds them again on the way back.", who[!to].name);
    if (!ask(title, s, "Play"))
        return false;
    draw_page();
    snprintf(title, sizeof(title), "Changing to %s", who[to].name);
    int status = run(title, to ? SWITCH "to Guest" : SWITCH "to Main");
    if (status == 0)
        return true;
    read_all();
    draw_page();
    if (status == 3) {
        tell("Changed", "Some of the lists could not be put back: the card may be full. They are kept in the profile.");
        return true;
    }
    tell("Not changed", status == 1 ? "The other profile is not on the card. Nothing was changed." : "The card may be full. Nothing was changed.");
    return false;
}

static void make_guest(bool again)
{
    char title[96];
    if (!ask(again ? "Start from new?" : "Make a Guest?",
             again ? "The Guest starts without saves and favorites. The old ones are kept on the card, in the folder Saves."
                   : "The Guest has its own saves, favorites, recent games and theme. The settings of the games are copied from the main profile.",
             again ? "Start" : "Make"))
        return;
    draw_page();
    snprintf(title, sizeof(title), "A new %s", who[1].name);
    int status = run(title, SWITCH "new");
    read_all();
    draw_page();
    if (status != 0)
        tell("Not done", "The card may be full. Nothing was changed.");
}

// ---- Actions ----

static const char *good_name(const char *s)
{
    return s[0] == ' ' ? "It cannot start with a space" : NULL;
}

static void change_name(int i)
{
    char s[PR_NAME];
    snprintf(s, sizeof(s), "%s", who[i].name);
    if (!keyboard("New name", s, sizeof(s), strlen(s), good_name))
        return;
    bool ok = pr_write_name(i, s);
    read_all();
    draw_page();
    if (!ok)
        tell("Not changed", "The name could not be written: the card may be full.");
}

static void actions(void)
{
    char flag[PR_PATH];
    int row = 0;
    pr_path(flag, ".tmp_update/config/.guestFollowsMain");
    if (at == 0) {
        const Choice l[] = {{.label = "Change the name", .right = who[0].name}};
        if (menu(who[0].name, NULL, l, 1, 0) == 0)
            change_name(0);
        return;
    }
    while (who[1].there && !quit) {
        bool follows = access(flag, F_OK) == 0;
        const Choice l[] = {{.label = "Same settings as Main", .right = follows ? "On" : "Off"},
                            {.label = "Copy the settings now"},
                            {.label = "Change the name", .right = who[1].name},
                            {.label = "Start from new", .right = who[1].playing ? "Main only" : NULL, .off = who[1].playing, .bad = true}};
        draw_page();
        row = menu(who[1].name, NULL, l, 4, row);
        draw_page();
        if (row == 0) {
            FILE *f = follows ? NULL : fopen(flag, "w");
            bool ok = follows ? unlink(flag) == 0 : f && fclose(f) == 0;
            if (!ok)
                tell("Not changed", "The card may be full.");
            continue;
        }
        if (row == 1 && ask("Copy the settings?", "The settings of the games of the main profile take the place of the Guest's. Saves stay as they are.", "Copy")) {
            draw_page();
            int status = run("Copying the settings", COPY);
            draw_page();
            if (status == 0)
                tell("Copied", "The Guest has the main profile's settings.");
            else
                tell("Not copied", status == 3 ? "The main profile has no settings of its own." : "The card may be full. The Guest's settings are as they were.");
        }
        if (row == 2)
            change_name(1);
        if (row == 3)
            make_guest(true);
        return;
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) // the tests, on a folder of the PC
        pr_root = argv[1];
    setenv("SDCARD_ROOT", pr_root, 1);
    if (!app_open())
        return 1;
    // Left half way by a power cut, and not put right at the start
    if (pr_cut_short() && system(SWITCH "repair > /dev/null") == -1)
        fprintf(stderr, "Guest Mode: no repair\n");
    read_all();
    at = who[0].playing; // on the other one: A is the change
    while (!quit) {
        draw_page();
        show();
        SDLKey k = wait_key(-1);
        if (k == SW_BTN_LEFT || k == SW_BTN_RIGHT || k == SW_BTN_L1 || k == SW_BTN_R1)
            at = !at;
        else if (k == SW_BTN_X && who[at].there)
            actions();
        else if (k == SW_BTN_A && !who[at].there && at)
            make_guest(false);
        else if (k == SW_BTN_A && who[at].there && !who[at].playing) {
            if (change(at))
                break;
        }
        else if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
    }
    SDL_Quit();
    return 0;
}
