// File Explorer's work on the card (src/fileExplorer/files.h), on a folder
// of the PC: what is copied is whole or not there, what is deleted can go
// back, what RedOnion needs stays.
#define _GNU_SOURCE
#include "onion_test.h"

// A write that fails and the power that goes, where the test asks for them
#include <stdio.h>
#include <unistd.h>
static long full_after = -1;
static int cut_at = -1, renames;
static ssize_t test_write(int fd, const void *p, size_t n);
static int test_rename(const char *a, const char *b);
#define write test_write
#define rename test_rename
#include "../src/fileExplorer/text.h"
#undef write
#undef rename
#include "../src/fileExplorer/archive.h"

#include <sys/wait.h>

static ssize_t test_write(int fd, const void *p, size_t n)
{
    if (full_after >= 0) {
        if (full_after == 0) {
            errno = ENOSPC;
            return -1;
        }
        if ((long)n > full_after)
            n = full_after;
        full_after -= n;
    }
    return write(fd, p, n);
}

static bool short_names; // as the card: a change of capitals is refused

static int test_rename(const char *a, const char *b)
{
    if (cut_at >= 0 && renames++ == cut_at)
        _exit(9);
    if (short_names && strcasecmp(a, b) == 0) {
        errno = EEXIST;
        return -1;
    }
    return rename(a, b);
}

#ifndef TEST_CARD
#define TEST_CARD "/tmp/fe_test_XXXXXX"
#endif
static char card[] = TEST_CARD;
static FeWork w;

static const char *at(const char *rel)
{
    static char s[8][FE_PATH];
    static int i;
    i = (i + 1) % 8;
    snprintf(s[i], FE_PATH, "%s%s%s", card, rel[0] ? "/" : "", rel);
    return s[i];
}

static void put(const char *rel, const char *text)
{
    char dir[FE_PATH];
    fe_parent(rel, dir);
    if (strchr(rel, '/'))
        fe_make_dirs(dir);
    FILE *f = fopen(at(rel), "w");
    fputs(text, f);
    fclose(f);
}

static const char *get(const char *rel)
{
    static char s[256];
    FILE *f = fopen(at(rel), "r");
    if (!f)
        return "(none)";
    size_t n = fread(s, 1, sizeof(s) - 1, f);
    s[n] = 0;
    fclose(f);
    return s;
}

static void fresh(void)
{
    FeWork c;
    fe_work_init(&c);
    fe_remove(&c, card, 0);
    mkdir(card, 0755);
    fe_work_init(&w);
    full_after = cut_at = -1;
}

static int gone(FeGone **l)
{
    return fe_trash_list(l);
}

TEST(names_in_the_order_people_expect)
{
    ASSERT_TRUE(fe_compare_names("Disk 2", "Disk 10") < 0);
    ASSERT_TRUE(fe_compare_names("apple", "Banana") < 0);
    ASSERT_TRUE(fe_compare_names("a", "a2") < 0);
    ASSERT_TRUE(fe_compare_names("a01", "a1") != 0);
    ASSERT_TRUE(fe_compare_names("a01", "a1") == -fe_compare_names("a1", "a01") || fe_compare_names("a01", "a1") * fe_compare_names("a1", "a01") < 0);
    ASSERT_EQ(fe_compare_names("same", "same"), 0);
}

TEST(folders_first_and_the_three_orders)
{
    FeList l = {0};
    fresh();
    put("b.txt", "12345");
    put("a10.txt", "1");
    put("a9.txt", "123");
    put("Zed/x", "");
    put(".hidden", "");
    mkdir(at(FE_TRASH), 0755);
    ASSERT_TRUE(fe_list_read(&l, card, false, FE_BY_NAME));
    ASSERT_EQ(l.n, 4);
    ASSERT_STREQ(l.item[0].name, "Zed");
    ASSERT_STREQ(l.item[1].name, "a9.txt");
    ASSERT_STREQ(l.item[2].name, "a10.txt");
    ASSERT_EQ((int)l.item[1].size, -1); // read only when it is shown
    fe_item_read(card, &l.item[1]);
    ASSERT_EQ((int)l.item[1].size, 3);
    fe_list_read(&l, card, true, FE_BY_SIZE);
    ASSERT_EQ(l.n, 5); // the hidden one, never the deleted ones' folder
    ASSERT_STREQ(l.item[0].name, "Zed");
    ASSERT_STREQ(l.item[1].name, "b.txt");
    ASSERT_EQ((int)l.item[1].size, 5);
    ASSERT_TRUE(!fe_list_read(&l, at("no such folder"), false, FE_BY_NAME));
    ASSERT_EQ(l.n, 0);
    fe_list_free(&l);
}

// Gallery lost them when one was renamed or the order changed
TEST(marks_stay_when_a_list_is_read_again)
{
    FeList l = {0}, was = {0};
    fresh();
    put("a.png", "1");
    put("b.png", "22");
    put("c.png", "333");
    fe_list_read(&was, card, false, FE_BY_NAME);
    was.item[0].mark = was.item[2].mark = true;
    unlink(at("a.png"));
    fe_list_read(&l, card, false, FE_BY_SIZE);
    fe_marks_from(&l, &was);
    ASSERT_EQ(l.n, 2);
    for (int i = 0; i < l.n; i++)
        ASSERT_EQ(l.item[i].mark, strcmp(l.item[i].name, "c.png") == 0);
    fe_list_free(&l);
    fe_list_free(&was);
}

TEST(what_redonion_needs_stays)
{
    char to[FE_PATH];
    fresh();
    const char *names[] = {"Roms", "roms", ".tmp_update", "miyoo", "App", "Saves"};
    for (int i = 0; i < 6; i++) {
        mkdir(at(names[i]), 0755);
        fe_work_init(&w);
        ASSERT_TRUE(!fe_trash(&w, at(names[i])));
        ASSERT_TRUE(strstr(w.error, "RedOnion needs it") != NULL);
        fe_work_init(&w);
        ASSERT_TRUE(!fe_rename(&w, at(names[i]), "x", to));
        mkdir(at("Else"), 0755);
        ASSERT_TRUE(!fe_move(&w, at(names[i]), at("Else"), FE_REPLACE, to));
        ASSERT_TRUE(fe_exists(at(names[i])));
    }
    ASSERT_TRUE(fe_needed(card));
    ASSERT_TRUE(!fe_needed(at("Roms/GB")));
    ASSERT_TRUE(!fe_needed(at("Media")));
    ASSERT_TRUE(fe_system(at(".tmp_update/config/x")));
    ASSERT_TRUE(!fe_system(at("miyoo games")));
    ASSERT_TRUE(!fe_system(at("Roms/GB")));
}

