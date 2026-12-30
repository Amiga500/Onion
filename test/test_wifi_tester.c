/* Wi-Fi Tester (robcodedev): what the buttons do while the checks and the
 * speed test run in their own process, the texts of iw, wpa_cli and ping, the
 * settings, and a real download from a server on this machine. The two jobs
 * are replaced here by ones the test drives, so no command is run and no
 * network is touched. */
#undef _GNU_SOURCE
#include "../src/wifiTester/app.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/resource.h>

#define refresh real_refresh
#include "../src/wifiTester/network.c"
#undef refresh
#define download real_download
#include "../src/wifiTester/download.c"
#undef download
#include "../src/wifiTester/files.c"

#undef swapab_on
#define main wifitester_main
#include "../src/wifiTester/main.c"
#undef main
#include "onion_test.h"

#if defined(__has_include)
#if __has_include(<curl/curl.h>)
#include <curl/curl.h>
#define HAVE_CURL_H
#endif
#endif

uint32_t canvas_px[640 * 480];
bool screen_init(void) { return true; }
void draw(const App *a) { (void)a; }
bool battery_again(void) { return false; }
void present(void) {}
void screen_close(void) {}

/* The checks: the address at once, then "Pinging" until they are stopped. */
static bool checks_without_address, checks_end;
void refresh(Report *r)
{
    put(r->phase, "Scanning");
    if (!checks_without_address)
        put(r->f[IP], "127.0.0.1");
    put(r->f[STATE], checks_without_address ? "DISCONNECTED" : "COMPLETED");
    send_report(r);
    if (checks_end || checks_without_address)
        return;
    pause();
}
/* The test: two points, then the end, or waits to be stopped. */
static bool test_ends = true, test_fails;
void download(Report *r, const Server *s, int mb)
{
    (void)s;
    r->meter.points[0].seconds = 0.2f;
    r->meter.points[0].mbps = 8;
    r->meter.points[1].seconds = 0.4f;
    r->meter.points[1].mbps = 12;
    r->meter.used = 2;
    r->meter.bytes = mb * 500000;
    r->meter.average = 10;
    r->meter.peak = 12;
    if (test_fails)
        put(r->error, "Failed to connect");
    send_report(r);
    while (!test_ends && !stop_download)
        usleep(1000);
}

static App app;
static bool key(int code, int value)
{
    return event(&app, (struct input_event){.type = EV_KEY, .code = code, .value = value});
}
static void press(int code)
{
    key(code, 1);
    key(code, 0);
}
static void fresh(void)
{
    cancel_job();
    testing = false;
    quit = 0;
    memset(&app, 0, sizeof app);
    app.nservers = 2;
    put(app.servers[0].name, "One");
    put(app.servers[1].name, "Two");
    app.mb = 10;
    checks_without_address = checks_end = false;
    test_ends = true;
    test_fails = false;
}

TEST(starts_without_waiting_for_the_checks)
{
    fresh();
    begin(&app, false);
    press(KEY_SPACE); /* the address is not known yet */
    ASSERT_TRUE(app.queued);
    ASSERT_EQ(app.page, SPEED);
    receive(&app); /* the first report of the checks: scan and pings not done */
    ASSERT_TRUE(!app.queued);
    ASSERT_TRUE(testing);
    ASSERT_STREQ(app.r.phase, "Downloading");
    ASSERT_TRUE(app.unfinished);
}

TEST(address_known_starts_at_once)
{
    fresh();
    begin(&app, false);
    receive(&app);
    ASSERT_TRUE(!testing);
    press(KEY_SPACE);
    ASSERT_TRUE(testing);
    ASSERT_TRUE(!app.queued);
}

TEST(graph_stays_after_the_test)
{
    fresh();
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    receive(&app); /* the points */
    receive(&app); /* the end */
    ASSERT_TRUE(!worker);
    ASSERT_STREQ(app.r.phase, "");
    ASSERT_EQ(app.page, SPEED);
    ASSERT_EQ(app.r.meter.used, 2);
    /* also after a look at another tab, and new checks */
    press(KEY_T);
    press(KEY_LEFTSHIFT);
    receive(&app);
    press(KEY_E);
    ASSERT_EQ(app.page, SPEED);
    ASSERT_EQ(app.r.meter.used, 2);
}

