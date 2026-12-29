// The terminal's lines: what programs write, and what stays on the screen.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../src/terminal/busy.h"
#include "../src/terminal/commands.h"
#include "../src/terminal/vt.h"
#include "onion_test.h"

static Vt *v;
static char text[4096];

static void put(const char *s)
{
    vt_write(v, s, strlen(s));
}

static void start(int cols, int rows)
{
    vt_free(v);
    v = vt_new(cols, rows);
}

// Row y as text, without the spaces at its end; back: lines up in the history
static const char *row_at(int back, int y)
{
    const VtLine *l = vt_view(v, back, y);
    size_t n = 0, end = 0;
    for (int x = 0; l && x < v->cols; x++) {
        uint32_t u = l->cell[x].text & VT_LETTER;
        if (l->cell[x].text & VT_AFTER)
            continue;
        n += vt_utf8(u ? u : ' ', text + n);
        if (u && u != ' ')
            end = n;
    }
    text[end] = 0;
    return text;
}

static const char *row(int y)
{
    return row_at(0, y);
}

#define AT(X, Y)              \
    do {                      \
        ASSERT_EQ(v->cur.x, X); \
        ASSERT_EQ(v->cur.y, Y); \
    } while (0)

TEST(text_goes_on_in_the_next_line)
{
    start(10, 4);
    put("0123456789");
    AT(9, 0); // full, not yet gone on
    ASSERT_TRUE(!vt_view(v, 0, 0)->wrapped);
    put("ab\r\nc");
    ASSERT_STREQ(row(0), "0123456789");
    ASSERT_STREQ(row(1), "ab");
    ASSERT_STREQ(row(2), "c");
    ASSERT_TRUE(vt_view(v, 0, 0)->wrapped && !vt_view(v, 0, 1)->wrapped);
    put("\033[?7l\r0123456789xyz"); // no going on: the last cell changes
    ASSERT_STREQ(row(2), "012345678z");
}

TEST(a_full_line_and_a_new_line_leave_no_empty_one)
{
    start(5, 4);
    put("12345\r\n67890\r\nx");
    ASSERT_STREQ(row(1), "67890");
    ASSERT_STREQ(row(2), "x");
}

TEST(lines_gone_off_the_top_are_kept)
{
    char s[20];
    start(20, 3);
    for (int i = 1; i <= 6; i++) {
        snprintf(s, sizeof(s), "%sline %d", i > 1 ? "\r\n" : "", i);
        put(s);
    }
    ASSERT_EQ(v->history_n, 3);
    ASSERT_STREQ(row(0), "line 4");
    ASSERT_STREQ(row_at(1, 0), "line 3");
    ASSERT_STREQ(row_at(3, 0), "line 1");
    ASSERT_STREQ(row_at(3, 2), "line 3");
    ASSERT_STREQ(row_at(2, 2), "line 4");
    ASSERT_TRUE(vt_view(v, 4, 0) == NULL);
    for (int i = 7; i <= VT_HISTORY + 50; i++) {
        snprintf(s, sizeof(s), "\r\nline %d", i);
        put(s);
    }
    ASSERT_EQ(v->history_n, VT_HISTORY);
    snprintf(s, sizeof(s), "line %d", 50 - 3 + 1);
    ASSERT_STREQ(row_at(VT_HISTORY, 0), s);
}

TEST(the_cursor_goes_where_it_is_told)
{
    start(20, 5);
    put("\033[3;4HX");
    AT(4, 2);
    ASSERT_STREQ(row(2), "   X");
    put("\033[2A\033[3D");
    AT(1, 0);
    put("\033[99B\033[99C");
    AT(19, 4);
    put("\033[H");
    AT(0, 0);
    put("\033[4d\033[7G");
    AT(6, 3);
    put("\0337\033[H\0338");
    AT(6, 3);
    put("\ta");
    AT(9, 3);
    put("\b\b");
    AT(7, 3);
}

