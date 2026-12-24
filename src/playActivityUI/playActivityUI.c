#include "./playActivityUI.h"
#include "./activity_nav.h"
#include "./activity_view.h"
#include "theme/render/round_aa.h"

static bool quit = false;

static void sigHandler(int sig)
{
    signal_handler_quit(&quit, sig);
}

static SDL_Surface *video;
static SDL_Surface *screen;

static SDL_Surface *background;

static TTF_Font *font40;
static TTF_Font *font30;
static TTF_Font *fontCJKRomName25;
static TTF_Font *font18;

static PlayActivities *play_activities;

static SDL_Color color_white = {255, 255, 255};
// Ranking numbers. The default is Onion's purple; a theme can change it
// through res/accent.txt ("R G B"), which system_skin.sh swaps with the
// rest of the Activity Tracker artwork when the theme changes.
static SDL_Color color_accent = {136, 97, 252};
static SDL_Color color_grey = {117, 123, 156};
static SDL_Color color_lightgrey = {214, 223, 246};

static bool show_raw_names = false;
// The chosen game (activity_nav.h), whether its own page is open, and
// whether the question before removing it is shown
static int selected = 0;
static bool game_page = false;
static bool asking_remove = false;

// The games shown (activity_view.h): SELECT changes their order, L and R the
// console. shown[] are places in play_activities, which stays by play time.
#define MAX_CONSOLES 128
static ActivityOrder order = ACTIVITY_MOST_PLAYED;
static ActivityKey *keys = NULL;
static int *shown = NULL;
static int shown_count = 0;
static int shown_time = 0;
static char consoles[MAX_CONSOLES][ACTIVITY_CONSOLE_LEN];
static int console_count = 0;
static int console_at = -1; // -1: every console
static char console_label[STR_MAX] = "";

static void loadAccentColor(void)
{
    FILE *fp = fopen("./res/accent.txt", "r");
    if (fp == NULL)
        return;
    int r, g, b;
    if (fscanf(fp, "%d %d %d", &r, &g, &b) == 3 && r >= 0 && r <= 255 &&
        g >= 0 && g <= 255 && b >= 0 && b <= 255)
        color_accent = (SDL_Color){r, g, b};
    fclose(fp);
}

// Cache of the 4 ROM images shown on the current page. Reloading + rescaling
// 4 images on every page change is the most expensive part of renderPage().
static SDL_Surface *rom_image_cache[4] = {NULL, NULL, NULL, NULL};
static int rom_image_cache_page = -1;

// The picture on the game's own page
static SDL_Surface *page_image = NULL;
static int page_image_of = -1; // the game's id

static void clearRomImageCache(void)
{
    if (page_image != NULL)
        SDL_FreeSurface(page_image);
    page_image = NULL;
    page_image_of = -1;
    for (int i = 0; i < 4; i++) {
        if (rom_image_cache[i] != NULL) {
            SDL_FreeSurface(rom_image_cache[i]);
            rom_image_cache[i] = NULL;
        }
    }
    rom_image_cache_page = -1;
}

void init(void)
{
    signal(SIGINT, sigHandler);
    signal(SIGTERM, sigHandler);

    SDL_Init(SDL_INIT_VIDEO);
    SDL_ShowCursor(SDL_DISABLE);
    SDL_EnableKeyRepeat(300, 50);
    TTF_Init();

    video = SDL_SetVideoMode(640, 480, 32, SDL_HWSURFACE);
    screen = SDL_CreateRGBSurface(SDL_HWSURFACE, 640, 480, 32, 0, 0, 0, 0);

    background = IMG_Load("./res/background.png");
    loadAccentColor();

    font40 = TTF_OpenFont("/customer/app/Exo-2-Bold-Italic.ttf", 40);
    font30 = TTF_OpenFont("/customer/app/Exo-2-Bold-Italic.ttf", 30);
    fontCJKRomName25 = TTF_OpenFont("/customer/app/wqy-microhei.ttc", 25);
    font18 = TTF_OpenFont("/customer/app/wqy-microhei.ttc", 18);
}

void free_resources(void)
{
    clearRomImageCache();

    TTF_CloseFont(font40);
    TTF_CloseFont(font30);
    TTF_CloseFont(fontCJKRomName25);
    TTF_CloseFont(font18);

    TTF_Quit();

    SDL_FreeSurface(background);

    SDL_FreeSurface(screen);
    SDL_FreeSurface(video);
    SDL_Quit();

    free_play_activities(play_activities);
    free(keys);
    free(shown);
}

