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

int main(void)
{
    printf("\n=== DraStic's exit keys ===\n\n");
    RUN_TEST(seen_at_once_is_asked_once);
    RUN_TEST(keys_not_seen_are_pressed_again);
    RUN_TEST(a_slow_card_is_waited_for);
    RUN_TEST(never_closing_ends_after_30_s);
    RUN_TEST(ended_already_is_not_asked);
    TEST_REPORT();
    return test_failures;
}