TEST(clearing)
{
    start(10, 3);
    put("aaaaaaaaaa\r\nbbbbbbbbbb\r\ncccccccccc\033[2;5H\033[K");
    ASSERT_STREQ(row(1), "bbbb");
    put("\033[1K");
    ASSERT_STREQ(row(1), "");
    put("\033[J");
    ASSERT_STREQ(row(2), "");
    ASSERT_STREQ(row(0), "aaaaaaaaaa");
    put("\033[1;3H\033[2P");
    ASSERT_STREQ(row(0), "aaaaaaaa");
    put("\033[2@");
    ASSERT_STREQ(row(0), "aa  aaaaaa");
    put("\033[1;1H\033[3X");
    ASSERT_STREQ(row(0), "    aaaaaa");
    put("\033[2J");
    ASSERT_STREQ(row(0), "");
    ASSERT_EQ(v->history_n, 0);
}

TEST(a_part_of_the_screen_scrolls)
{
    start(10, 5);
    put("1\r\n2\r\n3\r\n4\r\n5\033[2;4r");
    AT(0, 0);
    put("\033[4;1H\n");
    ASSERT_STREQ(row(0), "1");
    ASSERT_STREQ(row(1), "3");
    ASSERT_STREQ(row(3), "");
    ASSERT_STREQ(row(4), "5");
    ASSERT_EQ(v->history_n, 0);
    put("\033[2;1H\033M");
    ASSERT_STREQ(row(1), "");
    ASSERT_STREQ(row(2), "3");
    put("\033[3;1H\033[M");
    ASSERT_STREQ(row(2), "4");
    put("\033[L");
    ASSERT_STREQ(row(2), "");
    ASSERT_STREQ(row(3), "4");
    ASSERT_STREQ(row(4), "5");
    put("\033[r\033[1;1H\033[M"); // the first line taken out is not history
    ASSERT_EQ(v->history_n, 0);
}

TEST(colours_and_looks)
{
    start(20, 2);
    put("\033[1;31mA\033[0;44mB\033[38;5;200mC\033[48;2;255;0;0mD\033[7mE\033[mF\033[92mG");
    const VtCell *c = vt_view(v, 0, 0)->cell;
    ASSERT_TRUE(c[0].text == ('A' | VT_BOLD) && c[0].fg == 1 && c[0].bg == VT_BG);
    ASSERT_TRUE(c[1].text == 'B' && c[1].fg == VT_FG && c[1].bg == 4);
    ASSERT_EQ(c[2].fg, 200);
    ASSERT_EQ(c[3].bg, 196);
    ASSERT_TRUE((c[4].text & VT_REVERSE) != 0);
    ASSERT_TRUE(c[5].text == 'F' && c[5].fg == VT_FG && c[5].bg == VT_BG);
    ASSERT_EQ(c[6].fg, 10);
    put("\033[38;5mH"); // cut short: nothing changes, nothing breaks
    ASSERT_EQ(vt_rgb(0, 0, 0), 16);
    ASSERT_EQ(vt_rgb(255, 255, 255), 231);
    ASSERT_EQ(vt_rgb(128, 128, 128), 244);
}

TEST(letters_of_other_languages)
{
    start(10, 3);
    put("caff\xC3\xA8 \xE2\x82\xAC");
    ASSERT_STREQ(row(0), "caff\xC3\xA8 \xE2\x82\xAC");
    AT(7, 0);
    put("\r\n\xE6\x97\xA5\xE6\x9C\xAC"); // two cells each
    AT(4, 1);
    ASSERT_STREQ(row(1), "\xE6\x97\xA5\xE6\x9C\xAC");
    put("\033[2;2Hx"); // over half of one
    ASSERT_STREQ(row(1), " x\xE6\x9C\xAC");
    put("\r\n\xC3(\xFF\xE2\x82z\xC0\xAF"); // not UTF-8
    ASSERT_STREQ(row(2), "\xEF\xBF\xBD(\xEF\xBF\xBD\xEF\xBF\xBDz\xEF\xBF\xBD\xEF\xBF\xBD");
    start(5, 2);
    put("1234\xE6\x97\xA5"); // no room for both halves: the next line
    ASSERT_STREQ(row(0), "1234");
    ASSERT_STREQ(row(1), "\xE6\x97\xA5");
}

TEST(a_sequence_cut_in_two)
{
    start(20, 2);
    const char *s = "a\033[1;31mb\xC3\xA8\033]0;title\033\\c";
    for (; *s; s++)
        vt_write(v, s, 1);
    ASSERT_STREQ(row(0), "ab\xC3\xA8"
                         "c");
    ASSERT_EQ(vt_view(v, 0, 0)->cell[1].fg, 1);
}

