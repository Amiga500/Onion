#ifndef THEME_LOOK_SCENE_EXTRA_H__
#define THEME_LOOK_SCENE_EXTRA_H__

// Eighteen more backgrounds for look_scene.h, which includes this after
// look_scene_more.h: from Aliens on.

// Marks a box with round corners, wide px thick; radius half its size: a ring
static inline void lookscene_box(uint8_t *rgba, float x0, float y0, float w, float h, float radius, float wide)
{
    for (int y = (int)floorf(y0 - wide); y <= y0 + h + wide; y++)
        for (int x = (int)floorf(x0 - wide); x <= x0 + w + wide; x++) {
            if (x < 0 || y < 0 || x >= LOOKSCENE_W || y >= LOOKSCENE_H)
                continue;
            const float dx = fabsf(x - x0 - w / 2) - w / 2 + radius, dy = fabsf(y - y0 - h / 2) - h / 2 + radius;
            const float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            const float d = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(dx, dy), 0) - radius;
            const float on = lookscene_clamp(wide / 2 + 0.5f - fabsf(d));
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            if (p[3] < on * 255)
                p[3] = (uint8_t)(on * 255);
        }
}

// Marks a line through count points, turned by (c, s) and size times as big
static inline void lookscene_path(uint8_t *rgba, float x, float y, const int8_t (*at)[2], int count, float c, float s, float size, float wide)
{
    for (int i = 1; i < count; i++) {
        const float ax = at[i - 1][0] * size, ay = at[i - 1][1] * size, bx = at[i][0] * size, by = at[i][1] * size;
        lookscene_line(rgba, x + ax * c - ay * s, y + ax * s + ay * c, x + bx * c - by * s, y + bx * s + by * c, wide, 0, NULL, 0);
    }
}

// A picture of rows of bits, the first bit on the right, size px each
static inline void lookscene_bits(uint8_t *rgba, int x, int y, const uint16_t *rows, int w, int h, int size, const uint8_t *c, float k)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (rows[j] >> (w - 1 - i) & 1)
                lookscene_rect(rgba, x + i * size, y + j * size, size, size, c, k);
}

static inline void lookscene_aliens(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const uint16_t alien[3][7] = {
        {0x07C, 0x0FE, 0x1C7, 0x1D7, 0x1C7, 0x0FE, 0x092},  // one big eye
        {0x038, 0x044, 0x0FE, 0x1AB, 0x0FE, 0x028, 0x044},  // a saucer
        {0x010, 0x07C, 0x0BA, 0x0FE, 0x0C6, 0x07C, 0x0C6}}; // an antenna
    lookscene_page(rgba, acc, 0.07f, 0.12f);
    for (int j = 0; j < 8; j++)
        for (int i = -1; i < 9; i++)
            lookscene_bits(rgba, i * 80 + (j % 2) * 40 + 10, j * 62 + 9, alien[(i + 1 + j * 2) % 3], 9, 7, 4, acc, (0.11f + 0.022f * j) * strength);
}

static inline void lookscene_cartridges(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.18f, 0.07f);
    lookscene_unmark(rgba);
    for (int j = 0; j < 6; j++)
        for (int i = -1; i < 7; i++) {
            const float x = i * 110 + (j % 2) * 55 + 15, y = j * 89 + 8;
            lookscene_box(rgba, x, y, 56, 62, 6, 2.5f);
            lookscene_box(rgba, x + 10, y + 19, 36, 28, 3, 2);
            lookscene_line(rgba, x + 11, y + 10, x + 45, y + 10, 2, 0, NULL, 0);
            for (int n = 0; n < 5; n++)
                lookscene_line(rgba, x + 13 + 7.5f * n, y + 53, x + 13 + 7.5f * n, y + 61, 2, 0, NULL, 0);
        }
    lookscene_marked(rgba, acc, 0.24f * strength);
}

