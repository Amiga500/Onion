// accentgen: the custom accent colour's pictures (Tweaks > Look and feel >
// Accent colour > Custom, 4.6.2), made on the console.
//
//   accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR
//   accentgen --palette RRGGBB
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
    if (argc != 7 || strlen(argv[1]) != 6 || sscanf(argv[1], "%6x%c", &accent, &extra) != 1) {
        fprintf(stderr, "usage: accentgen RRGGBB RECIPE THEME_DIR RED_DIR EDITOR_DIR OUT_DIR\n"
                        "       accentgen --palette RRGGBB\n");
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
