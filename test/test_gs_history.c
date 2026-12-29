/**
 * @file test_gs_history.c
 * @brief Unit tests for src/gameSwitcher/gs_history.h
 *
 * Tests the pure-logic game history functions: parseJsonToRecentItem
 * JSON parsing and field extraction, colon-splitting of rompath into
 * launch+rompath, and setEntryDefaultValues initialization.
 *
 * SDL and filesystem dependencies are stubbed out.
 *
 * Build and run: make -f Makefile.unit test_gs_history
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Production code: RecentItem, Game_s, parseJsonToRecentItem() and
 * setEntryDefaultValues() from gameSwitcher/gs_recent_item.h (SDL_Surface
 * from the test SDL stub). */
#include "../src/gameSwitcher/gs_recent_item.h"
#include "utils/file.h"

/* ---- Tests ---- */

/* ---- parseJsonToRecentItem: valid entries ---- */

TEST(parse_valid_type_5) {
    const char *json = "{\"type\":5,\"label\":\"Super Mario\","
                       "\"rompath\":\"/mnt/SDCARD/Roms/GBA/mario.gba\","
                       "\"imgpath\":\"/mnt/SDCARD/Roms/GBA/Imgs/mario.png\","
                       "\"launch\":\"/mnt/SDCARD/Emu/GBA/launch.sh\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_EQ(item.type, 5);
    ASSERT_EQ(item.lineNo, 1);
    ASSERT_STREQ(item.label, "Super Mario");
    ASSERT_STREQ(item.rompath, "/mnt/SDCARD/Roms/GBA/mario.gba");
    ASSERT_STREQ(item.imgpath, "/mnt/SDCARD/Roms/GBA/Imgs/mario.png");
    ASSERT_STREQ(item.launch, "/mnt/SDCARD/Emu/GBA/launch.sh");
}

/* A line without a picture, in a place that held another game's. */
TEST(parse_leaves_nothing_of_the_last_line) {
    RecentItem item;
    memset(&item, 0, sizeof(item));
    ASSERT_TRUE(parseJsonToRecentItem("{\"type\":5,\"label\":\"Gone\",\"rompath\":\"/r/gone.gba\","
                                      "\"imgpath\":\"/i/gone.png\",\"launch\":\"/e/gone.sh\"}", &item, 1));
    ASSERT_TRUE(parseJsonToRecentItem("{\"type\":5,\"rompath\":\"/r/next.gba\"}", &item, 2));
    ASSERT_STREQ(item.rompath, "/r/next.gba");
    ASSERT_STREQ(item.imgpath, "");
    ASSERT_STREQ(item.label, "");
    ASSERT_STREQ(item.launch, "");
    ASSERT_EQ(item.lineNo, 2);

    /* Not a game: refused, the place as it was */
    ASSERT_FALSE(parseJsonToRecentItem("{\"type\":3,\"label\":\"App\"}", &item, 3));
    ASSERT_STREQ(item.rompath, "/r/next.gba");
}

TEST(parse_valid_type_17) {
    const char *json = "{\"type\":17,\"label\":\"Tetris\","
                       "\"rompath\":\"/mnt/SDCARD/Roms/GB/tetris.gb\","
                       "\"imgpath\":\"\","
                       "\"launch\":\"/mnt/SDCARD/Emu/GB/launch.sh\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 42));
    ASSERT_EQ(item.type, 17);
    ASSERT_EQ(item.lineNo, 42);
    ASSERT_STREQ(item.label, "Tetris");
}

/* ---- parseJsonToRecentItem: invalid entries ---- */

TEST(parse_invalid_json) {
    RecentItem item;
    memset(&item, 0, sizeof(item));
    ASSERT_FALSE(parseJsonToRecentItem("{bad json", &item, 1));
}

TEST(parse_wrong_type) {
    const char *json = "{\"type\":3,\"label\":\"Test\","
                       "\"rompath\":\"/test\",\"launch\":\"/launch\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));
    ASSERT_FALSE(parseJsonToRecentItem(json, &item, 1));
}

TEST(parse_missing_type) {
    const char *json = "{\"label\":\"Test\","
                       "\"rompath\":\"/test\",\"launch\":\"/launch\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));
    ASSERT_FALSE(parseJsonToRecentItem(json, &item, 1));
}

TEST(parse_type_string_not_number) {
    const char *json = "{\"type\":\"5\",\"label\":\"Test\","
                       "\"rompath\":\"/test\",\"launch\":\"/launch\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));
    ASSERT_FALSE(parseJsonToRecentItem(json, &item, 1));
}

/* ---- parseJsonToRecentItem: colon-splitting ---- */