TEST(vi_gives_the_screen_back)
{
    start(20, 4);
    put("one\r\ntwo\033[?1049h\033[H\033[2Jin vi\r\n\r\n\r\n\r\n\r\n\r\n");
    ASSERT_EQ(v->history_n, 0);
    put("\033[?1049l");
    ASSERT_STREQ(row(0), "one");
    ASSERT_STREQ(row(1), "two");
    AT(3, 1);
    put("\033[?1049l"); // once more: nothing
    AT(3, 1);
}

TEST(the_keyboard_opens_and_closes)
{
    start(20, 6);
    put("1\r\n2\r\n3\r\n4\r\n5\r\n$ ls");
    vt_resize(v, 20, 3);
    ASSERT_STREQ(row(0), "4");
    ASSERT_STREQ(row(2), "$ ls");
    AT(4, 2);
    ASSERT_EQ(v->history_n, 3);
    vt_resize(v, 20, 6);
    ASSERT_STREQ(row(0), "1");
    ASSERT_STREQ(row(5), "$ ls");
    AT(4, 5);
    ASSERT_EQ(v->history_n, 0);
    vt_resize(v, 20, 3);
    put("\033[H\033[2J$ "); // cleared meanwhile: the old lines stay away
    vt_resize(v, 20, 6);
    ASSERT_STREQ(row(0), "$");
    AT(2, 0);
    // With room under the cursor nothing moves
    start(20, 6);
    put("1\r\n2");
    vt_resize(v, 20, 3);
    vt_resize(v, 20, 6);
    ASSERT_STREQ(row(0), "1");
    AT(1, 1);
    // What was under the window does not come back among newer lines
    start(20, 6);
    put("1\r\n2\r\n3\r\n4\r\n5\r\n6\033[1;1H");
    vt_resize(v, 20, 3);
    put("\033[3;1Ha\r\nb");
    vt_resize(v, 20, 6);
    ASSERT_STREQ(row(2), "b");
    ASSERT_STREQ(row(4), "");
    ASSERT_STREQ(row(5), "");
    // Inside vi: the lines under it as well
    start(20, 6);
    put("1\r\n2\r\n3\r\n4\r\n5\r\n6\033[?1049h\033[HX");
    vt_resize(v, 20, 3);
    vt_resize(v, 20, 6);
    put("\033[?1049l");
    ASSERT_STREQ(row(0), "1");
    ASSERT_STREQ(row(5), "6");
    AT(1, 5);
}

TEST(larger_letters_and_back)
{
    start(20, 3);
    put("12345678901234567890");
    vt_resize(v, 10, 3);
    ASSERT_STREQ(row(0), "1234567890");
    vt_resize(v, 20, 3);
    ASSERT_STREQ(row(0), "12345678901234567890");
}

TEST(the_command_after_the_prompt)
{
    char s[100];
    start(20, 4);
    ASSERT_TRUE(!vt_command(v, s, sizeof(s)));
    put("sd # \033]777;p\007");
    ASSERT_TRUE(!vt_command(v, s, sizeof(s)));
    put("ls -l  Media");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "ls -l  Media");
    put(" | grep something-long"); // over two lines
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "ls -l  Media | grep something-long");
    ASSERT_TRUE(!vt_command(v, s, 10));
    put("\r\n1\r\n2\r\n3\r\n4\r\nsd # \033]777;p\007  top "); // further down
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "top");
    // The start of a long one gone off the top
    start(10, 2);
    put("# \033]777;p\007");
    put("abcdefghijklmnopqrstuvwxyz");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "abcdefghijklmnopqrstuvwxyz");
}

// BusyBox 1.20.2 ends a full line with \r\r\n: only the first line was kept,
// and "rm -r" of a file came back as one of its folder
TEST(a_long_command_as_busybox_writes_it)
{
    char s[200];
    start(20, 6);
    put("sd # \033]777;p\007rm -r /Videos/s\r\r\neason 1/episode 03.m\r\r\np4");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "rm -r /Videos/season 1/episode 03.mp4");
    // A space in the last place, and a line exactly full
    start(20, 6);
    put("sd # \033]777;p\007rm -r /Video/a \r\r\nb c");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "rm -r /Video/a b c");
    start(20, 6);
    put("sd # \033]777;p\00712345678901234");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "12345678901234");
    // A wide letter in the last two places
    start(10, 6);
    put("# \033]777;p\007abcdef\343\201\202\r\r\ngh");
    ASSERT_TRUE(vt_command(v, s, sizeof(s)));
    ASSERT_STREQ(s, "abcdef\343\201\202gh");
}

