#ifndef THEME_LOOK_SCENE_MORE_H__
#define THEME_LOOK_SCENE_MORE_H__

// Fourteen more backgrounds for look_scene.h, which includes this: from Dunes
// on. Each starts from a page, the accent on black from top to foot, and
// draws on it; strength is how far the drawing goes from the page.

// The accent on black, k of it
static inline void lookscene_tone(uint8_t out[3], const uint8_t acc[3], float k)
{
    out[0] = 11, out[1] = 10, out[2] = 13;
    lookscene_mix(out, acc, lookscene_clamp(k));
}

static inline void lookscene_page(uint8_t *rgba, const uint8_t acc[3], float top, float foot)
{
    for (int y = 0; y < LOOKSCENE_H; y++) {
        uint8_t row[3];
        lookscene_tone(row, acc, top + (foot - top) * y / 479.0f);
        for (int x = 0; x < LOOKSCENE_W; x++, rgba += 4)
            rgba[0] = row[0], rgba[1] = row[1], rgba[2] = row[2], rgba[3] = 255;
    }
}

// The noise at the corners of the squares a point is in: the same for the
// points near it, so it is kept from one to the next
typedef struct {
    int x[3], y[3];
    float at[3][4];
} LookCorners;
#define LOOKSCENE_NO_CORNERS {{-9999, -9999, -9999}, {0, 0, 0}, {{0}}}

// Clouds, 0..1: noise at a few sizes, 3 at most, each turned from the one
// before, so that its squares do not show
static inline float lookscene_cloudNear(LookCorners *near, float x, float y, int octaves)
{
    float sum = 0, all = 0, size = 1;
    for (int o = 0; o < octaves; o++, size *= 0.5f) {
        const float turned = x * 1.6f - y * 1.2f;
        y = x * 1.2f + y * 1.6f, x = turned;
        const int ix = (int)floorf(x), iy = (int)floorf(y);
        float fx = x - ix, fy = y - iy, *at = near->at[o];
        fx *= fx * (3 - 2 * fx), fy *= fy * (3 - 2 * fy);
        if (ix != near->x[o] || iy != near->y[o]) {
            near->x[o] = ix, near->y[o] = iy;
            at[0] = shade_noise(ix, iy + 97 * o), at[1] = shade_noise(ix + 1, iy + 97 * o);
            at[2] = shade_noise(ix, iy + 1 + 97 * o), at[3] = shade_noise(ix + 1, iy + 1 + 97 * o);
        }
        sum += size * (at[0] + (at[1] - at[0]) * fx + (at[2] - at[0] + (at[0] - at[1] - at[2] + at[3]) * fx) * fy);
        all += size;
    }
    return sum / all;
}

static inline float lookscene_cloud(float x, float y, int octaves)
{
    LookCorners none = LOOKSCENE_NO_CORNERS;
    return lookscene_cloudNear(&none, x, y, octaves);
}

static inline float lookscene_between(uint32_t *seed, float from, float to)
{
    return from + (to - from) * shade_next(seed, 10000) / 9999.0f;
}

// Small round lights, soft px at the edge
static inline void lookscene_dot(uint8_t *rgba, float cx, float cy, float radius, float soft, const uint8_t c[3], float k)
{
    for (int y = (int)floorf(cy - radius); y <= cy + radius + 1; y++)
        for (int x = (int)floorf(cx - radius); x <= cx + radius + 1; x++) {
            if (x < 0 || y < 0 || x >= LOOKSCENE_W || y >= LOOKSCENE_H)
                continue;
            const float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
            const float on = lookscene_clamp((radius - d) / soft + (soft > 1 ? 0 : 0.5f));
            lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, c, k * on);
        }
}

