/**
 * @file test_gs_overlay_init.c
 * @brief Unit tests for overlay_init(): the state folder of the running game
 *
 * Build and run: make -f Makefile.unit test_gs_overlay_init
 */

#include "onion_test.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "../src/gameSwitcher/gs_content_match.h"
#include "../src/gameSwitcher/gs_ra_files.h"
#define STATES_DIR "/states"
#include "utils/retroarch_cmd.h"

/* ---- stand-ins ---- */

typedef struct {
    char rom_name[512];
    char core_name[512];
    bool is_running;
} Game_s;

static Game_s game_list[1];
static struct { bool is_overlay; } appState = {true};
static pid_t overlay_retroarch_pid;
static pthread_mutex_t autosave_status_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_t autosave_thread_pt;
static bool autosave_thread_started, autosave_done;
#define OVERLAY_STATUS_TIMEOUT_MS 2000

static pid_t process_searchpid(const char *name) { (void)name; return 1; }
static bool _overlayRetroArchAlive(void *ctx) { (void)ctx; return true; }
static void _playActivityStopAllStart(void) {}
static void setFbAsFirstRomScreen(void) {}
static void _snapshotRomScreen(Game_s *game) { (void)game; }
static char core_name_at_autosave[512];
static void *_autosaveFirstThread(void *arg)
{
    strcpy(core_name_at_autosave, game_list[0].core_name);
    return arg;
}
static void msleep(int ms) { usleep(ms * 1000); }

#ifdef GS_OVERLAY_INIT /* not given to the dependency listing (-MM) */
#include GS_OVERLAY_INIT
#endif

/* ---- a fake RetroArch on localhost ---- */

static const char *status_reply, *path_reply;
static int ra_fd = -1;

static void *_fake_retroarch(void *arg)
{
    char buf[64];
    struct sockaddr_in from;
    socklen_t from_len = sizeof(from);
    ssize_t n;
    while ((n = recvfrom(ra_fd, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &from_len)) > 0) {
        buf[n] = '\0';
        const char *reply = strcmp(buf, "VERSION") == 0              ? "1.22.2"
                            : strcmp(buf, "GET_STATUS") == 0         ? status_reply
                            : strcmp(buf, "GET_PATH savestate") == 0 ? path_reply
                                                                     : NULL;
        if (strcmp(buf, "STOP") == 0)
            break;
        if (reply != NULL)
            sendto(ra_fd, reply, strlen(reply), 0, (struct sockaddr *)&from, from_len);
    }
    return arg;
}

static void _open_overlay(const char *info_core_name)
{
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t len = sizeof(addr);
    pthread_t ra;

    memset(game_list, 0, sizeof(game_list));
    strcpy(game_list[0].rom_name, "Mario");
    strcpy(game_list[0].core_name, info_core_name);

    ra_fd = socket(AF_INET, SOCK_DGRAM, 0);
    bind(ra_fd, (struct sockaddr *)&addr, sizeof(addr));
    getsockname(ra_fd, (struct sockaddr *)&addr, &len);
    retroarch_cmd_udp_port = ntohs(addr.sin_port);
    pthread_create(&ra, NULL, _fake_retroarch, NULL);

    bool opened = overlay_init();
    if (autosave_thread_started)
        pthread_join(autosave_thread_pt, NULL);
    autosave_thread_started = false;

    retroarch_cmd("STOP");
    pthread_join(ra, NULL);
    close(ra_fd);
    ASSERT_TRUE(opened);
}

TEST(retroarchs_folder_replaces_the_info_name) {
    status_reply = "GET_STATUS PAUSED super_nes,Mario,crc32=0\n";
    path_reply = "GET_PATH savestate " STATES_DIR "/Supafaust/Mario.state";
    _open_overlay("Beetle Supafaust");
    ASSERT_STREQ(game_list[0].core_name, "Supafaust");
    ASSERT_STREQ(core_name_at_autosave, "Supafaust");
}

TEST(no_answer_keeps_the_name) {
    status_reply = "GET_STATUS PAUSED super_nes,Mario,crc32=0\n";
    path_reply = NULL;
    _open_overlay("Snes9x");
    ASSERT_TRUE(game_list[0].is_running);
    ASSERT_STREQ(game_list[0].core_name, "Snes9x");
}

TEST(answer_about_another_path_keeps_the_name) {
    status_reply = "GET_STATUS PAUSED super_nes,Mario,crc32=0\n";
    path_reply = "GET_PATH recording " STATES_DIR "/Supafaust/Mario.state";
    _open_overlay("Snes9x");
    ASSERT_STREQ(game_list[0].core_name, "Snes9x");
}

TEST(path_that_is_not_a_file_in_a_core_folder_keeps_the_name) {
    char folder_too_long[600];
    snprintf(folder_too_long, sizeof(folder_too_long), "GET_PATH savestate " STATES_DIR "/%0256d/Mario.state", 0);
    const char *replies[] = {"GET_PATH savestate " STATES_DIR "/Mario.state",
                             "GET_PATH savestate " STATES_DIR "/SFC/Supafaust/Mario.state",
                             "GET_PATH savestate " STATES_DIR "-old/Supafaust/Mario.state",
                             "GET_PATH savestate " STATES_DIR "//Mario.state",
                             "GET_PATH savestate ", "", folder_too_long};
    status_reply = "GET_STATUS PAUSED super_nes,Mario,crc32=0\n";
    for (size_t i = 0; i < sizeof(replies) / sizeof(*replies); i++) {
        path_reply = replies[i];
        _open_overlay("Snes9x");
        ASSERT_STREQ(game_list[0].core_name, "Snes9x");
    }
}

TEST(longest_folder_name_and_cut_off_file_name) {
    char reply[3000], folder[256];
    snprintf(folder, sizeof(folder), "%0255d", 0);
    snprintf(reply, sizeof(reply), "GET_PATH savestate " STATES_DIR "/%s/%02000d.state", folder, 0);
    status_reply = "GET_STATUS PAUSED super_nes,Mario,crc32=0\n";
    path_reply = reply;
    _open_overlay("Snes9x");
    ASSERT_STREQ(game_list[0].core_name, folder);
}

TEST(another_game_running_keeps_the_name) {
    status_reply = "GET_STATUS PAUSED game_boy,Tetris,crc32=0\n";
    path_reply = "GET_PATH savestate " STATES_DIR "/Gambatte/Tetris.state";
    _open_overlay("Snes9x");
    ASSERT_FALSE(game_list[0].is_running);
    ASSERT_STREQ(game_list[0].core_name, "Snes9x");
}

int main(void)
{
    printf("\n=== gs_overlay.h overlay_init Unit Tests ===\n\n");
    RUN_TEST(retroarchs_folder_replaces_the_info_name);
    RUN_TEST(no_answer_keeps_the_name);
    RUN_TEST(answer_about_another_path_keeps_the_name);
    RUN_TEST(path_that_is_not_a_file_in_a_core_folder_keeps_the_name);
    RUN_TEST(longest_folder_name_and_cut_off_file_name);
    RUN_TEST(another_game_running_keeps_the_name);

    TEST_REPORT();
    return test_failures;
}
