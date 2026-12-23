/**
 * @file test_manage_consoles.c
 * @brief Tweaks > Home screen > Manage consoles and Manage apps: the
 * consoles read from Emu or RApp and the apps from App as Open MainUI lists
 * them, and "hide" written without touching the rest
 * (src/tweaks/manage_consoles.h).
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
    /* as SearchFilter's search_config.json: no "externalcache" (its launch left out: Apps scan this folder too) */
    put("SEARCH", "{\"label\":\" Search \",\"icon\":\"/mnt/SDCARD/Icons/search.png\",\"rompath\":\"../../App/Search/data\",\"hidebios\":0,\"extlist\":\"miyoocmd\"}");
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

/* Apps: those with a launch, hidden ones too, in Open MainUI 1.2.1's order
 * (as Games); Tweaks is never hidden there, it is a way back to Tweaks */
TEST(apps_listed_with_a_launch)
{
    ManagedConsole list[MC_MAX];
    ASSERT_EQ(mc_scan(root, MC_APPS, list, MC_MAX), 2); /* no rompath alone */
    ASSERT_STREQ(list[0].shown, "GBA");
    ASSERT_STREQ(list[1].shown, "Tool");
    ASSERT_TRUE(mc_mayHide(&list[1], MC_APPS));

    put("Tweaks", "{\"label\":\"Tweaks\",\"launch\":\"launch.sh\",\"hide\":true,\"order\":0}");
    ASSERT_EQ(mc_scan(root, MC_APPS, list, MC_MAX), 3);
    ASSERT_STREQ(list[0].shown, "Tweaks"); /* order 0 first */
    ASSERT_TRUE(list[0].hidden);
    ASSERT_FALSE(mc_mayHide(&list[0], MC_APPS));
    ASSERT_TRUE(mc_mayHide(&list[0], MC_EXPERT)); /* only in Apps */
    char cmd[300];
    snprintf(cmd, sizeof(cmd), "rm -rf %s/Tweaks", root);
    system(cmd);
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

/* As Open MainUI rc6: with "order" first, lower first, the same number
 * by name; then the others by name (robcodedev, 6/12) */
TEST(order_first_then_names)
{
    ManagedConsole l[5];
    memset(l, 0, sizeof(l));
    const char *names[] = {"Atari", "gba", "Game Boy", "Arcade", "NES"};
    for (int i = 0; i < 5; i++) {
        snprintf(l[i].label, sizeof(l[i].label), "%s", names[i]);
        snprintf(l[i].dir, sizeof(l[i].dir), "/Emu/%d", i);
    }
    l[1].has_order = true; l[1].order = 1;  /* gba */
    l[2].has_order = true; l[2].order = 5;  /* Game Boy */
    l[3].has_order = true; l[3].order = 5;  /* Arcade */
    mc_sort(l, 5);
    ASSERT_STREQ(l[0].label, "gba");
    ASSERT_STREQ(l[1].label, "Arcade"); /* 5, before Game Boy by name */
    ASSERT_STREQ(l[2].label, "Game Boy");
    ASSERT_STREQ(l[3].label, "Atari");  /* no order, by name */
    ASSERT_STREQ(l[4].label, "NES");
}

/* A move numbers the consoles up to the farther place (or the last with an
 * order); those after keep no order */
TEST(move_numbers_only_the_top)
{
    ManagedConsole l[5];
    memset(l, 0, sizeof(l));
    for (int i = 0; i < 5; i++)
        snprintf(l[i].label, sizeof(l[i].label), "%c", 'A' + i);
    ASSERT_EQ(mc_move(l, 5, 3, 0), 3); /* D to the top */
    ASSERT_STREQ(l[0].label, "D");
    ASSERT_STREQ(l[1].label, "A");
    ASSERT_STREQ(l[3].label, "C");
    ASSERT_EQ(l[0].order, 10);
    ASSERT_EQ(l[3].order, 40);
    ASSERT_FALSE(l[4].has_order);
    mc_sort(l, 5); /* as MainUI will list them */
    ASSERT_STREQ(l[0].label, "D");
    ASSERT_STREQ(l[4].label, "E");

    ASSERT_EQ(mc_move(l, 5, 0, 1), 3); /* D down one: up to C, last with order */
    ASSERT_STREQ(l[0].label, "A");
    ASSERT_STREQ(l[1].label, "D");
    ASSERT_EQ(l[1].order, 20);
    ASSERT_EQ(mc_move(l, 5, 2, 2), -1);
    ASSERT_EQ(mc_move(l, 5, 0, 9), -1);
}

/* A console carried from 1 to 3, then from 3 to 0: each row shows the
   console it will have once it is put down, as mc_move leaves them */
TEST(carried_rows_as_after_the_move)
{
    ManagedConsole l[5];
    for (int from = 0; from < 5; from++)
        for (int to = 0; to < 5; to++) {
            if (from == to)
                continue;
            memset(l, 0, sizeof(l));
            for (int i = 0; i < 5; i++)
                snprintf(l[i].label, sizeof(l[i].label), "%c", 'A' + i);
            ASSERT_TRUE(mc_move(l, 5, from, to) >= 0);
            for (int i = 0; i < 5; i++)
                ASSERT_EQ(l[i].label[0], 'A' + mc_pickSource(from, to, i));
        }
    ASSERT_EQ(mc_pickSource(1, 3, 3), 1);
    ASSERT_EQ(mc_pickSource(1, 3, 1), 2);
    ASSERT_EQ(mc_pickSource(3, 0, 0), 3);
    ASSERT_EQ(mc_pickSource(3, 0, 1), 0);
    ASSERT_EQ(mc_pickSource(3, 0, 4), 4);
    ASSERT_EQ(mc_pickSource(2, 2, 2), 2);
}

/* "order" written alone, removed with -1, nothing written when the same */
/* Sort A to Z and Z to A: every one by name, numbered in tens, whatever
 * order it had */
TEST(numbered_by_name)
{
    ManagedConsole list[4];
    memset(list, 0, sizeof(list));
    const char *labels[] = {"beta", "Alpha", "gamma", "Delta"};
    for (int i = 0; i < 4; i++) {
        snprintf(list[i].label, sizeof(list[i].label), "%s", labels[i]);
        snprintf(list[i].dir, sizeof(list[i].dir), "/App/%d", i);
    }
    list[2].has_order = true; /* gamma was first */
    list[2].order = 0;
    mc_numberByName(list, 4, false);
    ASSERT_STREQ(list[0].label, "Alpha");
    ASSERT_STREQ(list[1].label, "beta");
    ASSERT_STREQ(list[2].label, "Delta");
    ASSERT_STREQ(list[3].label, "gamma");
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(list[i].has_order);
        ASSERT_EQ(list[i].order, (i + 1) * 10);
    }
    mc_numberByName(list, 4, true);
    ASSERT_STREQ(list[0].label, "gamma");
    ASSERT_STREQ(list[3].label, "Alpha");
    ASSERT_EQ(list[0].order, 10);
    ASSERT_EQ(list[3].order, 40);
    /* mc_sort then keeps that order */
    mc_sort(list, 4);
    ASSERT_STREQ(list[0].label, "gamma");
}

