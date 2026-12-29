#ifndef THEME_STORE_SHA256_H__
#define THEME_STORE_SHA256_H__

// SHA-256 (FIPS 180-4), a piece at a time: the screen goes on meanwhile.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t h[8];
    uint8_t rest[64];
    uint64_t length;
} Sha256;

static void sha256_start(Sha256 *s)
{
    static const uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(s->h, h, sizeof(h));
    s->length = 0;
}

#define SHA_ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))

static void sha256_block(uint32_t *h, const uint8_t *p)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], i = h[7];
    for (int t = 0; t < 16; t++, p += 4)
        w[t] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    for (int t = 16; t < 64; t++) {
        const uint32_t x = w[t - 15], y = w[t - 2];
        w[t] = w[t - 16] + (SHA_ROR(x, 7) ^ SHA_ROR(x, 18) ^ x >> 3) + w[t - 7] + (SHA_ROR(y, 17) ^ SHA_ROR(y, 19) ^ y >> 10);
    }
    for (int t = 0; t < 64; t++) {
        const uint32_t one = i + (SHA_ROR(e, 6) ^ SHA_ROR(e, 11) ^ SHA_ROR(e, 25)) + ((e & f) ^ (~e & g)) + k[t] + w[t];
        const uint32_t two = (SHA_ROR(a, 2) ^ SHA_ROR(a, 13) ^ SHA_ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        i = g, g = f, f = e, e = d + one, d = c, c = b, b = a, a = one + two;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += i;
}

static void sha256_add(Sha256 *s, const uint8_t *p, size_t n)
{
    size_t kept = s->length % 64;
    s->length += n;
    if (kept) {
        size_t take = 64 - kept < n ? 64 - kept : n;
        memcpy(s->rest + kept, p, take);
        p += take, n -= take;
        if (kept + take < 64)
            return;
        sha256_block(s->h, s->rest);
    }
    for (; n >= 64; p += 64, n -= 64)
        sha256_block(s->h, p);
    memcpy(s->rest, p, n);
}

static void sha256_end(Sha256 *s, char hex[65])
{
    const uint64_t bits = s->length * 8;
    uint8_t end[72] = {0x80};
    const size_t kept = s->length % 64, n = (kept < 56 ? 56 : 120) - kept;
    for (int i = 0; i < 8; i++)
        end[n + i] = bits >> (56 - 8 * i);
    sha256_add(s, end, n + 8);
    for (int i = 0; i < 8; i++)
        snprintf(hex + i * 8, 9, "%08x", (unsigned)s->h[i]);
}

static void sha256_of(const void *data, size_t n, char hex[65])
{
    Sha256 s;
    sha256_start(&s);
    sha256_add(&s, data, n);
    sha256_end(&s, hex);
}

#endif // THEME_STORE_SHA256_H__