TEST(parse_colon_splits_rompath) {
    const char *json = "{\"type\":5,\"label\":\"Game\","
                       "\"rompath\":\"/mnt/SDCARD/Emu/launch.sh:/mnt/SDCARD/Roms/game.rom\","
                       "\"imgpath\":\"\","
                       "\"launch\":\"\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_STREQ(item.launch, "/mnt/SDCARD/Emu/launch.sh");
    ASSERT_STREQ(item.rompath, "/mnt/SDCARD/Roms/game.rom");
}

TEST(parse_no_colon_keeps_original) {
    const char *json = "{\"type\":5,\"label\":\"Game\","
                       "\"rompath\":\"/mnt/SDCARD/Roms/game.rom\","
                       "\"imgpath\":\"\","
                       "\"launch\":\"/mnt/SDCARD/Emu/launch.sh\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_STREQ(item.rompath, "/mnt/SDCARD/Roms/game.rom");
    ASSERT_STREQ(item.launch, "/mnt/SDCARD/Emu/launch.sh");
}

/* ---- parseJsonToRecentItem: missing optional fields ---- */

TEST(parse_missing_label) {
    const char *json = "{\"type\":5,"
                       "\"rompath\":\"/mnt/SDCARD/Roms/game.rom\","
                       "\"launch\":\"/mnt/SDCARD/Emu/launch.sh\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_STREQ(item.label, "");
    ASSERT_STREQ(item.rompath, "/mnt/SDCARD/Roms/game.rom");
}

TEST(parse_missing_imgpath) {
    const char *json = "{\"type\":5,\"label\":\"Game\","
                       "\"rompath\":\"/mnt/SDCARD/Roms/game.rom\","
                       "\"launch\":\"/mnt/SDCARD/Emu/launch.sh\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_STREQ(item.imgpath, "");
}

TEST(parse_missing_launch) {
    const char *json = "{\"type\":5,\"label\":\"Game\","
                       "\"rompath\":\"/mnt/SDCARD/Roms/game.rom\","
                       "\"imgpath\":\"/img.png\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 1));
    ASSERT_STREQ(item.launch, "");
}

/* ---- parseJsonToRecentItem: line number tracking ---- */

TEST(parse_line_number_preserved) {
    const char *json = "{\"type\":5,\"label\":\"L\","
                       "\"rompath\":\"/r\",\"launch\":\"/l\"}";
    RecentItem item;
    memset(&item, 0, sizeof(item));

    ASSERT_TRUE(parseJsonToRecentItem(json, &item, 99));
    ASSERT_EQ(item.lineNo, 99);
}

/* ---- setEntryDefaultValues ---- */

TEST(default_values_index) {
    Game_s game;
    memset(&game, 0xFF, sizeof(game));

    setEntryDefaultValues(&game, 7);

    ASSERT_EQ(game.index, 7);
}

TEST(default_values_clears_strings) {
    Game_s game;
    memset(&game, 0xFF, sizeof(game));

    setEntryDefaultValues(&game, 0);

    ASSERT_EQ(game.totalTime[0], '\0');
    ASSERT_EQ(game.name[0], '\0');
    ASSERT_EQ(game.shortname[0], '\0');
    ASSERT_EQ(game.core_name[0], '\0');
    ASSERT_EQ(game.core_path[0], '\0');
}

TEST(default_values_clears_flags) {
    Game_s game;
    memset(&game, 0xFF, sizeof(game));

    setEntryDefaultValues(&game, 0);

    ASSERT_FALSE(game.processed);
    ASSERT_FALSE(game.is_running);
    ASSERT_NULL(game.romScreen);
}

TEST(default_values_multiple_indices) {
    Game_s games[3];
    for (int i = 0; i < 3; i++) {
        memset(&games[i], 0xFF, sizeof(Game_s));
        setEntryDefaultValues(&games[i], i);
    }
    ASSERT_EQ(games[0].index, 0);
    ASSERT_EQ(games[1].index, 1);
    ASSERT_EQ(games[2].index, 2);
}

/* ---- recent_nextItem: line numbers as readHistory() counts them ---- */

/* GameSwitcher's first entry (readFirstEntry) was read with a 1536-byte
 * fgets(): a longer line counted as two or more, so the entry's line number
 * did not match readHistory()'s (getline) and resuming it could move or
 * delete another line (OnionUI/Onion#1963). */