int _renderText(const char *text, TTF_Font *font, SDL_Color color, SDL_Rect *rect, bool right_align)
{
    int text_width = 0;
    SDL_Surface *textSurface = TTF_RenderUTF8_Blended(font, text, color);
    if (textSurface != NULL) {
        text_width = textSurface->w;
        if (right_align)
            SDL_BlitSurface(textSurface, NULL, screen, &(SDL_Rect){rect->x - textSurface->w, rect->y, rect->w, rect->h});
        else
            SDL_BlitSurface(textSurface, NULL, screen, rect);
        SDL_FreeSurface(textSurface);
    }
    return text_width;
}

int renderText(const char *text, TTF_Font *font, SDL_Color color, SDL_Rect *rect)
{
    return _renderText(text, font, color, rect, false);
}

int renderTextAlignRight(const char *text, TTF_Font *font, SDL_Color color, SDL_Rect *rect)
{
    return _renderText(text, font, color, rect, true);
}

SDL_Surface *loadRomImage(const char *image_path, int max_w, int max_h)
{
    SDL_Surface *img = IMG_Load(image_path != NULL && is_file(image_path) ? image_path : "/mnt/SDCARD/miyoo/app/skin/thumb-default.png");
    if (img == NULL)
        return NULL;
    if (img->w == 0 || img->h == 0) {
        SDL_FreeSurface(img);
        return NULL;
    }
    if (img->format->palette != NULL) {
        // SDL_SoftStretch copies indexes, and the copy has no palette
        SDL_Surface *rgba = SDL_DisplayFormatAlpha(img);
        SDL_FreeSurface(img);
        if (rgba == NULL)
            return NULL;
        img = rgba;
    }

    double sw = (double)max_w / img->w;
    double sh = (double)max_h / img->h;
    double s = MIN(sw, sh);

    SDL_PixelFormat *ft = img->format;
    SDL_Surface *dst = SDL_CreateRGBSurface(0, (int)(s * img->w), (int)(s * img->h), ft->BitsPerPixel, ft->Rmask, ft->Gmask, ft->Bmask, ft->Amask);
    if (dst == NULL) {
        SDL_FreeSurface(img);
        return NULL;
    }

    SDL_Rect src_rect = {0, 0, img->w, img->h};
    SDL_Rect dst_rect = {0, 0, dst->w, dst->h};
    SDL_SoftStretch(img, &src_rect, dst, &dst_rect);

    SDL_FreeSurface(img);

    return dst;
}

/* New UI: drawn with the shared canvas look. Header with the chart icon
 * and the total play time as a chip; 4 games per page, each a row with its
 * rank, picture, name, details and total time; footer with the page. */
static void cleanRomName(char *out, const ROM *rom)
{
    if (show_raw_names) {
        strncpy(out, rom->name, STR_MAX - 1);
        out[STR_MAX - 1] = '\0';
    }
    else
        file_cleanName(out, rom->name);
}

static PlayActivity *shownGame(int index)
{
    return play_activities->play_activity[shown[index]];
}

// The console's name as in the menu; its folder when it has none
static void consoleLabel(const char *folder, char out[STR_MAX])
{
    char path[STR_MAX + 64];
    snprintf(path, sizeof(path), "/mnt/SDCARD/Emu/%s/config.json", folder);
    out[0] = '\0';
    if (is_file(path)) {
        cJSON *config = json_load(path);
        json_getString(config, "label", out);
        cJSON_Delete(config);
    }
    if (out[0] == '\0')
        snprintf(out, STR_MAX, "%s", folder);
}

// The list for the order and the console chosen
static void updateShown(void)
{
    shown_count = activityView_build(keys, play_activities->count, order,
                                     console_at < 0 ? NULL : consoles[console_at], shown);
    shown_time = 0;
    for (int i = 0; i < shown_count; i++)
        shown_time += shownGame(i)->play_time_total;
    if (console_at >= 0)
        consoleLabel(consoles[console_at], console_label);
    if (selected > shown_count - 1)
        selected = shown_count - 1;
    if (selected < 0)
        selected = 0;
    clearRomImageCache();
}