TEST(interrupted_checks_start_again)
{
    fresh();
    begin(&app, false);
    receive(&app);
    press(KEY_SPACE);
    receive(&app);
    receive(&app); /* the test ends */
    ASSERT_TRUE(worker > 0);
    ASSERT_TRUE(!testing);
    ASSERT_TRUE(!app.unfinished);
    ASSERT_EQ(app.page, SPEED);
    ASSERT_EQ(app.r.meter.used, 2);
}

TEST(finished_checks_do_not_start_again)
{
    fresh();
    checks_end = true;
    begin(&app, false);
    receive(&app);
    receive(&app);
    press(KEY_SPACE);
    receive(&app);
    receive(&app);
    ASSERT_TRUE(!worker);
}

TEST(no_connection_says_so)
{
    fresh();
    checks_without_address = true;
    begin(&app, false);
    press(KEY_SPACE);
    receive(&app);
    ASSERT_TRUE(app.queued);
    receive(&app); /* the checks end without an address */
    ASSERT_TRUE(!app.queued);
    ASSERT_TRUE(!worker);
    ASSERT_TRUE(strstr(app.note, "No Wi-Fi connection") != NULL);
}

TEST(b_stops_goes_back_and_exits)
{
    fresh();
    test_ends = false;
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    receive(&app);
    press(KEY_T); /* another tab during the test */
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(!worker);
    ASSERT_TRUE(!quit);
    ASSERT_EQ(app.page, SPEED); /* the graph of the part done */
    ASSERT_EQ(app.r.meter.used, 2);
    press(KEY_LEFTCTRL);
    ASSERT_EQ(app.page, OVERVIEW);
    ASSERT_TRUE(!quit);
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(quit);
}

TEST(swapped_a_and_b)
{
    fresh();
    swapab_state = 1;
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(testing);
    swapab_state = 0;
}

TEST(server_and_size_on_the_speed_tab)
{
    fresh();
    press(KEY_RIGHT); /* only there */
    press(KEY_DOWN);
    ASSERT_EQ(app.mb, 10);
    ASSERT_EQ(app.server, 0);
    press(KEY_T);
    press(KEY_RIGHT);
    press(KEY_DOWN);
    ASSERT_EQ(app.mb, 25);
    ASSERT_EQ(app.server, 1);
    static App saved;
    memset(&saved, 0, sizeof saved);
    FILE *f = fopen("servers.json", "w");
    fputs("[{\"name\":\"One\",\"url\":\"https://a/{bytes}\"},"
          "{\"name\":\"Not safe\",\"url\":\"http://b\"},{\"name\":\"Two\",\"url\":\"https://c\"}]",
          f);
    fclose(f);
    load_settings(&saved);
    ASSERT_EQ(saved.nservers, 2);
    ASSERT_EQ(saved.server, 1);
    ASSERT_EQ(saved.mb, 25);
    /* not while a test runs: it would not be the one tested */
    test_ends = false;
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    press(KEY_RIGHT);
    press(KEY_DOWN);
    ASSERT_EQ(app.mb, 25);
    ASSERT_EQ(app.server, 1);
}

TEST(damaged_settings)
{
    static App a;
    const char *bad[] = {"", "{", "[]", "{\"Server\":99,\"MB\":7}", "{\"Server\":\"x\",\"MB\":null}"};
    for (int i = 0; i < COUNT(bad); i++) {
        FILE *f = fopen("settings.json", "w");
        fputs(bad[i], f);
        fclose(f);
        f = fopen("servers.json", "w");
        fputs(bad[i], f);
        fclose(f);
        memset(&a, 0, sizeof a);
        load_settings(&a);
        ASSERT_EQ(a.nservers, 1);
        ASSERT_STREQ(a.servers[0].name, "Cloudflare");
        ASSERT_EQ(a.server, 0);
        ASSERT_EQ(a.mb, 10);
        ASSERT_TRUE(i > 1 || a.note[0]); /* said, not silent */
    }
}

TEST(only_real_changes_are_drawn)
{
    fresh();
    ASSERT_TRUE(!event(&app, (struct input_event){.type = EV_SYN}));
    ASSERT_TRUE(key(KEY_T, 1));
    ASSERT_TRUE(!key(KEY_T, 0));
    ASSERT_TRUE(!key(KEY_VOLUMEUP, 1));
}

