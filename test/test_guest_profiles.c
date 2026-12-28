// Guest Mode's page: what it says of the two profiles.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../src/guestMode/profiles.h"
#include "onion_test.h"

static char card[] = "/tmp/guest_profiles_XXXXXX";

static void put(const char *rel, const char *text)
{
    char path[PR_PATH], cmd[PR_PATH + 40];
    pr_path(path, rel);
    snprintf(cmd, sizeof(cmd), "mkdir -p \"$(dirname '%s')\"", path);
    if (system(cmd) != 0)
        exit(1);
    FILE *f = fopen(path, "w");
    fputs(text, f);
    fclose(f);
}

static void fresh(void)
{
    char cmd[200];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'; mkdir -p '%s/.tmp_update/config'", card, card);
    if (system(cmd) != 0)
        exit(1);
    pr_root = card;
}

TEST(the_main_profile_plays)
{
    Profile m, g;
    fresh();
    put("system.json", "{ \"vol\": 3, \"theme\": \"/mnt/SDCARD/Themes/Silky RedOnion/\" }");
    put("Roms/favourite.json", "{\"label\":\"a\"}\n{\"label\":\"b\"}\n\n");
    put("Saves/CurrentProfile/saves/Core/a.srm", "x");
    put("Saves/CurrentProfile/saves/Core/a.rtc", "x");
    put("Saves/CurrentProfile/saves/Core/Deeper/b.sav", "x");
    put("Saves/CurrentProfile/saves/currentTime.txt", "1");
    put("Saves/CurrentProfile/lists/favourite.json", "{}\n");
    put("Saves/GuestProfile/lists/favourite.json", "{\"label\":\"a\"}");
    put("Saves/GuestProfile/theme/currentTheme", "/mnt/SDCARD/Themes/Aurora\n");
    pr_read(0, &m);
    pr_read(1, &g);
    ASSERT_TRUE(m.there && m.playing && g.there && !g.playing);
    ASSERT_EQ(m.saves, 2);
    ASSERT_EQ(m.favorites, 2); // the lists in use, not the old copy
    ASSERT_EQ(g.saves, 0);
    ASSERT_EQ(g.favorites, 1);
    ASSERT_STREQ(m.theme, "Silky RedOnion");
    ASSERT_STREQ(g.theme, "Aurora");
    ASSERT_STREQ(m.name, "Main");
    ASSERT_STREQ(g.name, "Guest");
}

TEST(the_guest_plays)
{
    Profile m, g;
    fresh();
    put("Saves/CurrentProfile/saves/a.srm", "x");
    put("Saves/MainProfile/saves/a.srm", "x");
    put("Saves/MainProfile/saves/b.srm", "x");
    put("Saves/GuestProfile/saves/c.srm", "x"); // left by an update
    pr_read(0, &m);
    pr_read(1, &g);
    ASSERT_TRUE(m.there && !m.playing && g.there && g.playing);
    ASSERT_EQ(m.saves, 2);
    ASSERT_EQ(g.saves, 1);
    ASSERT_STREQ(g.theme, "");
}

TEST(no_guest_yet)
{
    Profile g;
    fresh();
    put("Saves/CurrentProfile/saves/a.srm", "x");
    pr_read(1, &g);
    ASSERT_TRUE(!g.there && !g.playing);
}

TEST(names)
{
    char s[PR_NAME], path[PR_PATH];
    fresh();
    ASSERT_TRUE(pr_write_name(1, "Little brother"));
    pr_read_name(1, s);
    ASSERT_STREQ(s, "Little brother");
    pr_read_name(0, s);
    ASSERT_STREQ(s, "Main");
    ASSERT_TRUE(pr_write_name(1, "")); // back to the usual one
    pr_read_name(1, s);
    ASSERT_STREQ(s, "Guest");
    ASSERT_TRUE(access(pr_path(path, pr_name_file(1)), F_OK) != 0);
    ASSERT_TRUE(pr_write_name(0, "Main"));
    ASSERT_TRUE(access(pr_path(path, pr_name_file(0)), F_OK) != 0);
}

// What profile_switch.sh repairs, and nothing else
TEST(a_change_cut_short)
{
    char path[PR_PATH];
    fresh();
    put("Saves/CurrentProfile/saves/a.srm", "x");
    ASSERT_TRUE(!pr_cut_short());
    put("Saves/GuestProfile/saves/a.srm", "x");
    ASSERT_TRUE(!pr_cut_short());
    put("Saves/.profileSwitch", "Guest\n");
    ASSERT_TRUE(pr_cut_short());
    unlink(pr_path(path, "Saves/.profileSwitch"));
    ASSERT_TRUE(!pr_cut_short());
    put("Saves/GuestProfile.new/saves/a.srm", "x");
    ASSERT_TRUE(pr_cut_short());
    fresh();
    put("Saves/MainProfile/saves/a.srm", "x");
    ASSERT_TRUE(pr_cut_short());
}

int main(void)
{
    char cmd[100];
    if (!mkdtemp(card))
        return 1;
    RUN_TEST(the_main_profile_plays);
    RUN_TEST(the_guest_plays);
    RUN_TEST(no_guest_yet);
    RUN_TEST(names);
    RUN_TEST(a_change_cut_short);
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", card);
    if (system(cmd) != 0)
        return 1;
    TEST_REPORT();
    return test_failures;
}