TEST(names_the_card_cannot_hold)
{
    char name[300];
    memset(name, 'a', 299);
    name[299] = 0;
    ASSERT_TRUE(fe_bad_name("") && fe_bad_name("a/b") && fe_bad_name("what?") && fe_bad_name("end.") && fe_bad_name("end "));
    ASSERT_TRUE(fe_bad_name("..") && fe_bad_name(".") && fe_bad_name(" a") && fe_bad_name("a\nb") && fe_bad_name(name));
    ASSERT_TRUE(!fe_bad_name("Notes (2).txt") && !fe_bad_name(".hidden") && !fe_bad_name("Perché è così"));
}

TEST(a_free_name)
{
    char s[FE_PATH];
    fresh();
    ASSERT_TRUE(fe_free_name(card, "a.txt", s));
    ASSERT_STREQ(s, at("a.txt"));
    put("a.txt", "");
    fe_free_name(card, "a.txt", s);
    ASSERT_STREQ(s, at("a (2).txt"));
    put("a (2).txt", "");
    fe_free_name(card, "a.txt", s);
    ASSERT_STREQ(s, at("a (3).txt"));
    mkdir(at(".config"), 0755);
    fe_free_name(card, ".config", s);
    ASSERT_STREQ(s, at(".config (2)"));
    char name[256] = "";
    for (int i = 0; i < 120; i++)
        strcat(name, "è"); // 240 bytes: shortened between two letters
    put(name, "");
    ASSERT_TRUE(fe_free_name(card, name, s));
    ASSERT_EQ((int)strlen(fe_base(s)), 234);
    ASSERT_STREQ(fe_base(s) + 230, " (2)");
}

TEST(a_folder_is_copied_whole)
{
    char to[FE_PATH];
    fresh();
    put("From/a.txt", "one");
    put("From/in/b.txt", "two");
    fe_make_dirs("From/empty");
    mkdir(at("To"), 0755);
    struct timespec t[2] = {{1000000000, 0}, {1000000000, 0}};
    utimensat(AT_FDCWD, at("From/a.txt"), t, 0);
    int files = 0;
    int64_t bytes = 0, taken = 0;
    ASSERT_TRUE(fe_measure(&w, at("From"), 32768, &files, &bytes, &taken, 0));
    ASSERT_EQ(files, 2);
    ASSERT_EQ((int)bytes, 6);
    ASSERT_EQ((int)taken, 5 * 32768); // two files, three folders
    ASSERT_TRUE(fe_copy(&w, at("From"), at("To"), FE_KEEP_BOTH, to));
    ASSERT_STREQ(to, at("To/From"));
    ASSERT_STREQ(get("To/From/a.txt"), "one");
    ASSERT_STREQ(get("To/From/in/b.txt"), "two");
    ASSERT_TRUE(fe_exists(at("To/From/empty")));
    ASSERT_STREQ(get("From/a.txt"), "one");
    ASSERT_EQ(w.files, 2);
    ASSERT_EQ((int)w.bytes, 6);
    struct stat st;
    stat(at("To/From/a.txt"), &st);
    ASSERT_EQ((int)st.st_mtime, 1000000000);
    ASSERT_TRUE(!fe_exists(at(FE_PART)));
}

TEST(copied_where_it_is_both_stay)
{
    char to[FE_PATH];
    fresh();
    put("a.txt", "one");
    // Also when "Replace" was asked: it would replace itself
    ASSERT_TRUE(fe_copy(&w, at("a.txt"), card, FE_REPLACE, to));
    ASSERT_STREQ(to, at("a (2).txt"));
    ASSERT_STREQ(get("a.txt"), "one");
    ASSERT_STREQ(get("a (2).txt"), "one");
    ASSERT_TRUE(fe_move(&w, at("a.txt"), card, FE_REPLACE, to));
    ASSERT_STREQ(get("a.txt"), "one");
}

TEST(the_one_replaced_can_go_back)
{
    char to[FE_PATH];
    FeGone *l;
    fresh();
    put("a.txt", "new");
    put("To/a.txt", "old");
    ASSERT_TRUE(fe_clash(at("a.txt"), at("To")));
    ASSERT_TRUE(!fe_clash(at("a.txt"), card));
    ASSERT_TRUE(fe_copy(&w, at("a.txt"), at("To"), FE_REPLACE, to));
    ASSERT_STREQ(get("To/a.txt"), "new");
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].name, "a.txt");
    ASSERT_STREQ(l[0].from, "To");
    ASSERT_TRUE(fe_restore(&w, &l[0], to));
    ASSERT_STREQ(to, at("To/a (2).txt"));
    ASSERT_STREQ(get("To/a (2).txt"), "old");
    ASSERT_STREQ(get("To/a.txt"), "new");
    free(l);
    ASSERT_EQ(gone(&l), 0);
    ASSERT_TRUE(fe_move(&w, at("a.txt"), at("To"), FE_REPLACE, to));
    ASSERT_TRUE(!fe_exists(at("a.txt")));
    ASSERT_STREQ(get("To/a.txt"), "new");
    ASSERT_EQ(gone(&l), 1);
    free(l);
}

TEST(never_into_itself)
{
    char to[FE_PATH];
    fresh();
    fe_make_dirs("A/B/A");
    put("A/x", "1");
    ASSERT_TRUE(!fe_copy(&w, at("A"), at("A/B"), FE_KEEP_BOTH, to));
    ASSERT_TRUE(strstr(w.error, "into itself") != NULL);
    ASSERT_TRUE(!fe_move(&w, at("A"), at("A"), FE_KEEP_BOTH, to));
    // A/B/A over A: what is replaced holds what is moved
    ASSERT_TRUE(!fe_move(&w, at("A/B/A"), card, FE_REPLACE, to));
    ASSERT_TRUE(!fe_copy(&w, at("A/B/A"), card, FE_REPLACE, to));
    ASSERT_STREQ(get("A/x"), "1");
    ASSERT_TRUE(fe_exists(at("A/B/A")));
    // "A2" is not in "A"
    mkdir(at("A2"), 0755);
    ASSERT_TRUE(fe_cannot_go(at("A"), at("A2")) == NULL);
}

TEST(a_full_card_leaves_no_piece)
{
    char to[FE_PATH];
    fresh();
    put("From/a", "0123456789");
    put("From/b", "0123456789");
    mkdir(at("To"), 0755);
    put("To/From", "the old one");
    full_after = 14;
    ASSERT_TRUE(!fe_copy(&w, at("From"), at("To"), FE_REPLACE, to));
    full_after = -1;
    ASSERT_TRUE(strstr(w.error, strerror(ENOSPC)) != NULL);
    ASSERT_STREQ(get("To/From"), "the old one");
    ASSERT_TRUE(!fe_exists(at(FE_PART)));
    ASSERT_STREQ(get("From/a"), "0123456789");
}