// A triangle: over its neighbours by less than a pixel, so that no page
// shows between the two and the edge is smooth. c NULL: only marked, in the
// alpha, for lookscene_marked()
static inline void lookscene_triangle(uint8_t *rgba, const float at[6], const uint8_t *c)
{
    float nx[3], ny[3], n0[3];
    const float turn = (at[2] - at[0]) * (at[5] - at[1]) - (at[3] - at[1]) * (at[4] - at[0]);
    if (fabsf(turn) < 0.01f)
        return;
    for (int i = 0; i < 3; i++) { // how far inside each edge
        const float *a = at + i * 2, *b = at + (i + 1) % 3 * 2;
        const float dx = b[0] - a[0], dy = b[1] - a[1], size = (turn > 0 ? 1 : -1) * sqrtf(dx * dx + dy * dy);
        nx[i] = -dy / size, ny[i] = dx / size;
        n0[i] = -(a[0] * nx[i] + a[1] * ny[i]);
    }
    const int x0 = (int)floorf(fminf(at[0], fminf(at[2], at[4]))) - 1, x1 = (int)ceilf(fmaxf(at[0], fmaxf(at[2], at[4]))) + 1;
    const int y0 = (int)floorf(fminf(at[1], fminf(at[3], at[5]))) - 1, y1 = (int)ceilf(fmaxf(at[1], fmaxf(at[3], at[5]))) + 1;
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < LOOKSCENE_H; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < LOOKSCENE_W; x++) {
            const float in = fminf(fminf(x * nx[0] + y * ny[0] + n0[0], x * nx[1] + y * ny[1] + n0[1]), x * nx[2] + y * ny[2] + n0[2]);
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            if (c != NULL) {
                if (in > -1)
                    lookscene_mix(p, c, lookscene_clamp(in + 1));
            }
            else if (in > -0.5f && p[3] < 255 * lookscene_clamp(in + 0.5f))
                p[3] = (uint8_t)(255 * lookscene_clamp(in + 0.5f));
        }
}

// Lines. soft 0: wide px across; else fading out at that distance. c NULL:
// only marked, so that nothing is drawn twice where two meet
static inline void lookscene_line(uint8_t *rgba, float ax, float ay, float bx, float by, float wide, float soft, const uint8_t *c, float k)
{
    const float reach = soft > 0 ? soft : wide / 2 + 1, dx = bx - ax, dy = by - ay, size = dx * dx + dy * dy + 0.0001f;
    const int x0 = (int)(fminf(ax, bx) - reach), x1 = (int)(fmaxf(ax, bx) + reach + 1);
    const int y0 = (int)(fminf(ay, by) - reach), y1 = (int)(fmaxf(ay, by) + reach + 1);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < LOOKSCENE_H; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < LOOKSCENE_W; x++) {
            const float t = lookscene_clamp(((x - ax) * dx + (y - ay) * dy) / size);
            const float ox = x - ax - t * dx, oy = y - ay - t * dy, far = ox * ox + oy * oy;
            if (far > reach * reach)
                continue;
            float on = soft > 0 ? 1 - sqrtf(far) / soft : lookscene_clamp(wide / 2 + 0.5f - sqrtf(far));
            if (soft > 0)
                on *= on;
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            if (c != NULL)
                lookscene_mix(p, c, on * k);
            else if (p[3] < on * 255)
                p[3] = (uint8_t)(on * 255);
        }
}

static inline void lookscene_unmark(uint8_t *rgba)
{
    for (size_t i = 0; i < (size_t)LOOKSCENE_W * LOOKSCENE_H; i++)
        rgba[i * 4 + 3] = 0;
}

// What was marked, in one color; the alpha is a picture's again
static inline void lookscene_marked(uint8_t *rgba, const uint8_t c[3], float k)
{
    for (size_t i = 0; i < (size_t)LOOKSCENE_W * LOOKSCENE_H; i++, rgba += 4) {
        if (rgba[3] > 0)
            lookscene_mix(rgba, c, k * rgba[3] / 255.0f);
        rgba[3] = 255;
    }
}

