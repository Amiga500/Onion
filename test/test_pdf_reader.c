/* PDF Reader: engine.h (pages drawn on the side, with a stand-in for Poppler
 * and cairo) and light.h (the light copies, with a stand-in for pdflight). */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "onion_test.h"

static char dir[200], meminfo[240];
static unsigned long long card_free = 1ull << 40;

static int fake_statvfs(const char *path, struct statvfs *v)
{
    (void)path;
    memset(v, 0, sizeof(*v));
    v->f_bavail = card_free;
    v->f_frsize = 1;
    return 0;
}
#define statvfs(path, v) fake_statvfs(path, v)
#define EN_MEMINFO meminfo
#include "../src/pdfReader/engine.h"
#include "../src/pdfReader/light.h"
#undef statvfs

/* ---- Poppler, cairo and GLib, as much as engine.h needs ---- */

struct _PopplerDocument {
    int pages;
    bool has_words;
};
struct _PopplerPage {
    int number;
    PopplerDocument *doc;
};
static int documents, bad_page = -1, wide_page = -1;
static int drawn[4000], drawn_n, fonts_told;
static double drawn_scale;

void pdf_fonts(void) { fonts_told = documents; } // after the PDF is opened
char *g_filename_to_uri(const char *name, const char *host, GError **e)
{
    (void)host;
    (void)e;
    return strdup(name);
}
void g_free(void *p) { free(p); }
void g_object_unref(void *o) { free(o); }
PopplerDocument *poppler_document_new_from_file(const char *uri, const char *password, GError **e)
{
    (void)password;
    (void)e;
    FILE *f = fopen(uri, "r");
    int pages = 0, words = 0;
    if (!f)
        return NULL;
    const int n = fscanf(f, "%d %d", &pages, &words);
    fclose(f);
    if (n != 2)
        return NULL;
    PopplerDocument *d = calloc(1, sizeof(*d));
    d->pages = pages;
    d->has_words = words;
    documents++;
    return d;
}
int poppler_document_get_n_pages(PopplerDocument *d) { return d->pages; }
PopplerPage *poppler_document_get_page(PopplerDocument *d, int i)
{
    PopplerPage *p = i == bad_page ? NULL : calloc(1, sizeof(*p));
    if (p) {
        p->number = i;
        p->doc = d;
    }
    return p;
}
void poppler_page_get_size(PopplerPage *p, double *w, double *h)
{
    *w = p->number == wide_page ? 842 : 595;
    *h = p->number == wide_page ? 595 : 842;
}
void poppler_page_render(PopplerPage *p, cairo_t *c)
{
    (void)c;
    if (drawn_n < 4000)
        drawn[drawn_n++] = p->number;
}
char *poppler_page_get_text(PopplerPage *p) { return strdup(p->doc->has_words ? "some words" : ""); }
GList *poppler_page_find_text(PopplerPage *p, const char *t)
{
    (void)t;
    if (!p->doc->has_words)
        return NULL;
    GList *l = calloc(1, sizeof(*l));
    PopplerRectangle *r = malloc(sizeof(*r));
    *r = (PopplerRectangle){10, 800, 50, 820}; // from the bottom
    l->data = r;
    return l;
}
void poppler_rectangle_free(PopplerRectangle *r) { free(r); }
void g_list_free(GList *l) { free(l); }
struct _PopplerIndexIter {
    int at;
};
PopplerIndexIter *poppler_index_iter_new(PopplerDocument *d) { return d->has_words ? calloc(1, sizeof(PopplerIndexIter)) : NULL; }
PopplerIndexIter *poppler_index_iter_get_child(PopplerIndexIter *i)
{
    (void)i;
    return NULL;
}
PopplerAction *poppler_index_iter_get_action(PopplerIndexIter *i)
{
    static const int page[] = {1, 3, 99}; // the last one is not in the PDF
    PopplerAction *a = calloc(1, sizeof(*a));
    a->type = POPPLER_ACTION_GOTO_DEST;
    a->title = "Chapter";
    a->dest = calloc(1, sizeof(*a->dest));
    a->dest->page_num = page[i->at];
    return a;
}
int poppler_index_iter_next(PopplerIndexIter *i) { return ++i->at < 3; }
void poppler_index_iter_free(PopplerIndexIter *i) { free(i); }
void poppler_action_free(PopplerAction *a)
{
    free(a->dest);
    free(a);
}
PopplerDest *poppler_document_find_dest(PopplerDocument *d, const char *n)
{
    (void)d;
    (void)n;
    return NULL;
}
void poppler_dest_free(PopplerDest *d) { free(d); }
cairo_surface_t *cairo_image_surface_create_for_data(unsigned char *d, int f, int w, int h, int s)
{
    (void)f;
    (void)w;
    (void)h;
    (void)s;
    return (cairo_surface_t *)d;
}
void cairo_surface_finish(cairo_surface_t *s) { (void)s; }
void cairo_surface_destroy(cairo_surface_t *s) { (void)s; }
cairo_t *cairo_create(cairo_surface_t *s) { return (cairo_t *)s; }
void cairo_destroy(cairo_t *c) { (void)c; }
void cairo_scale(cairo_t *c, double x, double y)
{
    (void)c;
    (void)y;
    drawn_scale = x;
}
void cairo_translate(cairo_t *c, double x, double y)
{
    (void)c;
    (void)x;
    (void)y;
}
void cairo_rotate(cairo_t *c, double a)
{
    (void)c;
    (void)a;
}

