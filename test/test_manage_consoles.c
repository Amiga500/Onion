/**
 * @file test_manage_consoles.c
 * @brief Tweaks > Home screen > Manage consoles: the consoles read from
 * Emu or RApp as Open MainUI lists them, and "hide" written without touching
 * the rest (src/tweaks/manage_consoles.h).
 *
 * Build and run: make -f Makefile.unit test_manage_consoles
 */

#include <sys/stat.h>
#include <unistd.h>

#include "../src/tweaks/manage_consoles.h"
#include "onion_test.h"

static char root[256];

static void put(const char *name, const char *json)
{
    char path[600];
    snprintf(path, sizeof(path), "%s/%s", root, name);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/%s/config.json", root, name);
    FILE *fp = fopen(path, "w");
    fputs(json, fp);
    fclose(fp);
}

static void setup(void)
{
    snprintf(root, sizeof(root), "/tmp/test_mc_%d", (int)getpid());
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf %s; mkdir -p %s", root, root);
    system(cmd);
    put("GBA", "{\"label\":\"GBA\",\"icon\":\"gba.png\",\"rompath\":\"../../Roms/GBA\",\"launch\":\"launch.sh\"}");
    put("SEARCH", "{\"label\":\" Search \",\"icon\":\"/mnt/SDCARD/Icons/search.png\",\"rompath\":\"../../App/Search/data\",\"externalcache\":1}");
    put("arcade", "{\"label\":\"arcade\",\"rompath\":\"../../Roms/ARCADE\",\"hide\":1}");
    put("ATARI", "{\"label\":\"Atari 2600\",\"rompath\":\"../../Roms/ATARI\",\"hide\":true}");
    put("TOOL", "{\"label\":\"Tool\",\"launch\":\"launch.sh\"}");
    put("BROKEN", "{\"label\":");
}

static void teardown(void)
{
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    system(cmd);
}

/* Games: those with a rompath, hidden ones too, in Open MainUI's order */
TEST(games_listed_as_mainui_sorts_them)
{
    ManagedConsole list[MC_MAX];
    int n = mc_scan(root, false, list, MC_MAX);
    ASSERT_EQ(n, 4); /* no Tool (no rompath), no broken file */
    ASSERT_STREQ(list[0].shown, "Search"); /* " Search ": its space first */
    ASSERT_STREQ(list[1].shown, "arcade");  /* case left aside */
    ASSERT_STREQ(list[2].shown, "Atari 2600");
    ASSERT_STREQ(list[3].shown, "GBA");
    ASSERT_TRUE(list[0].external);
    ASSERT_TRUE(list[1].hidden);  /* 1 */
    ASSERT_TRUE(list[2].hidden);  /* true */
    ASSERT_FALSE(list[3].hidden); /* missing */
}

/* Expert also lists standalone launchers, as Open MainUI */
TEST(expert_lists_launchers_too)
{
    ManagedConsole list[MC_MAX];
    ASSERT_EQ(mc_scan(root, true, list, MC_MAX), 5);
}

/* Icons: relative to the console's folder, or as written when absolute */
TEST(icon_paths)
{
    ManagedConsole mc;
    char dir[300];
    snprintf(dir, sizeof(dir), "%s/GBA", root);
    ASSERT_TRUE(mc_load(&mc, dir, false));
    char want[400];
    snprintf(want, sizeof(want), "%s/GBA/gba.png", root);
    ASSERT_STREQ(mc.icon, want);
    snprintf(dir, sizeof(dir), "%s/SEARCH", root);
    ASSERT_TRUE(mc_load(&mc, dir, false));
    ASSERT_STREQ(mc.icon, "/mnt/SDCARD/Icons/search.png");
}

/* "../" taken out by hand: All games' folder may not exist yet */
TEST(join_without_the_folder)
{
    char out[256];
    mc_join(out, sizeof(out), "/mnt/SDCARD/Emu/AllGames", "../../Icons/Default/allgames.png");
    ASSERT_STREQ(out, "/mnt/SDCARD/Icons/Default/allgames.png");
    mc_join(out, sizeof(out), "/mnt/SDCARD/Emu/GBA/", "./gba.png");
    ASSERT_STREQ(out, "/mnt/SDCARD/Emu/GBA/gba.png");
    mc_join(out, sizeof(out), "/mnt/SDCARD/Emu/GBA", "/abs/x.png");
    ASSERT_STREQ(out, "/abs/x.png");
}

/* Hiding writes "hide" only: the other keys stay, a boolean stays boolean */
TEST(hide_written_alone)
{
    char path[400];
    snprintf(path, sizeof(path), "%s/GBA/config.json", root);
    ASSERT_TRUE(mc_setHidden(path, true));
    char *text = _mc_readText(path);
    cJSON *j = cJSON_Parse(text);
    free(text);
    ASSERT_EQ(cJSON_GetObjectItem(j, "hide")->valueint, 1);
    ASSERT_STREQ(cJSON_GetObjectItem(j, "launch")->valuestring, "launch.sh");
    ASSERT_STREQ(cJSON_GetObjectItem(j, "icon")->valuestring, "gba.png");
    cJSON_Delete(j);
    ASSERT_TRUE(mc_setHidden(path, false));
    ManagedConsole mc;
    char dir[300];
    snprintf(dir, sizeof(dir), "%s/GBA", root);
    ASSERT_TRUE(mc_load(&mc, dir, false));
    ASSERT_FALSE(mc.hidden);

    snprintf(path, sizeof(path), "%s/ATARI/config.json", root);
    ASSERT_TRUE(mc_setHidden(path, false));
    text = _mc_readText(path);
    j = cJSON_Parse(text);
    free(text);
    ASSERT_TRUE(cJSON_IsFalse(cJSON_GetObjectItem(j, "hide")));
    cJSON_Delete(j);
}

/* A broken config.json is not rewritten */
TEST(broken_config_left_as_it_is)
{
    char path[400];
    snprintf(path, sizeof(path), "%s/BROKEN/config.json", root);
    ASSERT_FALSE(mc_setHidden(path, true));
    char *text = _mc_readText(path);
    ASSERT_STREQ(text, "{\"label\":");
    free(text);
}

int main(void)
{
    setup();
    RUN_TEST(games_listed_as_mainui_sorts_them);
    RUN_TEST(expert_lists_launchers_too);
    RUN_TEST(icon_paths);
    RUN_TEST(join_without_the_folder);
    RUN_TEST(hide_written_alone);
    RUN_TEST(broken_config_left_as_it_is);
    teardown();
    TEST_REPORT();
    return test_failures;
}