// Lightning: a bolt and, now and then, a smaller one from it
static inline void lookscene_bolt(uint8_t *rgba, uint32_t *seed, float x, float y, float lean, int steps, float wide, float soft)
{
    for (int i = 0; i < steps; i++, wide *= 0.965f) {
        const float nx = x + lookscene_between(seed, -17, 17) + lean, ny = y + lookscene_between(seed, 10, 23);
        lookscene_line(rgba, x, y, nx, ny, fmaxf(wide, 1), soft, NULL, 0);
        x = nx, y = ny;
        if (shade_next(seed, 100) < 17 && wide > 1.6f) {
            const int more = 4 + (int)shade_next(seed, 6); // on its own line: C doesn't say which argument comes first
            const float side = shade_next(seed, 2) ? 13 : -13;
            lookscene_bolt(rgba, seed, x, y, side, more, wide * 0.55f, soft);
        }
    }
}

static inline void lookscene_dunes(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    const float near = 0.45f + 0.55f * strength;
    static const float base[4] = {240, 298, 355, 422}, high[4] = {24, 34, 38, 34}, tone[4] = {0.30f, 0.24f, 0.17f, 0.10f};
    lookscene_page(rgba, acc, 0.10f, 0.22f);
    float edge[4][LOOKSCENE_W];
    for (int i = 0; i < 4; i++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            const float u = x / 640.0f;
            edge[i][x] = base[i] + high[i] * (sinf(u * (6 + i * 1.6f) + i * 1.9f) + 0.35f * sinf(u * 9 + i));
        }
    for (int y = 0; y < LOOKSCENE_H; y++) {
        const float page = 0.10f + 0.12f * y / 479; // a light drawing is nearer the page's tone, not see-through
        for (int x = 0; x < LOOKSCENE_W; x++) {
            int i = 3; // from the last dune that covers the whole pixel: what is under it is not seen
            while (i >= 0 && y - edge[i][x] + 0.5f < 1)
                i--;
            for (i = i < 0 ? 0 : i; i < 4; i++) {
                if (y < (int)edge[i][x])
                    continue;
                uint8_t sand[3];
                lookscene_tone(sand, acc, tone[i] * (0.45f + lookscene_clamp(1 - (y - edge[i][x]) / 106)) * near + page * (1 - near));
                lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, sand, lookscene_clamp(y - edge[i][x] + 0.5f));
            }
        }
    }
}

static inline void lookscene_sunset(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    const int sea = 384;
    lookscene_page(rgba, acc, 0.05f, 0.30f);
    for (int y = 190; y < LOOKSCENE_H; y++) {
        const float cut = y > 269 ? fmodf(y - 269, 19) - (y - 269) * 0.085f - 1.5f : 9; // below 0: between two stripes
        const float low = (y - sea) / 96.0f;
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4, c[3];
            if (y < sea) {
                const float d = sqrtf((x - 319.5f) * (x - 319.5f) + (y - 317.0f) * (y - 317.0f));
                lookscene_tone(c, acc, 0.60f - 0.30f * lookscene_clamp((y - 197) / 173.0f));
                lookscene_mix(p, c, lookscene_clamp(120.5f - d) * lookscene_clamp(cut + 0.5f) * strength);
                continue;
            }
            lookscene_tone(p, acc, 0.12f - 0.06f * low);
            if (y % 11 < 4 && fabsf(x - 319.5f) < 101 - 24 * low) {
                lookscene_tone(c, acc, 0.42f);
                lookscene_mix(p, c, 0.8f * (1 - low) * strength);
            }
        }
    }
}

