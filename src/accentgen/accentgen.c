// accentgen: the custom accent colour's pictures (Tweaks > Look and feel >
// Accent colour > Custom, 4.6.2), made on the console.
//
//   accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR
//   accentgen --palette RRGGBB
//   accentgen --look PLACE SPEC RRGGBB EXTRA SRC DST
//   accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR
//   accentgen --cards KIND DIGITS SHEET RRGGBB OUT_DIR
//   accentgen --scene N RRGGBB LEVEL SHEET DST
//   accentgen --picture DARK SRC DST
//   accentgen --pane BACKGROUND SRC DST
//
// --look makes a bar or a selected row of the Look editor (theme/
// look_gen.h: PLACE top, bottom or row, SPEC its four digits, EXTRA the
// color of the palette it asks for, or -) as large as the picture SRC it
// replaces, through DST.tmp (SRC may be DST).
//
// --icons makes the home cards (ic-<tab>-n.png and -f.png) of the tabs whose
// digit, in LOOKGEN_TABS' order, is not 0 (9, then a, b...): SHEET's icon in place of Games' on
// its two cards (theme/look_gen.h). Each through a .tmp.
//
// --cards makes the cards of a style drawn on the console (LOOKGEN_CARDS_)
// with SHEET's icons, 0..9, a, b...; a tab whose digit is x is left out.
//
// --scene makes a background (theme/look_scene.h; SHEET the small icons of
// two of them, res/accent/scene-icons.png), --picture one from the
// user's PNG or JPG, both 640x480 and upside down as a theme's is stored.
// DST ending in .raw: as it is seen, its RGBA bytes alone, for Tweaks.
//
// --pane makes the picture behind a list's cover (preview-bg.png): as large
// and as see-through as the theme's SRC, with BACKGROUND's colors, the part
// of it that the cover's pane stands on.
//
// --palette prints the colour's three shades, "accent light dark" as in
// res/accent/palette.txt (theme/accent_gen.h), for accent_color.sh.
//
// For each line of RECIPE (res/accent/editor/recipe.txt, written by
// tools/accent/gen_accent.py) the picture is made in the colour RRGGBB
// with the generator's own steps (theme/accent_gen.h) and written to
// OUT_DIR, straight to its name: OUT_DIR is a new folder that
// accent_color.sh puts in place only when every picture is made (a .tmp
// and a rename for each, 188 more renames on the FAT card, kept nothing
// safer). A picture not made is removed. Sources: "theme:" in
// THEME_DIR (Silky RedOnion; a picture resized for the game-list row count
// is read from its .bak, the theme's original), "red:" in RED_DIR
// (res/accent/red) and "editor:" in EDITOR_DIR (res/accent/editor).
// Exit status: 0 when every picture was made, 1 otherwise (each failure
// printed), 2 for wrong arguments.

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "./png_zlib.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "theme/accent_gen.h"
#include "theme/look_gen.h"
#include "theme/look_scene.h"

static const char *dirs[3]; // theme, red, editor

static int source(const char *spec, char *path, size_t size)
{
    static const char *prefix[3] = {"theme:", "red:", "editor:"};
    for (int i = 0; i < 3; i++) {
        size_t n = strlen(prefix[i]);
        if (strncmp(spec, prefix[i], n) == 0) {
            snprintf(path, size, "%s/%s", dirs[i], spec + n);
            if (i == 0) {
                char bak[1100];
                snprintf(bak, sizeof(bak), "%s.bak", path);
                if (access(bak, R_OK) == 0)
                    snprintf(path, size, "%s", bak);
            }
            return 1;
        }
    }
    return 0;
}

static void mkdirs(const char *file)
{
    char d[1100];
    snprintf(d, sizeof(d), "%s", file);
    for (char *p = d + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(d, 0777);
            *p = '/';
        }
}