TEST(network_names)
{
    char plain[] = "Cafe", accent[] = "Caff\\xc3\\xa8", zeros[] = "\\x00\\x00", slash[] = "a\\\\b", cut[] = "a\\x4";
    decode_ssid(plain);
    decode_ssid(accent);
    decode_ssid(zeros);
    decode_ssid(slash);
    decode_ssid(cut);
    ASSERT_STREQ(plain, "Cafe");
    ASSERT_STREQ(accent, "Caff\xc3\xa8");
    ASSERT_STREQ(zeros, "");
    ASSERT_STREQ(slash, "a\\b");
    ASSERT_STREQ(cut, "a\\x4");
}

TEST(names_that_are_not_text)
{
    char latin[] = "Caff\\xe8", cut[] = "a\\xc3", mixed[] = "\\xe2\\x82x\\xf0\\x9f\\x98\\x80";
    char overlong[] = "\\xc0\\xaf\\xe0\\x80\\xaf", pair[] = "\\xed\\xa0\\x80", lines[] = "a\\nb\\tc\\ed\\x07e";
    decode_ssid(latin);
    decode_ssid(cut);
    decode_ssid(mixed);
    decode_ssid(overlong);
    decode_ssid(pair);
    decode_ssid(lines);
    ASSERT_STREQ(latin, "Caff?");
    ASSERT_STREQ(cut, "a?");
    ASSERT_STREQ(mixed, "??x\xf0\x9f\x98\x80");
    ASSERT_STREQ(overlong, "?????");
    ASSERT_STREQ(pair, "???");
    ASSERT_STREQ(lines, "a b c d e");
}

/* X while a test waits for the address: the test is not lost. */
TEST(x_keeps_a_waiting_test)
{
    fresh();
    begin(&app, false);
    press(KEY_SPACE);
    ASSERT_TRUE(app.queued);
    press(KEY_LEFTSHIFT);
    ASSERT_TRUE(app.queued);
    receive(&app);
    ASSERT_TRUE(testing);
}

/* B just after the last report was sent, before it was read. */
TEST(b_at_the_end_keeps_the_result)
{
    fresh();
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    usleep(100000);
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(strcmp(app.r.speed, "Canceled") != 0);
    ASSERT_TRUE(!worker);
    /* and one that is still running is cancelled */
    test_ends = false;
    press(KEY_SPACE);
    usleep(50000);
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(!worker);
}

/* The address may have changed: the checks read it again. */
TEST(checks_start_again_after_an_error)
{
    fresh();
    test_fails = true;
    put(app.r.f[IP], "10.0.0.9");
    press(KEY_SPACE);
    for (int i = 0; i < 9 && testing; i++)
        receive(&app);
    ASSERT_TRUE(worker && !testing);
    ASSERT_STREQ(app.r.error, "Failed to connect");
    receive(&app);
    ASSERT_STREQ(app.r.f[IP], "127.0.0.1");
    ASSERT_STREQ(app.r.error, "Failed to connect");
}

/* B pressed as STOP when the test had just ended does not leave the app. */
TEST(b_just_after_the_end_does_not_exit)
{
    fresh();
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    press(KEY_T);
    press(KEY_T);
    press(KEY_T);
    ASSERT_EQ(app.page, OVERVIEW);
    for (int i = 0; i < 9 && testing && worker; i++)
        receive(&app);
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(!quit);
    app.ended -= 600;
    press(KEY_LEFTCTRL);
    ASSERT_TRUE(quit);
}

/* The console slept during a test: no burst, no lost time. */
TEST(a_pause_is_not_measured)
{
    static Report r;
    int keep = sock;
    sock = -1;
    Transfer t = {.r = &r, .limit = 50000000};
    for (int n = 1; n <= 10; n++) {
        t.received += 200000;
        sample(&t, 200 * n);
    }
    double peak = r.meter.peak;
    t.received += 2000000;
    sample(&t, 10000);
    t.received += 200000;
    sample(&t, 10200);
    ASSERT_TRUE(r.meter.peak <= peak * 1.01);
    ASSERT_TRUE(r.meter.elapsed < 2.5);
    sock = keep;
}

/* No file descriptor left: no worker, the reason on the screen. */
TEST(a_test_that_cannot_start)
{
    fresh();
    put(app.r.f[IP], "127.0.0.1");
    struct rlimit all, none;
    getrlimit(RLIMIT_NOFILE, &all);
    none = all;
    none.rlim_cur = 3;
    setrlimit(RLIMIT_NOFILE, &none);
    press(KEY_SPACE);
    setrlimit(RLIMIT_NOFILE, &all);
    ASSERT_TRUE(!worker);
    ASSERT_STREQ(app.r.phase, "");
    ASSERT_STREQ(app.note, "Could not start worker");
    ASSERT_STREQ(app.r.error, "Could not start worker");
}