// The games from the database, with their consoles. False without memory.
static bool readList(void)
{
    char before[ACTIVITY_CONSOLE_LEN] = "";
    if (console_at >= 0)
        strcpy(before, consoles[console_at]);
    free_play_activities(play_activities);
    play_activities = play_activity_find_all();
    if (play_activities == NULL)
        return false;
    int count = play_activities->count;
    free(keys);
    free(shown);
    keys = (ActivityKey *)malloc(sizeof(ActivityKey) * (count + 1));
    shown = (int *)malloc(sizeof(int) * (count + 1));
    if (keys == NULL || shown == NULL)
        return false;
    for (int i = 0; i < count; i++) {
        keys[i].file_path = play_activities->play_activity[i]->rom->file_path;
        keys[i].last_row = play_activities->play_activity[i]->last_row;
    }
    console_count = activityView_consoles(keys, count, consoles, MAX_CONSOLES);
    // the same console as before, or all of them when it has no games left
    console_at = -1;
    for (int i = 0; i < console_count && before[0] != '\0'; i++)
        if (strcasecmp(consoles[i], before) == 0)
            console_at = i;
    updateShown();
    return true;
}

// A picture with rounded corners, as the new look's (round_aa.h)
static void drawRounded(CuiCanvas *c, SDL_Surface *image, int x, int y)
{
    enum { THUMB_RADIUS = 8 };
    SDL_Rect r = {(Sint16)x, (Sint16)y};
    uint32_t corners[4 * THUMB_RADIUS * THUMB_RADIUS];
    bool round = image->w >= 2 * THUMB_RADIUS && image->h >= 2 * THUMB_RADIUS &&
                 r.x >= 0 && r.y >= 0 && r.x + image->w <= screen->w &&
                 r.y + image->h <= screen->h;
    uint32_t *at = c->px + r.y * c->pitch + r.x;
    if (round)
        roundAA_saveCorners(at, c->pitch, image->w, image->h, THUMB_RADIUS, corners);
    SDL_BlitSurface(image, NULL, screen, &r);
    if (round)
        roundAA_putCornersBack(at, c->pitch, image->w, image->h, THUMB_RADIUS, corners);
}

static void renderRemoveQuestion(CuiCanvas *c)
{
    if (!asking_remove || selected >= shown_count)
        return;
    char name[STR_MAX], fitted[STR_MAX], title[STR_MAX + 16];
    cleanRomName(name, shownGame(selected)->rom);
    cui_fit(name, 24, 360, fitted, sizeof(fitted));
    snprintf(title, sizeof(title), "Remove %s?", fitted);
    cui_confirmBox(c, title, "Play time is kept. Tweaks > System > Tools brings it back.",
                   "CANCEL", "REMOVE");
}

// One number of the game's page: its name in grey, the value under it
static void renderNumber(CuiCanvas *c, int column, int row, const char *name, const char *value)
{
    int x = 272 + column * 178, y = 176 + row * 58;
    cui_text(c, x, y, name, CUI_LABEL_SIZE, CUI_GREY, CUI_LEFT);
    cui_text(c, x, y + 25, value, 24, CUI_WHITE, CUI_LEFT);
}

/* The chosen game on a page of its own (A): the picture, its numbers and
 * its last plays as bars. No dates: a console without a clock of its own
 * starts from an old time, and would show the wrong ones. */
