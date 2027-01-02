/**
 * @file test_drastic_exit.c
 * @brief Tests for src/keymon/drastic_exit.h (production header)
 *
 * The exit keys are pressed again when DraStic did not see them: they were
 * pressed once, and it stayed open for 30 s.
 *
 * Build and run: make -f Makefile.unit test_drastic_exit
 */

#include "../src/keymon/drastic_exit.h"
#include "onion_test.h"

/* A DraStic that does not see the first `deaf` presses, and once it has seen
 * one needs `saving` pauses to write its state */
typedef struct {
    int deaf, saving;
    bool leaving;
    int asks, pauses;
} FakeDrastic;

static bool fake_running(void *arg)
{
    FakeDrastic *d = arg;
    return !(d->leaving && d->saving <= 0);
}

static void fake_ask(void *arg)
{
    FakeDrastic *d = arg;
    if (d->asks++ >= d->deaf)
        d->leaving = true;
}

static void fake_pause(void *arg)
{
    FakeDrastic *d = arg;
    d->pauses++;
    if (d->leaving)
        d->saving--;
}

static bool close_it(FakeDrastic *d)
{
    return drasticExit_wait(fake_running, fake_ask, fake_pause, d);
}

TEST(seen_at_once_is_asked_once)
{
    FakeDrastic d = {.deaf = 0, .saving = 4};
    ASSERT_TRUE(close_it(&d));
    ASSERT_EQ(1, d.asks);
    ASSERT_EQ(4, d.pauses);
}

TEST(keys_not_seen_are_pressed_again)
{
    FakeDrastic d = {.deaf = 1, .saving = 4};
    ASSERT_TRUE(close_it(&d));
    ASSERT_EQ(2, d.asks);
    /* 3 s for the second press, not the 30 s of the wait */
    ASSERT_EQ(DRASTIC_EXIT_ASK_EVERY + 4, d.pauses);
}

TEST(a_slow_card_is_waited_for)
{
    FakeDrastic d = {.deaf = 0, .saving = 100};
    ASSERT_TRUE(close_it(&d));
    ASSERT_EQ(100, d.pauses);
}

TEST(never_closing_ends_after_30_s)
{
    FakeDrastic d = {.deaf = 1000, .saving = 0};
    ASSERT_FALSE(close_it(&d));
    ASSERT_EQ(DRASTIC_EXIT_POLLS, d.pauses);
    ASSERT_EQ(10, d.asks);
}

TEST(ended_already_is_not_asked)
{
    FakeDrastic d = {.leaving = true, .saving = 0};
    ASSERT_TRUE(close_it(&d));
    ASSERT_EQ(0, d.asks);
}

/* ---- Not before it has read its position ---- */

typedef struct {
    long age;
    int pauses;
} YoungDrastic;

static long young_age(void *arg) { return ((YoungDrastic *)arg)->age; }

static void young_pause(void *arg)
{
    YoungDrastic *d = arg;
    d->pauses++;
    if (d->age >= 0)
        d->age += 200;
}

TEST(just_opened_is_waited_for)
{
    YoungDrastic d = {.age = 100};
    drasticExit_waitReady(young_age, young_pause, &d);
    ASSERT_TRUE(d.age >= DRASTIC_READY_MS);
    ASSERT_TRUE(d.age < DRASTIC_READY_MS + 200);
}

TEST(open_for_a_while_is_not_waited_for)
{
    YoungDrastic d = {.age = DRASTIC_READY_MS};
    drasticExit_waitReady(young_age, young_pause, &d);
    ASSERT_EQ(0, d.pauses);
}

TEST(age_not_known_is_not_waited_for)
{
    YoungDrastic d = {.age = -1};
    drasticExit_waitReady(young_age, young_pause, &d);
    ASSERT_EQ(0, d.pauses);
}

static long stuck_age(void *arg)
{
    (void)arg;
    return 0;
}

TEST(a_clock_that_stands_still_does_not_hold_it)
{
    YoungDrastic d = {.age = 0};
    drasticExit_waitReady(stuck_age, young_pause, &d);
    ASSERT_EQ(DRASTIC_READY_MS / 200 + 1, d.pauses);
}

TEST(age_from_proc)
{
    /* field 22 is the start: 12345 ticks = 123.45 s */
    const char *stat = "812 (drastic) S 800 800 800 0 -1 4194304 1 2 3 4 5 6 7 8 20 0 9 0 12345 99999 77 4294967295\n";
    ASSERT_EQ(1550, drasticExit_ageMs(stat, "125.00 400.00\n", 100));
    ASSERT_EQ(0, drasticExit_ageMs(stat, "123.00 400.00\n", 100));
    /* a name with a space and a parenthesis */
    ASSERT_EQ(1550, drasticExit_ageMs("812 (a b) c) S 800 800 800 0 -1 4194304 1 2 3 4 5 6 7 8 20 0 9 0 12345 9\n",
                                      "125.00 400.00\n", 100));
    ASSERT_EQ(-1, drasticExit_ageMs("", "125.00 400.00\n", 100));
    ASSERT_EQ(-1, drasticExit_ageMs("812 (drastic) S 800", "125.00 400.00\n", 100));
    ASSERT_EQ(-1, drasticExit_ageMs(stat, "", 100));
}

int main(void)
{
    printf("\n=== DraStic's exit keys ===\n\n");
    RUN_TEST(seen_at_once_is_asked_once);
    RUN_TEST(keys_not_seen_are_pressed_again);
    RUN_TEST(a_slow_card_is_waited_for);
    RUN_TEST(never_closing_ends_after_30_s);
    RUN_TEST(ended_already_is_not_asked);
    RUN_TEST(just_opened_is_waited_for);
    RUN_TEST(open_for_a_while_is_not_waited_for);
    RUN_TEST(age_not_known_is_not_waited_for);
    RUN_TEST(a_clock_that_stands_still_does_not_hold_it);
    RUN_TEST(age_from_proc);
    TEST_REPORT();
    return test_failures;
}