static inline void lookscene_lightning(uint8_t *rgba, const uint8_t acc[3], const uint8_t light[3], float strength)
{
    LookCorners near = LOOKSCENE_NO_CORNERS;
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++)
            lookscene_tone(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, acc, 0.07f + 0.20f * lookscene_cloudNear(&near, x / 300.0f, y / 190.0f, 3) * (1.2f - y / 479.0f));
    for (int glow = 1; glow >= 0; glow--) { // the light around them, then the bolts
        uint32_t seed = 4;
        lookscene_unmark(rgba);
        lookscene_bolt(rgba, &seed, 436, -5, -2, 30, 4.5f, glow ? 42 : 0);
        lookscene_bolt(rgba, &seed, 128, -5, 4, 18, 3, glow ? 42 : 0);
        lookscene_marked(rgba, glow ? acc : light, (glow ? 0.40f : 0.55f) * strength);
    }
}

// The ground of Terrain, higher at the sides
static inline float lookscene_ground(float t, float z)
{
    const float high = lookscene_cloud(t * 5 + 3, z * 3 + 11, 3) - 0.30f, side = 0.05f + 9 * (t - 0.5f) * (t - 0.5f);
    return 480 * (0.40f + 0.68f * powf(z, 1.7f)) - 252 * (0.35f + 0.65f * z) * (high > 0 ? high : 0) * fminf(1.5f, side);
}

enum { LOOKSCENE_NET_ROWS = 34, LOOKSCENE_NET_POINTS = 61 };

// Where one of its rows, wide px, is seen at x; how steep it is there
static inline float lookscene_netAt(const float row[LOOKSCENE_NET_POINTS], float wide, int x, float *slope)
{
    const float at = ((x - 319.5f) / wide + 0.5f) * (LOOKSCENE_NET_POINTS - 1);
    const int q = at < 0 ? 0 : at >= LOOKSCENE_NET_POINTS - 1 ? LOOKSCENE_NET_POINTS - 2 : (int)at;
    *slope = (row[q + 1] - row[q]) * (LOOKSCENE_NET_POINTS - 1) / wide;
    return row[q] + (row[q + 1] - row[q]) * (at - q);
}

static inline void lookscene_terrain(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { ROWS = LOOKSCENE_NET_ROWS, POINTS = LOOKSCENE_NET_POINTS };
    float net[ROWS][POINTS];
    lookscene_page(rgba, acc, 0.05f, 0.16f);
    for (int j = 0; j < ROWS; j++)
        for (int q = 0; q < POINTS; q++)
            net[j][q] = lookscene_ground(q / (POINTS - 1.0f), j / (ROWS - 1.0f));
    for (int j = 0; j < ROWS; j++) { // from the far end
        const float z = j / (ROWS - 1.0f), wide = 640 * (1 + 1.1f * z), next = wide + 704.0f / (ROWS - 1), before = wide - 704.0f / (ROWS - 1);
        uint8_t earth[3], line[3];
        lookscene_tone(earth, acc, 0.105f + (0.06f * z - 0.055f) * strength);
        lookscene_tone(line, acc, 0.22f + 0.30f * z);
        for (int x = 0; x < LOOKSCENE_W; x++) {
            float slope, unused, foot = LOOKSCENE_H;
            const float edge = lookscene_netAt(net[j], wide, x, &slope), across = sqrtf(1 + slope * slope);
            if (j + 1 < ROWS) // the next one covers the rest
                foot = fmaxf(edge, lookscene_netAt(net[j + 1], next, x, &unused)) + 2 + across;
            for (int y = edge - across < 1 ? 0 : (int)(edge - across); y < foot && y < LOOKSCENE_H; y++) {
                uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
                lookscene_mix(p, earth, lookscene_clamp(y - edge + 0.5f));
                const float on = 1.1f - fabsf(y - edge) / across;
                if (on > 0)
                    lookscene_mix(p, line, lookscene_clamp(on) * strength);
            }
        }
        for (int q = 0; j > 0 && q < POINTS; q += 2) { // to the row behind, where it is seen
            const float t = q / (POINTS - 1.0f) - 0.5f;
            if (net[j][q] > net[j - 1][q])
                lookscene_line(rgba, 319.5f + t * before, net[j - 1][q], 319.5f + t * wide, net[j][q], 1, 0, line, 0.7f * strength);
        }
    }
}

