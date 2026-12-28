// Screen Lab "As in a game": the same pictures at the size of a console's
// screen, given to RetroArch by a core of our own. RetroArch enlarges,
// filters and times them as it does with a game, and nothing is emulated.
// Started by launch.sh, with the test in SCREENLAB_TEST and SCREENLAB_PAGE.
#include <stdio.h>
#include <stdlib.h>

#include "../patterns.h"

// The part of the libretro interface used here
enum { ENV_SET_MESSAGE = 6,
       ENV_SHUTDOWN = 7,
       ENV_SET_PIXEL_FORMAT = 10,
       ENV_SET_SUPPORT_NO_GAME = 18,
       ENV_SET_GEOMETRY = 37 };
enum { PAD_B,
       PAD_Y,
       PAD_SELECT,
       PAD_START,
       PAD_UP,
       PAD_DOWN,
       PAD_LEFT,
       PAD_RIGHT,
       PAD_A,
       PAD_X,
       PAD_COUNT };
#define PIXEL_XRGB8888 1
#define DEVICE_JOYPAD 1

struct retro_message {
    const char *msg;
    unsigned frames;
};
struct retro_system_info {
    const char *library_name, *library_version, *valid_extensions;
    bool need_fullpath, block_extract;
};
struct retro_game_geometry {
    unsigned base_width, base_height, max_width, max_height;
    float aspect_ratio;
};
struct retro_system_timing {
    double fps, sample_rate;
};
struct retro_system_av_info {
    struct retro_game_geometry geometry;
    struct retro_system_timing timing;
};
struct retro_game_info;

typedef bool (*env_cb)(unsigned, void *);
typedef void (*video_cb)(const void *, unsigned, unsigned, size_t);
typedef void (*sample_cb)(int16_t, int16_t);
typedef size_t (*batch_cb)(const int16_t *, size_t);
typedef void (*poll_cb)(void);
typedef int16_t (*state_cb)(unsigned, unsigned, unsigned, unsigned);

static env_cb environ_cb;
static video_cb video;
static batch_cb audio;
static poll_cb input_poll;
static state_cb input_state;

#define MAX_W 320
#define MAX_H 240
#define FPS 60
#define RATE 48000

static const int sizes[][2] = {{256, 224}, {320, 240}, {240, 160}, {160, 144}};
#define NSIZES ((int)(sizeof(sizes) / sizeof(*sizes)))

static uint32_t pixels[MAX_W * MAX_H];
static uint32_t strip[(MAX_W + SCROLL_PERIOD) * (MAX_H + SCROLL_PERIOD)];
static Frame frame = {pixels, 256, 224};
static int test, page, size, speed = 2, offset;
static unsigned moved, count;
static int beep_left;
static int64_t beat_played;
static bool before[PAD_COUNT];

static struct retro_game_geometry geometry(void)
{
    return (struct retro_game_geometry){frame.w, frame.h, MAX_W, MAX_H, (float)frame.w / frame.h};
}

// What is shown, in RetroArch's own message: one line of its letters.
#define LINE 52
static void say(void)
{
    static char s[160];
    const char *what = test == DELAY ? "Hold A: the screen turns white" : test == SOUND ? "Flash and beep together?"
                                                                                       : page_text[test][page];
    int n = snprintf(s, sizeof(s), "%s", what);
    if (test == SCROLL || (test == GHOST && page < 3))
        n += snprintf(s + n, sizeof(s) - n, "  speed %d", speed);
    if (test == SOUND && offset)
        n += snprintf(s + n, sizeof(s) - n, "  %+d ms", offset);
    n += snprintf(s + n, sizeof(s) - n, "  X: %dx%d", frame.w, frame.h);
    if (n + 9 <= LINE)
        snprintf(s + n, sizeof(s) - n, "  B: back");
    environ_cb(ENV_SET_MESSAGE, &(struct retro_message){s, FPS * 3});
}

static void show(int to_page, int to_size)
{
    int n = test_pages(test);
    page = n ? (to_page + n) % n : 0;
    size = to_size % NSIZES;
    if (frame.w != sizes[size][0] || frame.h != sizes[size][1]) {
        frame.w = sizes[size][0];
        frame.h = sizes[size][1];
        struct retro_game_geometry g = geometry();
        environ_cb(ENV_SET_GEOMETRY, &g);
    }
    if (test == SCROLL)
        scroll_strip(strip, frame.w, frame.h, page);
}

static int from_env(const char *name, int below)
{
    const char *s = getenv(name);
    int v = s ? atoi(s) : 0;
    return v >= 0 && v < below ? v : 0;
}