static inline void lookscene_cassettes(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const int8_t foot[4][2] = {{18, 53}, {24, 42}, {61, 42}, {67, 53}};
    lookscene_page(rgba, acc, 0.10f, 0.18f);
    lookscene_unmark(rgba);
    for (int j = 0; j < 7; j++)
        for (int i = -1; i < 6; i++) {
            const float x = i * 132 + (j % 2) * 66 + 12, y = j * 76 + 7;
            lookscene_box(rgba, x, y, 85, 54, 6, 2.5f);
            lookscene_box(rgba, x + 15, y + 17, 55, 18, 9, 2);
            lookscene_box(rgba, x + 19.5f, y + 20.5f, 11, 11, 5.5f, 2);
            lookscene_box(rgba, x + 54.5f, y + 20.5f, 11, 11, 5.5f, 2);
            lookscene_path(rgba, x, y, foot, 4, 1, 0, 1, 2);
        }
    lookscene_marked(rgba, acc, 0.24f * strength);
}

static inline void lookscene_arcade(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const int8_t cabinet[15][2] = {{7, 0}, {47, 0}, {47, 13}, {43, 17}, {43, 46}, {54, 54}, {50, 61}, {50, 89}, {4, 89}, {4, 61}, {0, 54}, {11, 46}, {11, 17}, {7, 13}, {7, 0}};
    lookscene_page(rgba, acc, 0.08f, 0.18f);
    lookscene_unmark(rgba);
    for (int j = 0; j < 5; j++)
        for (int i = -1; i < 8; i++) {
            const float x = i * 93 + (j % 2) * 46 + 13, y = j * 107 + 5;
            lookscene_path(rgba, x, y, cabinet, 15, 1, 0, 1, 2.5f);
            lookscene_box(rgba, x + 17, y + 21, 20, 20, 2, 2);
            lookscene_line(rgba, x + 18, y + 56, x + 18, y + 50, 3, 0, NULL, 0);
            for (int n = 0; n < 2; n++)
                lookscene_line(rgba, x + 32 + 8 * n, y + 53, x + 32.5f + 8 * n, y + 53, 5, 0, NULL, 0);
        }
    lookscene_marked(rgba, acc, 0.24f * strength);
}

static inline void lookscene_hearts(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const uint16_t heart[6] = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};
    static const int sizes[3] = {3, 5, 6};
    uint32_t seed = 5;
    lookscene_page(rgba, acc, 0.06f, 0.13f);
    for (int j = 0; j < 8; j++)
        for (int i = -1; i < 10; i++) {
            const int size = sizes[shade_next(&seed, 3)], x = i * 75 + (j % 2) * 37 + (int)shade_next(&seed, 15) + 3, y = j * 63 + (int)shade_next(&seed, 13) + 6;
            lookscene_bits(rgba, x, y, heart, 7, 6, size, acc, (0.07f + 0.0022f * shade_next(&seed, 100)) * strength);
        }
}

static inline void lookscene_sound(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.06f, 0.12f);
    for (int i = 0; i < 80; i++) {
        const float off = (i - 39.5f) / 80, high = 3 + 130 * expf(-off * off * 8.7f) * (0.25f + 0.75f * fabsf(sinf(i * 0.55f) * cosf(i * 0.19f + 1)));
        lookscene_line(rgba, i * 8 + 3.5f, 288 - high, i * 8 + 3.5f, 288 + high, 4, 0, acc, (0.16f + 0.26f * expf(-off * off * 11)) * strength);
    }
}

static inline void lookscene_polka(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.09f, 0.17f);
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 21; i++)
            lookscene_dot(rgba, i * 32 + (j % 2) * 16, j * 32, 6.5f, 1, acc, 0.22f * strength);
}

static inline void lookscene_terrazzo(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { MOST = 420 };
    static const float tones[4] = {0.05f, 0.24f, 0.30f, 0.37f};
    float at[MOST][3];
    uint32_t seed = 8;
    int count = 0;
    lookscene_page(rgba, acc, 0.12f, 0.17f);
    for (int n = 0; n < 1900 && count < MOST; n++) {
        const float x = lookscene_between(&seed, 0, LOOKSCENE_W), y = lookscene_between(&seed, 0, LOOKSCENE_H), size = lookscene_between(&seed, 6.5f, 16);
        int free = 1;
        for (int i = 0; i < count && free; i++) {
            const float dx = x - at[i][0], dy = y - at[i][1], room = (size + at[i][2]) * 1.12f;
            free = dx * dx + dy * dy >= room * room;
        }
        if (!free)
            continue;
        at[count][0] = x, at[count][1] = y, at[count][2] = size, count++;
        const int corners = 4 + (int)shade_next(&seed, 3);
        const float turn = lookscene_between(&seed, 0, 6), first = size * lookscene_between(&seed, 0.7f, 1);
        const float page = 0.12f + 0.05f * y / 480;
        uint8_t c[3];
        lookscene_tone(c, acc, page + (tones[shade_next(&seed, 4)] - page) * strength);
        float from = first;
        for (int i = 1; i <= corners; i++) {
            const float to = i == corners ? first : size * lookscene_between(&seed, 0.7f, 1), a = turn + (i - 1) * 6.2832f / corners, b = turn + i * 6.2832f / corners;
            const float three[6] = {x, y, x + from * cosf(a), y + from * sinf(a), x + to * cosf(b), y + to * sinf(b)};
            lookscene_triangle(rgba, three, c);
            from = to;
        }
    }
}