/* ---- Helpers ---- */

static const char *in_dir(const char *name, const char *text) // a file of the test's, written when there is a text
{
    static char path[4][300];
    static int n;
    char *p = path[n = (n + 1) % 4];
    snprintf(p, sizeof(path[0]), "%s/%s", dir, name);
    if (text) {
        FILE *f = fopen(p, "w");
        fputs(text, f);
        fclose(f);
    }
    return p;
}

static bool open_pdf(const char *pages, const char *memory)
{
    in_dir("meminfo", memory);
    drawn_n = 0;
    bad_page = wide_page = -1;
    return en_open(in_dir("a.pdf", pages), NULL);
}

static bool settled(void) // the pages asked for are there: at most 3 s
{
    for (int i = 0; i < 3000; i++) {
        pthread_mutex_lock(&en.data);
        const bool busy = en.busy;
        pthread_mutex_unlock(&en.data);
        if (!busy)
            return true;
        usleep(1000);
    }
    return false;
}

static size_t kept_bytes(int *n)
{
    size_t all = 0;
    *n = 0;
    for (int i = 0; i < EN_KEPT; i++)
        if (en.kept[i].px) {
            all += en_bytes(&en.kept[i]);
            ++*n;
        }
    return all;
}

#define PLENTY "MemTotal: 103360 kB\nMemAvailable:   90000 kB\n"
#define AS_WIDE_AS_THE_SCREEN (640 / 595.0f)

/* ---- The pages ---- */

TEST(the_page_on_the_screen_is_drawn_first)
{
    ASSERT_TRUE(open_pdf("20 1", PLENTY));
    ASSERT_EQ(fonts_told, documents);
    en_ask((EnWant[]){{5, 0, 1}, {6, 0, 1}, {4, 0, 1}}, 3);
    ASSERT_TRUE(settled());
    ASSERT_EQ(drawn_n, 3);
    ASSERT_EQ(drawn[0], 5);
    ASSERT_EQ(drawn[1], 6);
    ASSERT_EQ(drawn[2], 4);
    ASSERT_TRUE(en_find(5, 0, 1) != NULL);
    ASSERT_TRUE(en_thumb(5) != NULL);
    en_close();
}

