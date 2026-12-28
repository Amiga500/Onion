// What Backup's first page says of the backups (src/backupPage/backups.h).
#include <stdlib.h>
#include "onion_test.h"
#include <unistd.h>

#include "../src/backupPage/backups.h"

static char dir[] = "/tmp/test_backup.XXXXXX";

static void make(const char *name, long size)
{
    char path[400];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *f = fopen(path, "w");
    if (f) {
        ftruncate(fileno(f), size);
        fclose(f);
    }
}

TEST(none)
{
    ASSERT_EQ(0, bk_read("/nowhere").n);
    ASSERT_EQ(0, bk_read(dir).n);
    ASSERT_STREQ("", bk_read(dir).last);
}

TEST(the_newest_and_how_much)
{
    char s[60];
    make("RedOnion_backup_2026-12-24_10-00-00_only-saves.zip", 3 << 20);
    make("RedOnion_backup_2026-02-01_10-00-00.zip", 5 << 20);
    make("RedOnion_backup_mine.zip", 1 << 20); // renamed: counted, no date
    make(".RedOnion_backup_2026-12-26_10-00-00.zip.part", 9 << 20);
    make("RedOnion_backup_notes.txt", 9 << 20);
    make("other.zip", 9 << 20);
    const Backups b = bk_read(dir);
    ASSERT_EQ(3, b.n);
    ASSERT_STREQ("9 MB", bk_size(b.all, s, sizeof(s)));
    ASSERT_STREQ("3 MB", bk_size(b.size, s, sizeof(s)));
    ASSERT_STREQ("24 Dec 2026, 10:00", bk_when(b.last, s, sizeof(s)));
    ASSERT_STREQ("Game saves", bk_what(b.last));
}

TEST(what_each_one_is)
{
#define P "RedOnion_backup_2026-12-24_10-00-00"
    ASSERT_STREQ("Everything", bk_what(P ".zip"));
    ASSERT_STREQ("Everything", bk_what(P "_2.zip"));
    ASSERT_STREQ("Everything", bk_what(P "_before-restore.zip"));
    ASSERT_STREQ("Save states", bk_what(P "_only-save-states.zip"));
    ASSERT_STREQ("Game saves", bk_what(P "_before-restore_only-saves_2.zip"));
    ASSERT_STREQ("Some of it", bk_what(P "_partial.zip"));
}

TEST(names_changed_by_hand)
{
    char s[60];
    ASSERT_STREQ("", bk_when("RedOnion_backup_2026-13-24_10-00-00.zip", s, sizeof(s)));
    ASSERT_STREQ("", bk_when("RedOnion_backup_2026-12.zip", s, sizeof(s)));
    ASSERT_STREQ("", bk_when("RedOnion_backup_.zip", s, sizeof(s)));
    ASSERT_STREQ("24 Dec 2026, 10:00", bk_when(P "_Zelda.zip", s, sizeof(s)));
}

TEST(sizes)
{
    char s[60];
    ASSERT_STREQ("1 KB", bk_size(1, s, sizeof(s)));
    ASSERT_STREQ("1.2 GB", bk_size(1288490189LL, s, sizeof(s)));
    ASSERT_STREQ("100 GB", bk_size(107374182400LL, s, sizeof(s)));
}

int main(void)
{
    if (!mkdtemp(dir))
        return 1;
    RUN_TEST(none);
    RUN_TEST(the_newest_and_how_much);
    RUN_TEST(what_each_one_is);
    RUN_TEST(names_changed_by_hand);
    RUN_TEST(sizes);
    DIR *f = opendir(dir);
    struct dirent *e;
    while (f && (e = readdir(f)))
        if (e->d_name[0] != '.' || strlen(e->d_name) > 2)
            unlinkat(dirfd(f), e->d_name, 0);
    if (f)
        closedir(f);
    rmdir(dir);
    TEST_REPORT();
    return test_failures;
}