static inline void lookscene_constellations(uint8_t *rgba, const uint8_t acc[3], const uint8_t light[3], float strength)
{
    enum { STARS = 62 };
    float at[STARS][2];
    uint32_t seed = 23;
    int count = 0;
    lookscene_page(rgba, acc, 0.06f, 0.17f);
    for (int tries = 0; count < STARS && tries < 4000; tries++) { // not too near one another
        const float x = shade_next(&seed, LOOKSCENE_W), y = shade_next(&seed, LOOKSCENE_H);
        int free_place = 1;
        for (int i = 0; i < count && free_place; i++)
            free_place = (x - at[i][0]) * (x - at[i][0]) + (y - at[i][1]) * (y - at[i][1]) > 46 * 46;
        if (free_place)
            at[count][0] = x, at[count++][1] = y;
    }
    lookscene_unmark(rgba);
    for (int i = 0; i < count; i++) // each to the two nearest
        for (int n = 0, last = -1; n < 2; n++) {
            int near = -1;
            float best = 1e9f;
            for (int j = 0; j < count; j++) {
                const float d = (at[i][0] - at[j][0]) * (at[i][0] - at[j][0]) + (at[i][1] - at[j][1]) * (at[i][1] - at[j][1]);
                if (j != i && j != last && d < best)
                    best = d, near = j;
            }
            if (near < 0)
                break;
            lookscene_line(rgba, at[i][0], at[i][1], at[near][0], at[near][1], 1, 0, NULL, 0);
            last = near;
        }
    lookscene_marked(rgba, acc, 0.36f * strength);
    for (int i = 0; i < count; i++) {
        const float size = 1.5f + 0.5f * (i * 7 % 5);
        lookscene_dot(rgba, at[i][0], at[i][1], size * 3, size * 3, acc, 0.45f * strength);
        lookscene_dot(rgba, at[i][0], at[i][1], size, 1, light, 0.62f * strength);
    }
}

static inline void lookscene_lowpoly(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { ACROSS = 13, DOWN = 8 };
    float at[DOWN + 1][ACROSS + 1][2];
    uint32_t seed = 39;
    lookscene_page(rgba, acc, 0.10f, 0.27f);
    for (int j = 0; j <= DOWN; j++)
        for (int i = 0; i <= ACROSS; i++) {
            at[j][i][0] = (i + (j % 2 ? 0.5f : 0) - 1.1f + lookscene_between(&seed, -0.3f, 0.3f)) * 640 / (ACROSS - 2.2f);
            at[j][i][1] = (j + (j > 0 && j < DOWN ? lookscene_between(&seed, -0.28f, 0.28f) : 0)) * 60;
        }
    at[0][0][1] = 0;
    for (int j = 0; j < DOWN; j++)
        for (int i = 0; i < ACROSS; i++)
            for (int half = 0; half < 2; half++) {
                const float *a = at[j][i], *b = at[j][i + 1], *c = at[j + 1][i], *d = at[j + 1][i + 1];
                const float *t[3] = {j % 2 && half ? a : j % 2 ? a : half ? b : a, j % 2 && half ? d : half ? d : b, j % 2 && !half ? d : c};
                const float three[6] = {t[0][0], t[0][1] - (j == 0), t[1][0], t[1][1], t[2][0], t[2][1]};
                const float page = 0.10f + 0.17f * (t[0][1] + t[1][1] + t[2][1]) / 1440;
                uint8_t tone[3];
                lookscene_tone(tone, acc, page + lookscene_between(&seed, -0.055f, 0.085f) * strength);
                lookscene_triangle(rgba, three, tone);
            }
}

static inline void lookscene_equalizer(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.06f, 0.12f);
    for (int i = 0; i < 40; i++) {
        const float high = 0.16f + 0.42f * fabsf(sinf(i * 0.47f) * cosf(i * 0.21f + 0.8f)) + 0.10f * shade_noise(i, 54);
        for (int n = 0; n * 10 < high * 480; n++)
            lookscene_rect(rgba, i * 16 + 1, 480 - 10 * (n + 1), 13, 7, acc, (0.12f + 0.30f * fminf(1, n / 29.0f)) * strength);
    }
}