TEST(stopped_leaves_no_piece)
{
    char to[FE_PATH];
    fresh();
    put("a", "1");
    mkdir(at("To"), 0755);
    w.stop = true;
    ASSERT_TRUE(!fe_copy(&w, at("a"), at("To"), FE_KEEP_BOTH, to));
    ASSERT_STREQ(w.error, ""); // stopped is not an error
    ASSERT_TRUE(!fe_exists(at("To/a")));
    ASSERT_TRUE(!fe_exists(at(FE_PART)));
}

// The power goes before each of the renames, one run for each: afterwards
// both the old and the new text are somewhere on the card, and what has the
// right name is whole.
static bool found(const char *text)
{
    FeGone *l;
    char p[FE_PATH];
    bool yes = strcmp(get("a.txt"), text) == 0 || strcmp(get("To/a.txt"), text) == 0;
    int n = gone(&l);
    for (int i = 0; i < n && !yes; i++)
        yes = fe_gone_path(&l[i], p) && strcmp(get(fe_relative(p)), text) == 0;
    free(l);
    return yes;
}

TEST(the_power_goes_at_any_point)
{
    char to[FE_PATH];
    for (int op = 0; op < 3; op++) {
        int cut = 0;
        for (; cut < 12; cut++) {
            fresh();
            put("a.txt", "new");
            put("To/a.txt", "old");
            fflush(NULL);
            pid_t p = fork();
            if (p == 0) {
                cut_at = cut;
                bool ok = op == 0 ? fe_copy(&w, at("a.txt"), at("To"), FE_REPLACE, to) : op == 1 ? fe_move(&w, at("a.txt"), at("To"), FE_REPLACE, to)
                                                                                                 : fe_trash(&w, at("To/a.txt"));
                _exit(ok ? 0 : 1);
            }
            int st = 0;
            waitpid(p, &st, 0);
            ASSERT_TRUE(WIFEXITED(st) && WEXITSTATUS(st) != 1);
            fe_tidy(&w, 0);
            ASSERT_STREQ(w.error, "");
            ASSERT_TRUE(found("old") && found("new"));
            ASSERT_TRUE(!fe_exists(at(FE_PART)));
            const char *there = get("To/a.txt");
            ASSERT_TRUE(!strcmp(there, "old") || !strcmp(there, "new") || !strcmp(there, "(none)"));
            if (WEXITSTATUS(st) == 0)
                break;
        }
        ASSERT_TRUE(cut >= 2 && cut < 12); // it was cut, and in the end it was not
    }
}

TEST(deleted_and_put_back_with_its_folder_gone)
{
    char to[FE_PATH];
    FeGone *l;
    fresh();
    put("Media/Pictures/a.png", "png");
    put("Media/b.txt", "text");
    ASSERT_TRUE(fe_trash(&w, at("Media/Pictures/a.png")));
    ASSERT_TRUE(fe_trash(&w, at("Media/b.txt")));
    ASSERT_TRUE(fe_trash(&w, at("Media")));
    ASSERT_TRUE(!fe_exists(at("Media")));
    ASSERT_EQ(gone(&l), 3);
    ASSERT_STREQ(l[0].name, "Media"); // the last one first
    ASSERT_TRUE(l[0].dir);
    ASSERT_STREQ(l[0].from, "");
    ASSERT_STREQ(l[2].from, "Media/Pictures");
    ASSERT_TRUE(fe_restore(&w, &l[2], to));
    ASSERT_STREQ(get("Media/Pictures/a.png"), "png");
    ASSERT_TRUE(fe_empty(&w, &l[1]));
    free(l);
    ASSERT_EQ(gone(&l), 1);
    ASSERT_TRUE(fe_restore(&w, &l[0], to));
    ASSERT_STREQ(to, at("Media (2)"));
    free(l);
    ASSERT_EQ(fe_count(at(FE_TRASH), true), 0); // nothing left behind
}

// 64 KB for each picture: 19 MB for 300 of them
TEST(deleted_together_share_a_folder)
{
    char to[FE_PATH], name[32];
    FeGone *l;
    fresh();
    for (int i = 1; i <= 12; i++) {
        snprintf(name, sizeof(name), "Pics/%d.png", i);
        put(name, name);
    }
    put("Other/x", "x");
    for (int i = 1; i <= 12; i++) {
        snprintf(name, sizeof(name), "Pics/%d.png", i);
        ASSERT_TRUE(fe_trash(&w, at(name)));
    }
    ASSERT_TRUE(fe_trash(&w, at("Other/x")));
    ASSERT_EQ(fe_count(at(FE_TRASH), true), 4); // two folders, two notes
    ASSERT_EQ(gone(&l), 13);
    ASSERT_STREQ(l[0].name, "x");
    ASSERT_STREQ(l[0].from, "Other");
    ASSERT_STREQ(l[1].name, "1.png");
    ASSERT_STREQ(l[2].name, "2.png");
    ASSERT_STREQ(l[12].from, "Pics");
    // One back, one for good: the others stay, and know where they were
    ASSERT_TRUE(fe_restore(&w, &l[3], to));
    ASSERT_STREQ(get("Pics/3.png"), "Pics/3.png");
    ASSERT_TRUE(fe_empty(&w, &l[4]));
    free(l);
    ASSERT_EQ(gone(&l), 11);
    ASSERT_STREQ(l[3].name, "5.png");
    ASSERT_STREQ(l[3].from, "Pics");
    fe_tidy(&w, 86400 * 400);
    free(l);
    ASSERT_EQ(gone(&l), 11);
    for (int i = 0; i < 11; i++)
        ASSERT_TRUE(fe_restore(&w, &l[i], to));
    free(l);
    ASSERT_EQ(fe_count(at(FE_TRASH), true), 1); // the count of the days
    ASSERT_EQ(fe_count(at("Pics"), true), 11);
    // Deleted again later: with the name of one still there
    FeWork later;
    fe_work_init(&later);
    ASSERT_TRUE(fe_trash(&w, at("Pics/1.png")));
    put("Pics/1.png", "new");
    ASSERT_TRUE(fe_trash(&w, at("Pics/1.png")));
    put("Pics/1.png", "newer");
    ASSERT_TRUE(fe_trash(&later, at("Pics/1.png")));
    ASSERT_EQ(gone(&l), 3);
    free(l);
}