static inline void lookscene_camo(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { STEP = 4, ACROSS = LOOKSCENE_W / STEP + 1 };
    static const float tones[4] = {0.13f, 0.22f, 0.06f, 0.31f}, from[3] = {0.52f, 0.55f, 0.59f};
    float rows[2][3][ACROSS]; // the clouds are worked out every STEP px, and shared out between
    uint8_t c[4][3];
    for (int i = 0; i < 4; i++)
        lookscene_tone(c[i], acc, tones[0] + (tones[i] - tones[0]) * strength);
    for (int j = 0; j <= LOOKSCENE_H / STEP; j++) {
        for (int n = 0; n < 3; n++)
            for (int i = 0; i < ACROSS; i++) {
                rows[0][n][i] = rows[1][n][i];
                rows[1][n][i] = lookscene_cloud(i * 0.022f + n * 13 + 2, j * 0.022f + n * 7 + 5, 3);
            }
        if (j == 0)
            continue;
        for (int y = 0; y < STEP; y++)
            for (int x = 0; x < LOOKSCENE_W; x++) {
                const int i = x / STEP;
                const float fx = (x % STEP) / (float)STEP, fy = y / (float)STEP;
                uint8_t *p = rgba + ((size_t)((j - 1) * STEP + y) * LOOKSCENE_W + x) * 4;
                memcpy(p, c[0], 3), p[3] = 255;
                for (int n = 0; n < 3; n++) {
                    const float *a = rows[0][n] + i, *b = rows[1][n] + i;
                    const float v = (a[0] + (a[1] - a[0]) * fx) * (1 - fy) + (b[0] + (b[1] - b[0]) * fx) * fy;
                    const float on = (v - from[n]) * 90 + 0.5f;
                    if (on >= 1)
                        memcpy(p, c[n + 1], 3);
                    else if (on > 0)
                        lookscene_mix(p, c[n + 1], on);
                }
            }
    }
}

static inline void lookscene_crystals(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    uint32_t seed = 3;
    lookscene_page(rgba, acc, 0.06f, 0.20f);
    for (int n = 0; n < 45; n++) {
        const int row = n / 15;
        const float x = (n % 15 + lookscene_between(&seed, 0, 1)) * 44 - 10, h = lookscene_between(&seed, 85, 215) * (1 - 0.17f * row), w = h * lookscene_between(&seed, 0.13f, 0.20f);
        const float lean = (x - 320) / 640 * 0.7f + lookscene_between(&seed, -0.13f, 0.13f), c = cosf(lean), s = sinf(lean);
        const float in[6][2] = {{-w, 0}, {-w, h * 0.78f}, {-w * 0.1f, h}, {-w * 0.2f, h * 0.70f}, {-w * 0.2f, 0}, {w, h * 0.74f}}, right[2] = {w, 0};
        float at[7][2];
        for (int i = 0; i < 7; i++) {
            const float *q = i < 6 ? in[i] : right;
            at[i][0] = x + q[0] * c + q[1] * s, at[i][1] = 500 + q[0] * s - q[1] * c;
        }
        static const uint8_t faces[6][3] = {{0, 1, 3}, {1, 2, 3}, {0, 3, 4}, {4, 3, 5}, {3, 2, 5}, {4, 5, 6}};
        const float tone = 0.12f + 0.07f * row, near = 0.45f + 0.55f * strength;
        uint8_t side[2][3], edge[3];
        lookscene_tone(side[0], acc, tone * 1.6f * near + 0.17f * (1 - near)); // light: nearer the page's tone
        lookscene_tone(side[1], acc, tone * near + 0.17f * (1 - near));
        lookscene_tone(edge, acc, tone * 2.1f * near + 0.17f * (1 - near));
        for (int i = 0; i < 6; i++) {
            const uint8_t *f = faces[i];
            const float three[6] = {at[f[0]][0], at[f[0]][1], at[f[1]][0], at[f[1]][1], at[f[2]][0], at[f[2]][1]};
            lookscene_triangle(rgba, three, side[i > 2]);
        }
        lookscene_line(rgba, at[1][0], at[1][1], at[2][0], at[2][1], 1, 0, edge, 1);
        lookscene_line(rgba, at[2][0], at[2][1], at[5][0], at[5][1], 1, 0, edge, 1);
    }
}

