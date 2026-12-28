#ifndef TWEAKS_LOOK_PREVIEW_H__
#define TWEAKS_LOOK_PREVIEW_H__

// The home screen the Look editor shows (look_editor.h), with a colour and
// a style before they are applied. Drawn from the same pictures the colour
// and the style copy into the theme (script/accent_color.sh), laid out as
// Open MainUI's home (menu_view.c: four cards of 155 px from x 10, the
// labels at y 260). Silky RedOnion only, as the two options.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

// res/accent/<colour>/<style>/: Theme style 1..6 (0 is Classic, the
// colour's or the theme's own pictures)
static const char *const LOOK_STYLE_DIRS[7] = {NULL, "tinted", "focus", "minimal", "dark", "gradient", "soft"};

#define LOOK_PATH_MAX 512

// Where a picture of the theme (rel, e.g. "skin/background.png") comes
// from with this colour and style, the first that exists of: the style's
// for the colour, the colour's, the theme's (as accent_color.sh copies
// them). Returns how many were written to out.
static inline int look_previewCandidates(char out[3][LOOK_PATH_MAX], const char *theme_path,
                                         const char *accent_res, const char *colour, int style,
                                         const char *rel)
{
    int n = 0;
    if (style >= 1 && style <= 6)
        snprintf(out[n++], LOOK_PATH_MAX, "%s/%s/%s/%s", accent_res, colour, LOOK_STYLE_DIRS[style], rel);
    if (strcmp(colour, "red") != 0)
        snprintf(out[n++], LOOK_PATH_MAX, "%s/%s/%s", accent_res, colour, rel);
    snprintf(out[n++], LOOK_PATH_MAX, "%s/%s", theme_path, rel);
    return n;
}

// A picture the editor offers: a name that lookParts' line can hold
static inline bool look_isPictureName(const char *name)
{
    const char *ext = strrchr(name, '.');
    const size_t len = strlen(name);
    return ext != NULL && len < 81 && name[0] != '.' && name[0] != ' ' && name[len - 1] != ' ' &&
           (strcasecmp(ext, ".png") == 0 || strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".jpeg") == 0);
}

#ifndef LOOK_PREVIEW_PURE

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <SDL/SDL_rotozoom.h>
#include <SDL/SDL_ttf.h>

#include "./look_parts.h"
#include "./main_menu.h"
#include "theme/look_gen.h"
#include "theme/look_scene.h"
#include "utils/blend_shrink.h"
#include "utils/rotate180.h"

// The pictures of Custom, and of a colour made as it (accent_isMade): those
// accent_color.sh made, when they are of this colour; else the few drawn
// here, made in /tmp for the style asked, once a colour. The colours seen
// before stay, up to 3 MB (one is 0.2 to 0.4 a style): the next in the list
// took their place, and going back to them made them again.
#define LOOK_CUSTOM_TMP "/tmp/look_custom"
static const char *look_customBase(uint32_t rgb, const char *theme_path, int style, char *name, size_t size)
{
    if (!accentCustom_needsMaking(ACCENT_CUSTOM_MADE, rgb)) {
        snprintf(name, size, "accent-custom");
        return "/mnt/SDCARD/.tmp_update/config";
    }
    snprintf(name, size, "%06X", (unsigned int)rgb);
    const char *dir = style >= 1 && style <= 6 ? LOOK_STYLE_DIRS[style] : "classic";
    char mark[96], cmd[1200];
    snprintf(mark, sizeof(mark), LOOK_CUSTOM_TMP "/%s/.%s", name, dir);
    if (!exists(mark)) {
        snprintf(cmd, sizeof(cmd),
                 "cd /mnt/SDCARD/.tmp_update; d=" LOOK_CUSTOM_TMP "; [ -d $d/%s ] || [ $(du -sk $d 2> /dev/null | cut -f1)0 -lt 30000 ] || rm -rf " LOOK_CUSTOM_TMP "; mkdir -p $d/%s; "
                 "grep -E ' (%s/)?skin/(background|bg-title|tips-bar-bg|bg-list-s|miyoo-topbar|ic-(recent|favorite|game|retroarch|app|setting)-[nf])[.]png( |$)' "
                 "res/accent/editor/recipe.txt > $d/recipe; "
                 "bin/accentgen %s $d/recipe '%s' res/accent/red res/accent/editor $d/%s > /dev/null 2>&1; : > %s",
                 name, name, dir, name, theme_path, name, mark);
        system(cmd);
    }
    return LOOK_CUSTOM_TMP;
}