static int copy_file(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    int ok = in && out;
    char buf[16384];
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof(buf), in)) > 0)
        ok = fwrite(buf, 1, n, out) == n;
    if (in)
        fclose(in);
    if (out && fclose(out) != 0)
        ok = 0;
    return ok;
}

static int parse_rgb(const char *text, unsigned int *out)
{
    char extra;
    return strlen(text) == 6 && strspn(text, "0123456789abcdefABCDEF") == 6 && sscanf(text, "%6x%c", out, &extra) == 1;
}

// A number from 0 to below limit, nothing else; -1
static int parse_number(const char *text, int limit)
{
    const size_t len = strlen(text);
    if (len < 1 || len > 2 || strspn(text, "0123456789") != len || atoi(text) >= limit)
        return -1;
    return atoi(text);
}

// One digit a tab, each an icon of the sheet or, when it may, x
static int parse_icons(const char *digits, int may_skip)
{
    if (strlen(digits) != LOOKGEN_TABS)
        return 0;
    for (int i = 0; i < LOOKGEN_TABS; i++) {
        const int icon = lookgen_value(digits[i]);
        if (!(may_skip && digits[i] == 'x') && (icon < 0 || icon >= LOOKGEN_ICONS))
            return 0;
    }
    return 1;
}

// Written beside its name, then put there: SRC may be the same file
static int write_png(const char *dst, const uint8_t *px, int w, int h)
{
    char tmp[1110];
    snprintf(tmp, sizeof(tmp), "%s.tmp", dst);
    if (stbi_write_png(tmp, w, h, 4, px, w * 4) && rename(tmp, dst) == 0)
        return 1;
    remove(tmp);
    fprintf(stderr, "accentgen: %s not made\n", dst);
    return 0;
}

static int make_look(char **arg)
{
    unsigned int accent, extra = 0;
    LookgenBar bar;
    int place = lookgen_find(LOOKGEN_PLACE_NAMES, LOOKGEN_PLACES, arg[0]);
    if (place < 0 || !lookgen_parse(arg[1], place == LOOKGEN_ROW ? LOOKGEN_ROW_SHAPES : LOOKGEN_BAR_SHAPES, &bar) ||
        !parse_rgb(arg[2], &accent) || (bar.colour >= LOOKGEN_PALETTE && !parse_rgb(arg[3], &extra))) {
        fprintf(stderr, "usage: accentgen --look PLACE SPEC RRGGBB EXTRA SRC DST\n");
        return 2;
    }
    bar.extra = extra;
    int w, h, n;
    uint8_t *px = stbi_load(arg[4], &w, &h, &n, 4);
    if (px == NULL || w < 48 || h < 12) { // too low for a line and its light: a theme's own may be 1 high
        fprintf(stderr, "accentgen: %s not read\n", arg[4]);
        stbi_image_free(px);
        return 1;
    }
    lookgen_draw(px, w, h, place, &bar, accent, px + ((size_t)(h / 2) * w + w / 2) * 4);
    png_zlib_setup();
    int ok = write_png(arg[5], px, w, h);
    stbi_image_free(px);
    return ok ? 0 : 1;
}

static uint8_t *load_sheet(const char *path, int want_w, int want_h)
{
    int w, h, n;
    uint8_t *sheet = stbi_load(path, &w, &h, &n, 1);
    if (sheet && w == want_w && h == want_h)
        return sheet;
    stbi_image_free(sheet);
    return NULL;
}