// A backup of Saves put back over Saves
TEST(folders_are_merged)
{
    char to[FE_PATH];
    FeGone *l;
    bool merge, replace;
    for (int op = 0; op < 2; op++) {
        fresh();
        put("Backup/Saves/GBA/new.sav", "new");
        put("Backup/Saves/GBA/both.sav", "from the backup");
        put("Backup/Saves/GBA/two.sav", "two");
        put("Backup/Saves/PS/deep/a", "a");
        put("Backup/Saves/top", "top");
        put("Saves/gba/BOTH.sav", "played since"); // the card knows no capitals
        put("Saves/gba/two.sav", "old two");
        put("Saves/gba/old.sav", "old");
        put("Saves/top", "old top");
        put("Saves/SFC/b", "b");
        merge = false, replace = true;
        fe_clash_can(at("Backup/Saves"), card, &merge, &replace);
        ASSERT_TRUE(merge && !replace);
        ASSERT_TRUE((op ? fe_move : fe_copy)(&w, at("Backup/Saves"), card, FE_MERGE, to));
        ASSERT_STREQ(w.error, "");
        ASSERT_STREQ(to, at("Saves"));
        ASSERT_STREQ(get("Saves/gba/new.sav"), "new");
        ASSERT_STREQ(get("Saves/gba/both.sav"), "from the backup");
        ASSERT_STREQ(get("Saves/gba/old.sav"), "old");
        ASSERT_STREQ(get("Saves/PS/deep/a"), "a");
        ASSERT_STREQ(get("Saves/top"), "top");
        ASSERT_STREQ(get("Saves/SFC/b"), "b");
        ASSERT_EQ(fe_count(at("Saves/gba"), true), 4);
        ASSERT_TRUE(!fe_exists(at("Saves (2)")) && !fe_exists(at(FE_PART)));
        ASSERT_TRUE(fe_exists(at("Backup/Saves")) == !op);
        // What was there: three files, two folders of them
        ASSERT_EQ(gone(&l), 3);
        ASSERT_EQ(fe_count(at(FE_TRASH), true), 4);
        ASSERT_STREQ(l[0].from, "Saves/gba");
        ASSERT_STREQ(l[2].from, "Saves");
        ASSERT_TRUE(fe_restore(&w, &l[0], to));
        ASSERT_STREQ(get("Saves/gba/BOTH (2).sav"), "played since");
        free(l);
    }
    // A file and a folder of the same name: the old one can go back
    fresh();
    put("A/x", "a file");
    put("To/A/x/y", "in a folder");
    ASSERT_TRUE(fe_copy(&w, at("A"), at("To"), FE_MERGE, to));
    ASSERT_STREQ(get("To/A/x"), "a file");
    ASSERT_EQ(gone(&l), 1);
    ASSERT_TRUE(l[0].dir);
    free(l);
    // A folder of the card that a file cannot take the place of
    fresh();
    put("B/Saves", "a file");
    put("Saves/x", "x");
    ASSERT_TRUE(!fe_copy(&w, at("B/Saves"), card, FE_MERGE, to));
    ASSERT_STREQ(get("Saves/x"), "x");
    // Other folders can be merged or replaced; files only replaced
    merge = false, replace = true;
    put("C/D/x", "x");
    put("D/y", "y");
    fe_clash_can(at("C/D"), card, &merge, &replace);
    ASSERT_TRUE(merge && replace);
    merge = false;
    put("C/f", "x");
    put("f", "y");
    fe_clash_can(at("C/f"), card, &merge, &replace);
    ASSERT_TRUE(!merge && replace);
}

// Before each of the renames of a merge
TEST(the_power_goes_in_a_merge)
{
    char to[FE_PATH], p[FE_PATH];
    for (int op = 0; op < 2; op++) {
        int cut = 0;
        for (; cut < 30; cut++) {
            fresh();
            put("B/S/a", "new a");
            put("B/S/b", "new b");
            put("B/S/c/d", "new d");
            put("S/a", "old a");
            put("S/c/d", "old d");
            put("S/c/e", "old e");
            fflush(NULL);
            pid_t pid = fork();
            if (pid == 0) {
                cut_at = cut;
                _exit((op ? fe_move : fe_copy)(&w, at("B/S"), card, FE_MERGE, to) ? 0 : 1);
            }
            int st = 0;
            waitpid(pid, &st, 0);
            ASSERT_TRUE(WIFEXITED(st) && WEXITSTATUS(st) != 1);
            fe_tidy(&w, 0);
            static const char *const text[] = {"new a", "new b", "new d", "old a", "old d", "old e"};
            static const char *const place[] = {"S/a", "S/b", "S/c/d", "S/c/e", "B/S/a", "B/S/b", "B/S/c/d"};
            for (int t = 0; t < 6; t++) { // each is whole somewhere
                bool yes = false;
                for (int i = 0; i < 7; i++)
                    yes = yes || strcmp(get(place[i]), text[t]) == 0;
                FeGone *l;
                int n = gone(&l);
                for (int i = 0; i < n; i++)
                    yes = yes || (fe_gone_path(&l[i], p) && strcmp(get(fe_relative(p)), text[t]) == 0);
                free(l);
                ASSERT_TRUE(yes);
            }
            if (WEXITSTATUS(st) == 0)
                break;
        }
        ASSERT_TRUE(cut >= 5 && cut < 30);
    }
}

TEST(what_is_put_back_stays_on_the_card)
{
    FeGone *l;
    fresh();
    put("a", "1");
    fe_trash(&w, at("a"));
    put(FE_TRASH "/1.txt", "0\n../../etc/a\n");
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].from, "");
    free(l);
    put(FE_TRASH "/1.txt", ""); // damaged: back to the root
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].from, "");
    ASSERT_EQ(l[0].days, 0);
    free(l);
}

TEST(thirty_days_and_a_clock_that_jumps)
{
    FeGone *l;
    const time_t day = 86400, t = 20000 * day;
    fresh();
    ASSERT_EQ(fe_new_day(t), 0);
    ASSERT_TRUE(!fe_exists(at(FE_TRASH))); // nothing deleted, nothing made
    put("a", "1");
    fe_trash(&w, at("a"));
    fe_tidy(&w, t);
    fe_tidy(&w, t + 3 * day);
    ASSERT_EQ(gone(&l), 1);
    ASSERT_EQ(l[0].days, 3);
    free(l);
    fe_tidy(&w, t + 3000 * day); // a wrong date: a week at most
    fe_tidy(&w, t + 4 * day);    // right again: nothing more
    fe_tidy(&w, 0);
    ASSERT_EQ(gone(&l), 1);
    ASSERT_EQ(l[0].days, 10);
    free(l);
    put("b", "2");
    fe_work_init(&w); // another time
    fe_trash(&w, at("b"));
    for (int i = 1; i <= 19; i++)
        fe_tidy(&w, t + (3000 + i) * day);
    ASSERT_EQ(gone(&l), 2); // 29 days
    free(l);
    fe_tidy(&w, t + 3020 * day);
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].name, "b");
    ASSERT_EQ(l[0].days, 20);
    free(l);
    ASSERT_STREQ(w.error, "");
}