// The pictures read last, kept as they are drawn: from one choice to the next
// most are the same (cards, logo, bars), and reading them again from the card
// was most of the wait. Given out with one more reference: SDL_FreeSurface
// takes it back. Not to be drawn on.
#define LOOK_FILES 16
typedef struct {
    char path[LOOK_PATH_MAX];
    uint32_t rgb; // Custom's files change with its color
    SDL_Surface *image;
    unsigned int used;
} LookFile;
static LookFile look_files[LOOK_FILES];
static unsigned int look_files_clock = 0;

static SDL_Surface *look_keptFile(const char *path, uint32_t rgb)
{
    for (int i = 0; i < LOOK_FILES; i++)
        if (look_files[i].image != NULL && look_files[i].rgb == rgb && strcmp(look_files[i].path, path) == 0) {
            look_files[i].used = ++look_files_clock;
            look_files[i].image->refcount++;
            return look_files[i].image;
        }
    return NULL;
}

static void look_keepFile(const char *path, uint32_t rgb, SDL_Surface *image)
{
    LookFile *to = &look_files[0];
    for (int i = 1; i < LOOK_FILES; i++)
        if (look_files[i].used < to->used)
            to = &look_files[i];
    if (to->image != NULL)
        SDL_FreeSurface(to->image);
    snprintf(to->path, sizeof(to->path), "%s", path);
    to->rgb = rgb;
    to->image = image;
    to->used = ++look_files_clock;
    image->refcount++;
}

// Where a picture was found last time, asked for as "style colour rel": to
// look for it again on the card took as long as to draw it
#define LOOK_PLACES 64
static struct {
    char as[96], path[LOOK_PATH_MAX];
} look_places[LOOK_PLACES];
static int look_places_next = 0;

static const char *look_place(const char *as)
{
    for (int i = 0; i < LOOK_PLACES; i++)
        if (strcmp(look_places[i].as, as) == 0)
            return look_places[i].path;
    return NULL;
}

static void look_setPlace(const char *as, const char *path)
{
    snprintf(look_places[look_places_next].as, sizeof(look_places[0].as), "%s", as);
    snprintf(look_places[look_places_next].path, sizeof(look_places[0].path), "%s", path);
    look_places_next = (look_places_next + 1) % LOOK_PLACES;
}

static void look_forgetShapes(void);
static void look_forgetCards(void);
static void look_forgetFiles(void)
{
    look_forgetShapes();
    look_forgetCards();
    memset(look_places, 0, sizeof(look_places));
    for (int i = 0; i < LOOK_FILES; i++)
        if (look_files[i].image != NULL)
            SDL_FreeSurface(look_files[i].image);
    memset(look_files, 0, sizeof(look_files));
    if (exists(LOOK_CUSTOM_TMP)) // /tmp is memory: not kept with the editor closed
        system("rm -rf " LOOK_CUSTOM_TMP);
}

// Raised by the editor to have a choice drawn ahead left, for another one
// (look_drawer.h); what was read is kept (look_files). NULL: never left
static volatile int *look_stop_at = NULL;
static bool look_stop(void)
{
    return look_stop_at != NULL && *look_stop_at != 0;
}