static int make_cards(char **arg)
{
    unsigned int accent;
    const int kind = parse_number(arg[0], LOOKGEN_CARDS);
    const char *digits = arg[1];
    if (kind < 0 || !parse_icons(digits, 1) || !parse_rgb(arg[3], &accent)) {
        fprintf(stderr, "usage: accentgen --cards KIND DIGITS SHEET RRGGBB OUT_DIR\n");
        return 2;
    }
    uint8_t *sheet = load_sheet(arg[2], LOOKGEN_CELL * LOOKGEN_ICONS, LOOKGEN_CELL * LOOKGEN_TABS), *card = malloc(LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4);
    int ok = sheet && card;
    if (!ok)
        fprintf(stderr, "accentgen: %s not read\n", arg[2]);
    png_zlib_setup();
    for (int i = 0; sheet && card && i < LOOKGEN_TABS * 2; i++) {
        if (digits[i / 2] == 'x')
            continue;
        char dst[1100];
        snprintf(dst, sizeof(dst), "%s/ic-%s-%c.png", arg[4], LOOKGEN_TAB_NAMES[i / 2], "nf"[i % 2]);
        lookgen_card(card, sheet, kind, i / 2, lookgen_value(digits[i / 2]), i % 2, accent);
        ok &= write_png(dst, card, LOOKGEN_CARD_W, LOOKGEN_CARD_H);
    }
    stbi_image_free(sheet);
    free(card);
    return ok ? 0 : 1;
}

static int write_scene(uint8_t *px, const char *dst)
{
    const size_t len = strlen(dst), size = (size_t)LOOKSCENE_W * LOOKSCENE_H * 4;
    if (len > 4 && strcmp(dst + len - 4, ".raw") == 0) {
        FILE *fp = fopen(dst, "wb");
        int ok = fp && fwrite(px, 1, size, fp) == size;
        if (fp && fclose(fp) != 0)
            ok = 0;
        if (!ok)
            remove(dst);
        return ok;
    }
    lookscene_turn(px);
    png_zlib_setup();
    return write_png(dst, px, LOOKSCENE_W, LOOKSCENE_H);
}

static int make_scene(char **arg)
{
    unsigned int accent;
    const int scene = parse_number(arg[0], LOOKSCENE_COUNT), level = parse_number(arg[2], 3);
    if (scene < 0 || level < 0 || !parse_rgb(arg[1], &accent)) {
        fprintf(stderr, "usage: accentgen --scene N RRGGBB LEVEL SHEET DST\n");
        return 2;
    }
    uint8_t *px = malloc((size_t)LOOKSCENE_W * LOOKSCENE_H * 4);
    if (px == NULL)
        return 1;
    uint8_t *sheet = lookscene_hasSheet(scene) ? load_sheet(arg[3], LOOKSCENE_W, LOOKSCENE_SHEET_H) : NULL;
    lookscene_draw(px, scene, accent, level, sheet);
    stbi_image_free(sheet);
    int ok = write_scene(px, arg[4]);
    free(px);
    return ok ? 0 : 1;
}

// The largest picture read, in bytes once decoded: a photo of 8 megapixels,
// 6 with transparency, less with 16 bits a color. Reading it takes two or
// three times as much, on a console with 128 MB
#define PICTURE_MAX (24 * 1000 * 1000)

static int make_picture(char **arg)
{
    const int dark = arg[0][0] - '0';
    if (strlen(arg[0]) != 1 || dark < 0 || dark > 2) {
        fprintf(stderr, "usage: accentgen --picture DARK SRC DST\n");
        return 2;
    }
    int w = 0, h = 0, n = 0;
    if (!stbi_info(arg[1], &w, &h, &n) || w < 1 || h < 1) {
        fprintf(stderr, "accentgen: %s not a PNG or JPG\n", arg[1]);
        return 1;
    }
    const int bpp = n == 2 || n == 4 ? 4 : 3;
    if ((long long)w * h * bpp * (stbi_is_16_bit(arg[1]) ? 2 : 1) > PICTURE_MAX) {
        fprintf(stderr, "accentgen: %s too large, %dx%d\n", arg[1], w, h);
        return 3;
    }
    uint8_t *src = stbi_load(arg[1], &w, &h, &n, bpp);
    uint8_t *px = src ? malloc((size_t)LOOKSCENE_W * LOOKSCENE_H * 4) : NULL;
    int ok = 0;
    if (px != NULL) {
        lookscene_fit(px, src, w, h, bpp);
        stbi_image_free(src);
        src = NULL;
        lookscene_darken(px, dark);
        ok = write_scene(px, arg[2]);
    }
    else
        fprintf(stderr, "accentgen: %s not read\n", arg[1]);
    stbi_image_free(src);
    free(px);
    return ok ? 0 : 1;
}