TEST(order_written_alone)
{
    char path[400];
    snprintf(path, sizeof(path), "%s/GBA/config.json", root);
    ASSERT_TRUE(mc_setOrder(path, 30));
    ManagedConsole mc;
    char dir[300];
    snprintf(dir, sizeof(dir), "%s/GBA", root);
    ASSERT_TRUE(mc_load(&mc, dir, false));
    ASSERT_TRUE(mc.has_order);
    ASSERT_EQ(mc.order, 30);
    ASSERT_STREQ(mc.icon_rel, "gba.png");
    ASSERT_TRUE(mc_setOrder(path, -1));
    ASSERT_TRUE(mc_load(&mc, dir, false));
    ASSERT_FALSE(mc.has_order);
    ASSERT_TRUE(mc_setOrder(path, -1)); /* already none */
}

/* Flat ROM list (robcodedev, Open MainUI 1.2.1): "flatlist": 1 in the
 * console's config.json, removed for folders; the other keys kept */
TEST(flat_list_written_alone)
{
    char path[400], dir[300];
    snprintf(path, sizeof(path), "%s/GBA/config.json", root);
    snprintf(dir, sizeof(dir), "%s/GBA", root);
    ManagedConsole mc;
    ASSERT_TRUE(mc_load(&mc, dir, MC_GAMES));
    ASSERT_FALSE(mc.flat);
    ASSERT_TRUE(mc_setFlat(path, true));
    char *text = _mc_readText(path);
    cJSON *json = cJSON_Parse(text);
    free(text);
    const cJSON *flat = cJSON_GetObjectItemCaseSensitive(json, "flatlist");
    ASSERT_TRUE(cJSON_IsNumber(flat) && flat->valueint == 1);
    ASSERT_STREQ(cJSON_GetObjectItemCaseSensitive(json, "rompath")->valuestring, "../../Roms/GBA");
    ASSERT_STREQ(cJSON_GetObjectItemCaseSensitive(json, "icon")->valuestring, "gba.png");
    cJSON_Delete(json);
    ASSERT_TRUE(mc_load(&mc, dir, MC_GAMES));
    ASSERT_TRUE(mc.flat);
    ASSERT_TRUE(mc_setFlat(path, true)); /* already flat */
    ASSERT_TRUE(mc_setFlat(path, false));
    text = _mc_readText(path);
    ASSERT_TRUE(strstr(text, "flatlist") == NULL);
    free(text);
    ASSERT_TRUE(mc_load(&mc, dir, MC_GAMES));
    ASSERT_FALSE(mc.flat);
    snprintf(path, sizeof(path), "%s/BROKEN/config.json", root);
    ASSERT_FALSE(mc_setFlat(path, true));
}

/* Offered for the consoles with a ROM list, hidden ones too: not for Search
 * or All games (externalcache) nor an Expert launcher without a rompath */
TEST(flat_list_only_for_rom_lists)
{
    ManagedConsole list[MC_MAX];
    int n = mc_scan(root, MC_EXPERT, list, MC_MAX);
    int offered = 0;
    for (int i = 0; i < n; i++) {
        bool rom_list = strcmp(list[i].shown, "Search") != 0 && strcmp(list[i].shown, "Tool") != 0;
        ASSERT_EQ(mc_mayFlatten(&list[i]), rom_list);
        offered += mc_mayFlatten(&list[i]);
    }
    ASSERT_EQ(offered, 3); /* arcade (hidden), Atari 2600, GBA */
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
    RUN_TEST(apps_listed_with_a_launch);
    RUN_TEST(icon_paths);
    RUN_TEST(join_without_the_folder);
    RUN_TEST(hide_written_alone);
    RUN_TEST(order_first_then_names);
    RUN_TEST(move_numbers_only_the_top);
    RUN_TEST(carried_rows_as_after_the_move);
    RUN_TEST(numbered_by_name);
    RUN_TEST(order_written_alone);
    RUN_TEST(flat_list_written_alone);
    RUN_TEST(flat_list_only_for_rom_lists);
    RUN_TEST(broken_config_left_as_it_is);
    teardown();
    TEST_REPORT();
    return test_failures;
}