static SDL_Surface *look_load(const char *theme_path, const char *colour, int style, const char *rel)
{
    char paths[3][LOOK_PATH_MAX];
    char custom[32], as[96] = " "; // no place is called that
    const char *res = ACCENT_RES;
    uint32_t rgb = colour[0] == '#' ? (uint32_t)strtoul(colour + 1, NULL, 16) : 0;
    if (snprintf(as, sizeof(as), "%d %s %s", style, colour, rel) < (int)sizeof(as)) {
        const char *path = look_place(as);
        SDL_Surface *kept = path != NULL ? look_keptFile(path, rgb) : NULL;
        if (kept != NULL)
            return kept;
    }
    if (colour[0] == '#') {
        res = look_customBase(rgb, theme_path, style, custom, sizeof(custom));
        colour = custom;
    }
    int n = look_previewCandidates(paths, theme_path, res, colour, style, rel);
    for (int i = 0; i < n; i++)
        if (exists(paths[i])) {
            // the background is kept as it is drawn (look_page)
            const bool keep = strcmp(rel, "skin/background.png") != 0;
            if (keep && look_place(as) == NULL)
                look_setPlace(as, paths[i]);
            SDL_Surface *kept = keep ? look_keptFile(paths[i], rgb) : NULL;
            if (kept != NULL)
                return kept;
            // At the pictures' own size: theme_loadImageFile scales them
            // to the screen (g_scale), and the home screen is laid out
            // here at 640x480, then scaled once (Mini v4, review)
            SDL_Surface *image = IMG_Load(paths[i]);
            if (image != NULL && image->format->BitsPerPixel != 32) {
                SDL_Surface *c = SDL_CreateRGBSurface(SDL_SWSURFACE, image->w, image->h, 32, 0x000000ff,
                                                      0x0000ff00, 0x00ff0000, 0xff000000);
                if (c != NULL)
                    SDL_BlitSurface(image, NULL, c, NULL);
                SDL_FreeSurface(image);
                image = c;
            }
            if (keep && image != NULL)
                look_keepFile(paths[i], rgb, image);
            return image;
        }
    return NULL;
}

// The part of the screen that is drawn, all of it or what a small picture
// shows (look_editor.h)
static SDL_Rect look_drawn = {0, 0, 640, 480};
static bool look_isDrawn(int x, int y, int w, int h)
{
    return x < look_drawn.x + look_drawn.w && y < look_drawn.y + look_drawn.h && x + w > look_drawn.x && y + h > look_drawn.y;
}

// s on dst, both of 32 bits, by blend_over; false: not such pictures
static bool look_blend(SDL_Surface *dst, SDL_Surface *s, int x, int y)
{
    const SDL_PixelFormat *a = s->format, *b = dst->format;
    const bool same = a->Rmask == b->Rmask && a->Bmask == b->Bmask;
    if (a->BytesPerPixel != 4 || b->BytesPerPixel != 4 || a->Amask != 0xff000000 || a->Gmask != 0x0000ff00 || b->Gmask != 0x0000ff00 ||
        !(same || (a->Rmask == b->Bmask && a->Bmask == b->Rmask)) || (s->flags & (SDL_SRCALPHA | SDL_SRCCOLORKEY)) != SDL_SRCALPHA)
        return false;
    const SDL_Rect *c = &dst->clip_rect;
    const int x0 = x > c->x ? x : c->x, x1 = x + s->w < c->x + c->w ? x + s->w : c->x + c->w;
    const int y0 = y > c->y ? y : c->y, y1 = y + s->h < c->y + c->h ? y + s->h : c->y + c->h;
    for (int i = y0; i < y1 && x0 < x1; i++)
        blend_over((uint32_t *)((uint8_t *)dst->pixels + i * dst->pitch) + x0,
                   (const uint32_t *)((const uint8_t *)s->pixels + (i - y) * s->pitch) + x0 - x, x1 - x0, !same);
    return true;
}

static void look_put(SDL_Surface *dst, SDL_Surface *s, int x, int y)
{
    if (s == NULL)
        return;
    if (look_blend(dst, s, x, y)) {
        SDL_FreeSurface(s);
        return;
    }
    SDL_Rect at = {x, y, 0, 0};
    SDL_BlitSurface(s, NULL, dst, &at);
    SDL_FreeSurface(s);
}

// The colour of a palette index, the name of its pictures (#RRGGBB when they
// are made here) and the theme's folder
static bool look_sources(int palette_index, SDL_Color *accent, char *colour, char *theme_path, size_t size)
{
    if (!accent_paletteColour(palette_index, accent, colour))
        return false;
    if (accent_isMade(palette_index))
        sprintf(colour, "#%06X", (unsigned int)accent_toRgb(*accent));
    const char *path = theme()->path;
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/')
        len--;
    snprintf(theme_path, size, "%.*s", (int)len, path);
    return true;
}

// The bars and rows made last: from one choice to the next most are the same.
// Given out as look_files
#define LOOK_SHAPES 8
typedef struct {
    int place, w, h;
    LookgenBar bar;
    uint32_t rgb;
    uint8_t mid[4];
} LookShapeKey;
static struct {
    LookShapeKey key;
    SDL_Surface *image;
    unsigned int used;
} look_shapes[LOOK_SHAPES];

