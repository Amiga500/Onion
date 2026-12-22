// accentgen: the custom accent colour's pictures (Tweaks > Look and feel >
// Accent colour > Custom, 4.6.2), made on the console.
//
//   accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR
//   accentgen --palette RRGGBB
//   accentgen --look SHAPE COLOUR RRGGBB SRC DST
//   accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR
//
// --look makes a bar or a selected row of the Look editor (theme/
// look_gen.h, its names for SHAPE and COLOUR) as large as the picture SRC
// it replaces, through DST.tmp (SRC may be DST).
//
// --icons makes the home cards (ic-<tab>-n.png and -f.png) of the tabs whose
// digit, in LOOKGEN_TABS' order, is 1..4: SHEET's icon in place of Games' on
// its two cards (theme/look_gen.h). Each through a .tmp.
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
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "./png_zlib.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "theme/accent_gen.h"
#include "theme/look_gen.h"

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

static int make_look(char **arg)
{
    unsigned int accent;
    char extra, tmp[1100];
    int shape = lookgen_find(LOOKGEN_SHAPE_NAMES, LOOKGEN_SHAPES, arg[0]);
    int colour = lookgen_find(LOOKGEN_COLOUR_NAMES, LOOKGEN_COLOURS, arg[1]);
    if (shape < 0 || colour < 0 || strlen(arg[2]) != 6 || sscanf(arg[2], "%6x%c", &accent, &extra) != 1) {
        fprintf(stderr, "usage: accentgen --look SHAPE COLOUR RRGGBB SRC DST\n");
        return 2;
    }
    int w, h, n;
    uint8_t *px = stbi_load(arg[3], &w, &h, &n, 4), rgba[4];
    if (px == NULL) {
        fprintf(stderr, "accentgen: %s not read\n", arg[3]);
        return 1;
    }
    lookgen_colour(shape, colour, accent, px + ((size_t)(h / 2) * w + w / 2) * 4, rgba);
    lookgen_draw(px, w, h, shape, rgba);
    png_zlib_setup();
    snprintf(tmp, sizeof(tmp), "%s.tmp", arg[4]);
    int ok = stbi_write_png(tmp, w, h, 4, px, w * 4) && rename(tmp, arg[4]) == 0;
    stbi_image_free(px);
    if (!ok) {
        remove(tmp);
        fprintf(stderr, "accentgen: %s not made\n", arg[4]);
    }
    return ok ? 0 : 1;
}

static int make_icons(char **arg)
{
    const char *digits = arg[0];
    if (strlen(digits) != LOOKGEN_TABS || strspn(digits, "01234") != LOOKGEN_TABS) {
        fprintf(stderr, "usage: accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR\n");
        return 2;
    }
    int w, h, n, failed = 0;
    uint8_t *sheet = stbi_load(arg[1], &w, &h, &n, 1);
    int ok = sheet && w == LOOKGEN_CELL * LOOKGEN_ICONS && h == LOOKGEN_CELL * LOOKGEN_TABS;
    const size_t size = LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4;
    uint8_t *made = malloc(size), *games[2];
    for (int s = 0; s < 2; s++) {
        games[s] = stbi_load(arg[2 + s], &w, &h, &n, 4);
        ok = ok && made && games[s] && w == LOOKGEN_CARD_W && h == LOOKGEN_CARD_H;
    }
    png_zlib_setup();
    for (int i = 0; ok && i < LOOKGEN_TABS * 2; i++) {
        const int tab = i / 2, icon = digits[tab] - '0';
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
    if (argc == 7 && strcmp(argv[1], "--look") == 0)
        return make_look(argv + 2);
    if (argc == 7 && strcmp(argv[1], "--icons") == 0)
        return make_icons(argv + 2);
    if (argc != 7 || strlen(argv[1]) != 6 || sscanf(argv[1], "%6x%c", &accent, &extra) != 1) {
        fprintf(stderr, "usage: accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR\n"
                        "       accentgen --palette RRGGBB\n"
                        "       accentgen --look SHAPE COLOUR RRGGBB SRC DST\n"
                        "       accentgen --icons DIGITS SHEET GAMES_N GAMES_F OUT_DIR\n");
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