/* Who reads waits for a key only, once nothing is on its way */
TEST(asked_for_again_nothing_is_drawn_and_it_rests)
{
    ASSERT_TRUE(open_pdf("20 1", PLENTY));
    en_ask((EnWant[]){{5, 0, 1}}, 1);
    ASSERT_TRUE(en.busy || en.fresh > 0); // at once, not when the thread wakes up
    ASSERT_TRUE(settled());
    const unsigned fresh = en.fresh;
    en_ask((EnWant[]){{5, 0, 1}}, 1);
    ASSERT_TRUE(settled());
    ASSERT_EQ(en.fresh, fresh);
    ASSERT_EQ(drawn_n, 1);
    en_ask(NULL, 0);
    ASSERT_FALSE(en.busy);
    en_close();
}

TEST(never_more_than_8_pages_and_the_room_given)
{
    static const char *const memory[] = {PLENTY, "MemAvailable: 30000 kB\n"};
    for (int m = 0; m < 2; m++) {
        ASSERT_TRUE(open_pdf("40 1", memory[m]));
        for (int p = 0; p < 39; p++) {
            int n;
            en_ask((EnWant[]){{p, 0, AS_WIDE_AS_THE_SCREEN}, {p + 1, 0, AS_WIDE_AS_THE_SCREEN}}, 2);
            ASSERT_TRUE(settled());
            ASSERT_TRUE(kept_bytes(&n) <= en.bytes);
            ASSERT_TRUE(n <= EN_KEPT);
            ASSERT_TRUE(en_find(p, 0, AS_WIDE_AS_THE_SCREEN) && en_find(p + 1, 0, AS_WIDE_AS_THE_SCREEN));
        }
        ASSERT_EQ(drawn_n, 40); // each page once
        en_close();
    }
}

// A page on its side between two others: smaller than them, all three were
// thought to fit, and the two pushed each other out for ever
TEST(a_small_page_between_large_ones_it_rests)
{
    ASSERT_TRUE(open_pdf("20 1", PLENTY));
    wide_page = 5;
    static const float room[] = {1.2f, 1.7f, 2.2f, 2.6f, 3.2f}; // in large pages
    for (int i = 0; i < 5; i++) {
        en.bytes = 595 * 842 * 4 * 4 * room[i];
        for (int p = 4; p < 7; p++) { // read forward
            const float scale = p == 5 ? 1.4f : 2;
            en_ask((EnWant[]){{p, 0, scale}, {p + 1, 0, p + 1 == 5 ? 1.4f : 2}, {p - 1, 0, p - 1 == 5 ? 1.4f : 2}}, 3);
            ASSERT_TRUE(settled());
            const int was = drawn_n;
            usleep(30000);
            ASSERT_EQ(drawn_n, was);
            int n;
            ASSERT_TRUE(en_find(p, 0, scale) != NULL);
            ASSERT_TRUE(kept_bytes(&n) <= en.bytes);
        }
    }
    en_close();
}

TEST(the_room_is_a_third_of_the_free_memory)
{
    in_dir("meminfo", "MemTotal: 103360 kB\nMemFree: 3292 kB\nMemAvailable: 30000 kB\n");
    ASSERT_EQ(en_room(), (size_t)10000 * 1024);
    in_dir("meminfo", PLENTY);
    ASSERT_EQ(en_room(), (size_t)EN_BYTES);
    in_dir("meminfo", "MemAvailable: 5000 kB\n");
    ASSERT_EQ(en_room(), (size_t)EN_LEAST);
    in_dir("meminfo", "nothing\n");
    ASSERT_EQ(en_room(), (size_t)EN_BYTES);
}

TEST(no_memory_for_it_larger_the_smaller_one_stays)
{
    ASSERT_TRUE(open_pdf("3 1", PLENTY));
    en_ask((EnWant[]){{0, 0, 1}}, 1);
    ASSERT_TRUE(settled());
    en_ask((EnWant[]){{0, 0, 9}}, 1); // 160 MB
    ASSERT_TRUE(settled());
    EnPicture *p = en_find(0, 0, 9);
    ASSERT_TRUE(p != NULL);
    ASSERT_EQ(p->w, 595);
    ASSERT_EQ(drawn_n, 1);
    en_close();
}

