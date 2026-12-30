// Gallery: pictures read on the side (src/gallery/pictures.h), their size in
// a box (canvas_picture.h).
#define _GNU_SOURCE
#include "onion_test.h"
#include <time.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../src/pngresize/stb_image.h"
#pragma GCC diagnostic pop
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/pngresize/stb_image_write.h"

#include "theme/render/canvas_picture.h"

#include "../src/fileExplorer/files.h"
#include "../src/gallery/list.h"
#include "../src/gallery/pictures.h"

static char dir[] = "/tmp/test_gallery.XXXXXX";

static char *make(int i, int w, int h, unsigned char red)
{
    static char path[64][64];
    unsigned char *px = calloc(w * h, 3);
    for (int k = 0; k < w * h; k++)
        px[k * 3] = red;
    snprintf(path[i], sizeof(path[i]), "%s/%d.png", dir, i);
    stbi_write_png(path[i], w, h, 3, px, w * 3);
    free(px);
    return path[i];
}

static bool wait_for(const char *path, bool large) // up to 10 s
{
    const struct timespec t = {0, 2000000};
    for (int i = 0; i < 5000; i++, nanosleep(&t, NULL)) {
        pthread_mutex_lock(&gp.lock);
        const bool there = gp_find(path, large) != NULL;
        pthread_mutex_unlock(&gp.lock);
        if (there)
            return true;
    }
    return false;
}

TEST(size_in_a_box)
{
    int w, h;
    picture_size(640, 480, 176, 110, &w, &h);
    ASSERT_EQ(146, w);
    ASSERT_EQ(110, h);
    picture_size(752, 560, 640, 480, &w, &h); // the Mini v4's screenshots
    ASSERT_EQ(640, w);
    ASSERT_EQ(476, h);
    picture_size(16, 16, 640, 480, &w, &h); // whole steps
    ASSERT_EQ(480, w);
    ASSERT_EQ(480, h);
    picture_size(16000, 1, 176, 110, &w, &h);
    ASSERT_EQ(176, w);
    ASSERT_EQ(1, h);
    picture_size(1, 16000, 176, 110, &w, &h);
    ASSERT_EQ(1, w);
    ASSERT_EQ(110, h);
}

TEST(read_on_the_side_and_kept)
{
    GpWant w[2] = {{make(0, 640, 480, 200), false}, {make(1, 320, 240, 90), true}};
    gp_ask(w, 2);
    ASSERT_TRUE(wait_for(w[0].path, false));
    ASSERT_TRUE(wait_for(w[1].path, true));
    pthread_mutex_lock(&gp.lock);
    GpPicture *p = gp_find(w[0].path, false);
    ASSERT_TRUE(p->px && p->w == 146 && p->h == 110);
    ASSERT_EQ(200 << 16, (int)(p->px[50 * 146 + 70] & 0xFFFFFF));
    ASSERT_EQ(640, gp_find(w[1].path, true)->w);
    pthread_mutex_unlock(&gp.lock);
}

TEST(a_damaged_one_is_said_once)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/bad.png", dir);
    FILE *f = fopen(path, "w");
    fputs("not a picture", f);
    fclose(f);
    GpWant w = {path, false};
    gp_ask(&w, 1);
    ASSERT_TRUE(wait_for(path, false));
    pthread_mutex_lock(&gp.lock);
    ASSERT_TRUE(!gp_find(path, false)->px && gp_find(path, false)->why);
    const unsigned fresh = gp.fresh;
    pthread_mutex_unlock(&gp.lock);
    usleep(30000);
    pthread_mutex_lock(&gp.lock);
    ASSERT_EQ(fresh, gp.fresh); // not read again and again
    pthread_mutex_unlock(&gp.lock);
}

// A good one of too many points: the grid said "Damaged"
TEST(a_too_large_one_is_not_a_damaged_one)
{
    int w, h;
    const char *why = "";
    ASSERT_TRUE(!picture_read(make(30, 3100, 2100, 1), 0, &w, &h, &why));
    ASSERT_STREQ(PICTURE_TOO_LARGE, why);
}