/* A key that does nothing still takes the message off the footer. */
TEST(any_key_clears_the_message)
{
    fresh();
    put(app.note, "Saved");
    ASSERT_TRUE(key(KEY_VOLUMEUP, 1));
    ASSERT_STREQ(app.note, "");
}

TEST(all_the_reports_before_drawing)
{
    fresh();
    put(app.r.f[IP], "127.0.0.1");
    press(KEY_SPACE);
    usleep(100000);
    receive_all(&app); /* the points and the end */
    ASSERT_TRUE(!worker);
    ASSERT_EQ(app.r.meter.used, 2);
}

TEST(scan_ping_and_route)
{
    static Report r;
    route(&r, "wlan0 00000000 0101A8C0 0003 0 0 10 00000000");
    ASSERT_STREQ(r.f[GATEWAY], "192.168.1.1");
    parse_ping(r.f[LOCAL], "5 packets transmitted, 5 packets received, 0% packet "
                           "loss\nround-trip min/avg/max = 0.1/2.5/6.0 ms");
    ASSERT_STREQ(r.f[LOCAL], "2.50 ms    0% loss");
    parse_ping(r.f[REMOTE], "100% packet loss");
    ASSERT_STREQ(r.f[REMOTE], "No replies    100% loss");
    char iw[] = "BSS 00:11:22:33:44:55(on wlan0)\n\tfreq: 2437\n\tsignal: -47.00 "
                "dBm\n\tSSID: Caff\\xc3\\xa8\n\tRSN:\n";
    parse_scan(&r, iw);
    char wpa[] = "01:23:45:67:89:ab\t2412\t-76\t[ESS]\t\\x00\\x00\nab:cd:ef:12:34:"
                 "56\t2462\t-68\t[WPA2-PSK-CCMP][ESS]\tOffice";
    parse_scan(&r, wpa);
    ASSERT_EQ(r.count, 3);
    ASSERT_STREQ(r.aps[0].name, "Caff\xc3\xa8");
    ASSERT_EQ(channel(r.aps[0].freq), 6);
    ASSERT_STREQ(r.aps[1].security, "WPA2");
    ASSERT_STREQ(r.aps[2].name, "(hidden)");
}

/* The first report came with the Wi-Fi on, then it was gone: "Connected" */
TEST(a_lost_connection_is_noticed)
{
    fresh();
    checks_end = true;
    begin(&app, false);
    receive(&app);
    receive(&app);
    ASSERT_TRUE(!worker);
    look_again(&app);
    ASSERT_TRUE(!worker); /* as it was */
    put(app.link, "1 10.0.0.9");
    look_again(&app);
    ASSERT_TRUE(worker > 0 && !testing);
    look_again(&app); /* already looking */
    receive(&app);
    receive(&app);
    look_again(&app);
    ASSERT_TRUE(!worker); /* once, not every half minute */
}

/* The signal while walking around, without the whole check each time */
TEST(the_signal_follows_the_console)
{
    static const char *const table =
        "Inter-| sta-|   Quality        |   Discarded packets               | Missed | WE\n"
        " face | tus | link level noise |  nwid  crypt   frag  retry   misc | beacon | 22\n"
        " wlan0: 0000  100.  -51.  -256.       0      0      0      0      0        0\n"
        " wlan1: 0000    0.  -256.  -256.       0      0      0      0      0        0\n";
    ASSERT_EQ(signal_of(table), -51);
    ASSERT_EQ(signal_of(strstr(table, " wlan1")), 0);
    ASSERT_EQ(signal_of(" wlan0: 0000    0.  -256.  -256."), 0);
    fresh();
    put(app.r.f[BSSID], "01:23:45:67:89:ab");
    put(app.r.f[SIGNAL], "-60 dBm");
    app.page = OVERVIEW;
    ASSERT_TRUE(walking(&app));
    ASSERT_TRUE(follow_signal(&app, -51));
    ASSERT_STREQ(app.r.f[SIGNAL], "-51 dBm");
    ASSERT_TRUE(!follow_signal(&app, -51)); /* nothing to draw */
    ASSERT_TRUE(!follow_signal(&app, 0));   /* gone: the last one stays */
    app.page = NEARBY;
    ASSERT_TRUE(!walking(&app));
}