TEST(a_page_that_cannot_be_drawn_is_white_and_tried_once)
{
    ASSERT_TRUE(open_pdf("3 1", PLENTY));
    bad_page = 1;
    en_ask((EnWant[]){{1, 0, 1}, {2, 0, 1}}, 2);
    ASSERT_TRUE(settled());
    EnPicture *p = en_find(1, 0, 1);
    ASSERT_TRUE(p && p->w == 1 && p->px[0] == 0xFFFFFFFF);
    ASSERT_TRUE(en_find(2, 0, 1) != NULL);
    en_close();
}

TEST(sizes_of_pages_and_turned)
{
    ASSERT_TRUE(open_pdf("3 1", PLENTY));
    wide_page = 1;
    ASSERT_EQ((int)en_page(1, 0).w, 595); // as the first one, until it is read
    en_ask((EnWant[]){{1, 0, 1}}, 1);
    ASSERT_TRUE(settled());
    ASSERT_EQ((int)en_page(1, 0).w, 842);
    ASSERT_EQ((int)en_page(1, 1).w, 595);
    en_ask((EnWant[]){{1, 1, 1}}, 1);
    ASSERT_TRUE(settled());
    ASSERT_EQ(en_find(1, 1, 1)->h, 842);
    en_close();
}

TEST(not_a_pdf_not_opened)
{
    ASSERT_FALSE(open_pdf("hello", PLENTY));
    ASSERT_FALSE(open_pdf("0 0", PLENTY));
    ASSERT_FALSE(en_open("/nowhere/a.pdf", NULL));
    en_close(); // nothing to close
}

/* ---- Words and chapters ---- */

/* The light copy of a scan has pictures only: its words are in the PDF */
TEST(words_and_chapters_come_from_the_pdf_of_a_light_copy)
{
    char source[300];
    int n = 0;
    PopplerRectangle r[4];
    strcpy(source, in_dir("source.pdf", "8 1"));
    in_dir("meminfo", PLENTY);
    documents = 0;
    ASSERT_TRUE(en_open(in_dir("light.pdf", "8 0"), source));
    ASSERT_EQ(documents, 1); // the other one only when it is needed
    char *s = en_text(2);
    ASSERT_STREQ(s, "some words");
    g_free(s);
    ASSERT_EQ(en_places(2, "words", r, 4), 1);
    ASSERT_EQ((int)r[0].y1, 842 - 820); // from the top
    EnChapter *l = en_chapters(&n);
    ASSERT_EQ(n, 2);
    ASSERT_EQ(l[1].page, 2);
    free(l);
    ASSERT_EQ(documents, 2);
    en_close();
    // Another PDF with that name now: its pages are not these
    strcpy(source, in_dir("source.pdf", "9 1"));
    ASSERT_TRUE(en_open(in_dir("light.pdf", "8 0"), source));
    s = en_text(2);
    ASSERT_STREQ(s, "");
    g_free(s);
    en_close();
}

/* ---- Light copies ---- */

static char program[300], off_switch[300];

static void pdflight_does(const char *script) // $1 --auto, $2 the PDF, $3 the copy
{
    char s[600];
    snprintf(s, sizeof(s), "#!/bin/sh\necho \"$GREEN_JPX_REDUCE\" >> '%s/calls'\n%s\n", dir, script);
    strcpy(program, in_dir("pdflight", s));
    chmod(program, 0755);
}

static int calls(void)
{
    int n = 0, ch;
    FILE *f = fopen(in_dir("calls", NULL), "r");
    while (f && (ch = fgetc(f)) != EOF)
        n += ch == '\n';
    if (f)
        fclose(f);
    return n;
}

