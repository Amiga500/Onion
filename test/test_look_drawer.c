/**
 * @file test_look_drawer.c
 * @brief The Look editor's second process (look_drawer.h): the pictures come
 *        back whole, one is left for another, and Tweaks goes on without it
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "onion_test.h"

#include "../src/tweaks/look_drawer.h"

// rgb is what to do: 1 a picture of page's color, 2 one that takes long and
// can be left, 3 a crash, 4 never done
static void draw(const LookJob *job, LookSheet *sheet)
{
    if (job->rgb == 3)
        abort();
    for (int i = 0; job->rgb == 4 || (job->rgb == 2 && i < 2000); i++) {
        usleep(1000);
        if (job->rgb == 2 && sheet->stop)
            return;
    }
    for (int i = 0; i < LOOK_SHEET_PIXELS; i++)
        sheet->pixels[i] = job->key.page;
    sheet->failed = 7;
    sheet->w = 640;
    sheet->h = 480;
}

static LookJob job_of(uint32_t what, int page, bool ahead)
{
    LookJob job;
    memset(&job, 0, sizeof(job));
    job.rgb = what;
    job.key.page = page;
    job.ahead = ahead;
    return job;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

TEST(a_picture_comes_back_whole)
{
    ASSERT_TRUE(lookDrawer_start(draw));
    ASSERT_FALSE(lookDrawer_done(0)); // nothing asked
    for (int i = 1; i <= 20; i++) {
        const LookJob job = job_of(1, i, true);
        lookDrawer_send(&job);
        ASSERT_TRUE(lookDrawer_is(&job.key));
        ASSERT_TRUE(lookDrawer_done(5000));
        ASSERT_FALSE(look_drawer.busy);
        ASSERT_EQ(look_drawer.sheet->w * look_drawer.sheet->h, LOOK_SHEET_PIXELS);
        ASSERT_EQ(look_drawer.sheet->failed, 7);
        ASSERT_EQ(look_drawer.sheet->pixels[0], (uint32_t)i);
        ASSERT_EQ(look_drawer.sheet->pixels[LOOK_SHEET_PIXELS - 1], (uint32_t)i);
    }
    lookDrawer_end(0);
}

TEST(one_drawn_ahead_is_left_for_another)
{
    ASSERT_TRUE(lookDrawer_start(draw));
    LookJob job = job_of(2, 1, true);
    lookDrawer_send(&job);
    const double at = now();
    ASSERT_FALSE(lookDrawer_done(20)); // the editor goes on meanwhile
    lookDrawer_stop();
    ASSERT_TRUE(lookDrawer_done(1500));
    ASSERT_TRUE(now() - at < 1.5);
    ASSERT_EQ(look_drawer.sheet->w, 0); // nothing to show
    job = job_of(1, 9, false); // and the next one is not
    lookDrawer_send(&job);
    lookDrawer_stop();
    ASSERT_TRUE(lookDrawer_done(5000));
    ASSERT_EQ(look_drawer.sheet->pixels[5], 9);
    lookDrawer_end(0);
}

TEST(it_stops_and_tweaks_goes_on)
{
    ASSERT_TRUE(lookDrawer_start(draw));
    LookJob job = job_of(3, 1, false);
    lookDrawer_send(&job);
    ASSERT_FALSE(lookDrawer_done(5000));
    ASSERT_FALSE(look_drawer.busy);
    ASSERT_FALSE(lookDrawer_start(draw)); // not again until the editor is left
    lookDrawer_send(&job);
    ASSERT_FALSE(look_drawer.busy);
    lookDrawer_end(0);

    // gone before it is asked: the write finds no one, and is not the end of Tweaks
    ASSERT_TRUE(lookDrawer_start(draw));
    kill(look_drawer.pid, SIGKILL);
    usleep(100000);
    lookDrawer_send(&job);
    ASSERT_FALSE(look_drawer.busy);
    lookDrawer_end(0);
}

// As SDL's, which closes the screen on its way out
static volatile int *closed_screen;
static void close_screen(int sig)
{
    (void)sig;
    *closed_screen = 1;
    _exit(1);
}
static void draw_with_a_fault(const LookJob *job, LookSheet *sheet)
{
    (void)sheet;
    raise((int)job->rgb);
}

TEST(a_fault_leaves_the_screen_to_tweaks)
{
    const int faults[] = {SIGSEGV, SIGBUS, SIGFPE, SIGQUIT};
    closed_screen = mmap(NULL, sizeof(*closed_screen), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (int i = 0; i < 4; i++) {
        void (*before)(int) = signal(faults[i], close_screen);
        ASSERT_TRUE(lookDrawer_start(draw_with_a_fault));
        const pid_t pid = look_drawer.pid;
        const LookJob job = job_of((uint32_t)faults[i], 1, false);
        lookDrawer_send(&job);
        siginfo_t info;
        ASSERT_EQ(waitid(P_PID, (id_t)pid, &info, WEXITED | WNOWAIT), 0);
        lookDrawer_end(0);
        signal(faults[i], before);
        ASSERT_EQ(*closed_screen, 0);
    }
    munmap((void *)closed_screen, sizeof(*closed_screen));
}

TEST(leaving_does_not_wait_for_a_drawing)
{
    ASSERT_TRUE(lookDrawer_start(draw));
    const LookJob job = job_of(4, 1, false);
    const pid_t pid = look_drawer.pid;
    lookDrawer_send(&job);
    usleep(20000);
    const double at = now();
    lookDrawer_end(0);
    ASSERT_TRUE(now() - at < 1);
    ASSERT_EQ(kill(pid, 0), -1);
    ASSERT_EQ(look_drawer.pid, 0);
}

// accentgen, reading a picture of the user's
static pid_t *reader;
static void draw_with_another(const LookJob *job, LookSheet *sheet)
{
    (void)job;
    const pid_t pid = fork();
    if (pid == 0) {
        execlp("sleep", "sleep", "20", (char *)NULL);
        _exit(127);
    }
    *reader = pid;
    waitpid(pid, NULL, 0);
    sheet->w = 0;
}

TEST(leaving_ends_what_it_had_started)
{
    reader = mmap(NULL, sizeof(*reader), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    ASSERT_TRUE(lookDrawer_start(draw_with_another));
    const LookJob job = job_of(1, 1, false);
    lookDrawer_send(&job);
    for (int i = 0; i < 500 && *reader == 0; i++)
        usleep(2000);
    ASSERT_TRUE(*reader > 0);
    lookDrawer_end(0);
    // killed; whoever adopts it may take a moment to collect it
    char path[32], state = 'Z';
    for (int i = 0; i < 100; i++) {
        snprintf(path, sizeof(path), "/proc/%d/stat", (int)*reader);
        FILE *fp = fopen(path, "r");
        if (fp == NULL || fscanf(fp, "%*d %*s %c", &state) != 1)
            state = 'Z';
        if (fp != NULL)
            fclose(fp);
        if (state == 'Z')
            break;
        usleep(2000);
    }
    ASSERT_EQ(state, 'Z');
    munmap(reader, sizeof(*reader));
}

int main(void)
{
    printf("\n=== look_drawer.h Unit Tests ===\n\n");
    RUN_TEST(a_picture_comes_back_whole);
    RUN_TEST(one_drawn_ahead_is_left_for_another);
    RUN_TEST(it_stops_and_tweaks_goes_on);
    RUN_TEST(a_fault_leaves_the_screen_to_tweaks);
    RUN_TEST(leaving_does_not_wait_for_a_drawing);
    RUN_TEST(leaving_ends_what_it_had_started);
    TEST_REPORT();
    return test_failures;
}