/* Wi-Fi on without a network: "Turn Wi-Fi on" */
TEST(no_connection_and_what_to_do)
{
    static Report r;
    const char *advice = NULL;
    put(r.f[STATE], "DISCONNECTED");
    ASSERT_STREQ(no_link(&r, &advice), "Not connected to a network");
    ASSERT_STREQ(advice, "Choose one in Settings, then press X.");
    put(r.f[STATE], "Wi-Fi is off");
    ASSERT_STREQ(no_link(&r, &advice), "Wi-Fi is off");
    ASSERT_STREQ(advice, "Turn Wi-Fi on in Settings, then press X.");
    put(r.f[STATE], "4WAY_HANDSHAKE");
    ASSERT_STREQ(no_link(&r, &advice), "Still connecting");
    put(r.f[STATE], "COMPLETED");
    ASSERT_TRUE(!no_link(&r, &advice));
    put(r.f[STATE], "DISCONNECTED");
    put(r.f[BSSID], "00:11:22:33:44:55"); /* iw knows better */
    ASSERT_TRUE(!no_link(&r, &advice));
}

/* It said only WPA3: an older device can join it too */
TEST(a_network_for_wpa2_and_wpa3)
{
    static Report r;
    char iw[] = "BSS 00:11:22:33:44:55(on wlan0)\n\tsignal: -40.00 dBm\n\tSSID: Both\n\tRSN:\t * Version: 1\n\t\t * Authentication suites: PSK SAE\n"
                "BSS 00:11:22:33:44:56(on wlan0)\n\tsignal: -50.00 dBm\n\tSSID: New\n\tRSN:\t * Version: 1\n\t\t * Authentication suites: SAE\n";
    parse_scan(&r, iw);
    char wpa[] = "01:23:45:67:89:ab\t2412\t-60\t[WPA2-PSK+SAE-CCMP][ESS]\tBoth too\nab:cd:ef:12:34:56\t2462\t-70\t[WPA2-SAE-CCMP][ESS]\tNew too";
    parse_scan(&r, wpa);
    ASSERT_EQ(r.count, 4);
    ASSERT_STREQ(r.aps[0].security, "WPA2/WPA3");
    ASSERT_STREQ(r.aps[1].security, "WPA3/SAE");
    ASSERT_STREQ(r.aps[2].security, "WPA2/WPA3");
    ASSERT_STREQ(r.aps[3].security, "WPA3/SAE");
}

TEST(points_for_a_whole_test)
{
    static Report r;
    Transfer t = {.r = &r, .received = 500000};
    r.tested_mb = 10;
    int keep = sock;
    sock = -1; /* no one to tell */
    for (int n = 1; n <= 600; n++)
        sample(&t, 200 * n);
    ASSERT_EQ(r.meter.used, 600); /* 120 s, the longest: from its start */
    ASSERT_TRUE(r.meter.points[0].seconds < 0.3f);
    for (int n = 601; n <= 700; n++)
        sample(&t, 200 * n);
    ASSERT_EQ(r.meter.used, MAX_POINTS);
    sock = keep;
}

/* One answer of `size` bytes on a free port; the server ignores ranges. */
static int serve_wait; /* seconds before the answer */
static int serve(const char *head, int size, int *port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t len = sizeof at;
    if (s < 0 || bind(s, (struct sockaddr *)&at, sizeof at) || listen(s, 1) ||
        getsockname(s, (struct sockaddr *)&at, &len))
        return -1;
    *port = ntohs(at.sin_port);
    int pid = fork();
    if (!pid) {
        static char block[65536];
        signal(SIGPIPE, SIG_DFL);
        int c = accept(s, NULL, NULL);
        if (read(c, block, sizeof block) < 0)
            _exit(1);
        sleep(serve_wait);
        memset(block, 0, sizeof block);
        char h[256];
        int n = snprintf(h, sizeof h, "%sContent-Length: %d\r\n\r\n", head, size);
        if (write(c, h, n) != n)
            _exit(1);
        while (size > 0) {
            n = write(c, block, size < (int)sizeof block ? size : (int)sizeof block);
            if (n <= 0)
                break;
            size -= n;
        }
        close(c);
        _exit(0);
    }
    close(s);
    return pid;
}