static void look_forgetShapes(void)
{
    for (int i = 0; i < LOOK_SHAPES; i++)
        if (look_shapes[i].image != NULL)
            SDL_FreeSurface(look_shapes[i].image);
    memset(look_shapes, 0, sizeof(look_shapes));
}

// A bar or a row made as accentgen --look makes it, from the picture it
// replaces (freed): look_gen.h
static SDL_Surface *look_makeShape(SDL_Surface *src, LookgenPlace place, LookgenBar bar, SDL_Color accent)
{
    if (src == NULL || !lookgen_fits(src->w, src->h))
        return src;
    uint8_t mid[4];
    const uint8_t *at = (const uint8_t *)src->pixels + src->h / 2 * src->pitch + src->w / 2 * 4;
    SDL_GetRGBA(*(const Uint32 *)at, src->format, &mid[0], &mid[1], &mid[2], &mid[3]);
    if (bar.colour >= LOOKGEN_PALETTE) {
        SDL_Color c = accent;
        char name[32];
        accent_paletteColour(bar.colour - LOOKGEN_PALETTE, &c, name);
        bar.extra = (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b;
    }
    static unsigned int clock = 0;
    LookShapeKey key;
    memset(&key, 0, sizeof(key));
    key.place = place, key.w = src->w, key.h = src->h, key.bar = bar;
    key.rgb = (uint32_t)accent.r << 16 | (uint32_t)accent.g << 8 | accent.b;
    memcpy(key.mid, mid, 4);
    int to = 0;
    for (int i = 0; i < LOOK_SHAPES; i++) {
        if (look_shapes[i].image != NULL && memcmp(&look_shapes[i].key, &key, sizeof(key)) == 0) {
            SDL_FreeSurface(src);
            look_shapes[i].used = ++clock;
            look_shapes[i].image->refcount++;
            return look_shapes[i].image;
        }
        if (look_shapes[i].used < look_shapes[to].used)
            to = i;
    }
    SDL_Surface *made = SDL_CreateRGBSurface(SDL_SWSURFACE, src->w, src->h, 32, 0x000000ff, 0x0000ff00,
                                             0x00ff0000, 0xff000000);
    if (made == NULL)
        return src;
    lookgen_draw((uint8_t *)made->pixels, made->w, made->h, place, &bar, key.rgb, mid);
    SDL_FreeSurface(src);
    if (look_shapes[to].image != NULL)
        SDL_FreeSurface(look_shapes[to].image);
    look_shapes[to].key = key;
    look_shapes[to].image = made;
    look_shapes[to].used = ++clock;
    made->refcount++;
    return made;
}

// The backgrounds made here and the user's pictures, as accentgen --scene
// and --picture make them (theme/look_scene.h). A picture is read by
// accentgen, which knows how to read a JPG; look_picture_failed says why the
// last one asked for is not there (its exit status, 3 too large).
#define LOOK_PICTURES_DIR "/mnt/SDCARD/Backgrounds"
#define LOOK_PICTURE_TMP "/tmp/look_picture.raw"
static int look_picture_failed = 0;

static int look_runPicture(const char *name, int darken)
{
    char path[LOOK_PATH_MAX], dark[2] = {(char)('0' + darken), '\0'};
    snprintf(path, sizeof(path), LOOK_PICTURES_DIR "/%s", name);
    pid_t pid = fork();
    if (pid == 0) { // no shell: the name is the user's
        execl("/mnt/SDCARD/.tmp_update/bin/accentgen", "accentgen", "--picture", dark, path, LOOK_PICTURE_TMP, (char *)NULL);
        _exit(127);
    }
    int status = 1;
    if (pid < 0)
        return 1;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            return 1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

// One of the grey pictures of res/accent; NULL when it is missing. Kept
static uint8_t *look_loadGrey(const char *path, int w, int h)
{
    uint8_t *px = NULL;
    SDL_Surface *s = IMG_Load(path);
    if (s != NULL && s->w == w && s->h == h && s->format->BitsPerPixel == 8 && (px = malloc((size_t)w * h)) != NULL)
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                uint8_t r, g, b;
                SDL_GetRGB(((uint8_t *)s->pixels)[y * s->pitch + x], s->format, &r, &g, &b);
                px[y * w + x] = g;
            }
    if (s != NULL)
        SDL_FreeSurface(s);
    return px;
}

// The small icons of two backgrounds
static const uint8_t *look_sceneSheet(void)
{
    static uint8_t *sheet = NULL;
    if (sheet == NULL)
        sheet = look_loadGrey(ACCENT_RES "/scene-icons.png", LOOKSCENE_W, LOOKSCENE_SHEET_H);
    return sheet;
}

static SDL_Surface *look_makeBackground(const LookEdit *e, SDL_Color accent)
{
    const size_t size = (size_t)LOOKSCENE_W * LOOKSCENE_H * 4;
    const uint32_t rgb = (uint32_t)accent.r << 16 | (uint32_t)accent.g << 8 | accent.b;
    const int background = e->value[LOOK_BACKGROUND];
    SDL_Surface *made = SDL_CreateRGBSurface(SDL_SWSURFACE, LOOKSCENE_W, LOOKSCENE_H, 32, 0x000000ff, 0x0000ff00,
                                             0x00ff0000, 0);
    if (made == NULL || made->pitch != LOOKSCENE_W * 4) {
        look_picture_failed = 1;
        if (made != NULL)
            SDL_FreeSurface(made);
        return NULL;
    }
    if (look_isPicture(e)) {
        look_picture_failed = look_runPicture(look_valueName(LOOK_BACKGROUND, background), e->value[LOOK_DARKEN]);
        FILE *fp = look_picture_failed == 0 ? fopen(LOOK_PICTURE_TMP, "rb") : NULL;
        if (look_picture_failed == 0 && (fp == NULL || fread(made->pixels, 1, size, fp) != size))
            look_picture_failed = 1;
        if (fp != NULL)
            fclose(fp);
        remove(LOOK_PICTURE_TMP);
    }
    else
        lookscene_draw((uint8_t *)made->pixels, background - 7, rgb, e->value[LOOK_INTENSITY], lookscene_hasSheet(background - 7) ? look_sceneSheet() : NULL);
    if (look_picture_failed != 0) {
        SDL_FreeSurface(made);
        return NULL;
    }
    return made;
}

// The pictures in the card's Backgrounds folder (made when it is not
// there), in the order of their names
static int look_byName(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

static void look_findPictures(void)
{
    look_pictures.count = 0;
    mkdir(LOOK_PICTURES_DIR, 0777);
    DIR *dir = opendir(LOOK_PICTURES_DIR);
    if (dir == NULL)
        return;
    char line[LOOK_LINE_MAX] = "";
    config_getString(LOOK_PARTS_CONFIG, line, sizeof(line));
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
        if (look_isPictureName(entry->d_name))
            look_addPicture(&look_pictures, entry->d_name, look_linePicture(line));
    closedir(dir);
    qsort(look_pictures.name, look_pictures.count, LOOK_PICTURE_NAME, look_byName);
}

// A background as it goes on the screen, 640x480 in f's format; the last ones
// are kept: most changes leave it as it is, and it is the slowest part. A
// theme's is stored upside down (theme/background.h). Not to be freed
#define LOOK_PAGES 6
typedef struct {
    char as[STR_MAX + LOOK_PICTURE_NAME + 64];
    SDL_Surface *image; // black when there is none
    int failed;         // look_picture_failed
    unsigned int used;
} LookPage;
static LookPage look_pages[LOOK_PAGES + 1]; // the last one for those of the page with all of them

static SDL_Surface *look_page(SDL_PixelFormat *f, const LookEdit *e, const char *theme_path, const char *colour, SDL_Color accent, bool small)
{
    static unsigned int clock = 0;
    const int background = e->value[LOOK_BACKGROUND], style = look_baseStyle(background);
    char as[sizeof(look_pages[0].as)];
    if (look_isPicture(e))
        snprintf(as, sizeof(as), "p %d/%s", e->value[LOOK_DARKEN], look_valueName(LOOK_BACKGROUND, background));
    else if (background > 6)
        snprintf(as, sizeof(as), "s %d %06X %d", background, (unsigned int)accent_toRgb(accent), e->value[LOOK_INTENSITY]);
    else
        snprintf(as, sizeof(as), "t %s %d %s", colour, style, theme_path);
    // drawn to be made small: not in the place of those kept
    LookPage *to = &look_pages[small ? LOOK_PAGES : 0];
    for (int i = 0; i <= LOOK_PAGES; i++) {
        LookPage *p = &look_pages[i];
        if (p->image != NULL && strcmp(p->as, as) == 0) {
            p->used = ++clock;
            look_picture_failed = p->failed;
            return p->image;
        }
        if (!small && i < LOOK_PAGES && p->used < to->used)
            to = p;
    }
    if (to->image == NULL && (to->image = SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, f->Rmask, f->Gmask, f->Bmask, 0)) == NULL)
        return NULL;
    look_picture_failed = 0;
    SDL_Surface *from = background > 6 ? look_makeBackground(e, accent) : NULL;
    if (from == NULL && (from = look_load(theme_path, colour, style, "skin/background.png")) != NULL)
        from = rotate180(from);
    SDL_FillRect(to->image, NULL, SDL_MapRGB(f, 0, 0, 0));
    if (from != NULL) {
        SDL_SetAlpha(from, 0, 255); // nothing see-through: copied, not blended
        SDL_BlitSurface(from, NULL, to->image, NULL);
        SDL_FreeSurface(from);
    }
    snprintf(to->as, sizeof(to->as), "%s", as);
    to->failed = look_picture_failed;
    to->used = ++clock;
    return to->image;
}

static void look_forgetPages(void)
{
    for (int i = 0; i <= LOOK_PAGES; i++)
        if (look_pages[i].image != NULL)
            SDL_FreeSurface(look_pages[i].image);
    memset(look_pages, 0, sizeof(look_pages));
}

// A 640x480 surface for a screen drawn as Open MainUI lays it out, with the
// background and the bars of the look
static SDL_Surface *look_makeScreen(SDL_PixelFormat *f, const LookEdit *e, const char *theme_path,
                                    const char *colour, SDL_Color accent)
{
    SDL_Surface *full = SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, f->Rmask, f->Gmask, f->Bmask, 0);
    if (full == NULL)
        return NULL;
    const int style = look_baseStyle(e->value[LOOK_BACKGROUND]);
    SDL_Surface *page = look_page(f, e, theme_path, colour, accent, false);
    SDL_SetClipRect(full, &look_drawn);
    if (page != NULL && page->pitch == full->pitch)
        memcpy((uint8_t *)full->pixels + look_drawn.y * full->pitch, (const uint8_t *)page->pixels + look_drawn.y * page->pitch,
               (size_t)full->pitch * look_drawn.h);
    else
        SDL_BlitSurface(page, NULL, full, NULL);
    if (!look_isDrawn(0, 0, 640, 60))
        ;
    else if (look_isOwn(e, LOOK_TOP))
        look_put(full, look_load(theme_path, colour, style, "skin/bg-title.png"), 0, 0);
    else
        look_put(full, look_makeShape(look_load(theme_path, colour, style, "skin/tips-bar-bg.png"), LOOKGEN_TOP, look_bar(e, LOOK_TOP), accent), 0, 0);
    if (!look_isDrawn(0, 420, 640, 60))
        return full;
    SDL_Surface *tips = look_load(theme_path, colour, style, "skin/tips-bar-bg.png");
    if (!look_isOwn(e, LOOK_BOTTOM))
        tips = look_makeShape(tips, LOOKGEN_BOTTOM, look_bar(e, LOOK_BOTTOM), accent);
    look_put(full, tips, 0, 420);
    return full;
}