static void renderGamePage(void)
{
    PlayActivity *entry = shownGame(selected);
    ActivityStats *stats = &entry->stats;
    CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
    cui_rect(&c, 0, 0, CUI_W, CUI_H, CUI_BG);
    char value[STR_MAX], console[ACTIVITY_CONSOLE_LEN], label[STR_MAX];
    snprintf(value, sizeof(value), "%d of %d", selected + 1, shown_count);
    cui_header(&c, "chart", "Activity Tracker", value, cui_batteryLevel());

    cui_rrect(&c, 16, 72, 236, 236, 12, CUI_RGB(36, 36, 39));
    if (page_image_of != entry->rom->id) {
        if (page_image != NULL)
            SDL_FreeSurface(page_image);
        page_image = loadRomImage(entry->rom->image_path, 220, 220);
        page_image_of = entry->rom->id;
    }
    if (page_image != NULL)
        drawRounded(&c, page_image, 16 + (236 - page_image->w) / 2, 72 + (236 - page_image->h) / 2);

    char name[STR_MAX];
    cleanRomName(name, entry->rom);
    if (includeCJK(name))
        renderText(name, fontCJKRomName25, color_white, &(SDL_Rect){272, 76, 352, 34});
    else {
        char lines[2][128];
        int n = cui_wrap(name, 24, 352, lines, 2);
        for (int i = 0; i < n; i++)
            cui_text(&c, 272, (n == 1 ? 98 : 86) + i * 28, lines[i], 24, CUI_WHITE, CUI_LEFT);
    }
    activityView_console(entry->rom->file_path, console);
    consoleLabel(console, label);
    cui_text(&c, 272, 142, label, CUI_DETAIL_SIZE, CUI_ACCENT_LIGHT, CUI_LEFT);

    str_serializeTime(value, entry->play_time_total);
    renderNumber(&c, 0, 0, "TOTAL TIME", value);
    double share = play_activities->play_time_total > 0
                       ? 100.0 * entry->play_time_total / play_activities->play_time_total
                       : 0;
    if (share < 1)
        strcpy(value, "under 1%");
    else
        snprintf(value, sizeof(value), "%.0f%%", share);
    renderNumber(&c, 1, 0, "OF ALL PLAY TIME", value);
    snprintf(value, sizeof(value), "%d", entry->play_count);
    renderNumber(&c, 0, 1, "PLAYS", value);
    str_serializeTime(value, entry->play_time_average);
    renderNumber(&c, 1, 1, "AVERAGE PLAY", value);
    if (stats->longest > 0)
        str_serializeTime(value, stats->longest);
    else
        strcpy(value, "-");
    renderNumber(&c, 0, 2, "LONGEST PLAY", value);
    if (stats->last > 0)
        str_serializeTime(value, stats->last);
    else
        strcpy(value, "-");
    renderNumber(&c, 1, 2, "LAST PLAY", value);

    // the last plays, the newest on the right, as tall as they were long
    cui_rrect(&c, 16, 352, 608, 66, 12, CUI_RGB(36, 36, 39));
    cui_text(&c, 32, 376, "LAST PLAYS", CUI_LABEL_SIZE, CUI_GREY, CUI_LEFT);
    if (stats->recent_count == 0)
        cui_text(&c, 32, 398, "None over a minute", CUI_DETAIL_SIZE, CUI_GREY, CUI_LEFT);
    else {
        int most = 1;
        for (int i = 0; i < stats->recent_count; i++)
            if (stats->recent[i] > most)
                most = stats->recent[i];
        str_serializeTime(value, most);
        snprintf(label, sizeof(label), "up to %s", value);
        cui_text(&c, 32, 398, label, CUI_DETAIL_SIZE, CUI_WHITE, CUI_LEFT);
        for (int i = 0; i < stats->recent_count; i++) {
            float h = 46.0f * stats->recent[i] / most;
            if (h < 6)
                h = 6;
            int x = 608 - (stats->recent_count - i) * 34;
            cui_rrect(&c, x, 410 - h, 26, h, 3, i == stats->recent_count - 1 ? CUI_ACCENT : CUI_DIM);
        }
    }

    cui_rect(&c, 0, 428, CUI_W, 52, CUI_HEAD);
    int hx = 16;
    hx += cui_hint(&c, hx, 454, "Y", show_raw_names ? "CLEAN NAMES" : "FILE NAMES", 20);
    hx += cui_hint(&c, hx, 454, "X", "REMOVE", 20);
    hx += cui_hint(&c, hx, 454, "B", "BACK", 20);
    if (shown_count > 1) {
        cui_rrect(&c, hx, 441, 40, 26, 13, CUI_ACCENT);
        cui_chevron(&c, hx + 13, 454, -1, CUI_WHITE);
        cui_chevron(&c, hx + 27, 454, 1, CUI_WHITE);
        cui_text(&c, hx + 47, 454, "GAME", 20, CUI_WHITE, CUI_LEFT);
    }
    renderRemoveQuestion(&c);
}

