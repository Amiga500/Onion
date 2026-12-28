/**
 * Tweaks > Network > Folder sync: what its page says (syncthing_page.h).
 */
#include "../src/tweaks/syncthing_page.h"

#include "onion_test.h"
#include <stdlib.h>
#include <unistd.h>

TEST(status)
{
    ASSERT_STREQ(syncthing_statusText("running", true, true, true), "running");
    ASSERT_STREQ(syncthing_statusText("running", true, true, false), "stopped");
    ASSERT_STREQ(syncthing_statusText("running", false, true, true), "off");
    ASSERT_STREQ(syncthing_statusText("", true, false, false), "waiting for the Wi-Fi");
    ASSERT_STREQ(syncthing_statusText("", true, true, false), "starting...");
    ASSERT_STREQ(syncthing_statusText("starting", true, true, true), "starting...");
    ASSERT_STREQ(syncthing_statusText("failed", true, true, false), "could not start");
    ASSERT_STREQ(syncthing_statusText("new_settings", true, true, true), "add your folders again");
}

/* Every word syncthing.sh can leave has a text of its own. */
TEST(every_state_of_the_script)
{
    FILE *fp = fopen("../static/build/.tmp_update/script/network/syncthing.sh", "r");
    ASSERT_TRUE(fp != NULL);
    char line[512], word[32];
    int found = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *at = strstr(line, "st_set_state ");
        if (at == NULL || sscanf(at, "st_set_state %31[a-z_]", word) != 1)
            continue;
        found++;
        if (strcmp(word, "starting") != 0)
            ASSERT_TRUE(strcmp(syncthing_statusText(word, true, true, true), "starting...") != 0);
    }
    fclose(fp);
    ASSERT_TRUE(found >= 8);
}

TEST(address)
{
    char out[64];
    syncthing_addressText(out, sizeof(out), "IP address: 192.168.100.200 (wlan0)");
    ASSERT_STREQ(out, "http://192.168.100.200:8384");
    syncthing_addressText(out, sizeof(out), "IP address: 0.0.0.0 (wlan0)");
    ASSERT_STREQ(out, "no address yet");
    syncthing_addressText(out, sizeof(out), "IP address: not connected");
    ASSERT_STREQ(out, "no address yet");
    syncthing_addressText(out, sizeof(out), "");
    ASSERT_STREQ(out, "no address yet");
}

TEST(password)
{
    char out[64], line[32];
    syncthing_passwordText(out, sizeof(out), "", false);
    ASSERT_STREQ(out, "made at the first start");
    syncthing_passwordText(out, sizeof(out), "", true);
    ASSERT_STREQ(out, "the one you set");
    char path[] = "/tmp/st_pageXXXXXX";
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0 && write(fd, "3fa907c2\n", 9) == 9);
    close(fd);
    syncthing_readLine(path, line, sizeof(line));
    unlink(path);
    syncthing_passwordText(out, sizeof(out), line, true);
    ASSERT_STREQ(out, "3fa907c2");
    syncthing_readLine(path, line, sizeof(line));
    ASSERT_STREQ(line, "");
}

int main(void)
{
    printf("\n=== Tweaks: Syncthing page ===\n\n");
    RUN_TEST(status);
    RUN_TEST(every_state_of_the_script);
    RUN_TEST(address);
    RUN_TEST(password);
    TEST_REPORT();
}