static Commands kept;
static char whole[CMD_SIZE];
static bool partial;

static const char *enter(const char *line, bool more)
{
    cmd_enter(&kept, whole, &partial, line, more);
    return kept.n ? kept.list[0].text : "";
}

TEST(a_command_on_more_lines_is_kept_whole)
{
    kept.n = 0;
    start(40, 6);
    put("# \033]777;p\007for i in 1 2; do");
    ASSERT_TRUE(!v->more);
    put("\r\n> \033]777;q\007");
    ASSERT_TRUE(v->more);
    put("echo n$i\r\n# \033]777;p\007");
    ASSERT_TRUE(!v->more);

    enter("ls", false);
    enter("for i in 1 2; do", false);
    ASSERT_STREQ(enter("echo n$i", true), "for i in 1 2; do echo n$i");
    ASSERT_STREQ(enter("done", true), "for i in 1 2; do echo n$i; done");
    ASSERT_EQ(kept.n, 2);
    ASSERT_STREQ(kept.list[1].text, "ls");
    enter("if true", false);
    enter("then", true);
    enter("echo a &&", true);
    enter("", true);
    enter("echo b", true);
    ASSERT_STREQ(enter("fi", true), "if true; then echo a && echo b; fi");
    enter("ls -l \\", false);
    ASSERT_STREQ(enter("/mnt", true), "ls -l /mnt");
    enter("echo undo", false);
    ASSERT_STREQ(enter("x", true), "echo undo; x"); // "do" as the end of a word
    ASSERT_EQ(kept.n, 5);

    // Something open that one line cannot say: not even its first line stays
    static const char *const not[][2] = {{"echo 'a", "b'"}, {"echo \"it's", "b\""}, {"cat <<X", "a"}, {"case $a in", "b) ls;;"}, {"for i in 1; do # all", "ls"}};
    for (int i = 0; i < 5; i++) {
        enter(not[i][0], false);
        ASSERT_STREQ(enter(not[i][1], true), "echo undo; x");
        ASSERT_STREQ(enter("more", true), "echo undo; x");
    }
    ASSERT_EQ(kept.n, 5);
    // One that was there before stays
    enter("cat <<X", false);
    kept.list[0].keep = true;
    enter("cat <<X", false);
    enter("a", true);
    ASSERT_STREQ(kept.list[0].text, "cat <<X");
    // Too long as one: left out, nothing cut
    char big[CMD_SIZE];
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = 0;
    enter(big, false);
    enter("y", true);
    ASSERT_EQ(cmd_find(&kept, big), -1);
}

// What the shell makes of the joined ones
TEST(the_joined_command_does_the_same)
{
    static const char *const lines[][6] = {
        {"for i in 1 2; do", "echo n$i", "done"},
        {"if false", "then", "echo a", "else", "echo b", "fi"},
        {"f() {", "echo in f", "}; f"},
        {"echo a |", "cat"},
        {"(echo a", "echo b)"},
        {"while true; do", "echo once; break", "done"}};
    for (int i = 0; i < 6; i++) {
        char all[CMD_SIZE] = "", as_lines[2 * CMD_SIZE], got[2][200] = {"", ""};
        snprintf(as_lines, sizeof(as_lines), "%s", lines[i][0]);
        snprintf(all, sizeof(all), "%s", lines[i][0]);
        for (int k = 1; k < 6 && lines[i][k]; k++) {
            ASSERT_TRUE(cmd_join(all, sizeof(all), lines[i][k]));
            strcat(strcat(as_lines, "\n"), lines[i][k]);
        }
        const char *const run[2] = {as_lines, all};
        for (int k = 0; k < 2; k++) {
            FILE *f = popen(run[k], "r");
            ASSERT_TRUE(f != NULL);
            got[k][fread(got[k], 1, sizeof(got[k]) - 1, f)] = 0;
            int code = pclose(f);
            ASSERT_EQ(code, 0);
        }
        ASSERT_TRUE(got[0][0] != 0);
        ASSERT_STREQ(got[0], got[1]);
    }
}

