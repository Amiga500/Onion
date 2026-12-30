// Get more themes: the signed list, what may be written and removed on the
// card, and the downloads (a script stands for curl).

#include "onion_test.h"

#include <stdlib.h>
#include <sys/stat.h>

static char box[] = "/tmp/onion_store_XXXXXX";
static char curl[64];
#define STORE_CURL curl
#define STORE_URL "https://site/"
#define STORE_OPENSSL "openssl"
#define STORE_TMP "/tmp/onion_store_tmp"
// signed.h joins it to a format: a fixed place, linked to the box
#define STORE_KEYS "/tmp/onion_store_keys"

#include "../src/themeStore/catalog.h"
#include "../src/themeStore/fetch.h"
#include "../src/themeStore/scaled.h"
#include "../src/themeStore/sha256.h"
#include "../src/themeStore/signed.h"

#define SUM "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define SUM2 "1123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

static void put(const char *name, const char *text)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", box, name);
    for (char *p = path + strlen(box) + 1; (p = strchr(p, '/')); p++) {
        *p = 0;
        mkdir(path, 0755);
        *p = '/';
    }
    write_file(path, text, strlen(text));
}

static bool has(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", box, name);
    return there(path);
}

TEST(sums)
{
    char hex[65];
    sha256_of("", 0, hex);
    ASSERT_STREQ(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    sha256_of("abc", 3, hex);
    ASSERT_STREQ(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // a million a, in pieces of every size around a block
    static char a[200];
    memset(a, 'a', sizeof(a));
    Sha256 s;
    sha256_start(&s);
    size_t left = 1000000;
    for (size_t n = 1; left; n = n % 199 + 1) {
        const size_t take = n < left ? n : left;
        sha256_add(&s, (uint8_t *)a, take);
        left -= take;
    }
    sha256_end(&s, hex);
    ASSERT_STREQ(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // ends of a block, where the length has to go in one more
    static const char *const want[] = {"9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318", "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"};
    for (int i = 0; i < 2; i++) {
        sha256_of(a, 55 + i, hex);
        ASSERT_STREQ(hex, want[i]);
    }
}

static Catalog l;

// One theme with fields of its own over the good ones
static int read_with(const char *more)
{
    char text[2048];
    snprintf(text, sizeof(text), "{\"version\":1,\"themes\":[{%s%s\"file\":\"themes/Neon by Ann.zip\",\"author\":\"Ann\",\"size\":2000000,\"sha256\":\"" SUM "\",\"folders\":[\"Neon by Ann\"],\"preview\":\"previews/Neon by Ann.png\",\"preview_sha256\":\"" SUM "\"}]}",
             more, *more ? "," : "");
    return catalog_read(&l, text) ? l.count : -1;
}

TEST(a_good_theme)
{
    ASSERT_EQ(read_with("\"tags\":[\"featured\",\"music\",\"?\",3],\"needs\":200,\"updated\":\"2026-12-28\""), 1);
    ASSERT_STREQ(l.all[0].name, "Neon");
    ASSERT_EQ(l.all[0].tags, TAG_FEATURED | TAG_MUSIC);
    ASSERT_EQ(l.all[0].needs, 200);
    ASSERT_STREQ(l.all[0].small, "previews/Neon by Ann.png"); // no small one
    ASSERT_STREQ(l.all[0].small_sha, SUM);
}

// The first of two equal names counts for cJSON: the bad one is in front
TEST(what_would_leave_the_folder_is_left_out)
{
    static const char *const bad[] = {
        "\"file\":\"themes/../../x.zip\"", "\"file\":\"themes/a/b.zip\"", "\"file\":\"/etc/x.zip\"", "\"file\":\"themes/.zip\"",
        "\"file\":\"themes/x.sh\"", "\"file\":\"themes/x$(id).zip\"", "\"file\":\"themes/a\\nb.zip\"", "\"file\":3",
        "\"folders\":[\"..\"]", "\"folders\":[\"a/b\"]", "\"folders\":[\"\"]", "\"folders\":[]", "\"folders\":\"x\"", "\"folders\":[\"x\",7]",
        "\"folders\":[\".previews\"]", "\"folders\":[\"x.\"]", "\"folders\":[\"x \"]", "\"sha256\":\"12\"", "\"sha256\":\"" SUM "0\"",
        "\"size\":0", "\"size\":-5", "\"size\":1e18", "\"size\":\"9\""};
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++) {
        const int n = read_with(bad[i]);
        if (n != 0)
            printf("    taken: %s\n", bad[i]);
        ASSERT_EQ(n, 0);
    }
    ASSERT_EQ(read_with("\"preview\":\"previews/../x.png\""), 1);
    ASSERT_STREQ(l.all[0].preview, ""); // the theme stays, without it
    ASSERT_EQ(read_with("\"preview_sha256\":\"\""), 1);
    ASSERT_STREQ(l.all[0].preview, "");
}

TEST(not_a_list_leaves_the_one_there)
{
    ASSERT_EQ(read_with(""), 1);
    ASSERT_FALSE(catalog_read(&l, NULL));
    ASSERT_FALSE(catalog_read(&l, "<html>Sign in</html>"));
    ASSERT_FALSE(catalog_read(&l, "{\"themes\":3}"));
    ASSERT_FALSE(catalog_read(&l, "[]"));
    ASSERT_EQ(l.count, 1);
    ASSERT_TRUE(catalog_read(&l, "{\"themes\":[]}"));
    ASSERT_EQ(l.count, 0);
    ASSERT_TRUE(category_shown(&l, CAT_ALL) && category_shown(&l, CAT_INSTALLED) && !category_shown(&l, CAT_MUSIC));
}

TEST(what_the_card_has)
{
    ASSERT_EQ(read_with(""), 1);
    StoreTheme *t = &l.all[0];
    theme_look(t, box, "Silky RedOnion");
    ASSERT_EQ(t->state, NOT_INSTALLED);
    put("Neon by Ann/readme.txt", "x"); // a folder that is no theme
    theme_look(t, box, "Neon by Ann");
    ASSERT_EQ(t->state, NOT_INSTALLED);
    put("Neon by Ann/config.json", "{}"); // copied by hand, or bundled
    theme_look(t, box, "Silky RedOnion");
    ASSERT_EQ(t->state, INSTALLED);
    ASSERT_FALSE(t->ours); // never removed from here
    put(".store/Neon by Ann.zip.sum", SUM);
    theme_look(t, box, "Silky RedOnion");
    ASSERT_TRUE(t->state == INSTALLED && t->ours && !t->newer);
    put(".store/Neon by Ann.zip.sum", SUM2);
    theme_look(t, box, "Silky RedOnion");
    ASSERT_TRUE(t->state == UPDATE && t->newer);
    theme_look(t, box, "NEON BY ANN"); // FAT
    ASSERT_TRUE(t->state == IN_USE && t->newer);
    char path[256];
    snprintf(path, sizeof(path), "%s/Neon by Ann/config.json", box);
    unlink(path);
    theme_look(t, box, "Neon by Ann"); // only its sum is left
    ASSERT_TRUE(t->state == NOT_INSTALLED && !t->ours && !t->newer);
    put("Neon by Ann.zip", "x");
    theme_look(t, box, "Neon by Ann");
    ASSERT_EQ(t->state, UPDATE);
}

// The settings' path ends with "/": the name was empty, and the theme in use
// could be removed
TEST(the_theme_in_use_by_its_path)
{
    char name[64];
    theme_nameOf("/mnt/SDCARD/Themes/Neon by Ann/", name, sizeof(name));
    ASSERT_STREQ(name, "Neon by Ann");
    ASSERT_EQ(read_with(""), 1);
    put("Neon by Ann/config.json", "{}");
    theme_look(&l.all[0], box, name);
    ASSERT_EQ(l.all[0].state, IN_USE);
    theme_nameOf("/mnt/SDCARD/Themes/Neon by Ann", name, sizeof(name));
    ASSERT_STREQ(name, "Neon by Ann");
    theme_nameOf("./", name, sizeof(name));
    ASSERT_STREQ(name, ".");
    theme_nameOf("", name, sizeof(name));
    ASSERT_STREQ(name, "");
    // (the page asks it of the settings' theme)
    ASSERT_EQ(system("grep -q 'theme_nameOf(settings.theme, in_use, sizeof(in_use));' ../src/themeStore/themeStore.c"), 0);
}

TEST(search_and_sort)
{
    ASSERT_TRUE(catalog_read(&l, "{\"themes\":["
                                 "{\"file\":\"themes/Neon by Ann.zip\",\"author\":\"Ann\",\"size\":3,\"sha256\":\"" SUM "\",\"folders\":[\"a\"],\"updated\":\"2026-01-02\",\"tags\":[\"music\"]},"
                                 "{\"file\":\"themes/blue Sea by Zed.zip\",\"author\":\"Zed\",\"size\":2,\"sha256\":\"" SUM "\",\"folders\":[\"b\"],\"updated\":\"2026-03-02\"},"
                                 "{\"file\":\"themes/Mist by Bob.zip\",\"author\":\"Bob\",\"size\":1,\"sha256\":\"" SUM "\",\"folders\":[\"c\"],\"updated\":\"2026-02-02\",\"tags\":[\"music\"]}]}"));
    int o[3];
    ASSERT_EQ(choose(&l, CAT_ALL, "", SORT_NEWEST, o), 3);
    ASSERT_TRUE(o[0] == 1 && o[1] == 2 && o[2] == 0);
    choose(&l, CAT_ALL, "", SORT_NAME, o);
    ASSERT_TRUE(o[0] == 1 && o[1] == 2 && o[2] == 0);
    choose(&l, CAT_ALL, "", SORT_AUTHOR, o);
    ASSERT_TRUE(o[0] == 0 && o[1] == 2 && o[2] == 1);
    choose(&l, CAT_ALL, "", SORT_SIZE, o);
    ASSERT_TRUE(o[0] == 2 && o[1] == 1 && o[2] == 0);
    ASSERT_EQ(choose(&l, CAT_MUSIC, "", SORT_NAME, o), 2);
    ASSERT_EQ(choose(&l, CAT_ALL, "SEA zed", SORT_NAME, o), 1);
    ASSERT_EQ(choose(&l, CAT_ALL, "mus ann", SORT_NAME, o), 1);
    ASSERT_EQ(choose(&l, CAT_ALL, "sea ann", SORT_NAME, o), 0);
}

TEST(addresses)
{
    char url[64];
    ASSERT_TRUE(fetch_url("themes/A b&c#%\xC3\xA9.zip", url, sizeof(url)));
    ASSERT_STREQ(url, "https://site/themes/A%20b%26c%23%25%C3%A9.zip");
    ASSERT_FALSE(fetch_url("themes/0123456789012345678901234567890123456789012345678901234567890.zip", url, sizeof(url)));
}

static char list_file[4096];

// themes.list as make_index.py writes it, with a key
static void sign_list(const char *key, const char *json)
{
    char cmd[1024];
    put("json", json);
    snprintf(cmd, sizeof(cmd), "cd %s && { echo 'RedOnion themes 1'; openssl dgst -sha256 -sign %s json | base64 -w0; echo; cat json; } > list", box, key);
    ASSERT_EQ(system(cmd), 0);
    snprintf(cmd, sizeof(cmd), "%s/list", box);
    FILE *fp = fopen(cmd, "r");
    list_file[fread(list_file, 1, sizeof(list_file) - 1, fp)] = 0;
    fclose(fp);
}

TEST(only_a_list_with_our_signature)
{
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "cd %s && mkdir keys && ln -s %s/keys " STORE_KEYS " && for i in 1 2 3; do openssl genrsa -out k$i 2048 2>/dev/null && openssl rsa -in k$i -pubout -out keys/$i.pem 2>/dev/null; done", box, box);
    ASSERT_EQ(system(cmd), 0);
    sign_list("k1", "{\"themes\":[]}\n");
    ASSERT_TRUE(signed_good(list_file));
    ASSERT_STREQ(signed_text(list_file), "{\"themes\":[]}\n");
    ASSERT_FALSE(there(STORE_TMP ".sig") || there(STORE_TMP ".json"));
    char *at = strstr(list_file, "[]"); // changed after
    at[0] = '3', at[1] = ' ';
    ASSERT_FALSE(signed_good(list_file));
    sign_list("k2", "{\"themes\":[]}\n"); // the spare one
    ASSERT_TRUE(signed_good(list_file));
    sign_list("k3", "{\"themes\":[]}\n"); // somebody else's
    ASSERT_FALSE(signed_good(list_file));
    ASSERT_FALSE(signed_good(NULL));
    ASSERT_FALSE(signed_good("{\"themes\":[]}"));
    ASSERT_FALSE(signed_good(LIST_HEAD));
    ASSERT_FALSE(signed_good(LIST_HEAD "\n{\"themes\":[]}\n"));
    ASSERT_FALSE(signed_good(LIST_HEAD "<html>\n{\"themes\":[]}\n"));
}

// Waits for the end of it, 5 s at most
static int end_of(Fetch *f, int *came)
{
    int code = -1, new = 0;
    *came = 0;
    for (int i = 0; i < 500 && (code = fetch_done(f, &new)) < 0; i++) {
        *came += new;
        usleep(10000);
    }
    *came += new;
    return code;
}

TEST(downloads)
{
    // writes each file; those of an address with "gone" as curl does with 404
    put("curl", "#!/bin/sh\nrc=0\nwhile [ $# -gt 0 ]; do\n  if [ \"$1\" = -o ]; then\n    case \"$3\" in\n    *gone*) echo \"404 $2\" >&2; rc=22 ;;\n    *slow*) echo half > \"$2\"; exec sleep 20 ;;\n    *) echo \"$3\" > \"$2\"; echo \"200 $2\" >&2 ;;\n    esac\n    shift 2\n  fi\n  shift\ndone\nexit $rc\n");
    snprintf(curl, sizeof(curl), "%s/curl", box);
    chmod(curl, 0755);
    char a[64], b[64], c[64];
    snprintf(a, sizeof(a), "%s/a b", box);
    snprintf(b, sizeof(b), "%s/b", box);
    snprintf(c, sizeof(c), "%s/c", box);
    static Fetch f;
    int came;
    ASSERT_EQ(fetch_done(&f, NULL), -1); // none yet
    ASSERT_TRUE(fetch_start(&f, (const char *const[]){"one", "gone", "two"}, (const char *const[]){a, b, c}, 3, 5));
    ASSERT_FALSE(fetch_start(&f, (const char *const[]){"one"}, (const char *const[]){a}, 1, 5)); // one at a time
    ASSERT_EQ(end_of(&f, &came), 22);
    ASSERT_EQ(came, 2);
    ASSERT_TRUE(f.came[0] && !f.came[1] && f.came[2]);
    ASSERT_TRUE(has("a b") && !has("b") && has("c") && !has("a b.part") && !has("b.part"));

    ASSERT_TRUE(fetch_start(&f, (const char *const[]){"slow"}, (const char *const[]){b}, 1, 0));
    for (int i = 0; i < 300 && fetch_size(&f) != 5; i++)
        usleep(10000);
    ASSERT_EQ(fetch_size(&f), 5);
    ASSERT_TRUE(has("b.part") && !has("b"));
    fetch_stop(&f); // B
    ASSERT_FALSE(has("b.part") || has("b"));
    ASSERT_EQ(fetch_done(&f, NULL), -1);

    snprintf(curl, sizeof(curl), "/nowhere/curl");
    ASSERT_TRUE(fetch_start(&f, (const char *const[]){"one"}, (const char *const[]){b}, 1, 5));
    ASSERT_EQ(end_of(&f, &came), 127);
    ASSERT_EQ(came, 0);
}

// A preview smaller than the screen: no steps, and nothing read past its end
TEST(pictures_to_size)
{
    static const int size[][4] = {{480, 360, 640, 480}, {1, 1, 640, 480}, {639, 479, 640, 480}, {320, 480, 640, 480}, {640, 480, 640, 480}, {2048, 2048, 640, 480}, {360, 270, 176, 132}};
    for (int k = 0; k < 7; k++) {
        const int *q = size[k];
        uint8_t *from = malloc((size_t)q[0] * q[1] * 3);
        for (int i = 0; i < q[0] * q[1] * 3; i++)
            from[i] = i % 3 == 0 ? 200 : i % 3 == 1 ? 100 : 255;
        uint32_t *to = scaled(from, q[0], q[1], q[2], q[3]);
        int other = 0;
        for (int i = 0; i < q[2] * q[3]; i++)
            other += to[i] != 0xC864FF;
        ASSERT_EQ(0, other);
        free(from);
        free(to);
    }
    const uint8_t two[12] = {0, 0, 0, 255, 255, 255, 0, 0, 0, 255, 255, 255};
    uint32_t *to = scaled(two, 2, 2, 5, 5);
    ASSERT_EQ(0x000000, to[10]);
    ASSERT_EQ(0x7F7F7F, to[12]);
    ASSERT_EQ(0xFFFFFF, to[14]);
    free(to);
}

int main(void)
{
    if (!mkdtemp(box))
        return 1;
    unlink(STORE_KEYS);
    RUN_TEST(sums);
    RUN_TEST(a_good_theme);
    RUN_TEST(what_would_leave_the_folder_is_left_out);
    RUN_TEST(not_a_list_leaves_the_one_there);
    RUN_TEST(what_the_card_has);
    RUN_TEST(the_theme_in_use_by_its_path);
    RUN_TEST(search_and_sort);
    RUN_TEST(addresses);
    RUN_TEST(only_a_list_with_our_signature);
    RUN_TEST(downloads);
    RUN_TEST(pictures_to_size);
    catalog_free(&l);
    unlink(STORE_KEYS);
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", box);
    if (system(cmd) != 0)
        return 1;
    TEST_REPORT();
    return test_failures;
}