TEST(renamed)
{
    char to[FE_PATH];
    fresh();
    put("a.txt", "1");
    put("b.txt", "2");
    ASSERT_TRUE(!fe_rename(&w, at("a.txt"), "b.txt", to));
    ASSERT_TRUE(!fe_rename(&w, at("a.txt"), "x/y", to));
    ASSERT_TRUE(fe_rename(&w, at("a.txt"), "A.txt", to));
    ASSERT_STREQ(get("A.txt"), "1");
    ASSERT_STREQ(get("b.txt"), "2");
    ASSERT_TRUE(fe_new_folder(&w, card, "New", to));
    fe_work_init(&w);
    ASSERT_TRUE(!fe_new_folder(&w, card, "New", to));
    ASSERT_TRUE(strstr(w.error, "taken") != NULL);
}

TEST(what_cannot_be_read_is_there)
{
    char p[FE_PATH];
    fresh();
    ASSERT_EQ(symlink("loop", at("loop")), 0);
    ASSERT_TRUE(fe_exists(at("loop/a"))); // not sure: nothing goes in its place
    ASSERT_TRUE(!fe_exists(at("none")));
    ASSERT_TRUE(!fe_exists(at("none/a")));
    // The folder that was open has gone: the ones before it, up to the root
    snprintf(p, sizeof(p), "%s", at("x/y"));
    fe_parent(p, p);
    ASSERT_STREQ(p, at("x"));
    fe_parent(p, p);
    ASSERT_STREQ(p, card);
}

TEST(renamed_only_by_its_capitals)
{
    char to[FE_PATH];
    fresh();
    // Two files, one name in short ("MYLONG~1.SAV") and one as it was given:
    // the card has both when a PC wrote them
    put("my long game.sav", "old");
    put("My Long Game.sav", "good");
    ASSERT_TRUE(!fe_rename(&w, at("my long game.sav"), "My Long Game.sav", to));
    ASSERT_TRUE(strstr(w.error, "taken") != NULL);
    ASSERT_STREQ(get("My Long Game.sav"), "good");
    // Nor a third name for the same thing on a PC
    put("a.txt", "1");
    ASSERT_TRUE(!fe_rename(&w, at("a.txt"), "MY LONG game.sav", to));
    fe_work_init(&w);
    ASSERT_TRUE(!fe_new_folder(&w, card, "A.TXT", to));
    ASSERT_TRUE(strstr(w.error, "taken") != NULL);
    fe_work_init(&w);
    put("GAME.SAV", "1");
    short_names = true;
    bool ok = fe_rename(&w, at("GAME.SAV"), "game.sav", to);
    short_names = false;
    ASSERT_TRUE(ok);
    ASSERT_STREQ(get("game.sav"), "1");
}

TEST(the_folder_replaced_does_not_hold_the_new_one)
{
    char to[FE_PATH];
    fresh();
    put("Games/games/a", "1");
    ASSERT_TRUE(!fe_copy(&w, at("Games/games"), card, FE_REPLACE, to));
    ASSERT_TRUE(!fe_move(&w, at("Games/games"), card, FE_REPLACE, to));
    ASSERT_STREQ(get("Games/games/a"), "1");
}

TEST(other_capitals_are_the_same_name)
{
    char to[FE_PATH];
    fresh();
    put("Save.srm", "new");
    put("To/SAVE.srm", "old");
    ASSERT_TRUE(fe_clash(at("Save.srm"), at("To")));
    ASSERT_TRUE(fe_copy(&w, at("Save.srm"), at("To"), FE_KEEP_BOTH, to));
    ASSERT_STREQ(to, at("To/Save (2).srm"));
    ASSERT_TRUE(fe_move(&w, at("Save.srm"), at("To"), FE_REPLACE, to));
    ASSERT_STREQ(to, at("To/Save.srm"));
    ASSERT_STREQ(get("To/Save.srm"), "new");
    ASSERT_TRUE(!fe_exists(at("To/SAVE.srm")));
    FeGone *l;
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].name, "SAVE.srm");
    free(l);
    ASSERT_TRUE(!fe_clash(at("To/Save.srm"), at("To"))); // itself
}

TEST(a_name_the_console_cannot_say)
{
    char to[FE_PATH];
    fresh();
    put("Fun/a ?.txt", "1"); // an emoji on the PC
    ASSERT_TRUE(!fe_trash(&w, at("Fun/a ?.txt")));
    ASSERT_TRUE(strstr(w.error, "letters") != NULL);
    ASSERT_TRUE(!fe_remove(&w, at("Fun/a ?.txt"), 0));
    ASSERT_TRUE(!fe_rename(&w, at("Fun/a ?.txt"), "b.txt", to));
    ASSERT_TRUE(!fe_move(&w, at("Fun/a ?.txt"), card, FE_KEEP_BOTH, to));
    ASSERT_TRUE(!fe_copy(&w, at("Fun"), at(""), FE_KEEP_BOTH, to));
    ASSERT_STREQ(get("Fun/a ?.txt"), "1");
    fe_work_init(&w);
    ASSERT_TRUE(fe_trash(&w, at("Fun"))); // its folder can go
    remove(at(FE_TRASH "/1/Fun/a ?.txt"));
}

TEST(two_dots_in_the_name_of_a_folder)
{
    char to[FE_PATH];
    FeGone *l;
    fresh();
    put("Best of.. 2000/a", "1");
    fe_trash(&w, at("Best of.. 2000/a"));
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].from, "Best of.. 2000");
    ASSERT_TRUE(fe_restore(&w, &l[0], to));
    ASSERT_STREQ(get("Best of.. 2000/a"), "1");
    free(l);
    put("a", "1");
    fe_trash(&w, at("a"));
    put(FE_TRASH "/1.txt", "0\nMedia/../../x/a\n");
    ASSERT_EQ(gone(&l), 1);
    ASSERT_STREQ(l[0].from, "");
    free(l);
}

TEST(tidied_once_a_day)
{
    const time_t day = 86400, t = 20000 * day;
    fresh();
    put("a", "1");
    fe_trash(&w, at("a"));
    fe_tidy(&w, t);
    put(FE_TRASH "/7.txt", "0\na\n"); // a deletion that did not happen
    put(FE_PART "/b", "1");
    fe_tidy(&w, t + 60);
    ASSERT_TRUE(!fe_exists(at(FE_PART))); // at each start
    ASSERT_TRUE(fe_exists(at(FE_TRASH "/7.txt")));
    fe_tidy(&w, t + day);
    ASSERT_TRUE(!fe_exists(at(FE_TRASH "/7.txt")));
}

TEST(a_link_is_not_followed)
{
    char to[FE_PATH];
    fresh();
    put("Keep/a", "1");
    mkdir(at("X"), 0755);
    ASSERT_EQ(symlink(at("Keep"), at("X/link")), 0);
    ASSERT_TRUE(!fe_copy(&w, at("X"), at("Keep"), FE_KEEP_BOTH, to));
    fe_work_init(&w);
    ASSERT_TRUE(fe_remove(&w, at("X"), 0));
    ASSERT_STREQ(get("Keep/a"), "1");
}