static bool has_line(const char *name, const char *want)
{
    char s[100] = "";
    FILE *f = fopen(in_dir(name, NULL), "r");
    if (!f)
        return false;
    if (!fgets(s, sizeof(s), f))
        s[0] = 0;
    fclose(f);
    s[strcspn(s, "\n")] = 0;
    return !strcmp(s, want);
}

static bool there(const char *name) { return access(in_dir(name, NULL), F_OK) == 0; }

static bool light(Light *l, const char *pdf) // as read_pdf(): true, the copy is opened
{
    const LgState st = lg_state(l, pdf, off_switch, program);
    if (st != LG_TO_MAKE)
        return st == LG_READY;
    if (!lg_start(l, pdf, program))
        return false;
    while (lg_goes_on(l))
        usleep(1000);
    return lg_end(l, false);
}

#define MAKES "echo 'pages 2'; printf 'page 1/'; sleep 0.05; echo 2; echo light > \"$3\"; echo 'page 2/2'"

TEST(a_light_copy_follows_its_pdf)
{
    Light l;
    char pdf[300], to[300];
    pdflight_does(MAKES);
    unlink(in_dir("calls", NULL));
    strcpy(pdf, in_dir("Before.pdf", "scan"));
    ASSERT_TRUE(light(&l, pdf));
    mkdir(in_dir("sub", NULL), 0755);
    strcpy(to, in_dir("sub/After.pdf", NULL));
    ASSERT_EQ(rename(pdf, to), 0);
    lg_follow(pdf, to);
    ASSERT_TRUE(light(&l, to));
    ASSERT_EQ(calls(), 1); // not made again: it takes minutes
    ASSERT_FALSE(there(".light/Before.pdf"));
    ASSERT_FALSE(there(".light/Before.pdf.size"));
}

TEST(copies_with_no_pdf_are_removed)
{
    Light l;
    char pdf[300], gone[300];
    pdflight_does(MAKES);
    strcpy(pdf, in_dir("Stays.pdf", "scan"));
    strcpy(gone, in_dir("Gone.pdf", "scan"));
    ASSERT_TRUE(light(&l, pdf) && light(&l, gone));
    in_dir(".light/Gone too.PDF.skip", "4");
    in_dir(".light/not ours", "x");
    unlink(gone);
    lg_clean(pdf);
    ASSERT_TRUE(there(".light/Stays.pdf") && there(".light/Stays.pdf.size") && there("Stays.pdf"));
    ASSERT_FALSE(there(".light/Gone.pdf"));
    ASSERT_FALSE(there(".light/Gone.pdf.size"));
    ASSERT_FALSE(there(".light/Gone too.PDF.skip"));
    ASSERT_TRUE(there(".light/not ours"));
}

TEST(a_place_on_a_turned_page)
{
    const PopplerRectangle r = {.x1 = 10, .y1 = 20, .x2 = 40, .y2 = 30};
    const EnSize s = {100, 200};
    PopplerRectangle t = en_turned(r, 0, s);
    ASSERT_TRUE(t.x1 == 10 && t.y1 == 20 && t.x2 == 40 && t.y2 == 30);
    t = en_turned(r, 1, s); // to the right: the top is on the right
    ASSERT_TRUE(t.x1 == 170 && t.y1 == 10 && t.x2 == 180 && t.y2 == 40);
    t = en_turned(r, 2, s);
    ASSERT_TRUE(t.x1 == 60 && t.y1 == 170 && t.x2 == 90 && t.y2 == 180);
    t = en_turned(r, 3, s);
    ASSERT_TRUE(t.x1 == 20 && t.y1 == 60 && t.x2 == 30 && t.y2 == 90);
}

