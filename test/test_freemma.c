// Which graphics memory freemma gives back, and what it clears of the screen
#include "onion_test.h"

#include "../src/freemma/heap.h"

// As a Mini Plus lists them (28/12/2026), with two blocks a program left
#define HEAD "                 mma heap name        heap_base_cpu_bus_addr                        length               chunk_mgr_avail\n" \
             "                mma_heap_name0                      26700000                       1500000                       10cf000\n"      \
             "chunk_mgr info:\n              offset              length               avail\n"                                          \
             "                   0             1500000             10cf000\n\neach chunk info:\n"                                        \
             "              offset              length           used_flag           task_name\n"                                      \
             "                   0               20000                   1              CMDMEM\n"                                        \
             "               20000                1000                   1       sys-logConfig\n"
#define SCREEN "               21000              400000                   1           fb_device\n"
#define REST "              421000               10000                   1         ao-Dev0-tmp\n"  \
             "              431000              12c000                   1              MainUI\n"  \
             "              55d000                4000                   1        daemon_x\n"     \
             "              561000                2000                   1  SDL surface\n"         \
             "              563000              f9d000                   0                  NA\n"

static HeapBlock left[HEAP_MAX];
static uint32_t screen;

static int read_list(const char *text, int max)
{
    FILE *f = tmpfile();
    fputs(text, f);
    rewind(f);
    const int n = heap_left(f, left, max, &screen);
    fclose(f);
    return n;
}

TEST(only_what_programs_left)
{
    ASSERT_EQ(2, read_list(HEAD SCREEN REST, HEAP_MAX));
    ASSERT_EQ(0x21000, screen);
    ASSERT_EQ(0x431000, left[0].offset);
    ASSERT_EQ(0x12c000, left[0].length);
    ASSERT_EQ(0x561000, left[1].offset);
    ASSERT_EQ(1, read_list(HEAD SCREEN REST, 1));
    ASSERT_EQ(0, read_list(HEAD SCREEN, HEAP_MAX));
}

TEST(not_without_the_screen)
{
    ASSERT_EQ(-1, read_list(HEAD REST, HEAP_MAX));
    ASSERT_EQ(-1, read_list("", HEAP_MAX));
}

TEST(what_is_cleared)
{
    HeapBlock dark[2];
    const uint32_t page = 640 * 480 * 4, all = 0x400000;
    ASSERT_EQ(1, heap_dark(all, 0, page, false, dark));
    ASSERT_EQ(all, dark[0].length);
    // the first page is shown
    ASSERT_EQ(1, heap_dark(all, 0, page, true, dark));
    ASSERT_EQ(page, dark[0].offset);
    ASSERT_EQ(all - page, dark[0].length);
    // the second
    ASSERT_EQ(2, heap_dark(all, page, 2 * page, true, dark));
    ASSERT_EQ(0, dark[0].offset);
    ASSERT_EQ(page, dark[0].length);
    ASSERT_EQ(2 * page, dark[1].offset);
    ASSERT_EQ(all - 2 * page, dark[1].length);
    // the last, to the end
    ASSERT_EQ(1, heap_dark(3 * page, 2 * page, 3 * page, true, dark));
    // a page that is not there: everything
    ASSERT_EQ(1, heap_dark(all, all, all + page, true, dark));
    ASSERT_EQ(all, dark[0].length);
}

int main(void)
{
    RUN_TEST(only_what_programs_left);
    RUN_TEST(not_without_the_screen);
    RUN_TEST(what_is_cleared);
    TEST_REPORT();
    return test_failures;
}