static inline void lookscene_rockets(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const int8_t body[9][2] = {{0, -33}, {9, -19}, {12, -1}, {11, 25}, {-11, 25}, {-12, -1}, {-9, -19}, {0, -33}, {0, -33}};
    static const int8_t fin[2][4][2] = {{{-12, 3}, {-23, 23}, {-22, 33}, {-11, 25}}, {{12, 3}, {23, 23}, {22, 33}, {11, 25}}};
    static const int8_t fire[3][2][2] = {{{-7, 32}, {-7, 40}}, {{0, 32}, {0, 47}}, {{7, 32}, {7, 40}}};
    lookscene_page(rgba, acc, 0.08f, 0.15f);
    lookscene_unmark(rgba);
    for (int j = 0; j < 6; j++)
        for (int i = -1; i < 7; i++) {
            const float x = i * 112 + (j % 2) * 56 + 46, y = j * 88 + 36, turn = (i + 1 + j) % 2 ? 0.66f : -0.35f, c = cosf(turn), s = sinf(turn), size = 0.72f;
            lookscene_path(rgba, x, y, body, 8, c, s, size, 2.5f);
            for (int n = 0; n < 2; n++)
                lookscene_path(rgba, x, y, fin[n], 4, c, s, size, 2.5f);
            for (int n = 0; n < 3; n++)
                lookscene_path(rgba, x, y, fire[n], 2, c, s, size, 2);
            lookscene_box(rgba, x + 5 * size * s - 4, y - 5 * size * c - 4, 8, 8, 4, 2);
        }
    lookscene_marked(rgba, acc, 0.27f * strength);
}

static inline void lookscene_comets(uint8_t *rgba, const uint8_t acc[3], const uint8_t light[3], float strength)
{
    static const float at[6][4] = {{512, 288, 260, 3.5f}, {230, 211, 165, 2.5f}, {384, 413, 200, 3}, {608, 144, 130, 2}, {141, 384, 150, 2}, {352, 106, 115, 2}};
    const float c = 0.883f, s = -0.469f; // the way the tails go
    uint32_t seed = 9;
    lookscene_page(rgba, acc, 0.05f, 0.16f);
    for (int n = 0; n < 150; n++) {
        const float x = shade_next(&seed, LOOKSCENE_W), y = shade_next(&seed, LOOKSCENE_H);
        lookscene_dot(rgba, x, y, 1 + 0.4f * (n % 2), 1, light, (0.10f + 0.0020f * shade_next(&seed, 100)) * strength);
    }
    for (int n = 0; n < 6; n++) {
        const float x0 = at[n][0], y0 = at[n][1], size = at[n][2], wide = at[n][3];
        for (int y = (int)(y0 + s * size) - 4; y < y0 + 5 && y < LOOKSCENE_H; y++)
            for (int x = (int)x0 - 4; y >= 0 && x < x0 + c * size + 4 && x < LOOKSCENE_W; x++) {
                const float t = (x - x0) * c + (y - y0) * s, off = fabsf((y - y0) * c - (x - x0) * s), left = 1 - t / size;
                if (t >= 0 && left > 0 && off < wide)
                    lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, acc, lookscene_clamp(wide * left - off + 0.5f) * left * sqrtf(left) * 0.62f * strength);
            }
        lookscene_dot(rgba, x0, y0, wide * 4.5f, wide * 4.5f, acc, 0.50f * strength);
        lookscene_dot(rgba, x0, y0, wide * 1.6f, wide * 1.4f, light, 0.60f * strength);
    }
}