static void renderScreen(void)
{
    if (game_page && selected < shown_count) {
        renderGamePage();
        return;
    }
    int current_page = activity_page(selected);
    int num_pages = (shown_count + ACTIVITY_PER_PAGE - 1) / ACTIVITY_PER_PAGE;
    CuiCanvas c = {(uint32_t *)screen->pixels, screen->pitch / 4};
    cui_rect(&c, 0, 0, CUI_W, CUI_H, CUI_BG);
    char chip[STR_MAX * 2], total_str[STR_MAX], label_fit[STR_MAX];
    str_serializeTime(total_str, shown_time);
    if (console_at >= 0) {
        cui_fit(console_label, CUI_CHIP_SIZE, 130, label_fit, sizeof(label_fit));
        snprintf(chip, sizeof(chip), "%s \xc2\xb7 %s", label_fit, total_str);
    }
    else
        snprintf(chip, sizeof(chip), "%s total", total_str);
    cui_header(&c, "chart", "Activity Tracker", chip, cui_batteryLevel());

    if (rom_image_cache_page != current_page) {
        clearRomImageCache();
        rom_image_cache_page = current_page;
        for (int row = 0; row < 4; row++) {
            int index = current_page * 4 + row;
            if (index >= shown_count)
                break;
            rom_image_cache[row] = loadRomImage(shownGame(index)->rom->image_path, IMG_MAX_WIDTH, IMG_MAX_HEIGHT);
        }
    }

    if (play_activities->count == 0)
        cui_text(&c, 320, 240, "No games played yet", 22, CUI_GREY, CUI_CENTER);

    for (int row = 0; row < 4; row++) {
        int index = current_page * 4 + row;
        if (index >= shown_count)
            break;
        PlayActivity *entry = shownGame(index);
        ROM *rom = entry->rom;
        int top = 68 + row * 88;
        float cy = top + 40;

        if (index == selected) {
            // the chosen game framed in the accent colour, as Themes' card
            cui_rrect(&c, 10, top, 620, 80, 12, CUI_ACCENT);
            cui_rrect(&c, 12, top + 2, 616, 76, 10, CUI_RGB(36, 36, 39));
        }
        else
            cui_rrect(&c, 10, top, 620, 80, 12, CUI_RGB(36, 36, 39));
        char num_str[12];
        snprintf(num_str, sizeof(num_str), "%d", index + 1);
        cui_text(&c, 46, cy, num_str, 26, index < 3 && order == ACTIVITY_MOST_PLAYED ? CUI_ACCENT : CUI_GREY, CUI_CENTER);

        SDL_Surface *romImage = rom_image_cache[row];
        if (romImage != NULL)
            drawRounded(&c, romImage, 76 + (72 - romImage->w) / 2, top + 4 + (72 - romImage->h) / 2);

        char rom_name[STR_MAX];
        cleanRomName(rom_name, rom);

        char total[25], average[25], details[STR_MAX];
        str_serializeTime(total, entry->play_time_total);
        str_serializeTime(average, entry->play_time_average);
        if (order == ACTIVITY_LAST_PLAYED && entry->stats.last > 0) {
            char last[STR_MAX];
            str_serializeTime(last, entry->stats.last);
            snprintf(details, sizeof(details), "Last play %s", last);
        }
        else
            snprintf(details, sizeof(details), "%d %s \xc2\xb7 %s on average", entry->play_count,
                     entry->play_count == 1 ? "play" : "plays", average);

        int time_w = cui_text_width(total, 22);
        int name_max = 610 - 18 - time_w - 164;
        if (includeCJK(rom_name))
            renderText(rom_name, fontCJKRomName25, color_white, &(SDL_Rect){164, top + 10, name_max, 34});
        else {
            char fitted[STR_MAX];
            cui_fit(rom_name, 21, name_max, fitted, sizeof(fitted));
            cui_text(&c, 164, cy - 12, fitted, 21, CUI_WHITE, CUI_LEFT);
        }
        cui_text(&c, 164, cy + 17, details, CUI_DETAIL_SIZE, CUI_GREY, CUI_LEFT); /* 15 was hard to read */
        cui_text(&c, 612, cy, total, 22, CUI_WHITE, CUI_RIGHT);
    }

    cui_rect(&c, 0, 428, CUI_W, 52, CUI_HEAD);
    /* the order and the consoles; X and Y work here too, and are written on
       the game's page */
    int hx = 16;
    if (shown_count > 0)
        hx += cui_hint(&c, hx, 454, "A", "OPEN", 20);
    if (play_activities->count > 1)
        hx += cui_hint(&c, hx, 454, "SELECT", order == ACTIVITY_MOST_PLAYED ? "RECENT" : "BY TIME", 20);
    if (console_count > 1)
        hx += cui_hint(&c, hx, 454, "L R", "CONSOLE", 20);
    hx += cui_hint(&c, hx, 454, "B", "EXIT", 20);
    char pages[24];
    snprintf(pages, sizeof(pages), "%d/%d", current_page + 1, num_pages > 0 ? num_pages : 1);
    cui_text(&c, 624, 454, pages, 17, CUI_GREY, CUI_RIGHT);

    renderRemoveQuestion(&c);
}