TEST(found_by_a_piece_of_the_name)
{
    FeList l = {0};
    fresh();
    put("Media/Beach at sunset.png", "1");
    put("Media/.beach", "1");
    put("Backups/BEACH/x", "1");
    put(FE_TRASH "/1/beach", "1");
    fe_find(&w, card, "beach", false, &l, 500, 0);
    ASSERT_EQ(l.n, 2);
    fe_list_sort(&l, FE_BY_NAME);
    ASSERT_STREQ(l.item[0].name, "Backups/BEACH");
    ASSERT_TRUE(l.item[0].dir);
    ASSERT_STREQ(l.item[1].name, "Media/Beach at sunset.png");
    fe_list_free(&l);
    fe_find(&w, card, "beach", true, &l, 500, 0);
    ASSERT_EQ(l.n, 3);
    fe_list_free(&l);
    fe_find(&w, card, "", true, &l, 2, 0);
    ASSERT_EQ(l.n, 2);
    fe_list_free(&l);
}

static bool same(const char *rel, const char *text, void (*change)(FeText *))
{
    FeText t = {0};
    put("t.txt", rel);
    if (fe_text_read(&t, at("t.txt")))
        return false;
    if (change)
        change(&t);
    bool ok = fe_text_write(&t, at("t.txt")) && strcmp(get("t.txt"), text) == 0 && !fe_exists(at(FE_PART));
    if (change && ok) { // and undone: as it was
        ok = fe_text_undo(&t) && !fe_text_undo(&t) && fe_text_write(&t, at("t.txt")) && strcmp(get("t.txt"), rel) == 0;
    }
    fe_text_free(&t);
    return ok;
}

static void set(FeText *t) { fe_text_set(t, 1, "B"); }
static void add(FeText *t) { fe_text_insert(t, 1, "new"); }
static void add_last(FeText *t) { fe_text_insert(t, t->n, "new"); }
static void take(FeText *t) { fe_text_remove(t, 0); }

TEST(accents_do_not_hide_a_name)
{
    static const char *const same[][2] = {{"Pok\303\251mon Red.gb", "pokemon"}, {"Pokemon", "pok\303\251"}, {"\303\211CLAIR.txt", "\303\251clair"}, {"Pok\145\314\201mon", "pokemon"}, {"Stra\303\237e", "STRASSE"}, {"\305\201\303\263d\305\272", "lodz"}, {"\320\234\320\230\320\240", "\320\274\320\270\321\200"}, {"\316\221\316\222", "\316\261\316\262"}, {"\343\202\271\343\203\274\343\203\221\343\203\274", "\343\203\274\343\203\221"}, {"abc", ""}};
    for (size_t i = 0; i < sizeof(same) / sizeof(*same); i++)
        ASSERT_TRUE(fe_has(same[i][0], same[i][1]));
    ASSERT_TRUE(!fe_has("Pokemon", "pokemin") && !fe_has("\343\202\271", "\343\203\274") && !fe_has("a", "\316\261"));
    // Damaged letters, and one cut at the end
    ASSERT_TRUE(fe_has("a\303", "a") && fe_has("\303(x", "x") && fe_has("\377\303\251", "e"));
    char out[1024];
    for (unsigned u = 0xC0; u < 0x800; u++) {
        char s[3] = {(char)(0xC0 | u >> 6), (char)(0x80 | (u & 0x3F)), 0};
        fe_plain(s, out, sizeof(out));
        ASSERT_TRUE(strlen(out) <= 2 && (out[0] || (u >= 0x300 && u < 0x370)));
    }
    char small[8];
    fe_plain("\303\206\303\206\303\206\303\206\303\206", small, sizeof(small));
    ASSERT_TRUE(strlen(small) < sizeof(small));
}

TEST(a_text_is_written_as_it_was)
{
    fresh();
    const char *all[] = {"a\nb\n", "a\nb", "a\r\nb\r\n", "a\r\nb", "a\r\nb\n", "\n", "\n\n", "a", "", "a\n\n\nb\n", "\r\n", "a\r"};
    for (int i = 0; i < 12; i++)
        ASSERT_TRUE(same(all[i], all[i], NULL));
}

TEST(only_the_line_changed_changes)
{
    fresh();
    ASSERT_TRUE(same("a\nb\nc\n", "a\nB\nc\n", set));
    ASSERT_TRUE(same("a\r\nb\r\nc", "a\r\nB\r\nc", set));
    ASSERT_TRUE(same("a\nb", "a\nnew\nb", add));
    ASSERT_TRUE(same("a\nb\n", "a\nb\nnew\n", add_last));
    ASSERT_TRUE(same("a\nb\n", "b\n", take));
    ASSERT_TRUE(same("a", "", take)); // the only line stays, empty
}

TEST(what_is_not_a_text_is_refused)
{
    FeText t = {0};
    fresh();
    FILE *f = fopen(at("x"), "w");
    fwrite("a\0b", 1, 3, f);
    fclose(f);
    ASSERT_TRUE(fe_text_read(&t, at("x")) != NULL);
    ASSERT_TRUE(fe_text_read(&t, at("none")) != NULL);
    ASSERT_EQ(truncate(at("x"), FE_TEXT_MAX + 1), 0);
    ASSERT_TRUE(strstr(fe_text_read(&t, at("x")), "4 MB") != NULL);
    ASSERT_EQ(t.n, 0);
    f = fopen(at("x"), "w");
    for (int i = 0; i <= FE_TEXT_LINES; i++)
        fputc('\n', f);
    fclose(f);
    ASSERT_TRUE(strstr(fe_text_read(&t, at("x")), "lines") != NULL);
    ASSERT_EQ(truncate(at("x"), FE_TEXT_LINES), 0);
    ASSERT_TRUE(fe_text_read(&t, at("x")) == NULL);
    ASSERT_EQ(t.n, FE_TEXT_LINES);
    fe_text_free(&t);
}

// What a script wrote is in /tmp, another disk than the card's bin
// Ten points a letter, twenty for one of more bytes
static int ten(const char *s, int bytes)
{
    (void)s;
    return bytes > 1 ? 20 : 10;
}

static void in_rows(const char *s, int max, char *out)
{
    out[0] = 0;
    for (int b = 0, e; s[b]; b = e) {
        e = fe_wrap_next(s, b, max, ten);
        sprintf(out + strlen(out), "[%.*s]", e - b, s + b);
        if (e <= b) // it would go on for ever
            break;
    }
}