// The icons' picture, grey; NULL when it is missing
static const uint8_t *look_iconSheet(void)
{
    static uint8_t *sheet = NULL;
    if (sheet == NULL)
        sheet = look_loadGrey(ACCENT_RES "/home-icons.png", LOOKGEN_CELL * LOOKGEN_ICONS, LOOKGEN_CELL * LOOKGEN_TABS);
    return sheet;
}

// A card of the styles made here, as accentgen --cards makes it
static SDL_Surface *look_makeCard(int style, int tab, int icon, bool selected, SDL_Color accent)
{
    const uint8_t *sheet = look_iconSheet();
    SDL_Surface *made = sheet == NULL ? NULL
                                      : SDL_CreateRGBSurface(SDL_SWSURFACE, LOOKGEN_CARD_W, LOOKGEN_CARD_H, 32, 0x000000ff,
                                                             0x0000ff00, 0x00ff0000, 0xff000000);
    if (made != NULL)
        lookgen_card((uint8_t *)made->pixels, sheet, style - 7, tab, icon, selected,
                     (uint32_t)accent.r << 16 | (uint32_t)accent.g << 8 | accent.b);
    return made;
}

// A tab's card with one of the other icons, from Games' card (left as it
// is) as accentgen --icons makes it: look_gen.h. NULL should the icons'
// picture be missing.
static SDL_Surface *look_makeIcon(SDL_Surface *games, int tab, int icon)
{
    const uint8_t *sheet = look_iconSheet();
    if (sheet == NULL || games == NULL || games->w != LOOKGEN_CARD_W || games->h != LOOKGEN_CARD_H)
        return NULL;
    SDL_Surface *made = SDL_CreateRGBSurface(SDL_SWSURFACE, games->w, games->h, 32, 0x000000ff, 0x0000ff00,
                                             0x00ff0000, 0xff000000);
    if (made == NULL)
        return NULL;
    const bool same = games->format->Rmask == made->format->Rmask && games->format->Gmask == made->format->Gmask &&
                      games->format->Bmask == made->format->Bmask && games->format->Amask == made->format->Amask;
    for (int y = 0; same && y < made->h; y++)
        memcpy((uint8_t *)made->pixels + y * made->pitch, (const uint8_t *)games->pixels + y * games->pitch, made->w * 4);
    for (int y = 0; !same && y < made->h; y++)
        for (int x = 0; x < made->w; x++) {
            const Uint32 px = *(const Uint32 *)((const uint8_t *)games->pixels + y * games->pitch + x * 4);
            uint8_t *to = (uint8_t *)made->pixels + y * made->pitch + x * 4;
            SDL_GetRGBA(px, games->format, &to[0], &to[1], &to[2], &to[3]);
        }
    lookgen_icon((uint8_t *)made->pixels, sheet, tab, icon);
    return made;
}