static inline void lookscene_papercut(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { SHEETS = 6 };
    static const uint8_t black[3] = {6, 5, 8};
    uint8_t c[SHEETS + 1][3];
    for (int i = 0; i <= SHEETS; i++)
        lookscene_tone(c[i], acc, 0.20f + (0.35f - 0.052f * i - 0.20f) * strength);
    float edge[SHEETS][LOOKSCENE_W];
    for (int x = 0; x < LOOKSCENE_W; x++) {
        const float u = x / 640.0f;
        for (int i = 0; i < SHEETS; i++)
            edge[i][x] = (i == 0 ? 484 : 470 - 72 * i) + 48 * sinf(u * (3.2f + 0.7f * i) + i * 2) + 24 * sinf(u * (7 + i) + i);
    }
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            int first = SHEETS; // from the last sheet that covers the whole pixel: what is under it is not seen
            while (first > 0 && y - edge[first - 1][x] > -0.5f)
                first--;
            memcpy(p, c[first], 3), p[3] = 255;
            for (int i = first; i < SHEETS; i++) {
                const float under = y - edge[i][x];
                if (under > 0 && under < 13)
                    lookscene_mix(p, black, (1 - under / 13) * 0.42f * strength);
                if (under < 0.5f)
                    lookscene_mix(p, c[i + 1], lookscene_clamp(0.5f - under));
            }
        }
}