TEST(real_download)
{
    void *lib = dlopen("libcurl.so.4", RTLD_NOW);
    if (!lib) {
        printf("    (no libcurl.so.4 here: skipped)\n");
        return;
    }
    static Report r;
    Server s = {"Local", ""};
    int port = 0, keep = sock;
    sock = -1;
    unsetenv("http_proxy");
    /* a larger file than asked: stopped at 2 MB */
    int pid = serve("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n", 5000000, &port);
    fmt(s.url, "http://127.0.0.1:%d/f", port);
    put(r.f[IP], "127.0.0.1");
    real_download(&r, &s, 2);
    waitpid(pid, NULL, 0);
    ASSERT_STREQ(r.error, "");
    ASSERT_EQ((int)r.meter.bytes, 2000000);
    ASSERT_TRUE(strstr(r.speed, "2 MB in") != NULL);
    ASSERT_TRUE(r.meter.average > 0 && r.meter.peak >= r.meter.average);
    /* the wait for the first data is not in the measure */
    serve_wait = 1;
    pid = serve("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n", 5000000, &port);
    fmt(s.url, "http://127.0.0.1:%d/f", port);
    memset(&r.meter, 0, sizeof r.meter);
    real_download(&r, &s, 2);
    waitpid(pid, NULL, 0);
    serve_wait = 0;
    ASSERT_EQ((int)r.meter.bytes, 2000000);
    ASSERT_TRUE(r.meter.elapsed < 0.9);
    ASSERT_TRUE(r.meter.used >= 1 && r.meter.points[0].seconds == 0);
    /* a page in place of the file, and an error */
    pid = serve("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n", 300, &port);
    fmt(s.url, "http://127.0.0.1:%d/f", port);
    memset(&r.meter, 0, sizeof r.meter);
    real_download(&r, &s, 2);
    waitpid(pid, NULL, 0);
    ASSERT_STREQ(r.speed, "Unexpected text response");
    pid = serve("HTTP/1.1 404 Not Found\r\n", 10, &port);
    fmt(s.url, "http://127.0.0.1:%d/f", port);
    memset(&r.meter, 0, sizeof r.meter);
    real_download(&r, &s, 2);
    waitpid(pid, NULL, 0);
    ASSERT_STREQ(r.speed, "HTTP 404");
    ASSERT_TRUE(*r.error != 0);
    sock = keep;
}

TEST(curl_numbers)
{
#ifdef HAVE_CURL_H
    ASSERT_EQ((int)WT_OPT_WRITEDATA, (int)CURLOPT_WRITEDATA);
    ASSERT_EQ((int)WT_OPT_URL, (int)CURLOPT_URL);
    ASSERT_EQ((int)WT_OPT_RANGE, (int)CURLOPT_RANGE);
    ASSERT_EQ((int)WT_OPT_ERRORBUFFER, (int)CURLOPT_ERRORBUFFER);
    ASSERT_EQ((int)WT_OPT_XFERINFODATA, (int)CURLOPT_XFERINFODATA);
    ASSERT_EQ((int)WT_OPT_INTERFACE, (int)CURLOPT_INTERFACE);
    ASSERT_EQ((int)WT_OPT_WRITEFUNCTION, (int)CURLOPT_WRITEFUNCTION);
    ASSERT_EQ((int)WT_OPT_XFERINFOFUNCTION, (int)CURLOPT_XFERINFOFUNCTION);
    ASSERT_EQ((int)WT_OPT_TIMEOUT, (int)CURLOPT_TIMEOUT);
    ASSERT_EQ((int)WT_OPT_NOPROGRESS, (int)CURLOPT_NOPROGRESS);
    ASSERT_EQ((int)WT_OPT_FAILONERROR, (int)CURLOPT_FAILONERROR);
    ASSERT_EQ((int)WT_OPT_FOLLOWLOCATION, (int)CURLOPT_FOLLOWLOCATION);
    ASSERT_EQ((int)WT_OPT_SSL_VERIFYPEER, (int)CURLOPT_SSL_VERIFYPEER);
    ASSERT_EQ((int)WT_OPT_SSL_VERIFYHOST, (int)CURLOPT_SSL_VERIFYHOST);
    ASSERT_EQ((int)WT_OPT_CONNECTTIMEOUT, (int)CURLOPT_CONNECTTIMEOUT);
    ASSERT_EQ((int)WT_OPT_IPRESOLVE, (int)CURLOPT_IPRESOLVE);
    ASSERT_EQ((int)WT_INFO_RESPONSE_CODE, (int)CURLINFO_RESPONSE_CODE);
    ASSERT_EQ((int)WT_INFO_CONTENT_TYPE, (int)CURLINFO_CONTENT_TYPE);
    ASSERT_EQ((int)WT_IPRESOLVE_V4, (int)CURL_IPRESOLVE_V4);
    ASSERT_EQ((int)WT_ERROR_SIZE, (int)CURL_ERROR_SIZE);
    ASSERT_EQ((int)WT_E_WRITE_ERROR, (int)CURLE_WRITE_ERROR);
    ASSERT_EQ((int)WT_E_OPERATION_TIMEDOUT, (int)CURLE_OPERATION_TIMEDOUT);
#endif
    ASSERT_EQ((int)WT_E_OK, 0);
}