// The cards made last, given out as look_files
#define LOOK_MADE_CARDS 12
typedef struct {
    int style, tab, icon;
    bool selected;
    uint32_t rgb;
} LookCardKey;
static struct {
    LookCardKey key;
    SDL_Surface *image;
    unsigned int used;
} look_cards[LOOK_MADE_CARDS];
static unsigned int look_cards_clock = 0;

static void look_forgetCards(void)
{
    for (int i = 0; i < LOOK_MADE_CARDS; i++)
        if (look_cards[i].image != NULL)
            SDL_FreeSurface(look_cards[i].image);
    memset(look_cards, 0, sizeof(look_cards));
}

static SDL_Surface *look_keptCard(const LookCardKey *key)
{
    for (int i = 0; i < LOOK_MADE_CARDS; i++)
        if (look_cards[i].image != NULL && memcmp(&look_cards[i].key, key, sizeof(*key)) == 0) {
            look_cards[i].used = ++look_cards_clock;
            look_cards[i].image->refcount++;
            return look_cards[i].image;
        }
    return NULL;
}

static void look_keepCard(const LookCardKey *key, SDL_Surface *image)
{
    int to = 0;
    for (int i = 1; i < LOOK_MADE_CARDS; i++)
        if (look_cards[i].used < look_cards[to].used)
            to = i;
    if (look_cards[to].image != NULL)
        SDL_FreeSurface(look_cards[to].image);
    look_cards[to].key = *key;
    look_cards[to].image = image;
    look_cards[to].used = ++look_cards_clock;
    image->refcount++;
}