static inline void lookscene_bricks(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    for (int y = 0; y < LOOKSCENE_H; y++) {
        const int row = y / 30, in = y % 30;
        const float down = 0.8f + 0.4f * y / 479.0f;
        uint8_t joint[3], wall[3];
        lookscene_tone(joint, acc, 0.05f * down + 0.12f * down * (1 - strength));
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            const int at = x + (row % 2) * 35;
            const uint8_t *c = joint;
            if (in >= 2 && at % 70 >= 2) {
                const float tone = 0.15f + 0.12f * shade_noise(at / 70, row + 47) + (in == 2 ? 0.07f : 0); // lit from above
                lookscene_tone(wall, acc, (0.17f + (tone - 0.17f) * strength) * down);
                c = wall;
            }
            p[0] = c[0], p[1] = c[1], p[2] = c[2], p[3] = 255;
        }
    }
}

static inline void lookscene_maze(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    enum { ACROSS = 33, DOWN = 25 };
    uint8_t open[DOWN * 2 + 1][ACROSS * 2 + 1];
    uint16_t path[ACROSS * DOWN];
    int count = 1;
    uint32_t seed = 9;
    memset(open, 0, sizeof(open));
    open[1][1] = 1, path[0] = 0;
    while (count > 0) { // dug from the corner, back a step where it is shut
        static const int go[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const int x = path[count - 1] % ACROSS, y = path[count - 1] / ACROSS, first = (int)shade_next(&seed, 4);
        int turn = 0;
        for (; turn < 4; turn++) {
            const int nx = x + go[(first + turn) % 4][0], ny = y + go[(first + turn) % 4][1];
            if (nx < 0 || ny < 0 || nx >= ACROSS || ny >= DOWN || open[ny * 2 + 1][nx * 2 + 1])
                continue;
            open[ny * 2 + 1][nx * 2 + 1] = open[y + ny + 1][x + nx + 1] = 1;
            path[count++] = (uint16_t)(ny * ACROSS + nx);
            break;
        }
        if (turn == 4)
            count--;
    }
    lookscene_page(rgba, acc, 0.07f, 0.10f);
    for (int y = 0; y < 48; y++)
        for (int x = 0; x < 64; x++)
            if (!open[y][x])
                lookscene_rect(rgba, x * 10, y * 10, 10, 10, acc, (0.10f + 0.17f * y / 47) * strength);
}

// A pad's cross and its four buttons, in turn
static inline void lookscene_gamepads(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.20f, 0.08f);
    for (int j = 0; j < 6; j++)
        for (int i = -1; i < 6; i++) {
            const int x0 = i * 125 + (j % 2 ? 62 : 0) + 30, y0 = j * 87 + 10;
            for (int y = y0 < 1 ? 0 : y0 - 1; y < y0 + 58 && y < LOOKSCENE_H; y++)
                for (int x = x0 < 1 ? 0 : x0 - 1; x < x0 + 58 && x < LOOKSCENE_W; x++) {
                    float d; // from the edge, below 0 inside
                    if ((i + j) % 2)
                        d = fminf(shade_distance(x, y, x0, y0 + 19, 56, 18, 4.5f), shade_distance(x, y, x0 + 19, y0, 18, 56, 4.5f));
                    else {
                        const float a = fabsf(x + 0.5f - x0 - 28), b = fabsf(y + 0.5f - y0 - 28), far = fmaxf(a, b) - 19, side = fminf(a, b);
                        d = sqrtf(far * far + side * side) - 9.5f;
                    }
                    lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, acc, 0.24f * lookscene_clamp(1.75f - fabsf(d + 1.25f)) * strength);
                }
        }
}