TEST(a_long_line_goes_on_in_the_next_row)
{
    char s[300];
    in_rows("one two three", 80, s);
    ASSERT_STREQ(s, "[one two ][three]"); // the space at the end goes over the edge
    in_rows("one two three", 70, s);
    ASSERT_STREQ(s, "[one two ][three]");
    in_rows("abcdefghij kl", 40, s); // a word longer than a row
    ASSERT_STREQ(s, "[abcd][efgh][ij ][kl]");
    in_rows("ab\u00e8\u00e8cd", 40, s); // never inside a letter
    ASSERT_STREQ(s, "[ab\u00e8][\u00e8cd]");
    in_rows("\u20ac\u20ac", 10, s); // wider than the row: one each
    ASSERT_STREQ(s, "[\u20ac][\u20ac]");
    in_rows("\xff\xffz\xc3", 20, s); // no real letters
    ASSERT_STREQ(s, "[\xff\xff][z\xc3]");
    ASSERT_EQ(fe_wrap_rows("", 40, ten), 1);
    ASSERT_EQ(fe_wrap_rows("abcd", 40, ten), 1);
    ASSERT_EQ(fe_wrap_rows("abcde", 40, ten), 2);
    ASSERT_EQ(fe_wrap_rows("abcdefghij kl", 40, ten), 4);
}

// Every line is reached in both directions, whole on the screen when it fits,
// and one longer than the screen has all its rows shown
TEST(all_of_a_wrapped_text_can_be_read)
{
    FeText t = {0};
    static const int rows[] = {1, 3, 1, 12, 1, 1, 7, 4, 5, 1, 20, 1, 2};
    const int n = sizeof(rows) / sizeof(*rows), shown = 5;
    fresh();
    for (int i = 0; i < n; i++) {
        char s[200] = "";
        memset(s, 'x', rows[i] * 4);
        ASSERT_TRUE(fe_text_put(&t, i, strdup(s)));
    }
    for (int way = 0; way < 4; way++) { // down, up, a screen down, a screen up
        const int by = way % 2 ? -1 : 1;
        int at = by > 0 ? 0 : n - 1, steps = 0;
        bool seen[13][20] = {{false}};
        FeTop top = {0, 0};
        fe_wrap_show(&t, &top, at, shown, 40, ten);
        if (by < 0)
            top = (FeTop){at, 0}, fe_wrap_show(&t, &top, at, shown, 40, ten);
        for (; steps < 60; steps++) {
            int row = -top.skip, first = 99, last = -99;
            ASSERT_TRUE(top.line >= 0 && top.line < n && top.skip >= 0 && top.skip < rows[top.line]);
            for (int l = top.line; l < n && row < shown; l++)
                for (int i = 0; i < rows[l]; i++, row++)
                    if (row >= 0 && row < shown) {
                        seen[l][i] = true;
                        if (l == at) {
                            first = i < first ? i : first;
                            last = i > last ? i : last;
                        }
                    }
            ASSERT_TRUE(last - first + 1 >= (rows[at] < shown ? rows[at] : shown));
            const bool whole = rows[at] <= shown || (by > 0 ? last == rows[at] - 1 : first == 0);
            if (at == (by > 0 ? n - 1 : 0) && whole)
                break;
            (way < 2 ? fe_wrap_move : fe_wrap_page)(&t, &top, &at, by, shown, 40, ten);
        }
        ASSERT_TRUE(steps < 60);
        for (int l = 0; l < n; l++)
            for (int i = 0; i < rows[l]; i++)
                ASSERT_TRUE(seen[l][i]);
    }
    fe_text_free(&t);
}

TEST(opens_where_it_was_left)
{
    char dir[FE_PATH], name[FE_PATH];
    fresh();
    ASSERT_FALSE(fe_place_read(at("place"), dir, name)); // the first time
    fe_place_write(at("place"), at("Roms/GBA"), "a b.gba");
    ASSERT_TRUE(fe_place_read(at("place"), dir, name));
    ASSERT_STREQ(dir, at("Roms/GBA"));
    ASSERT_STREQ(name, "a b.gba");
    fe_place_write(at("place"), card, "Roms"); // the root: no slash at its end
    ASSERT_TRUE(fe_place_read(at("place"), dir, name));
    ASSERT_STREQ(dir, card);
    ASSERT_STREQ(name, "Roms");
    fe_place_write(at("place"), at("Empty"), "");
    ASSERT_TRUE(fe_place_read(at("place"), dir, name));
    ASSERT_STREQ(dir, at("Empty"));
    ASSERT_STREQ(name, "");
    // Nothing out of the card, nothing cut short
    fe_place_write(at("place"), "/etc", "passwd");
    ASSERT_STREQ(get("place"), "Empty\n\n");
    put("place", "Roms/../../etc\nx\n");
    ASSERT_FALSE(fe_place_read(at("place"), dir, name));
    put("place", "Roms\n../x\n");
    ASSERT_FALSE(fe_place_read(at("place"), dir, name));
    put("place", "Roms/GB");
    ASSERT_FALSE(fe_place_read(at("place"), dir, name));
    put("place", "");
    ASSERT_FALSE(fe_place_read(at("place"), dir, name));
}

// The card is not written when nothing changed
TEST(the_same_place_is_not_written_again)
{
    struct stat a, b;
    fresh();
    fe_place_write(at("place"), at("Roms"), "x");
    ASSERT_EQ(stat(at("place"), &a), 0);
    fe_place_write(at("place"), at("Roms"), "x");
    ASSERT_EQ(stat(at("place"), &b), 0);
    ASSERT_EQ(a.st_ino, b.st_ino); // a new file is put in its place each time
    fe_place_write(at("place"), at("Roms"), "y");
    ASSERT_STREQ(get("place"), "Roms\ny\n");
}

TEST(a_text_out_of_the_card)
{
    char path[] = "/tmp/fe_log_XXXXXX", line[20] = "", part[40];
    FeText t = {0};
    fresh();
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0 && write(fd, "a\nb\n", 4) == 4);
    close(fd);
    ASSERT_TRUE(fe_text_read(&t, path) == NULL && fe_text_set(&t, 0, "new"));
    ASSERT_TRUE(fe_text_write(&t, path));
    ASSERT_TRUE(access(at(".recently-deleted"), F_OK) != 0); // the card is not touched
    snprintf(part, sizeof(part), "%s.part", path);
    ASSERT_TRUE(access(part, F_OK) != 0);
    FILE *f = fopen(path, "r");
    ASSERT_TRUE(f && fgets(line, sizeof(line), f));
    fclose(f);
    ASSERT_STREQ(line, "new\n");
    fe_text_free(&t);
    unlink(path);
}

// 7z, as much as archive.h needs: what it says and what it leaves
static void stand_in(const char *what_it_does)
{
    static char path[FE_PATH];
    snprintf(path, sizeof(path), "%s", at("7z"));
    FILE *f = fopen(path, "w");
    fprintf(f, "#!/bin/sh\nfor a; do case \"$a\" in -o*) cd \"${a#-o}\";; esac; done\n%s\n", what_it_does);
    fclose(f);
    chmod(path, 0755);
    ar_program = path;
}