// Kept: always the same theme here (Silky RedOnion)
static TTF_Font *look_home_font = NULL, *look_title_font = NULL, *look_list_font = NULL;

// The home screen; tab: the one selected, among those shown, or -1 (Games
// and the three around it, as most often)
static SDL_Surface *look_makeHome(SDL_PixelFormat *f, int palette_index, const LookEdit *e, int tab)
{
    int tabs[LOOK_TABS] = {1, 2, 4, 5}, first = 0, cards = 4;
    if (tab >= 0) { // the page moves by one, as Open MainUI's
        int n = mainmenu_tabsShown(tabs), at = 0;
        for (int i = 0; i < n; i++)
            if (tabs[i] == tab)
                at = i;
        first = at > 3 ? at - 3 : 0;
        cards = n < 4 ? n : 4;
    }
    else
        tab = 2;
    SDL_Color accent;
    char colour[32], theme_path[STR_MAX];
    if (!look_sources(palette_index, &accent, colour, theme_path, sizeof(theme_path)))
        return NULL;
    SDL_Surface *full = look_makeScreen(f, e, theme_path, colour, accent);
    if (full == NULL)
        return NULL;
    SDL_Surface *logo = NULL;
    if (look_isDrawn(0, 0, 640, 60))
        logo = look_load(theme_path, colour, look_baseStyle(e->value[LOOK_BACKGROUND]), "skin/miyoo-topbar.png");
    if (logo != NULL)
        look_put(full, logo, 20, (60 - logo->h) / 2);

    if (look_home_font == NULL)
        look_home_font = TTF_OpenFont(theme()->grid.font, theme()->grid.grid1x4 > 0 ? theme()->grid.grid1x4 : 25);
    SDL_Surface *games[2] = {NULL, NULL}; // Games' card, the others' with another icon come from it
    bool stop = look_stop();
    for (int i = 0; i < cards && !stop; i++) {
        const int t = tabs[first + i], icon = e->icon[t];
        bool selected = t == tab;
        char rel[64];
        snprintf(rel, sizeof(rel), "skin/ic-%s-%c.png", LOOKGEN_TAB_NAMES[icon > 0 ? 2 : t], selected ? 'f' : 'n');
        int x = 10 + i * 155;
        if (!look_isDrawn(x - 40, 60, 235, 360)) // a card may be a little wider
            continue;
        LookCardKey key;
        memset(&key, 0, sizeof(key));
        key.style = e->value[LOOK_CARDS], key.tab = t, key.icon = icon, key.selected = selected, key.rgb = accent_toRgb(accent);
        const bool make = key.style > 6 || icon > 0; // else it is a picture, kept as one
        SDL_Surface *card = make ? look_keptCard(&key) : NULL;
        const bool kept = card != NULL;
        if (card == NULL && key.style > 6)
            card = look_makeCard(e->value[LOOK_CARDS], t, icon, selected, accent);
        if (card == NULL && icon > 0) {
            if (games[selected] == NULL)
                games[selected] = look_load(theme_path, colour, look_baseStyle(e->value[LOOK_CARDS]), rel);
            card = look_makeIcon(games[selected], t, icon);
        }
        if (make && !kept && card != NULL)
            look_keepCard(&key, card);
        if (card == NULL)
            card = look_load(theme_path, colour, look_baseStyle(e->value[LOOK_CARDS]), rel);
        if (card != NULL)
            look_put(full, card, x + (155 - card->w) / 2, 60 + (360 - card->h) / 2 - 10);
        // Open MainUI draws no labels with the theme's "Hide icon labels"
        if (look_home_font != NULL && e->value[LOOK_LABELS]) {
            SDL_Surface *text = TTF_RenderUTF8_Blended(
                look_home_font, LOOK_TAB_NAMES[t], selected ? theme()->grid.selectedcolor : theme()->grid.color);
            if (text != NULL)
                look_put(full, text, x + (155 - text->w) / 2, 260 + (50 - text->h) / 2);
        }
        stop = i < cards - 1 && look_stop();
    }
    for (int i = 0; i < 2; i++)
        if (games[i] != NULL)
            SDL_FreeSurface(games[i]);
    if (stop) {
        SDL_FreeSurface(full);
        return NULL;
    }
    return full;
}

// The parts saved, with a style chosen
static void look_readParts(LookEdit *e, int style)
{
    char line[LOOK_LINE_MAX] = "";
    config_getString(LOOK_PARTS_CONFIG, line, sizeof(line));
    look_load_parts(e, style, line);
    e->value[LOOK_LABELS] = theme()->hideLabels.icons ? 0 : 1;
}

#endif // LOOK_PREVIEW_PURE

#endif // TWEAKS_LOOK_PREVIEW_H__