static int make_pane(char **arg)
{
    int w = 0, h = 0, n = 0, bw = 0, bh = 0;
    uint8_t *px = stbi_load(arg[1], &w, &h, &n, 4);
    uint8_t *bg = px ? stbi_load(arg[0], &bw, &bh, &n, 3) : NULL;
    int ok = 0;
    if (bg != NULL && bw == LOOKSCENE_W && bh == LOOKSCENE_H && w <= LOOKSCENE_W) {
        lookscene_pane(px, w, h, bg);
        png_zlib_setup();
        ok = write_png(arg[2], px, w, h);
    }
    else
        fprintf(stderr, "accentgen: %s or %s not usable\n", arg[0], arg[1]);
    stbi_image_free(bg);
    stbi_image_free(px);
    return ok ? 0 : 1;
}

static int make_icons(char **arg)
{
    const char *digits = arg[0];
    if (!parse_icons(digits, 0)) {
        fprintf(stderr, "usage: accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR\n");
        return 2;
    }
    int w, h, n, failed = 0;
    uint8_t *sheet = load_sheet(arg[1], LOOKGEN_CELL * LOOKGEN_ICONS, LOOKGEN_CELL * LOOKGEN_TABS);
    int ok = sheet != NULL;
    const size_t size = LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4;
    uint8_t *made = malloc(size), *games[2];
    for (int s = 0; s < 2; s++) {
        games[s] = stbi_load(arg[2 + s], &w, &h, &n, 4);
        ok = ok && made && games[s] && w == LOOKGEN_CARD_W && h == LOOKGEN_CARD_H;
    }
    png_zlib_setup();
    for (int i = 0; ok && i < LOOKGEN_TABS * 2; i++) {
        const int tab = i / 2, icon = lookgen_value(digits[tab]);
        if (icon == 0)
            continue;
        char dst[1100], tmp[1110];
        snprintf(dst, sizeof(dst), "%s/ic-%s-%c.png", arg[4], LOOKGEN_TAB_NAMES[tab], "nf"[i % 2]);
        snprintf(tmp, sizeof(tmp), "%s.tmp", dst);
        memcpy(made, games[i % 2], size);
        lookgen_icon(made, sheet, tab, icon);
        if (!stbi_write_png(tmp, LOOKGEN_CARD_W, LOOKGEN_CARD_H, 4, made, LOOKGEN_CARD_W * 4) || rename(tmp, dst) != 0) {
            remove(tmp);
            fprintf(stderr, "accentgen: %s not made\n", dst);
            failed = 1;
        }
    }
    if (!ok)
        fprintf(stderr, "accentgen: the icons' pictures not read\n");
    stbi_image_free(sheet);
    stbi_image_free(games[0]);
    stbi_image_free(games[1]);
    free(made);
    return ok && !failed ? 0 : 1;
}

