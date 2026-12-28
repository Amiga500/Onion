#ifndef GALLERY_PICTURES_H__
#define GALLERY_PICTURES_H__

// The pictures as small ones for the grid and as large as the screen, read
// on the side: the keys never wait for one. The last ones stay in memory.
// Include after canvas_picture.h.

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define GP_W 176
#define GP_H 110
#define GP_SMALL 54 // 4 MB
#define GP_LARGE 4  // 5 MB: the one shown, those beside it, one just left
#define GP_WANTS 32

typedef struct {
    char *path; // NULL: free
    bool large;
    int w, h;
    uint32_t *px; // NULL: why it cannot be shown
    const char *why;
    unsigned used;
} GpPicture;

typedef struct {
    const char *path; // stays valid until the next gp_ask()
    bool large;
} GpWant;

static struct {
    GpPicture small[GP_SMALL], large[GP_LARGE];
    GpWant want[GP_WANTS];
    int wants;
    unsigned clock, fresh; // fresh: goes up with each one read
    bool stop;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t more;
} gp = {.lock = PTHREAD_MUTEX_INITIALIZER, .more = PTHREAD_COND_INITIALIZER};

// The caller has gp.lock
static GpPicture *gp_find(const char *path, bool large)
{
    GpPicture *l = large ? gp.large : gp.small;
    for (int i = 0; i < (large ? GP_LARGE : GP_SMALL); i++)
        if (l[i].path && strcmp(l[i].path, path) == 0) {
            l[i].used = ++gp.clock;
            return &l[i];
        }
    return NULL;
}

static void gp_drop(GpPicture *p)
{
    free(p->path);
    free(p->px);
    memset(p, 0, sizeof(*p));
}

static GpPicture gp_read(const char *path, bool large)
{
    GpPicture p = {.path = strdup(path), .large = large};
    int w, h;
    unsigned char *px = picture_read(path, CUI_RGB(0, 0, 0), &w, &h, &p.why);
    if (px) {
        picture_size(w, h, large ? CUI_W : GP_W, large ? CUI_H : GP_H, &p.w, &p.h);
        p.px = malloc((size_t)p.w * p.h * 4);
        if (p.px)
            picture_scale(px, w, h, p.px, p.w, p.w, p.h);
        stbi_image_free(px);
    }
    return p;
}

static void *gp_work(void *unused)
{
    (void)unused;
    pthread_mutex_lock(&gp.lock);
    while (!gp.stop) {
        char *path = NULL;
        bool large = false;
        for (int i = 0; i < gp.wants && !path; i++)
            if (!gp_find(gp.want[i].path, gp.want[i].large)) {
                path = strdup(gp.want[i].path);
                large = gp.want[i].large;
            }
        if (!path) {
            pthread_cond_wait(&gp.more, &gp.lock);
            continue;
        }
        pthread_mutex_unlock(&gp.lock);
        GpPicture p = gp_read(path, large);
        free(path);
        pthread_mutex_lock(&gp.lock);
        if (!p.path) { // no memory at all
            free(p.px);
            gp.wants = 0;
            continue;
        }
        GpPicture *l = large ? gp.large : gp.small, *to = l;
        for (int i = 1; i < (large ? GP_LARGE : GP_SMALL) && to->path; i++)
            if (!l[i].path || l[i].used < to->used)
                to = &l[i];
        gp_drop(to);
        *to = p;
        to->used = ++gp.clock;
        gp.fresh++;
    }
    pthread_mutex_unlock(&gp.lock);
    return NULL;
}

static bool gp_open(void)
{
    return pthread_create(&gp.thread, NULL, gp_work, NULL) == 0;
}

// What is wanted from now on, the first first
static void gp_ask(const GpWant *w, int n)
{
    pthread_mutex_lock(&gp.lock);
    n = n > GP_WANTS ? GP_WANTS : n;
    if (n)
        memcpy(gp.want, w, n * sizeof(*w));
    gp.wants = n;
    pthread_cond_signal(&gp.more);
    pthread_mutex_unlock(&gp.lock);
}

// Another file has its name now, or none
static void gp_forget(const char *path)
{
    pthread_mutex_lock(&gp.lock);
    gp.wants = 0;
    for (int k = 0; k < 2; k++) {
        GpPicture *p = gp_find(path, k == 1);
        if (p)
            gp_drop(p);
    }
    pthread_mutex_unlock(&gp.lock);
}

static void gp_close(void)
{
    pthread_mutex_lock(&gp.lock);
    gp.stop = true;
    pthread_cond_signal(&gp.more);
    pthread_mutex_unlock(&gp.lock);
    pthread_join(gp.thread, NULL);
    for (int i = 0; i < GP_SMALL; i++)
        gp_drop(&gp.small[i]);
    for (int i = 0; i < GP_LARGE; i++)
        gp_drop(&gp.large[i]);
}

#endif // GALLERY_PICTURES_H__