TEST(a_light_copy_is_made_once)
{
    Light l;
    pdflight_does(MAKES);
    unlink(in_dir("calls", NULL));
    char pdf[300];
    strcpy(pdf, in_dir("Scan.pdf", "scan"));
    ASSERT_TRUE(light(&l, pdf));
    ASSERT_EQ(l.pages, 2);
    ASSERT_EQ(l.done, 2); // a line in two pieces is read whole
    ASSERT_TRUE(has_line(".light/Scan.pdf", "light"));
    ASSERT_TRUE(has_line(".light/Scan.pdf.size", "4"));
    ASSERT_TRUE(has_line("calls", "1")); // JPEG 2000 at half the size
    ASSERT_FALSE(there(".light/Scan.pdf.tmp"));
    ASSERT_TRUE(has_line("Scan.pdf", "scan"));
    ASSERT_TRUE(light(&l, pdf));
    ASSERT_EQ(calls(), 1);
    in_dir("Scan.pdf", "another scan"); // another size
    ASSERT_TRUE(light(&l, pdf));
    ASSERT_EQ(calls(), 2);
    ASSERT_TRUE(has_line(".light/Scan.pdf.size", "12"));
}

TEST(not_worth_it_or_not_readable_noted_at_once)
{
    static const char *const ends[] = {"exit 3", "exit 4"};
    for (int i = 0; i < 2; i++) {
        Light l;
        char pdf[300];
        pdflight_does(ends[i]);
        unlink(in_dir("calls", NULL));
        unlink(in_dir(".light/Text.pdf.skip", NULL));
        strcpy(pdf, in_dir("Text.pdf", "text"));
        ASSERT_FALSE(light(&l, pdf));
        ASSERT_TRUE(there(".light/Text.pdf.skip"));
        ASSERT_FALSE(light(&l, pdf));
        ASSERT_EQ(calls(), 1);
    }
}

TEST(another_failure_is_tried_once_more)
{
    Light l;
    char pdf[300];
    pdflight_does("echo partial > \"$3\"; exit 1");
    unlink(in_dir("calls", NULL));
    strcpy(pdf, in_dir("Bad.pdf", "scan"));
    ASSERT_FALSE(light(&l, pdf));
    ASSERT_TRUE(there(".light/Bad.pdf.fail") && !there(".light/Bad.pdf.skip"));
    ASSERT_TRUE(!there(".light/Bad.pdf") && !there(".light/Bad.pdf.tmp"));
    ASSERT_FALSE(light(&l, pdf));
    ASSERT_TRUE(!there(".light/Bad.pdf.fail") && there(".light/Bad.pdf.skip"));
    ASSERT_FALSE(light(&l, pdf));
    ASSERT_EQ(calls(), 2);
}

TEST(stopped_with_b_it_is_offered_again)
{
    Light l;
    char pdf[300];
    pdflight_does("echo 'pages 2'; echo partial > \"$3\"; exec sleep 30");
    strcpy(pdf, in_dir("Slow.pdf", "scan"));
    ASSERT_EQ(lg_state(&l, pdf, off_switch, program), LG_TO_MAKE);
    ASSERT_TRUE(lg_start(&l, pdf, program));
    for (int i = 0; i < 2000 && !there(".light/Slow.pdf.tmp"); i++)
        usleep(1000);
    ASSERT_TRUE(lg_goes_on(&l));
    ASSERT_FALSE(lg_end(&l, true));
    ASSERT_TRUE(kill(l.pid, 0) != 0); // gone
    ASSERT_TRUE(!there(".light/Slow.pdf") && !there(".light/Slow.pdf.tmp") && !there(".light/Slow.pdf.skip") && !there(".light/Slow.pdf.fail"));
    ASSERT_EQ(lg_state(&l, pdf, off_switch, program), LG_TO_MAKE);
}