static inline void lookscene_pines(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    const float near = 0.45f + 0.55f * strength;
    static const float foot[3] = {298, 384, 480}, high[3] = {96, 144, 202}, tone[3] = {0.19f, 0.12f, 0.05f};
    uint32_t seed = 36;
    lookscene_page(rgba, acc, 0.12f, 0.38f);
    for (int i = 0; i < 3; i++) {
        uint8_t c[3];
        lookscene_unmark(rgba);
        for (float x = -20; x < LOOKSCENE_W + 20;) {
            const float h = high[i] * lookscene_between(&seed, 0.65f, 1.1f), top = foot[i] + lookscene_between(&seed, -6, 6) - h;
            for (int part = 0; part < 5; part++) {
                const float y = top + h * part * 0.17f, w = h * (0.07f + 0.045f * part);
                const float three[6] = {x, y, x + w, y + h * 0.30f, x - w, y + h * 0.30f};
                lookscene_triangle(rgba, three, NULL);
            }
            x += h * lookscene_between(&seed, 0.30f, 0.62f);
        }
        for (size_t p = (size_t)(foot[i] - 17) * LOOKSCENE_W; p < (size_t)LOOKSCENE_W * LOOKSCENE_H; p++)
            rgba[p * 4 + 3] = 255;
        lookscene_tone(c, acc, tone[i] * near + 0.30f * (1 - near)); // light: nearer the page's tone, not see-through
        lookscene_marked(rgba, c, 1);
    }
}

static inline void lookscene_snow(uint8_t *rgba, const uint8_t acc[3], const uint8_t light[3], float strength)
{
    static const struct {
        int count;
        float size, soft, k;
    } flakes[3] = {{170, 1.4f, 1, 0.42f}, {75, 3.4f, 2.4f, 0.42f}, {20, 10, 9, 0.34f}};
    uint32_t seed = 37;
    lookscene_page(rgba, acc, 0.12f, 0.30f);
    for (int i = 0; i < 3; i++)
        for (int n = 0; n < flakes[i].count; n++) {
            const float x = shade_next(&seed, LOOKSCENE_W), y = shade_next(&seed, LOOKSCENE_H);
            lookscene_dot(rgba, x, y, flakes[i].size, flakes[i].soft, light, flakes[i].k * strength);
        }
}

static inline void lookscene_triangles(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    static const float more[5] = {0, 0, 0.03f, 0.07f, 0.14f};
    uint32_t seed = 40;
    lookscene_page(rgba, acc, 0.10f, 0.12f);
    for (int j = 0; j < 13; j++)
        for (int i = -1; i < 30; i++) {
            const float x = i * 23 - (j % 2 ? 23 : 0), y = j * 40, up[6] = {x, y + 40, x + 23, y, x + 46, y + 40}, down[6] = {x, y, x + 46, y, x + 23, y + 40};
            uint8_t c[3];
            const float tone = (i % 2 ? 0.03f : 0) - 0.02f + more[shade_next(&seed, 5)] * (0.4f + 0.8f * y / 480);
            lookscene_tone(c, acc, 0.10f + tone * strength);
            lookscene_triangle(rgba, i % 2 ? down : up, c);
        }
}

static inline void lookscene_halftone(uint8_t *rgba, const uint8_t acc[3], float strength)
{
    lookscene_page(rgba, acc, 0.06f, 0.12f);
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            const float a = (x + y) * 0.70711f / 15, b = (x - y + 480) * 0.70711f / 15, u = (a - floorf(a) - 0.5f) * 15, v = (b - floorf(b) - 0.5f) * 15;
            const float size = 1 + 5.5f * lookscene_clamp(1.15f * y / 480 - 0.05f + 0.18f * sinf(x / 128.0f));
            lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, acc, 0.30f * lookscene_clamp(size - sqrtf(u * u + v * v) + 0.5f) * strength);
        }
}

#endif // THEME_LOOK_SCENE_MORE_H__