TEST(log_is_valid_json)
{
    fresh();
    put(app.r.f[SSID], "A \"quoted\" name\\");
    app.r.count = 2;
    put(app.r.aps[0].name, "Caff\xc3\xa8");
    put(app.r.aps[1].name, "Caff\\xe8");
    decode_ssid(app.r.aps[1].name);
    save_log(&app, "logs");
    ASSERT_TRUE(!strncmp(app.note, "Saved in logs: ", 15)); /* and where */
    char path[300], *text = calloc(1, 65536);
    fmt(path, "logs/%s", app.note + 15);
    FILE *f = fopen(path, "r");
    ASSERT_TRUE(f != NULL && fread(text, 1, 65535, f) > 0);
    fclose(f);
    cJSON *json = cJSON_Parse(text);
    ASSERT_TRUE(json != NULL);
    for (char *p = text; *p; p++) /* only the two bytes of the good name */
        ASSERT_TRUE(!(*p & 0x80) || !strncmp(p, "\xc3\xa8", 2) || (p > text && !strncmp(p - 1, "\xc3\xa8", 2)));
    ASSERT_STREQ(string(cJSON_GetObjectItem(json, "Report"), "SSID"), "A \"quoted\" name\\");
    cJSON_Delete(json);
    free(text);
    unlink(path);
    rmdir("logs");
}

int main(void)
{
    char dir[] = "/tmp/wifitester-XXXXXX";
    if (!mkdtemp(dir) || chdir(dir))
        return 1;
    swapab_state = 0;
    printf("\n=== Wi-Fi Tester ===\n\n");
    RUN_TEST(starts_without_waiting_for_the_checks);
    RUN_TEST(address_known_starts_at_once);
    RUN_TEST(graph_stays_after_the_test);
    RUN_TEST(interrupted_checks_start_again);
    RUN_TEST(finished_checks_do_not_start_again);
    RUN_TEST(no_connection_says_so);
    RUN_TEST(b_stops_goes_back_and_exits);
    RUN_TEST(swapped_a_and_b);
    RUN_TEST(server_and_size_on_the_speed_tab);
    RUN_TEST(damaged_settings);
    RUN_TEST(only_real_changes_are_drawn);
    RUN_TEST(network_names);
    RUN_TEST(names_that_are_not_text);
    RUN_TEST(x_keeps_a_waiting_test);
    RUN_TEST(b_at_the_end_keeps_the_result);
    RUN_TEST(checks_start_again_after_an_error);
    RUN_TEST(b_just_after_the_end_does_not_exit);
    RUN_TEST(a_pause_is_not_measured);
    RUN_TEST(a_test_that_cannot_start);
    RUN_TEST(any_key_clears_the_message);
    RUN_TEST(all_the_reports_before_drawing);
    RUN_TEST(scan_ping_and_route);
    RUN_TEST(a_lost_connection_is_noticed);
    RUN_TEST(the_signal_follows_the_console);
    RUN_TEST(no_connection_and_what_to_do);
    RUN_TEST(a_network_for_wpa2_and_wpa3);
    RUN_TEST(points_for_a_whole_test);
    RUN_TEST(real_download);
    RUN_TEST(curl_numbers);
    RUN_TEST(log_is_valid_json);
    cancel_job();
    unlink("settings.json");
    unlink("servers.json");
    if (chdir("/") || rmdir(dir))
        printf("  (%s not removed)\n", dir);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