TEST(switched_off_or_no_room_or_no_program)
{
    Light l;
    char pdf[300];
    pdflight_does(MAKES);
    strcpy(pdf, in_dir("Off.pdf", "scan"));
    ASSERT_EQ(lg_state(&l, pdf, in_dir("off", ""), program), LG_NONE);
    ASSERT_EQ(lg_state(&l, pdf, off_switch, "/nowhere/pdflight"), LG_NONE);
    card_free = 1 << 20;
    ASSERT_EQ(lg_state(&l, pdf, off_switch, program), LG_NONE);
    card_free = 1ull << 40;
    ASSERT_EQ(lg_state(&l, pdf, off_switch, program), LG_TO_MAKE);
}

TEST(a_page_is_read_a_screen_at_a_time)
{
    // A4 as wide as the screen: two screens, the second ends with the page
    ASSERT_EQ(425, en_screen(0, 905, 480, 480, 1));
    ASSERT_EQ(-1, en_screen(425, 905, 480, 480, 1));
    ASSERT_EQ(0, en_screen(425, 905, 480, 480, -1));
    ASSERT_EQ(-1, en_screen(0, 905, 480, 480, -1));
    // Larger: nothing is skipped, some lines are seen twice
    ASSERT_EQ(440, en_screen(0, 2000, 480, 480, 1));
    ASSERT_EQ(880, en_screen(440, 2000, 480, 480, 1));
    ASSERT_EQ(440, en_screen(880, 2000, 480, 480, -1));
    // All of it on the screen: the next page at once
    ASSERT_EQ(-1, en_screen(0, 480, 480, 480, 1));
    ASSERT_EQ(-1, en_screen(0, 300, 480, 480, 1));
    ASSERT_EQ(-1, en_screen(0, 300, 480, 480, -1));
    // With the bar over it the last lines are not seen yet
    ASSERT_EQ(336, en_screen(0, 905, 480, 376, 1));
    ASSERT_EQ(425, en_screen(425, 905, 480, 376, 1));
    ASSERT_EQ(0, en_screen(0, 480, 480, 376, 1));
}

int main(void)
{
    char s[260];
    printf("\n=== PDF Reader Unit Tests ===\n\n");
    snprintf(dir, sizeof(dir), "/tmp/test_pdf_reader.XXXXXX");
    if (!mkdtemp(dir))
        return 1;
    snprintf(meminfo, sizeof(meminfo), "%s/meminfo", dir);
    snprintf(off_switch, sizeof(off_switch), "%s/no_such_file", dir);
    RUN_TEST(the_page_on_the_screen_is_drawn_first);
    RUN_TEST(asked_for_again_nothing_is_drawn_and_it_rests);
    RUN_TEST(never_more_than_8_pages_and_the_room_given);
    RUN_TEST(a_small_page_between_large_ones_it_rests);
    RUN_TEST(the_room_is_a_third_of_the_free_memory);
    RUN_TEST(no_memory_for_it_larger_the_smaller_one_stays);
    RUN_TEST(a_page_that_cannot_be_drawn_is_white_and_tried_once);
    RUN_TEST(sizes_of_pages_and_turned);
    RUN_TEST(not_a_pdf_not_opened);
    RUN_TEST(words_and_chapters_come_from_the_pdf_of_a_light_copy);
    RUN_TEST(a_light_copy_is_made_once);
    RUN_TEST(a_place_on_a_turned_page);
    RUN_TEST(a_page_is_read_a_screen_at_a_time);
    RUN_TEST(copies_with_no_pdf_are_removed);
    RUN_TEST(a_light_copy_follows_its_pdf);
    RUN_TEST(not_worth_it_or_not_readable_noted_at_once);
    RUN_TEST(another_failure_is_tried_once_more);
    RUN_TEST(stopped_with_b_it_is_offered_again);
    RUN_TEST(switched_off_or_no_room_or_no_program);
    snprintf(s, sizeof(s), "rm -rf '%s'", dir);
    if (system(s) != 0)
        printf("(%s left)\n", dir);
    TEST_REPORT();
    return test_failures;
}