int main(int argc, char *argv[])
{
    log_setName("playActivityUI");

    init();

    if (!readList()) {
        free_resources();
        return EXIT_FAILURE;
    }
    printf_debug("found %d roms\n", play_activities->count);

    renderScreen();
    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);

    bool changed;
    KeyState keystate[320] = {(KeyState)0};
    bool menu_armed = false; // MENU pressed while Activity Tracker was open

    while (!quit) {
        changed = false;

        if (updateKeystate(keystate, &quit, true, NULL)) {
            // MENU leaves on its release, once its press was seen here:
            // RELEASED is also the state of every idle key.
            if (keystate[SW_BTN_MENU] >= PRESSED)
                menu_armed = true;
            else if (menu_armed)
                quit = true;
            if (asking_remove) {
                // "Remove <game>?": A removes it, B stays
                if (keystate[SW_BTN_A] == PRESSED) {
                    if (selected < shown_count)
                        play_activity_hide(shownGame(selected)->rom->id);
                    asking_remove = false;
                    game_page = false;
                    // the game after the removed one, or the new last one
                    if (!readList())
                        break;
                    changed = true;
                }
                else if (keystate[SW_BTN_B] == PRESSED) {
                    asking_remove = false;
                    changed = true;
                }
            }
            else {
                int before = selected;
                if (keystate[SW_BTN_B] == PRESSED) {
                    if (game_page) {
                        game_page = false;
                        changed = true;
                    }
                    else
                        quit = true;
                }
                else if (keystate[SW_BTN_A] == PRESSED && !game_page && shown_count > 0) {
                    game_page = true;
                    changed = true;
                }
                if (game_page) {
                    // the game before and the one after
                    if (keystate[SW_BTN_DOWN] >= PRESSED || keystate[SW_BTN_RIGHT] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_DOWN);
                    if (keystate[SW_BTN_UP] >= PRESSED || keystate[SW_BTN_LEFT] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_UP);
                }
                else {
                    if (keystate[SW_BTN_DOWN] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_DOWN);
                    if (keystate[SW_BTN_UP] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_UP);
                    if (keystate[SW_BTN_RIGHT] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_RIGHT);
                    if (keystate[SW_BTN_LEFT] >= PRESSED)
                        selected = activity_move(selected, shown_count, ACTIVITY_LEFT);
                    if (keystate[SW_BTN_SELECT] == PRESSED && play_activities->count > 1) {
                        order = order == ACTIVITY_MOST_PLAYED ? ACTIVITY_LAST_PLAYED : ACTIVITY_MOST_PLAYED;
                        selected = 0;
                        updateShown();
                        changed = true;
                    }
                    bool next = keystate[SW_BTN_R1] == PRESSED, previous = keystate[SW_BTN_L1] == PRESSED;
                    if (console_count > 1 && next != previous) {
                        // all, then each console, and round again
                        console_at += next ? 1 : -1;
                        if (console_at >= console_count)
                            console_at = -1;
                        else if (console_at < -1)
                            console_at = console_count - 1;
                        selected = 0;
                        updateShown();
                        changed = true;
                    }
                }
                if (selected != before)
                    changed = true;
                if (keystate[SW_BTN_Y] == PRESSED) {
                    show_raw_names = !show_raw_names;
                    changed = true;
                }
                if (keystate[SW_BTN_X] == PRESSED && shown_count > 0) {
                    asking_remove = true;
                    changed = true;
                }
            }
        }

        if (!changed) {
            SDL_Delay(15); // wait for input without spinning
            continue;
        }

        renderScreen();

        SDL_BlitSurface(screen, NULL, video, NULL);
        SDL_Flip(video);
    }

    free_resources();

    return EXIT_SUCCESS;
}
