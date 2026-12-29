#ifndef THEME_STORE_SIGNED_H__
#define THEME_STORE_SIGNED_H__

// themes.list: a first line that says what it is, a line with the signature
// of the rest (base64), and the rest, themes.json. Made by make_index.py of
// RedOnion-themes. The site's certificate is not looked at: it does not hold
// on a console with a wrong date, and many have one. The signature does, on
// any day, and the list has the sum of everything else that is downloaded.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "utils/file.h"
#include "utils/str.h"

#include "utils/process.h"

#ifndef STORE_OPENSSL
#define STORE_OPENSSL "/mnt/SDCARD/.tmp_update/bin/openssl"
#endif
#ifndef STORE_KEYS // the one in use and the spare one
#define STORE_KEYS "/mnt/SDCARD/.tmp_update/res/themes-keys"
#endif
#ifndef STORE_TMP
#define STORE_TMP "/tmp/theme_store"
#endif
#define LIST_HEAD "RedOnion themes 1\n"

static size_t base64_read(const char *s, size_t n, uint8_t *out, size_t size)
{
    size_t made = 0;
    uint32_t bits = 0;
    int have = 0;
    for (; n && *s != '='; s++, n--) {
        const char c = *s;
        const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26
                                                   : c >= '0' && c <= '9'   ? c - '0' + 52
                                                   : c == '+'               ? 62
                                                   : c == '/'               ? 63
                                                                            : -1;
        if (v < 0)
            return 0;
        bits = bits << 6 | v;
        if ((have += 6) >= 8) {
            if (made == size)
                return 0;
            out[made++] = bits >> (have -= 8);
        }
    }
    return made;
}

// Where themes.json begins in it, NULL when it is another kind of file
static const char *signed_text(const char *file)
{
    const size_t head = strlen(LIST_HEAD);
    const char *end;
    if (!file || strncmp(file, LIST_HEAD, head) != 0 || !(end = strchr(file + head, '\n')))
        return NULL;
    return end + 1;
}

static bool write_file(const char *path, const void *data, size_t n)
{
    FILE *fp = fopen(path, "wb");
    if (!fp)
        return false;
    const bool good = fwrite(data, 1, n, fp) == n;
    return fclose(fp) == 0 && good;
}

// true: made with one of our keys, and not changed since
static bool signed_good(const char *file)
{
    const char *text = signed_text(file), *from = file + strlen(LIST_HEAD);
    uint8_t signature[1024];
    if (!text)
        return false;
    const size_t n = base64_read(from, text - 1 - from, signature, sizeof(signature));
    bool good = false;
    if (n && write_file(STORE_TMP ".sig", signature, n) && write_file(STORE_TMP ".json", text, strlen(text)))
        for (int i = 1; i <= 2 && !good; i++) {
            char key[256];
            snprintf(key, sizeof(key), STORE_KEYS "/%d.pem", i);
            good = access(key, R_OK) == 0 &&
                   process_run_wait((char *const[]){STORE_OPENSSL, "dgst", "-sha256", "-verify", key, "-signature", STORE_TMP ".sig", STORE_TMP ".json", NULL}) == 0;
        }
    unlink(STORE_TMP ".sig");
    unlink(STORE_TMP ".json");
    return good;
}

#endif // THEME_STORE_SIGNED_H__