static void draw(bool held)
{
    int64_t now = (int64_t)count * 1000000 / FPS;
    int off = beat_offset(now, BEAT_US);
    switch (test) {
    case COLORS:
        draw_colors(&frame, page);
        break;
    case SOLID:
        fill(&frame, 0, 0, frame.w, frame.h, solid_color[page]);
        break;
    case SHARP:
        draw_sharp(&frame, page);
        break;
    case LIGHT:
        draw_light(&frame, page);
        break;
    case SCROLL:
        draw_scroll(&frame, strip, page, moved);
        break;
    case GHOST:
        draw_ghost(&frame, page, moved, count);
        break;
    case DELAY:
        fill(&frame, 0, 0, frame.w, frame.h, held ? 0xffffff : 0x1c1c1e);
        break;
    default: // a square that lights up, and one that passes over the mark
        fill(&frame, 0, 0, frame.w, frame.h, 0x1c1c1e);
        fill(&frame, frame.w / 2 - 30, frame.h / 4 - 15, 60, 60, now >= BEAT_US && off >= 0 && off < 60000 ? 0xffffff : 0x2e2e31);
        fill(&frame, 10, frame.h * 3 / 4, frame.w - 20, 2, 0x6e6e73);
        fill(&frame, frame.w / 2 - 1, frame.h * 3 / 4 - 10, 2, 22, 0xffffff);
        fill(&frame, frame.w / 2 - 4 + (int)((int64_t)off * (frame.w / 2 - 14) / (BEAT_US / 2)), frame.h * 3 / 4 - 3, 8, 8, 0xc63a59);
    }
}

void retro_run(void)
{
    bool now[PAD_COUNT], hit[PAD_COUNT];
    input_poll();
    for (int i = 0; i < PAD_COUNT; i++) {
        now[i] = input_state(0, DEVICE_JOYPAD, 0, i) != 0;
        hit[i] = now[i] && !before[i] && count > 0; // not a key held since before
        before[i] = now[i];
    }
    if (hit[PAD_B])
        environ_cb(ENV_SHUTDOWN, NULL);
    int d = hit[PAD_RIGHT] - hit[PAD_LEFT], up = hit[PAD_UP] - hit[PAD_DOWN];
    if (d && test == SOUND)
        offset = offset + d * 5 > 300 ? 300 : offset + d * 5 < -300 ? -300
                                                                    : offset + d * 5;
    else if (d || hit[PAD_X])
        show(page + d, size + hit[PAD_X]);
    if (up)
        speed = speed + up < 1 ? 1 : speed + up > 16 ? 16
                                                     : speed + up;
    if (d || up || hit[PAD_X] || count == 30) // RetroArch's own come first
        say();

    draw(now[PAD_A]);
    video(pixels, frame.w, frame.h, (size_t)frame.w * 4);

    static int16_t samples[RATE / FPS * 2];
    if (test == SOUND)
        beep_samples(samples, RATE / FPS, RATE, (int64_t)count * 1000000 / FPS, BEAT_US, (int64_t)offset * 1000, &beep_left, &beat_played);
    audio(samples, RATE / FPS);
    moved += speed;
    count++;
}

void retro_set_environment(env_cb cb)
{
    bool yes = true;
    environ_cb = cb;
    cb(ENV_SET_SUPPORT_NO_GAME, &yes);
}

bool retro_load_game(const struct retro_game_info *game)
{
    int format = PIXEL_XRGB8888;
    (void)game;
    if (!environ_cb(ENV_SET_PIXEL_FORMAT, &format))
        return false;
    moved = count = 0;
    offset = beep_left = 0;
    beat_played = -1;
    test = from_env("SCREENLAB_TEST", NTESTS);
    show(from_env("SCREENLAB_PAGE", 6), 0);
    return true;
}

void retro_get_system_info(struct retro_system_info *info)
{
    *info = (struct retro_system_info){"Screen Lab", "1.0", "", false, false};
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    *info = (struct retro_system_av_info){geometry(), {FPS, RATE}};
}

void retro_set_video_refresh(video_cb cb) { video = cb; }
void retro_set_audio_sample(sample_cb cb) { (void)cb; }
void retro_set_audio_sample_batch(batch_cb cb) { audio = cb; }
void retro_set_input_poll(poll_cb cb) { input_poll = cb; }
void retro_set_input_state(state_cb cb) { input_state = cb; }
unsigned retro_api_version(void) { return 1; }
unsigned retro_get_region(void) { return 0; }
void retro_init(void) {}
void retro_deinit(void) {}
void retro_reset(void) {}
void retro_unload_game(void) {}
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port, (void)device; }
bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t n) { return (void)type, (void)info, (void)n, false; }
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *data, size_t n) { return (void)data, (void)n, false; }
bool retro_unserialize(const void *data, size_t n) { return (void)data, (void)n, false; }
void *retro_get_memory_data(unsigned id) { return (void)id, NULL; }
size_t retro_get_memory_size(unsigned id) { return (void)id, 0; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool on, const char *code) { (void)i, (void)on, (void)code; }