TEST(what_7z_says)
{
    ArSaid is = {.size = 0};
    fe_work_init(&w);
    w.bytes_total = 200;
    ar_line(&w, &is, " 45% 12 - GBA/one.gba");
    ASSERT_EQ(90, (int)w.bytes);
    ASSERT_STREQ("one.gba", w.name);
    ar_line(&w, &is, "2026-12-29 13:08:19 .....            3            3  my Wrong password 5 files/x");
    ASSERT_TRUE(!is.password);
    ar_line(&w, &is, "2026-12-29 13:08:19            3000006      3000193  3 files, 2 folders");
    ASSERT_EQ(3000006, (int)is.size);
    ASSERT_EQ(3, (int)is.count);
    ar_line(&w, &is, "                               7000       12  4 files");
    ASSERT_EQ(7000, (int)is.size);
    ar_line(&w, &is, "ERROR: Wrong password : a.txt");
    ASSERT_TRUE(is.password);
    char name[64];
    ar_name("/x/Game.tar.gz", name, sizeof(name));
    ASSERT_STREQ("Game", name);
    ar_name("/x/Game v1.2.zip", name, sizeof(name));
    ASSERT_STREQ("Game v1.2", name);
}

TEST(an_archive_goes_in_a_folder_of_its_own)
{
    char made[FE_PATH];
    fresh();
    fe_work_init(&w);
    stand_in("echo a > a; echo b > b");
    mkdir(at("Game"), 0755); // the name is taken: that one is left alone
    ASSERT_EQ(AR_DONE, ar_extract(&w, at("Game.zip"), made));
    ASSERT_STREQ(at("Game (2)"), made);
    ASSERT_TRUE(fe_exists(at("Game (2)/a")));
    ASSERT_EQ(0, fe_count(at("Game"), true));
    // One folder in it: not a folder in a folder
    stand_in("mkdir Lamp; echo a > Lamp/a");
    ASSERT_EQ(AR_DONE, ar_extract(&w, at("Lamp.zip"), made));
    ASSERT_STREQ(at("Lamp"), made);
    ASSERT_TRUE(fe_exists(at("Lamp/a")));
    // One file only stays in the folder
    stand_in("echo a > a");
    ASSERT_EQ(AR_DONE, ar_extract(&w, at("one.zip"), made));
    ASSERT_TRUE(fe_exists(at("one/a")));
}

TEST(an_archive_that_fails_leaves_nothing)
{
    static const struct {
        const char *does;
        ArEnd end;
    } t[] = {{"echo a > a; echo 'ERROR: Wrong password : a'; exit 2", AR_PASSWORD},
             {"echo a > a; echo 'ERROR: No space left on device : a' >&2; exit 2", AR_FULL},
             {"echo 'ERROR: Cannot open output file : errno=22 : Invalid argument : ./Pok\\202mon.txt'; exit 2", AR_NAMES},
             {"echo 'ERROR: Cannot open output file : errno=2 : No such file or directory : ./Edi\\207\\306o/a.gba'; exit 2", AR_NAMES},
             {"echo 'ERROR: CRC Failed : errno=22.txt'; exit 2", AR_DAMAGED},
             {"exit 2", AR_DAMAGED}};
    char made[FE_PATH];
    fresh();
    for (int i = 0; i < 6; i++) {
        fe_work_init(&w);
        stand_in(t[i].does);
        ASSERT_EQ(t[i].end, ar_extract(&w, at("x.zip"), made));
        ASSERT_TRUE(!fe_exists(at("x")));
    }
    // Stopped half way
    fe_work_init(&w);
    w.stop = true;
    stand_in("echo a > a; exec sleep 5");
    ASSERT_EQ(AR_STOPPED, ar_extract(&w, at("x.zip"), made));
    ASSERT_TRUE(!fe_exists(at("x")));
    // One file of two could not be written: the other is kept, and said
    fe_work_init(&w);
    stand_in("echo a > a; echo 'ERROR: Can not open output file : b:c'; exit 2");
    ASSERT_EQ(AR_PART, ar_extract(&w, at("x.zip"), made));
    ASSERT_TRUE(fe_exists(at("x/a")));
}

int main(void)
{
    if (!mkdtemp(card))
        return 1;
    fe_root = card;
    RUN_TEST(what_7z_says);
    RUN_TEST(an_archive_goes_in_a_folder_of_its_own);
    RUN_TEST(an_archive_that_fails_leaves_nothing);
    RUN_TEST(names_in_the_order_people_expect);
    RUN_TEST(folders_first_and_the_three_orders);
    RUN_TEST(marks_stay_when_a_list_is_read_again);
    RUN_TEST(what_redonion_needs_stays);
    RUN_TEST(names_the_card_cannot_hold);
    RUN_TEST(a_free_name);
    RUN_TEST(a_folder_is_copied_whole);
    RUN_TEST(copied_where_it_is_both_stay);
    RUN_TEST(the_one_replaced_can_go_back);
    RUN_TEST(never_into_itself);
    RUN_TEST(a_full_card_leaves_no_piece);
    RUN_TEST(stopped_leaves_no_piece);
    RUN_TEST(the_power_goes_at_any_point);
    RUN_TEST(deleted_and_put_back_with_its_folder_gone);
    RUN_TEST(deleted_together_share_a_folder);
    RUN_TEST(folders_are_merged);
    RUN_TEST(the_power_goes_in_a_merge);
    RUN_TEST(what_is_put_back_stays_on_the_card);
    RUN_TEST(thirty_days_and_a_clock_that_jumps);
    RUN_TEST(renamed);
    RUN_TEST(what_cannot_be_read_is_there);
    RUN_TEST(renamed_only_by_its_capitals);
    RUN_TEST(the_folder_replaced_does_not_hold_the_new_one);
    RUN_TEST(other_capitals_are_the_same_name);
    RUN_TEST(a_name_the_console_cannot_say);
    RUN_TEST(two_dots_in_the_name_of_a_folder);
    RUN_TEST(tidied_once_a_day);
    RUN_TEST(a_link_is_not_followed);
    RUN_TEST(found_by_a_piece_of_the_name);
    RUN_TEST(accents_do_not_hide_a_name);
    RUN_TEST(a_text_is_written_as_it_was);
    RUN_TEST(only_the_line_changed_changes);
    RUN_TEST(what_is_not_a_text_is_refused);
    RUN_TEST(a_long_line_goes_on_in_the_next_row);
    RUN_TEST(all_of_a_wrapped_text_can_be_read);
    RUN_TEST(opens_where_it_was_left);
    RUN_TEST(the_same_place_is_not_written_again);
    RUN_TEST(a_text_out_of_the_card);
    fe_remove(&w, card, 0);
    TEST_REPORT();
    return test_failures;
}