TEST(next_item_counts_a_long_line_once) {
    char path[] = "/tmp/onion_test_recent_XXXXXX";
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0);
    FILE *f = fdopen(fd, "w");
    char label[2001];
    memset(label, 'a', sizeof(label) - 1);
    label[sizeof(label) - 1] = '\0';
    fprintf(f, "{\"label\":\"%s\",\"rompath\":\"/r/long.gba\",\"launch\":\"/e/launch.sh\",\"type\":5}\n", label);
    fprintf(f, "{\"label\":\"Short\",\"rompath\":\"/r/short.gba\",\"launch\":\"/e/launch.sh\",\"type\":5}\n");
    fclose(f);

    f = fopen(path, "r");
    ASSERT_TRUE(f != NULL);
    char *line = NULL;
    size_t cap = 0;
    int lineNo = 0;
    RecentItem item;
    ASSERT_TRUE(recent_nextItem(f, &line, &cap, &lineNo, &item));
    ASSERT_STREQ(item.rompath, "/r/long.gba");
    ASSERT_EQ(item.lineNo, 1);
    ASSERT_TRUE(recent_nextItem(f, &line, &cap, &lineNo, &item));
    ASSERT_STREQ(item.rompath, "/r/short.gba");
    ASSERT_EQ(item.lineNo, 2);
    ASSERT_FALSE(recent_nextItem(f, &line, &cap, &lineNo, &item));
    free(line);
    fclose(f);
    unlink(path);
}

/* ---- readFirstEntry(): the picture is decoded only when it is shown ---- */

#ifdef GS_FIRST_ENTRY
static Game_s game_list[2];
static int game_list_len;
static int metas, pictures;
static char recents[] = "/tmp/onion_test_first_XXXXXX";

static const char *getMiyooRecentFilePath(void) { return recents; }
static void romscreen_ensureMeta(Game_s *game) { (void)game; metas++; }
static int started_after = -1; /* metas and entries there when the picture is started */
static void romscreen_firstStart(void)
{
    pictures++;
    started_after = metas * 10 + game_list_len;
}
#include GS_FIRST_ENTRY

TEST(first_entry_decodes_its_picture_only_outside_a_game) {
    int fd = mkstemp(recents);
    ASSERT_TRUE(fd >= 0);
    /* an entry whose game is gone first, as readHistory() skips it */
    dprintf(fd, "{\"label\":\"Gone\",\"rompath\":\"/r/gone.gba\",\"launch\":\"/e/gone.sh\",\"type\":5}\n");
    dprintf(fd, "{\"label\":\"Here\",\"rompath\":\"%s\",\"launch\":\"%s\",\"type\":5}\n", recents, recents);
    close(fd);

    readFirstEntry(true);
    ASSERT_EQ(game_list_len, 1);
    ASSERT_STREQ(game_list[0].recentItem.label, "Here");
    ASSERT_EQ(metas, 1);
    ASSERT_EQ(pictures, 1);
    ASSERT_EQ(started_after, 11); /* its name read and the list there: the other thread uses both */

    metas = pictures = game_list_len = 0;
    readFirstEntry(false); /* the overlay: name and core, no picture */
    ASSERT_EQ(game_list_len, 1);
    ASSERT_STREQ(game_list[0].recentItem.label, "Here");
    ASSERT_EQ(metas, 1);
    ASSERT_EQ(pictures, 0);
    unlink(recents);
}

TEST(the_overlay_asks_for_no_picture) {
    static char src[1 << 18];
    FILE *fp = fopen("../src/gameSwitcher/gameSwitcher.c", "r");
    ASSERT_TRUE(fp != NULL);
    src[fread(src, 1, sizeof(src) - 1, fp)] = '\0';
    fclose(fp);
    ASSERT_TRUE(strstr(src, "readFirstEntry(!appState.is_overlay);") != NULL);
}
#endif

/* ---- main ---- */

int main(void)
{
    printf("\n=== gs_history.h Unit Tests ===\n\n");

    RUN_TEST(parse_valid_type_5);
    RUN_TEST(parse_valid_type_17);
    RUN_TEST(parse_leaves_nothing_of_the_last_line);

    RUN_TEST(parse_invalid_json);
    RUN_TEST(parse_wrong_type);
    RUN_TEST(parse_missing_type);
    RUN_TEST(parse_type_string_not_number);

    RUN_TEST(parse_colon_splits_rompath);
    RUN_TEST(parse_no_colon_keeps_original);

    RUN_TEST(parse_missing_label);
    RUN_TEST(parse_missing_imgpath);
    RUN_TEST(parse_missing_launch);

    RUN_TEST(parse_line_number_preserved);

    RUN_TEST(default_values_index);
    RUN_TEST(default_values_clears_strings);
    RUN_TEST(default_values_clears_flags);
    RUN_TEST(default_values_multiple_indices);

    RUN_TEST(next_item_counts_a_long_line_once);
#ifdef GS_FIRST_ENTRY
    RUN_TEST(first_entry_decodes_its_picture_only_outside_a_game);
    RUN_TEST(the_overlay_asks_for_no_picture);
#endif

    TEST_REPORT();
    return test_failures;
}