TEST(only_the_last_ones_stay)
{
    GpWant w[GP_LARGE + 2];
    for (int i = 0; i < GP_LARGE + 2; i++) {
        w[i] = (GpWant){make(10 + i, 40, 30, i), true};
        gp_ask(&w[i], 1);
        ASSERT_TRUE(wait_for(w[i].path, true));
    }
    pthread_mutex_lock(&gp.lock);
    ASSERT_TRUE(!gp_find(w[0].path, true));
    ASSERT_TRUE(!gp_find(w[1].path, true));
    for (int i = 2; i < GP_LARGE + 2; i++)
        ASSERT_TRUE(gp_find(w[i].path, true) != NULL);
    pthread_mutex_unlock(&gp.lock);
}

TEST(another_picture_with_the_same_name)
{
    GpWant w = {make(20, 40, 30, 10), false};
    gp_ask(&w, 1);
    ASSERT_TRUE(wait_for(w.path, false));
    gp_forget(w.path);
    make(20, 40, 30, 250);
    gp_ask(&w, 1);
    ASSERT_TRUE(wait_for(w.path, false));
    pthread_mutex_lock(&gp.lock);
    ASSERT_EQ(250 << 16, (int)(gp_find(w.path, false)->px[0] & 0xFFFFFF));
    pthread_mutex_unlock(&gp.lock);
}

static void touch(const char *name, int day)
{
    char path[FE_PATH];
    fe_join(path, dir, name);
    FILE *f = fopen(path, "w");
    fclose(f);
    const struct timespec t[2] = {{day * 86400, 0}, {day * 86400, 0}};
    utimensat(AT_FDCWD, path, t, 0);
}

// File Explorer opens them, and they were not in the list here
TEST(gif_and_bmp_too)
{
    // Two points wide, one high: a red and a green one
    static const unsigned char gif[] = {'G', 'I', 'F', '8', '9', 'a', 2, 0, 1, 0, 0x80, 0, 0, 255, 0, 0, 0, 255, 0, 0x2C, 0, 0, 0, 0, 2, 0, 1, 0, 0, 2, 2, 0x44, 0x0A, 0, 0x3B};
    char path[2][80];
    const unsigned char two[6] = {255, 0, 0, 0, 255, 0};
    ASSERT_TRUE(gl_is_picture("a.gif"));
    ASSERT_TRUE(gl_is_picture("A.BMP"));
    ASSERT_TRUE(gl_is_picture("a.jpeg"));
    ASSERT_FALSE(gl_is_picture("a.gif.txt"));
    ASSERT_FALSE(gl_is_picture("gif"));
    ASSERT_FALSE(gl_is_picture("a.webp"));
    snprintf(path[0], sizeof(path[0]), "%s/two.gif", dir);
    snprintf(path[1], sizeof(path[1]), "%s/two.bmp", dir);
    FILE *f = fopen(path[0], "wb");
    fwrite(gif, 1, sizeof(gif), f);
    fclose(f);
    ASSERT_TRUE(stbi_write_bmp(path[1], 2, 1, 3, two));
    for (int i = 0; i < 2; i++) {
        int w = 0, h = 0;
        const char *why = NULL;
        unsigned char *px = picture_read(path[i], CUI_RGB(0, 0, 0), &w, &h, &why);
        ASSERT_TRUE(px != NULL);
        ASSERT_EQ(2, w);
        ASSERT_EQ(1, h);
        ASSERT_EQ(0, memcmp(px, two, 6));
        stbi_image_free(px);
        unlink(path[i]);
    }
}

/* Found by Guigacmt: the height is negative in the header of one written from
 * the top down. */
