#ifndef EBOOK_ZIP_H__
#define EBOOK_ZIP_H__

// A zip archive, read: an epub is one. The list of its files once, then each
// file whole, in memory. Nothing in the archive is believed: sizes and
// places are checked against the file.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define ZIP_MOST (24u << 20) // a file in the archive larger than this is not read
#define ZIP_FILES 20000

typedef struct {
    char *name;
    uint32_t packed, size, at;
    uint16_t method;
    bool secret; // encrypted
} ZipFile;

typedef struct {
    FILE *f;
    long length;
    ZipFile *files;
    int n;
} Zip;

static uint32_t zip_u16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t zip_u32(const uint8_t *p)
{
    return zip_u16(p) | zip_u16(p + 2) << 16;
}

static void zip_close(Zip *z)
{
    for (int i = 0; i < z->n; i++)
        free(z->files[i].name);
    free(z->files);
    if (z->f)
        fclose(z->f);
    memset(z, 0, sizeof(*z));
}

static bool zip_read_at(Zip *z, long at, void *to, size_t n)
{
    return at >= 0 && at + (long)n <= z->length && fseek(z->f, at, SEEK_SET) == 0 && fread(to, 1, n, z->f) == n;
}

static bool zip_open(Zip *z, const char *path)
{
    memset(z, 0, sizeof(*z));
    if (!(z->f = fopen(path, "rb")))
        return false;
    fseek(z->f, 0, SEEK_END);
    z->length = ftell(z->f);

    // The end of the list is in the last 64 KB
    long tail = z->length < 66000 ? z->length : 66000;
    uint8_t *b = tail >= 22 ? malloc(tail) : NULL;
    long end = -1;
    if (b && zip_read_at(z, z->length - tail, b, tail))
        for (long i = tail - 22; i >= 0 && end < 0; i--)
            if (zip_u32(b + i) == 0x06054b50)
                end = i;
    if (end < 0) {
        free(b);
        zip_close(z);
        return false;
    }
    const uint32_t count = zip_u16(b + end + 10), length = zip_u32(b + end + 12), start = zip_u32(b + end + 16);
    // Something written before the archive: every place is that much further
    const long before = z->length - tail + end - (long)length - (long)start;
    free(b);
    b = NULL;
    if (length > (uint32_t)z->length || length > (16u << 20) || before < 0 || !count || count > ZIP_FILES || !(b = malloc(length + 1)) || !zip_read_at(z, before + start, b, length) || !(z->files = calloc(count, sizeof(ZipFile)))) {
        free(b);
        zip_close(z);
        return false;
    }
    for (uint32_t at = 0; at + 46 <= length && z->n < (int)count && zip_u32(b + at) == 0x02014b50;) {
        const uint8_t *p = b + at;
        const uint32_t name = zip_u16(p + 28), next = 46 + name + zip_u16(p + 30) + zip_u16(p + 32);
        if (at + 46 + name > length)
            break;
        ZipFile *f = &z->files[z->n];
        if (!(f->name = malloc(name + 1)))
            break;
        memcpy(f->name, p + 46, name);
        f->name[name] = 0;
        f->secret = zip_u16(p + 8) & 1;
        f->method = zip_u16(p + 10);
        f->packed = zip_u32(p + 20);
        f->size = zip_u32(p + 24);
        f->at = zip_u32(p + 42) + before;
        z->n++;
        at += next;
    }
    free(b);
    if (!z->n) {
        zip_close(z);
        return false;
    }
    return true;
}

// By its name; when there is none, whatever the capitals
static int zip_find(const Zip *z, const char *name)
{
    for (int i = 0; i < z->n; i++)
        if (!strcmp(z->files[i].name, name))
            return i;
    for (int i = 0; i < z->n; i++)
        if (!strcasecmp(z->files[i].name, name))
            return i;
    return -1;
}

// The whole file, with a zero after it; NULL when it cannot be read. What
// could be unpacked of a damaged one is given.
static char *zip_get(Zip *z, int i, size_t *size)
{
    uint8_t head[30];
    *size = 0;
    if (i < 0 || i >= z->n)
        return NULL;
    const ZipFile *f = &z->files[i];
    if (f->secret || f->size > ZIP_MOST || f->packed > ZIP_MOST || (f->method != 0 && f->method != 8))
        return NULL;
    if (!zip_read_at(z, f->at, head, 30) || zip_u32(head) != 0x04034b50)
        return NULL;
    const long from = (long)f->at + 30 + zip_u16(head + 26) + zip_u16(head + 28);
    uint32_t packed = f->packed;
    if (from > z->length || (from == z->length && packed))
        return NULL;
    if (from + (long)packed > z->length) // a file cut short
        packed = z->length - from;
    uint8_t *in = malloc(packed + 1);
    char *out = malloc((size_t)f->size + 1);
    if (!in || !out || !zip_read_at(z, from, in, packed)) {
        free(in);
        free(out);
        return NULL;
    }
    if (f->method == 0) {
        *size = packed < f->size ? packed : f->size;
        memcpy(out, in, *size);
    }
    else {
        z_stream s = {0};
        s.next_in = in;
        s.avail_in = packed;
        s.next_out = (Bytef *)out;
        s.avail_out = f->size;
        if (inflateInit2(&s, -MAX_WBITS) == Z_OK) {
            inflate(&s, Z_FINISH);
            *size = f->size - s.avail_out;
            inflateEnd(&s);
        }
    }
    free(in);
    if (!*size && f->size) {
        free(out);
        return NULL;
    }
    out[*size] = 0;
    return out;
}

#endif // EBOOK_ZIP_H__