static void card(const char *path, long in, long out)
{
    FILE *f = fopen(path, "w");
    fprintf(f, "   100    5  %ld  70   200   6  %ld  80  0  90  100\n", in, out);
    fclose(f);
}

TEST(a_long_copy_is_not_inactivity)
{
    char stat[] = "/tmp/busyXXXXXX", flag[40];
    close(mkstemp(stat));
    snprintf(flag, sizeof(flag), "%s.flag", stat);
    Busy b = {.stat = stat, .flag = flag};
    card(stat, 1000000, 0);
    busy_look(&b, 5, true); // what was read before says nothing
    ASSERT_TRUE(access(flag, F_OK) != 0);
    card(stat, 1001000, 3000);
    busy_look(&b, 10000, true); // too early
    ASSERT_TRUE(access(flag, F_OK) != 0);
    busy_look(&b, 15005, true);
    ASSERT_TRUE(access(flag, F_OK) == 0);
    card(stat, 1001000, 3100); // it waits for a key now
    busy_look(&b, 30005, true);
    ASSERT_TRUE(access(flag, F_OK) != 0);
    card(stat, 1001000, 9000);
    busy_look(&b, 45005, false); // no command: something else writes
    ASSERT_TRUE(access(flag, F_OK) != 0);
    card(stat, 1001000, 19000);
    busy_look(&b, 60005, true);
    ASSERT_TRUE(access(flag, F_OK) == 0);
    busy_end(&b);
    ASSERT_TRUE(access(flag, F_OK) != 0);
    // Another program's flag is left there
    close(open(flag, O_WRONLY | O_CREAT, 0644));
    card(stat, 1001000, 29000);
    busy_look(&b, 75005, true);
    busy_look(&b, 90005, true);
    busy_end(&b);
    ASSERT_TRUE(access(flag, F_OK) == 0);
    unlink(flag);
    unlink(stat);
}

TEST(questions_to_the_terminal)
{
    start(20, 5);
    put("\033[3;7H\033[6n\033[5n\033[c");
    ASSERT_EQ(v->answer_n, 6 + 4 + 5);
    ASSERT_TRUE(memcmp(v->answer, "\033[3;7R\033[0n\033[?6c", 15) == 0);
    for (int i = 0; i < 500; i++)
        put("\033[6n"); // nobody reads: no more than its room
    ASSERT_TRUE(v->answer_n <= sizeof(v->answer));
}

TEST(modes)
{
    start(20, 3);
    put("\033[?1h\033[?25l");
    ASSERT_TRUE(v->app_keys && v->hidden);
    put("\033[?1l\033[?25h");
    ASSERT_TRUE(!v->app_keys && !v->hidden);
    put("\033(0qx\033(Bqx");
    ASSERT_STREQ(row(0), "\xE2\x94\x80\xE2\x94\x82qx");
    put("\r\033[4hZ\033[4l");
    ASSERT_STREQ(row(0), "Z\xE2\x94\x80\xE2\x94\x82qx");
    put("\r\033[3b");
    ASSERT_STREQ(row(0), "ZZZqx");
}

// Whatever comes (a binary file shown by mistake) the terminal holds
TEST(anything_at_all)
{
    static const char pieces[] = "\033\033\033[[[];;??0123456789:<=>HfJKLMPXSTmrhlsuABCDEFGbcdn78DEMc@()#\007\n\r\t\b\016\017 !";
    unsigned seed = 12345;
    bool inside = true;
    for (int round = 0; round < 60; round++) {
        start(2 + round, 2 + round % 38);
        for (int i = 0; i < 6000; i++) {
            char s[8];
            for (int k = 0; k < 8; k++) {
                seed = seed * 1103515245u + 12345u;
                unsigned r = seed >> 16;
                s[k] = round % 3 == 0 ? (char)r : r % 9 == 0 ? (char)(r >> 4) : pieces[r % (sizeof(pieces) - 1)];
            }
            vt_write(v, s, sizeof(s));
            if (i % 40 == 0)
                vt_resize(v, 2 + (seed >> 9) % 110, 2 + (seed >> 17) % 45);
            char out[300];
            vt_command(v, out, sizeof(out));
            for (int y = 0; y < v->rows; y += 5)
                vt_view(v, (seed >> 11) % (v->history_n + 1), y);
            inside = inside && v->cur.x >= 0 && v->cur.x < v->cols && v->cur.y >= 0 && v->cur.y < v->rows && v->top < v->bottom && v->bottom < v->rows && v->history_n <= VT_HISTORY;
        }
    }
    ASSERT_TRUE(inside);
}