static inline void lookscene_origami(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const float tones[2][4] = {{0.09f, 0.19f, 0.25f, 0.13f}, {0.25f, 0.15f, 0.07f, 0.17f}};
    static const uint8_t corner[5][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
    lookscene_page(rgba, acc, 0.13f, 0.21f);
    for (int j = 0; j < 6; j++)
        for (int i = 0; i < 8; i++)
            for (int n = 0; n < 4; n++) {
                const float x = i * 80, y = j * 80, page = 0.13f + 0.08f * (y + 40) / 480;
                const float three[6] = {x + corner[n][0] * 80, y + corner[n][1] * 80, x + corner[n + 1][0] * 80, y + corner[n + 1][1] * 80, x + 40, y + 40};
                uint8_t c[3];
                lookscene_tone(c, acc, page + (tones[(i + j) % 2][n] * (0.8f + 0.5f * y / 480) - page) * strength);
                lookscene_triangle(rgba, three, c);
            }
}

static inline void lookscene_crt(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const float rows[4] = {0, 0.40f, 0.72f, 0.40f}; // soft: a screen of another size shows no bands
    float across[LOOKSCENE_W];
    for (int x = 0; x < LOOKSCENE_W; x++)
        across[x] = 0.90f + 0.10f * ((x % 3) - 1);
    for (int y = 0; y < LOOKSCENE_H; y++) {
        const float dy = (y - 239.5f) / 240, off = (y - 326) / 24.0f, line = 1 - rows[y % 4] * strength, band = 0.11f * expf(-off * off) * strength;
        for (int x = 0; x < LOOKSCENE_W; x++) {
            const float dx = (x - 319.5f) / 320, glow = lookscene_clamp(1 - dx * dx * 0.42f - dy * dy * 0.50f);
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            lookscene_tone(p, acc, (0.36f * line + band) * glow * across[x]);
            p[3] = 255;
        }
    }
}

static inline void lookscene_code(uint8_t *rgba, const uint8_t acc[3], const uint8_t light[3], float strength)
{
    enum { SIGNS = 20, ROW = 18 };
    static const uint16_t sign[SIGNS][7] = {
        {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31}, {31, 2, 4, 2, 1, 17, 14}, {2, 6, 10, 18, 31, 2, 2},
        {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8}, {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
        {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
        {2, 4, 8, 16, 8, 4, 2}, {8, 4, 2, 1, 2, 4, 8}, {0, 4, 4, 31, 4, 4, 0}, {0, 0, 31, 0, 31, 0, 0}, {10, 10, 31, 10, 31, 10, 10}};
    uint32_t seed = 20;
    lookscene_page(rgba, acc, 0.05f, 0.07f);
    for (int i = 0; i < 43; i++) {
        int above = -1000; // where the string over this one ends: never one on the other
        for (int part = 0; part < 2; part++) {
            const int count = 7 + (int)shade_next(&seed, 9), foot = part * 270 + (int)shade_next(&seed, 230);
            for (int n = 0; n < count && foot - n * ROW >= above + ROW; n++) // the first one is lit, the others fade
                lookscene_bits(rgba, i * 15 + 3, foot - n * ROW, sign[shade_next(&seed, SIGNS)], 5, 7, 2, n == 0 ? light : acc, (n == 0 ? 0.26f : 0.30f * (1 - n / (float)count)) * strength);
            above = foot;
        }
    }
}

static inline void lookscene_glass(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { CELL = 70 };
    static const uint8_t black[3] = {5, 4, 6};
    float at[9][11][3]; // where each piece is, and its tone
    for (int j = 0; j < 9; j++)
        for (int i = 0; i < 11; i++) {
            at[j][i][0] = (i - 0.5f + 0.15f + 0.7f * shade_noise(i, j + 60)) * CELL;
            at[j][i][1] = (j - 0.5f + 0.15f + 0.7f * shade_noise(i, j + 80)) * CELL;
            at[j][i][2] = 0.09f + 0.24f * shade_noise(i, j + 100);
        }
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            const int ci = (x + CELL / 2) / CELL, cj = (y + CELL / 2) / CELL;
            float near = 1e9f, next = 1e9f;
            const float *a = at[0][0], *b = at[0][1]; // the two nearest
            for (int j = cj > 0 ? cj - 1 : 0; j <= cj + 1 && j < 9; j++)
                for (int i = ci > 0 ? ci - 1 : 0; i <= ci + 1 && i < 11; i++) {
                    const float dx = x - at[j][i][0], dy = y - at[j][i][1], d = dx * dx + dy * dy;
                    if (d < near)
                        next = near, b = a, near = d, a = at[j][i];
                    else if (d < next)
                        next = d, b = at[j][i];
                }
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            const float dx = a[0] - b[0], dy = a[1] - b[1], joint = (next - near) / (2 * sqrtf(dx * dx + dy * dy)); // how far it is
            lookscene_tone(p, acc, (0.20f + (a[2] - 0.20f) * strength) * (0.8f + 0.4f * y / 479));
            lookscene_mix(p, black, lookscene_clamp(2.1f - joint) * (0.35f + 0.65f * strength));
            p[3] = 255;
        }
}

static inline void lookscene_puzzle(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { PIECE = 64, POINTS = 18 };
    float tab[POINTS][2] = {{0, 0}, {0.38f, 0}, {0.41f, 0.05f}};
    for (int i = 0; i < 12; i++) { // the round head
        const float a = (232 - 284 * i / 11.0f) * 0.0174533f;
        tab[3 + i][0] = 0.5f + 0.13f * cosf(a), tab[3 + i][1] = 0.16f + 0.13f * sinf(a);
    }
    tab[15][0] = 0.59f, tab[15][1] = 0.05f, tab[16][0] = 0.62f, tab[16][1] = 0, tab[17][0] = 1, tab[17][1] = 0;
    lookscene_page(rgba, acc, 0.13f, 0.22f);
    lookscene_unmark(rgba);
    for (int j = 0; j < 9; j++)
        for (int i = 0; i < 11; i++)
            for (int down = 0; down < 2; down++) {
                const float side = shade_noise(i + 20 * down, j + 120) < 0.5f ? -PIECE : PIECE, x = i * PIECE - PIECE / 2, y = j * PIECE - 48;
                for (int n = 1; n < POINTS; n++) {
                    const float *a = tab[n - 1], *b = tab[n];
                    if (down)
                        lookscene_line(rgba, x + a[1] * side, y + a[0] * PIECE, x + b[1] * side, y + b[0] * PIECE, 2, 0, NULL, 0);
                    else
                        lookscene_line(rgba, x + a[0] * PIECE, y + a[1] * side, x + b[0] * PIECE, y + b[1] * side, 2, 0, NULL, 0);
                }
            }
    lookscene_marked(rgba, acc, 0.24f * strength);
}

#endif // THEME_LOOK_SCENE_EXTRA_H__