TEST(a_bmp_written_from_the_top_down)
{
    unsigned char bmp[54 + 16] = {'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0,
                                  0xFE, 0xFF, 0xFF, 0xFF, 1, 0, 24, 0};
    bmp[54 + 2] = 255;     /* the first row, on the left: red */
    bmp[54 + 8] = 255;     /* the second: blue */
    const char *path = "/tmp/onion_test_gallery_down.bmp", *why;
    for (int height = -2; height <= -1; height++) {
        bmp[22] = (unsigned char)height;
        FILE *f = fopen(path, "wb");
        ASSERT_TRUE(f && fwrite(bmp, 1, sizeof(bmp), f) == sizeof(bmp));
        fclose(f);
        int w = 0, h = 0;
        unsigned char *px = picture_read(path, 0, &w, &h, &why);
        ASSERT_TRUE(px != NULL);
        ASSERT_EQ(w, 2);
        ASSERT_EQ(h, -height);
        ASSERT_EQ(px[0], 255);
        if (h == 2)
            ASSERT_EQ(px[6 + 2], 255);
        free(px);
    }
    /* The largest negative one has no positive: refused, as a too tall one. */
    const unsigned char tall[2][4] = {{0, 0, 0, 0x80}, {0, 0, 0, 0xFF}};
    for (int i = 0; i < 2; i++) {
        memcpy(bmp + 22, tall[i], 4);
        FILE *f = fopen(path, "wb");
        ASSERT_TRUE(f && fwrite(bmp, 1, sizeof(bmp), f) == sizeof(bmp));
        fclose(f);
        int w = 0, h = 0;
        ASSERT_TRUE(!picture_read(path, 0, &w, &h, &why));
    }
    remove(path);
}

TEST(pictures_in_folders_are_listed_too)
{
    static const char *const by_date[] = {"GBA/deep/c.JPG", "b.png", "GBA/a.png"};
    FeList l = {0};
    char path[FE_PATH], to[FE_PATH];
    const char *folders[] = {"GBA", "GBA/deep", ".hidden", "x.png"};
    for (int i = 0; i < 4; i++) {
        fe_join(path, dir, folders[i]);
        mkdir(path, 0755);
    }
    touch("GBA/a.png", 10);
    touch("b.png", 11);
    touch("GBA/deep/c.JPG", 12);
    touch("GBA/notes.txt", 13);
    touch(".hidden/d.png", 14);
    gl_read(&l, dir, false);
    ASSERT_EQ(3, l.n);
    for (int i = 0; i < 3; i++)
        ASSERT_STREQ(by_date[i], l.item[i].name);
    gl_read(&l, dir, true);
    ASSERT_EQ(3, l.n);
    ASSERT_STREQ("b.png", l.item[0].name);
    ASSERT_STREQ("GBA/a.png", l.item[1].name);
    // Another name: in the same folder
    ASSERT_TRUE(gl_renamed("GBA/a.png", "z.png", to));
    ASSERT_STREQ("GBA/z.png", to);
    ASSERT_TRUE(gl_renamed("b.png", "z.png", to));
    ASSERT_STREQ("z.png", to);
    fe_list_free(&l);
}

int main(void)
{
    if (!mkdtemp(dir) || !gp_open())
        return 1;
    RUN_TEST(gif_and_bmp_too);
    RUN_TEST(a_bmp_written_from_the_top_down);
    RUN_TEST(pictures_in_folders_are_listed_too);
    RUN_TEST(size_in_a_box);
    RUN_TEST(read_on_the_side_and_kept);
    RUN_TEST(a_damaged_one_is_said_once);
    RUN_TEST(a_too_large_one_is_not_a_damaged_one);
    RUN_TEST(only_the_last_ones_stay);
    RUN_TEST(another_picture_with_the_same_name);
    gp_close();
    for (int i = 0; i < 64; i++) {
        char path[64];
        snprintf(path, sizeof(path), "%s/%d.png", dir, i);
        unlink(path);
    }
    char bad[64];
    snprintf(bad, sizeof(bad), "%s/bad.png", dir);
    unlink(bad);
    rmdir(dir);
    TEST_REPORT();
    return test_failures;
}