int main(int argc, char **argv)
{
    unsigned int accent;
    char extra;
    if (argc == 3 && strcmp(argv[1], "--palette") == 0) {
        if (strlen(argv[2]) != 6 || sscanf(argv[2], "%6x%c", &accent, &extra) != 1) {
            fprintf(stderr, "usage: accentgen --palette RRGGBB\n");
            return 2;
        }
        uint32_t pal[3];
        agen_palette(accent, pal);
        printf("%06X %06X %06X\n", (unsigned int)pal[0], (unsigned int)pal[1], (unsigned int)pal[2]);
        return 0;
    }
    if (argc == 8 && strcmp(argv[1], "--look") == 0)
        return make_look(argv + 2);
    if (argc == 7 && strcmp(argv[1], "--cards") == 0)
        return make_cards(argv + 2);
    if (argc == 7 && strcmp(argv[1], "--scene") == 0)
        return make_scene(argv + 2);
    if (argc == 5 && strcmp(argv[1], "--picture") == 0)
        return make_picture(argv + 2);
    if (argc == 5 && strcmp(argv[1], "--pane") == 0)
        return make_pane(argv + 2);
    if (argc == 7 && strcmp(argv[1], "--icons") == 0)
        return make_icons(argv + 2);
    if (argc != 7 || strlen(argv[1]) != 6 || sscanf(argv[1], "%6x%c", &accent, &extra) != 1) {
        fprintf(stderr, "usage: accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR\n"
                        "       accentgen --palette RRGGBB\n"
                        "       accentgen --look PLACE SPEC RRGGBB EXTRA SRC DST\n"
                        "       accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR\n"
                        "       accentgen --cards KIND DIGITS SHEET RRGGBB OUT_DIR\n"
                        "       accentgen --scene N RRGGBB LEVEL SHEET DST\n"
                        "       accentgen --picture DARK SRC DST\n"
                        "       accentgen --pane BACKGROUND SRC DST\n");
        return 2;
    }
    dirs[0] = argv[3], dirs[1] = argv[4], dirs[2] = argv[5];
    const char *out_dir = argv[6];
    FILE *recipe = fopen(argv[2], "r");
    if (recipe == NULL) {
        fprintf(stderr, "accentgen: %s: %s\n", argv[2], strerror(errno));
        return 1;
    }
    png_zlib_setup();
    char line[1024], last_dir[1100] = "";
    int made = 0, failed = 0;
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    while (fgets(line, sizeof(line), recipe)) {
        AgenLine l;
        if (!agen_parseLine(line, &l))
            continue;
        char dst[1100], src[1100], src2[1100];
        snprintf(dst, sizeof(dst), "%s/%s", out_dir, l.out);
        // its folders made once, not for every picture (the recipe lists a
        // folder's pictures together)
        const char *slash = strrchr(dst, '/');
        size_t dlen = slash ? (size_t)(slash - dst) : 0;
        if (dlen != strlen(last_dir) || strncmp(dst, last_dir, dlen) != 0) {
            mkdirs(dst);
            snprintf(last_dir, sizeof(last_dir), "%.*s", (int)dlen, dst);
        }
        int ok = 0;
        if (l.op == AGEN_GRADIENT) {
            uint8_t *px = malloc((size_t)AGEN_GRADIENT_W * AGEN_GRADIENT_H * 4);
            if (px != NULL) {
                agen_gradient(px, acc);
                ok = stbi_write_png(dst, AGEN_GRADIENT_W, AGEN_GRADIENT_H, 4, px, AGEN_GRADIENT_W * 4);
                free(px);
            }
        }
        else if (!source(l.src, src, sizeof(src)) || (l.op == AGEN_LIN && !source(l.src2, src2, sizeof(src2))))
            ok = 0;
        else if (l.op == AGEN_COPY)
            ok = copy_file(src, dst);
        else {
            int w, h, n, w2 = 0, h2 = 0;
            uint8_t *px = stbi_load(src, &w, &h, &n, 4), *px2 = NULL;
            if (px != NULL && l.op == AGEN_LIN)
                px2 = stbi_load(src2, &w2, &h2, &n, 4);
            if (px != NULL && (l.op != AGEN_LIN || (px2 != NULL && w2 == w && h2 == h))) {
                agen_apply(&l, px, px2, w, h, accent);
                ok = stbi_write_png(dst, w, h, 4, px, w * 4);
            }
            stbi_image_free(px);
            stbi_image_free(px2);
        }
        if (ok)
            made++;
        else {
            remove(dst);
            fprintf(stderr, "accentgen: %s not made\n", l.out);
            failed++;
        }
    }
    fclose(recipe);
    fprintf(stderr, "accentgen: %06X, %d pictures made, %d failed\n", accent, made, failed);
    return failed > 0 || made == 0 ? 1 : 0;
}
