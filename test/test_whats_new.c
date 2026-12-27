/**
 * @file test_whats_new.c
 * @brief The installer's "What's new" page (src/installUI/whats_new.h): its
 * list is read only for the version it was written for, and the list shipped
 * now (src/installUI/res/whatsnew.txt) fits on the screen in RedOnion's font.
 */

#include <unistd.h>

#include "../src/installUI/whats_new.h"
#include "onion_test.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third-party/redamp/third_party/stb_truetype.h"
#pragma GCC diagnostic pop

#define LIST "../src/installUI/res/whatsnew.txt"
#define FONT "../static/build/miyoo/app/Exo-2-Bold-Italic_Universal.ttf"

static WhatsNew news;

static bool load(const char *content, const char *version)
{
    char path[] = "/tmp/whatsnewXXXXXX";
    int fd = mkstemp(path);
    if (fd < 0 || write(fd, content, strlen(content)) < 0)
        return false;
    close(fd);
    bool found = whatsnew_load(path, version, &news);
    unlink(path);
    return found;
}

TEST(the_list_of_this_version)
{
    ASSERT_TRUE(load("# a comment | not a change\n\nversion=4.6.2-tester6\n  Neo Geo |  loads sooner \r\nPower off|quicker\n",
                     "4.6.2-tester6-20270101-1a2b3c4d"));
    ASSERT_EQ(news.count, 2);
    ASSERT_STREQ(news.line[0].key, "Neo Geo");
    ASSERT_STREQ(news.line[0].text, "loads sooner");
    ASSERT_STREQ(news.line[1].key, "Power off");
    ASSERT_STREQ(news.line[1].text, "quicker");
}

TEST(the_list_of_another_version_is_not_shown)
{
    const char *list = "version=4.6.2-tester6\nA | b\n";
    ASSERT_FALSE(load(list, "4.6.2-tester7-20270102-1a2b3c4d"));
    ASSERT_FALSE(load(list, "4.6.2-tester60-20270102-1a2b3c4d"));
    ASSERT_FALSE(load(list, "4.6.2-20270103-1a2b3c4d"));
    ASSERT_FALSE(load(list, "4.6.2"));
    ASSERT_TRUE(load(list, "4.6.2-tester6"));
}

TEST(the_list_of_a_stable_is_not_for_its_test_builds)
{
    const char *list = "version=4.6.2\nA | b\n";
    ASSERT_TRUE(load(list, "4.6.2-20270103-1a2b3c4d"));
    ASSERT_TRUE(load(list, "4.6.2"));
    ASSERT_FALSE(load(list, "4.6.2-tester7-20270102-1a2b3c4d"));
    ASSERT_FALSE(load(list, "4.6.2-b1-20270102-1a2b3c4d"));
    ASSERT_FALSE(load(list, "4.6.2-"));
}

TEST(nothing_to_show)
{
    ASSERT_FALSE(load("version=4.6.2\n", "4.6.2"));
    ASSERT_FALSE(load("A | b\n", "4.6.2"));
    ASSERT_FALSE(load("version=\nA | b\n", "4.6.2"));
    ASSERT_FALSE(load("version=4.6.2\nno bar here\n | no name\n", "4.6.2"));
    ASSERT_FALSE(whatsnew_load("/nonexistent/whatsnew.txt", "4.6.2", &news));
}

TEST(never_more_than_five_nor_past_the_buffers)
{
    char list[2048] = "version=1\n", line[400];
    memset(line, 'k', sizeof(line));
    memcpy(line + 100, "|", 1);
    strcpy(line + 200, "\n");
    for (int i = 0; i < 7; i++)
        strcat(list, line);
    ASSERT_TRUE(load(list, "1"));
    ASSERT_EQ(news.count, WHATSNEW_MAX);
    ASSERT_EQ((int)strlen(news.line[4].key), (int)sizeof(news.line[4].key) - 1);
    ASSERT_EQ((int)strlen(news.line[4].text), (int)sizeof(news.line[4].text) - 1);
}

static float width(const stbtt_fontinfo *font, const char *s, int size)
{
    // SDL_ttf's size is the em's
    float scale = stbtt_ScaleForMappingEmToPixels(font, (float)size), w = 0;
    for (; *s; s++) {
        int advance, left;
        stbtt_GetCodepointHMetrics(font, (unsigned char)*s, &advance, &left);
        w += advance * scale;
    }
    return w;
}

TEST(the_shipped_list_fits_on_the_screen)
{
    char text[4096], version[64] = "";
    FILE *file = fopen(LIST, "r");
    ASSERT_NOT_NULL(file);
    int changes = 0;
    while (fgets(text, sizeof(text), file)) {
        if (sscanf(text, "version=%63s", version) != 1 && text[0] != '#' && strchr(text, '|'))
            changes++;
        for (char *c = text; *c; c++)
            ASSERT_TRUE((unsigned char)*c < 128);
    }
    fclose(file);
    ASSERT_TRUE(whatsnew_load(LIST, version, &news));
    ASSERT_EQ(news.count, changes);

    static unsigned char data[8 << 20];
    file = fopen(FONT, "rb");
    ASSERT_NOT_NULL(file);
    size_t size = fread(data, 1, sizeof(data), file);
    fclose(file);
    ASSERT_TRUE(size > 0 && size < sizeof(data));
    stbtt_fontinfo font;
    ASSERT_TRUE(stbtt_InitFont(&font, data, stbtt_GetFontOffsetForIndex(data, 0)));
    for (int i = 0; i < news.count; i++) {
        float used = width(&font, news.line[i].key, WHATSNEW_KEY_SIZE) + width(&font, news.line[i].text, WHATSNEW_TEXT_SIZE);
        // 10 pixels for the hinting, which rounds each letter's width
        ASSERT_TRUE(used + 10 <= WHATSNEW_TEXT_RIGHT - WHATSNEW_KEY_X - WHATSNEW_GAP);
    }
    // the font is really measured: "Neo Geo" is 74 pixels on the console
    float known = width(&font, "Neo Geo", WHATSNEW_KEY_SIZE);
    ASSERT_TRUE(known > 68 && known < 80);
}

int main(void)
{
    printf("\n=== Installer: What's new ===\n\n");
    RUN_TEST(the_list_of_this_version);
    RUN_TEST(the_list_of_another_version_is_not_shown);
    RUN_TEST(the_list_of_a_stable_is_not_for_its_test_builds);
    RUN_TEST(nothing_to_show);
    RUN_TEST(never_more_than_five_nor_past_the_buffers);
    RUN_TEST(the_shipped_list_fits_on_the_screen);
    TEST_REPORT();
    return test_failures;
}