TEST(commands_kept_and_used)
{
    static Commands c, d;
    char path[] = "/tmp/terminal_commands_XXXXXX", s[CMD_SIZE + 50];
    close(mkstemp(path));
    c.n = 0;
    cmd_add(&c, "ls", false);
    cmd_add(&c, "top", false);
    cmd_add(&c, "ls", false); // again: first, once
    ASSERT_EQ(c.n, 2);
    ASSERT_STREQ(c.list[0].text, "ls");
    c.list[1].keep = true; // top
    for (int i = 0; i < 100; i++) {
        snprintf(s, sizeof(s), "echo %d", i);
        cmd_add(&c, s, false);
    }
    ASSERT_EQ(c.n, CMD_USED + 1); // the last ones, and the one kept
    ASSERT_TRUE(cmd_find(&c, "top") >= 0 && cmd_find(&c, "ls") < 0);
    cmd_add(&c, "top", false);
    ASSERT_TRUE(c.list[0].keep);
    cmd_add(&c, "", false);
    memset(s, 'x', sizeof(s));
    s[CMD_SIZE] = 0;
    cmd_add(&c, s, false); // too long
    ASSERT_EQ(c.n, CMD_USED + 1);
    ASSERT_TRUE(cmd_write(&c, path));
    cmd_read(&d, path);
    ASSERT_EQ(d.n, c.n);
    ASSERT_TRUE(d.list[0].keep && !strcmp(d.list[0].text, "top") && !strcmp(d.list[d.n - 1].text, c.list[c.n - 1].text));
    for (int i = 0; i < 100; i++) {
        snprintf(s, sizeof(s), "keep %d", i);
        cmd_add(&c, s, true);
    }
    ASSERT_EQ(c.n, CMD_MAX);
    FILE *f = fopen(path, "w"); // written by hand, or damaged
    memset(s, 'y', sizeof(s) - 1);
    s[sizeof(s) - 1] = 0;
    fprintf(f, "keep a b\r\nnothing\nused \nused %s%s\nused last", s, s);
    fclose(f);
    cmd_read(&d, path);
    ASSERT_EQ(d.n, 2);
    ASSERT_STREQ(d.list[0].text, "a b");
    ASSERT_STREQ(d.list[1].text, "last");
    unlink(path);
    cmd_read(&d, path);
    ASSERT_EQ(d.n, 0);
}

int main(void)
{
    RUN_TEST(text_goes_on_in_the_next_line);
    RUN_TEST(a_full_line_and_a_new_line_leave_no_empty_one);
    RUN_TEST(lines_gone_off_the_top_are_kept);
    RUN_TEST(the_cursor_goes_where_it_is_told);
    RUN_TEST(clearing);
    RUN_TEST(a_part_of_the_screen_scrolls);
    RUN_TEST(colours_and_looks);
    RUN_TEST(letters_of_other_languages);
    RUN_TEST(a_sequence_cut_in_two);
    RUN_TEST(vi_gives_the_screen_back);
    RUN_TEST(the_keyboard_opens_and_closes);
    RUN_TEST(larger_letters_and_back);
    RUN_TEST(the_command_after_the_prompt);
    RUN_TEST(a_long_command_as_busybox_writes_it);
    RUN_TEST(a_command_on_more_lines_is_kept_whole);
    RUN_TEST(the_joined_command_does_the_same);
    RUN_TEST(a_long_copy_is_not_inactivity);
    RUN_TEST(questions_to_the_terminal);
    RUN_TEST(modes);
    RUN_TEST(anything_at_all);
    RUN_TEST(commands_kept_and_used);
    vt_free(v);
    TEST_REPORT();
    return test_failures;
}
