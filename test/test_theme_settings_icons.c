/**
 * @file test_theme_settings_icons.c
 * @brief Settings icons a theme lacks, made to match its own
 *
 * theme/settings_icons.h on pictures made here, then the themeSettingsIcons
 * program itself on folders of real PNG files (a theme, the built-in skin,
 * the profile overrides).
 *
 * Build and run: make -f Makefile.unit test_theme_settings_icons
 */

#include "onion_test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../src/pngresize/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/pngresize/stb_image_write.h"

#include "theme/settings_icons.h"

#define TEST_DIR "/tmp/onion_test_settings_icons"
#ifndef TSI_BIN
#define TSI_BIN "../build_test/themeSettingsIcons"
#endif

/* A w x h picture with a filled square of side s, colour c, at (x, y); the
 * rest clear. */
static SiImage square(int w, int h, int x, int y, int s, uint8_t r, uint8_t g, uint8_t b)
{
    SiImage im = si_new(w, h);
    for (int j = y; j < y + s && j < h; j++)
        for (int i = x; i < x + s && i < w; i++) {
            uint8_t *p = si_at(&im, i, j);
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    return im;
}

static void save(const char *path, const SiImage *im)
{
    stbi_write_png(path, im->w, im->h, 4, im->px, im->w * 4);
}

static SiImage load(const char *path)
{
    SiImage im = {0, 0, NULL};
    int w, h, n;
    uint8_t *px = stbi_load(path, &w, &h, &n, 4);
    if (px) {
        im.w = w;
        im.h = h;
        im.px = px;
    }
    return im;
}

static bool exists(const char *path) { return access(path, F_OK) == 0; }

static bool file_has_line(const char *path, const char *line)
{
    FILE *fp = fopen(path, "r");
    char buf[256];
    bool found = false;
    while (fp && fgets(buf, sizeof buf, fp)) {
        buf[strcspn(buf, "\n")] = '\0';
        found |= strcmp(buf, line) == 0;
    }
    if (fp)
        fclose(fp);
    return found;
}

/* ---- the logic ---- */

TEST(copy_saved_again_is_the_same_picture)
{
    SiImage a = square(48, 48, 0, 0, 48, 255, 255, 255);
    SiImage b = square(48, 48, 0, 0, 48, 250, 251, 249); /* within 8 levels */
    ASSERT_TRUE(si_samePixels(&a, &b));
    si_at(&b, 10, 10)[0] = 200;
    ASSERT_FALSE(si_samePixels(&a, &b));
    /* clear pixels: only the alpha counts */
    SiImage c = si_new(8, 8), d = si_new(8, 8);
    si_at(&c, 1, 1)[0] = 255;
    ASSERT_TRUE(si_samePixels(&c, &d));
    SiImage e = si_new(8, 9);
    ASSERT_FALSE(si_samePixels(&c, &e));
    si_free(&a);
    si_free(&b);
    si_free(&c);
    si_free(&d);
    si_free(&e);
}

TEST(main_colour_is_the_most_common_solid_one)
{
    SiImage im = square(32, 32, 0, 0, 20, 120, 60, 200); /* violet, 400 px */
    for (int y = 25; y < 27; y++)
        for (int x = 0; x < 10; x++) { /* 20 px of black */
            uint8_t *p = si_at(&im, x, y);
            p[0] = p[1] = p[2] = 0;
            p[3] = 255;
        }
    uint8_t c[3];
    ASSERT_TRUE(si_mainColour(&im, false, c));
    ASSERT_EQ(c[0], 120);
    ASSERT_EQ(c[1], 60);
    ASSERT_EQ(c[2], 200);
    SiImage clear = si_new(8, 8);
    ASSERT_FALSE(si_mainColour(&clear, false, c));
    si_free(&im);
    si_free(&clear);
}

TEST(vote_is_by_icon_not_by_pixel)
{
    /* one big filled grey icon, three thin violet ones: violet wins */
    SiImage big = square(48, 48, 0, 0, 48, 128, 128, 128);
    SiImage v1 = square(48, 48, 20, 20, 6, 120, 60, 200);
    SiImage v2 = square(48, 48, 20, 20, 6, 124, 64, 196);
    SiImage v3 = square(48, 48, 20, 20, 6, 116, 58, 204);
    const SiImage *own[] = {&big, &v1, &v2, &v3};
    uint8_t c[3];
    ASSERT_TRUE(si_vote(own, 4, false, c));
    ASSERT_EQ(c[0], 120);
    ASSERT_EQ(c[1], 61);
    ASSERT_EQ(c[2], 200);
    si_free(&big);
    si_free(&v1);
    si_free(&v2);
    si_free(&v3);
}

TEST(white_theme_icons_keep_the_borrowed_ones_white)
{
    SiImage w1 = square(48, 48, 0, 0, 40, 255, 255, 255);
    SiImage w2 = square(48, 48, 0, 0, 40, 250, 250, 250);
    const SiImage *own[] = {&w1, &w2};
    SiImage dark = square(64, 64, 0, 0, 64, 20, 20, 20);
    uint8_t c[3];
    ASSERT_FALSE(si_colourFor(own, 2, &dark, c));
    si_free(&w1);
    si_free(&w2);
    si_free(&dark);
}

TEST(white_icons_with_outlines_on_a_light_background_take_the_outline)
{
    /* BMO-like: white drawings with dark green outlines, light background */
    SiImage o1 = square(48, 48, 0, 0, 40, 30, 90, 60);
    SiImage o2 = square(48, 48, 0, 0, 40, 30, 90, 60);
    for (int k = 0; k < 2; k++) {
        SiImage *o = k ? &o2 : &o1;
        for (int y = 4; y < 36; y++) /* the white inside, larger than the outline */
            for (int x = 4; x < 36; x++) {
                uint8_t *p = si_at(o, x, y);
                p[0] = p[1] = p[2] = 255;
            }
    }
    const SiImage *own[] = {&o1, &o2};
    SiImage light = square(64, 64, 0, 0, 64, 230, 230, 220);
    uint8_t c[3];
    ASSERT_TRUE(si_colourFor(own, 2, &light, c));
    ASSERT_EQ(c[0], 30);
    ASSERT_EQ(c[1], 90);
    ASSERT_EQ(c[2], 60);
    SiImage dark = square(64, 64, 0, 0, 64, 20, 20, 20);
    ASSERT_FALSE(si_colourFor(own, 2, &dark, c));
    si_free(&o1);
    si_free(&o2);
    si_free(&light);
    si_free(&dark);
}

TEST(icons_of_every_colour_keep_the_borrowed_ones_white)
{
    /* pixel art: each icon its own colour (Game Boy Scouts, Dragon Ball) */
    SiImage a = square(48, 48, 0, 0, 40, 220, 30, 30);
    SiImage b = square(48, 48, 0, 0, 40, 30, 200, 40);
    SiImage c = square(48, 48, 0, 0, 40, 40, 60, 220);
    SiImage d = square(48, 48, 0, 0, 40, 230, 200, 20);
    const SiImage *own[] = {&a, &b, &c, &d};
    SiImage dark = square(64, 64, 0, 0, 64, 20, 20, 20);
    uint8_t col[3];
    ASSERT_FALSE(si_colourFor(own, 4, &dark, col));
    si_free(&a);
    si_free(&b);
    si_free(&c);
    si_free(&d);
    si_free(&dark);
}

TEST(a_colour_lost_on_the_background_keeps_them_white)
{
    /* red icons on a red background (Beneath The Mask), black on black
     * (Contra Miyoo): white instead */
    SiImage r1 = square(48, 48, 0, 0, 40, 200, 20, 20);
    SiImage r2 = square(48, 48, 0, 0, 40, 205, 25, 25);
    const SiImage *own[] = {&r1, &r2};
    SiImage red = square(64, 64, 0, 0, 64, 210, 30, 30);
    SiImage black = square(64, 64, 0, 0, 64, 10, 10, 10);
    uint8_t col[3];
    ASSERT_FALSE(si_colourFor(own, 2, &red, col));
    ASSERT_TRUE(si_colourFor(own, 2, &black, col)); /* red on black shows */
    SiImage k1 = square(48, 48, 0, 0, 40, 5, 5, 5);
    SiImage k2 = square(48, 48, 0, 0, 40, 8, 8, 8);
    const SiImage *dark_own[] = {&k1, &k2};
    ASSERT_FALSE(si_colourFor(dark_own, 2, &black, col));
    si_free(&r1);
    si_free(&r2);
    si_free(&red);
    si_free(&black);
    si_free(&k1);
    si_free(&k2);
}

TEST(black_outlines_on_a_darker_background_keep_them_white)
{
    /* pixel art with black outlines, the most common colour of each icon,
     * and a different fill (Super Onion Entertainment System Remix, its
     * background at luma 79, black 32 to 46 % of each icon): white; on a
     * light background (System 9) the black still shows and is taken; icons
     * filled with black keep it */
    static const uint8_t fill[3][3] = {{128, 128, 200}, {255, 181, 0}, {72, 160, 104}};
    SiImage o[3];
    for (int k = 0; k < 3; k++) {
        o[k] = square(48, 48, 0, 0, 40, 0, 0, 0);
        /* black 576 of 1600 pixels (36 %); the fill, half its colour and
         * half white, 512 each */
        for (int y = 4; y < 36; y++)
            for (int x = 4; x < 36; x++) {
                uint8_t *p = si_at(&o[k], x, y);
                p[0] = y < 20 ? fill[k][0] : 255;
                p[1] = y < 20 ? fill[k][1] : 255;
                p[2] = y < 20 ? fill[k][2] : 255;
            }
    }
    const SiImage *own[] = {&o[0], &o[1], &o[2]};
    SiImage darker = square(64, 64, 0, 0, 64, 79, 79, 79);
    SiImage light = square(64, 64, 0, 0, 64, 249, 249, 249);
    uint8_t col[3];
    ASSERT_FALSE(si_colourFor(own, 3, &darker, col));
    ASSERT_TRUE(si_colourFor(own, 3, &light, col));
    ASSERT_EQ(col[0], 0);
    ASSERT_EQ(col[1], 0);
    ASSERT_EQ(col[2], 0);
    /* icons filled with black (999-in-1) keep it on the same background */
    SiImage f1 = square(48, 48, 0, 0, 40, 0, 0, 0);
    SiImage f2 = square(48, 48, 0, 0, 40, 4, 4, 4);
    const SiImage *filled[] = {&f1, &f2};
    ASSERT_TRUE(si_colourFor(filled, 2, &darker, col));
    ASSERT_EQ(col[0], 2);
    si_free(&f1);
    si_free(&f2);
    for (int k = 0; k < 3; k++)
        si_free(&o[k]);
    si_free(&darker);
    si_free(&light);
}

TEST(tint_keeps_shading_and_transparency)
{
    SiImage im = si_new(2, 1);
    uint8_t *a = si_at(&im, 0, 0), *b = si_at(&im, 1, 0);
    a[0] = a[1] = a[2] = 255;
    a[3] = 255;
    b[0] = b[1] = b[2] = 128;
    b[3] = 100;
    const uint8_t violet[3] = {120, 60, 200};
    si_tint(&im, violet);
    ASSERT_EQ(a[0], 120);
    ASSERT_EQ(a[2], 200);
    ASSERT_EQ(a[3], 255);
    ASSERT_EQ(b[0], 60); /* half the grey, half the colour */
    ASSERT_EQ(b[3], 100);
    si_free(&im);
}

TEST(fit_takes_the_theme_icons_size_and_place)
{
    /* the theme's: 32 x 32 pictures, a 20 px drawing at (8, 8) */
    SiImage t1 = square(32, 32, 8, 8, 20, 120, 60, 200);
    SiImage t2 = square(32, 32, 8, 8, 20, 120, 60, 200);
    const SiImage *own[] = {&t1, &t2};
    SiLayout l;
    ASSERT_TRUE(si_layout(own, 2, &l));
    ASSERT_EQ(l.size, 20);
    ASSERT_EQ(l.width, 32);
    /* the built-in: a 48 px drawing filling its 48 x 48 picture */
    SiImage stock = square(48, 48, 0, 0, 48, 255, 255, 255);
    SiImage fitted = si_fit(&stock, &l);
    ASSERT_EQ(fitted.w, 32);
    ASSERT_EQ(fitted.h, 32);
    int bx, by, bw, bh;
    ASSERT_TRUE(si_box(&fitted, &bx, &by, &bw, &bh));
    ASSERT_EQ(bw, 20);
    ASSERT_EQ(bh, 20);
    ASSERT_EQ(bx, 8);
    ASSERT_EQ(by, 8);
    si_free(&t1);
    si_free(&t2);
    si_free(&stock);
    si_free(&fitted);
}

TEST(fit_never_makes_an_icon_larger)
{
    SiImage t1 = square(64, 64, 2, 2, 60, 0, 0, 0);
    const SiImage *own[] = {&t1};
    SiLayout l;
    ASSERT_TRUE(si_layout(own, 1, &l));
    SiImage stock = square(48, 48, 0, 0, 48, 255, 255, 255);
    SiImage fitted = si_fit(&stock, &l);
    int bx, by, bw, bh;
    ASSERT_TRUE(si_box(&fitted, &bx, &by, &bw, &bh));
    ASSERT_EQ(bw, 48); /* kept at 48, not grown to 60 */
    ASSERT_EQ(fitted.w, 64);
    si_free(&t1);
    si_free(&stock);
    si_free(&fitted);
}

/* ---- the program, on files ---- */

static const char *const NAMES[] = {"icon-Shutdown.png", "icon-brightness-48.png",
                                    "icon-setting-wifi.png", "color.png", "icon-theme.png",
                                    "fixit.png", "icon-language-48.png", "sound-icon.png",
                                    "icon-device-info-48.png"};

static void setup(void)
{
    if (system("rm -rf " TEST_DIR " && mkdir -p " TEST_DIR "/stock " TEST_DIR "/Violet/skin " TEST_DIR
               "/Complete/skin " TEST_DIR "/profile/skin") != 0)
        fprintf(stderr, "setup failed\n");
    char path[512];
    SiImage white = square(48, 48, 0, 0, 48, 255, 255, 255);
    SiImage violet = square(32, 32, 8, 8, 20, 120, 60, 200);
    for (int i = 0; i < 9; i++) {
        snprintf(path, sizeof path, TEST_DIR "/stock/%s", NAMES[i]);
        save(path, &white);
        snprintf(path, sizeof path, TEST_DIR "/Complete/skin/%s", NAMES[i]);
        save(path, &violet);
        /* Violet: its own icons, but no Wi-Fi, the stock Tweaks copied in,
         * and no Themes (the user has their own in the overrides) */
        if (strcmp(NAMES[i], "icon-setting-wifi.png") && strcmp(NAMES[i], "fixit.png") &&
            strcmp(NAMES[i], "icon-theme.png")) {
            snprintf(path, sizeof path, TEST_DIR "/Violet/skin/%s", NAMES[i]);
            save(path, &violet);
        }
    }
    if (system("cp " TEST_DIR "/stock/fixit.png " TEST_DIR "/Violet/skin/fixit.png") != 0)
        fprintf(stderr, "cp failed\n");
    SiImage mine = square(32, 32, 0, 0, 32, 10, 200, 10);
    save(TEST_DIR "/profile/skin/icon-theme.png", &mine);
    si_free(&white);
    si_free(&violet);
    si_free(&mine);
}

static int run(const char *theme)
{
    char cmd[1024];
    snprintf(cmd, sizeof cmd, TSI_BIN " %s " TEST_DIR "/stock " TEST_DIR "/profile/skin > /dev/null",
             theme);
    return system(cmd);
}

TEST(missing_and_copied_icons_are_made_like_the_themes_own)
{
    setup();
    ASSERT_EQ(system("cd " TEST_DIR "/Violet && md5sum skin/* > ../violet.md5"), 0);
    ASSERT_EQ(run(TEST_DIR "/Violet/"), 0);

    SiImage wifi = load(TEST_DIR "/profile/skin/icon-setting-wifi.png");
    ASSERT_TRUE(si_valid(&wifi));
    ASSERT_EQ(wifi.w, 32);
    uint8_t c[3];
    ASSERT_TRUE(si_mainColour(&wifi, false, c));
    ASSERT_EQ(c[0], 120);
    ASSERT_EQ(c[2], 200);
    int bx, by, bw, bh;
    ASSERT_TRUE(si_box(&wifi, &bx, &by, &bw, &bh));
    ASSERT_EQ(bw, 20);
    ASSERT_EQ(bx, 8);
    ASSERT_TRUE(exists(TEST_DIR "/profile/skin/fixit.png")); /* the copied stock one */

    /* the user's own override stays as it is, and counts as the theme's */
    SiImage mine = load(TEST_DIR "/profile/skin/icon-theme.png");
    ASSERT_TRUE(si_mainColour(&mine, false, c));
    ASSERT_EQ(c[1], 200);
    ASSERT_EQ(mine.w, 32);

    /* the theme is never changed */
    ASSERT_EQ(system("cd " TEST_DIR "/Violet && md5sum -c --quiet ../violet.md5"), 0);
    ASSERT_FALSE(exists(TEST_DIR "/Violet/skin/icon-setting-wifi.png"));

    /* the list names exactly the files made */
    const char *list = TEST_DIR "/profile/skin/.settings_icons_files";
    ASSERT_TRUE(file_has_line(list, "icon-setting-wifi.png"));
    ASSERT_TRUE(file_has_line(list, "fixit.png"));
    ASSERT_FALSE(file_has_line(list, "icon-theme.png"));
    ASSERT_FALSE(file_has_line(list, "color.png"));
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/color.png"));
    ASSERT_EQ(system("ls " TEST_DIR "/profile/skin/*.tmp > /dev/null 2>&1"), 512);
    si_free(&wifi);
    si_free(&mine);
}

TEST(another_theme_takes_the_icons_made_for_the_last_one_away)
{
    setup();
    ASSERT_EQ(run(TEST_DIR "/Violet/"), 0);
    ASSERT_TRUE(exists(TEST_DIR "/profile/skin/icon-setting-wifi.png"));
    ASSERT_EQ(run(TEST_DIR "/Complete/"), 0); /* has all its icons */
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/icon-setting-wifi.png"));
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/fixit.png"));
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/.settings_icons_files"));
    ASSERT_TRUE(exists(TEST_DIR "/profile/skin/icon-theme.png")); /* the user's */
}

TEST(a_list_naming_other_files_removes_none_of_them)
{
    setup();
    FILE *fp = fopen(TEST_DIR "/profile/skin/.settings_icons_files", "w");
    ASSERT_TRUE(fp != NULL);
    fputs("icon-theme.png.bak\n../../Violet/skin/color.png\nbackground.png\n", fp);
    fclose(fp);
    SiImage bg = square(8, 8, 0, 0, 8, 1, 2, 3);
    save(TEST_DIR "/profile/skin/background.png", &bg);
    si_free(&bg);
    ASSERT_EQ(run(""), 0); /* no theme: only removes its own */
    ASSERT_TRUE(exists(TEST_DIR "/Violet/skin/color.png"));
    ASSERT_TRUE(exists(TEST_DIR "/profile/skin/background.png"));
    ASSERT_TRUE(exists(TEST_DIR "/profile/skin/icon-theme.png"));
}

TEST(a_theme_with_no_icons_of_its_own_gets_none)
{
    setup();
    ASSERT_EQ(system("mkdir -p " TEST_DIR "/Bare/skin && rm -f " TEST_DIR "/profile/skin/icon-theme.png"), 0);
    ASSERT_EQ(run(TEST_DIR "/Bare/"), 0);
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/icon-setting-wifi.png"));
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/.settings_icons_files"));
}

TEST(the_builtin_skin_itself_gets_none)
{
    setup();
    ASSERT_EQ(system("mkdir -p " TEST_DIR "/Builtin && ln -s " TEST_DIR "/stock " TEST_DIR "/Builtin/skin"), 0);
    ASSERT_EQ(run(TEST_DIR "/Builtin/"), 0);
    ASSERT_FALSE(exists(TEST_DIR "/profile/skin/.settings_icons_files"));
}

int main(void)
{
    printf("\n=== themeSettingsIcons: Settings icons a theme lacks ===\n\n");
    RUN_TEST(copy_saved_again_is_the_same_picture);
    RUN_TEST(main_colour_is_the_most_common_solid_one);
    RUN_TEST(vote_is_by_icon_not_by_pixel);
    RUN_TEST(white_theme_icons_keep_the_borrowed_ones_white);
    RUN_TEST(white_icons_with_outlines_on_a_light_background_take_the_outline);
    RUN_TEST(icons_of_every_colour_keep_the_borrowed_ones_white);
    RUN_TEST(a_colour_lost_on_the_background_keeps_them_white);
    RUN_TEST(black_outlines_on_a_darker_background_keep_them_white);
    RUN_TEST(tint_keeps_shading_and_transparency);
    RUN_TEST(fit_takes_the_theme_icons_size_and_place);
    RUN_TEST(fit_never_makes_an_icon_larger);
    RUN_TEST(missing_and_copied_icons_are_made_like_the_themes_own);
    RUN_TEST(another_theme_takes_the_icons_made_for_the_last_one_away);
    RUN_TEST(a_list_naming_other_files_removes_none_of_them);
    RUN_TEST(a_theme_with_no_icons_of_its_own_gets_none);
    RUN_TEST(the_builtin_skin_itself_gets_none);
    if (system("rm -rf " TEST_DIR) != 0)
        fprintf(stderr, "rm failed\n");
    TEST_REPORT();
    return test_failures > 0 ? 1 : 0;
}
