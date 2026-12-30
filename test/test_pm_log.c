/**
 * @file test_pm_log.c
 * @brief Package Manager: its steps in install.log during an update
 *
 * pm_logTo (src/packageManager/pm_log.h) writes one line with the seconds
 * since power-on, at once, so an update that hangs in Package Manager and is
 * ended by pulling the battery still shows where it was (POGMAN, 4.6.0).
 * apply.h and packageManager.c must write them with --auto_update only.
 *
 * Build and run: make -f Makefile.unit test_pm_log
 */
#include "onion_test.h"
#include <fcntl.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/packageManager/pm_log.h"

static char *read_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = malloc(n + 1);
    size_t got = fread(s, 1, n, f);
    s[got] = '\0';
    fclose(f);
    return s;
}

static char log_path[] = "/tmp/test_pm_log_XXXXXX";
static char uptime_path[] = "/tmp/test_pm_uptime_XXXXXX";

static int open_log(void)
{
    int fd = mkstemp(log_path);
    return fd;
}

TEST(a_line_with_the_seconds_since_power_on)
{
    int ufd = mkstemp(uptime_path);
    ASSERT_TRUE(ufd >= 0);
    ASSERT_EQ(write(ufd, "123.45 456.78\n", 14), 14);
    close(ufd);
    int fd = open_log();
    ASSERT_TRUE(fd >= 0);
    pm_logTo(fd, uptime_path, "%s: copying", "Search");
    pm_logTo(fd, uptime_path, "end");
    close(fd);
    char *text = read_all(log_path);
    ASSERT_STREQ(text, "[123.45] packageManager: Search: copying\n"
                       "[123.45] packageManager: end\n");
    free(text);
    unlink(log_path);
    unlink(uptime_path);
    strcpy(log_path, "/tmp/test_pm_log_XXXXXX");
    strcpy(uptime_path, "/tmp/test_pm_uptime_XXXXXX");
}

TEST(no_uptime_the_line_all_the_same)
{
    int fd = open_log();
    ASSERT_TRUE(fd >= 0);
    pm_logTo(fd, "/nonexistent/uptime", "start");
    close(fd);
    char *text = read_all(log_path);
    ASSERT_STREQ(text, "[] packageManager: start\n");
    free(text);
    unlink(log_path);
    strcpy(log_path, "/tmp/test_pm_log_XXXXXX");
}

TEST(a_long_line_is_cut_and_still_ends_the_line)
{
    char name[1000];
    memset(name, 'x', sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    int fd = open_log();
    ASSERT_TRUE(fd >= 0);
    pm_logTo(fd, "/nonexistent/uptime", "%s: copying", name);
    pm_logTo(fd, "/nonexistent/uptime", "end");
    close(fd);
    char *text = read_all(log_path);
    char *newline = strchr(text, '\n');
    ASSERT_TRUE(newline != NULL);
    ASSERT_EQ((int)(newline - text), 510);
    ASSERT_STREQ(newline + 1, "[] packageManager: end\n");
    free(text);
    unlink(log_path);
    strcpy(log_path, "/tmp/test_pm_log_XXXXXX");
}

TEST(exit_codes_as_a_shell_shows_them)
{
    ASSERT_EQ(pm_exitCode(system("exit 0")), 0);
    ASSERT_EQ(pm_exitCode(system("exit 3")), 3);
    ASSERT_EQ(pm_exitCode(system("kill -9 $$")), 137);
    ASSERT_EQ(pm_exitCode(-1), -1);
}

/* Only with --auto_update, around every step */
TEST(apply_logs_each_package_on_update)
{
    char *src = read_all("../src/packageManager/apply.h");
    ASSERT_TRUE(src != NULL);
    char *start = strstr(src, "pm_log(\"applying the changes\")");
    char *copying = strstr(src, "pm_log(\"%s: copying\", package->name)");
    char *copy = strstr(src, "int copied = process_run_wait(copy);");
    char *inst = strstr(src, "int installed = callPackageInstaller(data_path, package->name, true);");
    char *done = strstr(src, "pm_log(\"%s: copied (%d), its install.sh (%d)\"");
    char *removing = strstr(src, "pm_log(\"%s: removing\", package->name)");
    char *applied = strstr(src, "pm_log(\"changes applied\")");
    ASSERT_TRUE(start && copying && copy && inst && done && removing && applied);
    ASSERT_TRUE(start < copying && copying < copy && copy < inst && inst < done);
    ASSERT_TRUE(done < removing && removing < applied);
    // every call behind "if (auto_update)"
    int calls = 0;
    for (char *p = strstr(src, "pm_log("); p; p = strstr(p + 1, "pm_log(")) {
        calls++;
        char *line = p;
        while (line > src && line[-1] != '\n')
            line--;
        char *prev = line - 1;
        while (prev > src && prev[-1] != '\n')
            prev--;
        ASSERT_TRUE(strncmp(strstr(prev, "if"), "if (auto_update)", 16) == 0);
    }
    ASSERT_EQ(calls, 6);
    free(src);

    src = read_all("../src/packageManager/packageManager.c");
    ASSERT_TRUE(src != NULL);
    char *begin = strstr(src, "pm_log(\"start\")");
    char *init = strstr(src, "initResources();");
    char *ready = strstr(src, "pm_log(\"screen ready\")");
    char *read = strstr(src, "pm_log(\"packages read\")");
    char *end = strstr(src, "pm_log(\"end\")");
    ASSERT_TRUE(begin && init && ready && read && end);
    ASSERT_TRUE(begin < init && init < ready && ready < read && read < end);
    free(src);
}

int main(void)
{
    RUN_TEST(a_line_with_the_seconds_since_power_on);
    RUN_TEST(no_uptime_the_line_all_the_same);
    RUN_TEST(a_long_line_is_cut_and_still_ends_the_line);
    RUN_TEST(exit_codes_as_a_shell_shows_them);
    RUN_TEST(apply_logs_each_package_on_update);
    TEST_REPORT();
    return test_failures;
}
