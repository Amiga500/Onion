// The Ebook Reader's books: archives, markup, chapters and text.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <unistd.h>

#include <stdlib.h>
// The largest room asked for
static size_t asked;
static void *asked_malloc(size_t n)
{
    asked = n > asked ? n : asked;
    return malloc(n);
}
#define malloc(n) asked_malloc(n)
#include "../src/ebookReader/layout.h"
#undef malloc
#include "../src/ebookReader/shelf.h"
#include "onion_test.h"

static char card[] = "/tmp/ebook_test_XXXXXX";
static char path[300];

// ---- An archive made here ----

static uint8_t arc[400000], list[20000];
static size_t arc_n, list_n;
static int files_n;

static void w16(uint8_t *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void w32(uint8_t *p, unsigned v)
{
    w16(p, v);
    w16(p + 2, v >> 16);
}

static void zip_start(void)
{
    arc_n = list_n = files_n = 0;
}

static void zip_add(const char *name, const char *text, bool packed)
{
    static uint8_t out[200000];
    const size_t n = strlen(name), len = strlen(text);
    size_t out_n = len;
    memcpy(out, text, len);
    if (packed) {
        z_stream s = {0};
        deflateInit2(&s, 6, Z_DEFLATED, -MAX_WBITS, 8, 0);
        s.next_in = (Bytef *)text;
        s.avail_in = len;
        s.next_out = out;
        s.avail_out = sizeof(out);
        deflate(&s, Z_FINISH);
        out_n = sizeof(out) - s.avail_out;
        deflateEnd(&s);
    }
    uint8_t h[46] = {0};
    w32(h, 0x04034b50);
    w16(h + 8, packed ? 8 : 0);
    w32(h + 18, out_n);
    w32(h + 22, len);
    w16(h + 26, n);
    const size_t at = arc_n;
    memcpy(arc + arc_n, h, 30);
    memcpy(arc + arc_n + 30, name, n);
    memcpy(arc + arc_n + 30 + n, out, out_n);
    arc_n += 30 + n + out_n;
    memset(h, 0, sizeof(h));
    w32(h, 0x02014b50);
    w16(h + 10, packed ? 8 : 0);
    w32(h + 20, out_n);
    w32(h + 24, len);
    w16(h + 28, n);
    w32(h + 42, at);
    memcpy(list + list_n, h, 46);
    memcpy(list + list_n + 46, name, n);
    list_n += 46 + n;
    files_n++;
}

static void save(const char *name, const void *s, size_t n)
{
    snprintf(path, sizeof(path), "%s/%s", card, name);
    FILE *f = fopen(path, "wb");
    fwrite(s, 1, n, f);
    fclose(f);
}

static void zip_end(const char *name)
{
    uint8_t h[22] = {0};
    w32(h, 0x06054b50);
    w16(h + 8, files_n);
    w16(h + 10, files_n);
    w32(h + 12, list_n);
    w32(h + 16, arc_n);
    memcpy(arc + arc_n, list, list_n);
    memcpy(arc + arc_n + list_n, h, 22);
    arc_n += list_n + 22;
    save(name, arc, arc_n);
}

#define CONTAINER "<?xml version='1.0'?><container><rootfiles><rootfile full-path=\"OEBPS/book.opf\"/></rootfiles></container>"

static void an_epub(bool nav)
{
    zip_start();
    zip_add("mimetype", "application/epub+zip", false);
    zip_add("META-INF/container.xml", CONTAINER, true);
    zip_add("OEBPS/book.opf",
            "<package><metadata><dc:title>The  Sea\n&amp; the Whale</dc:title><dc:creator>H. M\xC3\xA8lville</dc:creator><meta name=\"cover\" content=\"c\"/></metadata>"
            "<manifest><item id='a' href='Text/one%20a.xhtml' media-type='application/xhtml+xml'/><item id=\"b\" href=\"Text/two.xhtml\" media-type=\"application/xhtml+xml\"/>"
            "<item id=\"c\" href=\"Images/front.jpg\" media-type=\"image/jpeg\"/><item id=\"css\" href=\"s.css\" media-type=\"text/css\"/>"
            "<item id=\"ncx\" href=\"toc.ncx\" media-type=\"application/x-dtbncx+xml\"/><item id=\"n\" href=\"nav.xhtml\" properties=\"nav\" media-type=\"application/xhtml+xml\"/></manifest>"
            "<spine toc=\"ncx\"><itemref idref=\"a\"/><itemref idref=\"gone\"/><itemref idref=\"b\"/></spine></package>",
            true);
    zip_add("OEBPS/s.css", "/* a { comment } */ .it, p.sm{font-style:italic} .calibre3 { font-weight : bold; } @media x { .mid { text-align: center } } .no{display:none} p.x a{font-weight:bold}", true);
    zip_add("OEBPS/toc.ncx",
            "<ncx><docTitle><text>Not a chapter</text></docTitle><navMap><navPoint><navLabel><text>One</text></navLabel><content src=\"Text/one%20a.xhtml\"/>"
            "<navPoint><navLabel><text>One, again</text></navLabel><content src=\"Text/one%20a.xhtml#again\"/></navPoint></navPoint>"
            "<navPoint><navLabel><text>Two</text></navLabel><content src=\"Text/two.xhtml\"/></navPoint></navMap></ncx>",
            true);
    zip_add("OEBPS/nav.xhtml", nav ? "<html><nav epub:type=\"landmarks\"><ol><li><a href=\"x\">No</a></li></ol></nav><nav epub:type=\"toc\"><ol><li><a href=\"Text/two.xhtml\"><span>From</span> nav</a></li></ol></nav></html>" : "<html/>", true);
    zip_add("OEBPS/Text/one a.xhtml",
            "<html><head><title>Skip me</title><style>p{}</style></head><body><h1>Loomings</h1>\n<p>Call me <i>Ishmael</i>.  Some\nyears&nbsp;ago&#8212;never &lt;mind&gt;.</p>"
            "<p class=\"it\">All of it</p><p>A <span class=\"big calibre3\">bold</span> word<br/>and a line</p><p class=\"mid\">middle</p><p class=\"no\">hidden</p>"
            "<h2 id=\"again\">Again</h2><p>More</p><img src=\"../Images/front.jpg\" alt=\"x\"/><ul><li>first</li><li>second<ol><li>inner</li></ol></li></ul><hr/><blockquote><p>Said</p></blockquote><pre>a\n  b</pre></body></html>",
            true);
    zip_add("OEBPS/Text/two.xhtml", "<body><p>The end", false);
    zip_add("OEBPS/Images/front.jpg", "JPEG", false);
    zip_end("a.epub");
}

static const char *para(const BkText *t, int i)
{
    static char s[1000];
    snprintf(s, sizeof(s), "%.*s", i < t->paras_n ? t->paras[i].len : 0, i < t->paras_n ? t->text + t->paras[i].at : "");
    return s;
}

static int style_at(const BkText *t, const char *word)
{
    const char *at = strstr(t->text, word);
    int style = 0;
    for (int i = 0; at && i < t->runs_n && t->runs[i].at <= at - t->text; i++)
        style = t->runs[i].style;
    return at ? style : -1;
}

TEST(an_epub_with_all_in_it)
{
    Book b;
    BkText t;
    an_epub(false);
    ASSERT_TRUE(book_open(&b, path));
    ASSERT_STREQ(b.title, "The Sea & the Whale");
    ASSERT_STREQ(b.author, "H. M\xC3\xA8lville");
    ASSERT_EQ(b.parts_n, 3); // the one that is not there counts
    ASSERT_STREQ(b.zip.files[b.cover].name, "OEBPS/Images/front.jpg");
    ASSERT_EQ(b.chapters_n, 3);
    ASSERT_STREQ(b.chapters[1].title, "One, again");
    ASSERT_TRUE(b.chapters[1].level == 1 && b.chapters[1].part == 0 && b.chapters[2].part == 2 && b.chapters[2].level == 0);
    ASSERT_TRUE(book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "Loomings");
    ASSERT_TRUE(t.paras[0].kind == BK_HEAD && t.paras[0].level == 1 && t.paras[0].align == BK_CENTER);
    ASSERT_STREQ(para(&t, 1), "Call me Ishmael. Some years\xC2\xA0"
                              "ago\xE2\x80\x94never <mind>.");
    ASSERT_EQ(style_at(&t, "Ishmael"), BK_ITALIC);
    ASSERT_EQ(style_at(&t, ". Some"), 0);
    ASSERT_EQ(style_at(&t, "All of it"), BK_ITALIC);
    ASSERT_EQ(style_at(&t, "bold"), BK_BOLD);
    ASSERT_EQ(style_at(&t, "word"), 0);
    ASSERT_STREQ(para(&t, 3), "A bold word");
    ASSERT_STREQ(para(&t, 4), "and a line");
    ASSERT_TRUE(t.paras[5].align == BK_CENTER);
    ASSERT_TRUE(!strstr(t.text, "hidden") && !strstr(t.text, "Skip"));
    ASSERT_STREQ(para(&t, 6), "Again");
    ASSERT_EQ(b.chapters[1].at, t.paras[6].at);
    ASSERT_TRUE(t.paras[8].kind == BK_IMAGE);
    ASSERT_STREQ(para(&t, 8), "OEBPS/Images/front.jpg");
    ASSERT_STREQ(para(&t, 9), "\xE2\x80\xA2 first");
    ASSERT_STREQ(para(&t, 11), "1. inner");
    ASSERT_EQ(t.paras[11].level, 2);
    ASSERT_EQ(t.paras[12].kind, BK_RULE);
    ASSERT_TRUE(t.paras[13].kind == BK_QUOTE);
    ASSERT_STREQ(para(&t, 15), "  b");
    bk_text_free(&t);
    ASSERT_TRUE(book_read(&b, 1, &t)); // empty, not an error
    ASSERT_EQ(t.paras_n, 0);
    bk_text_free(&t);
    ASSERT_TRUE(book_read(&b, 2, &t));
    ASSERT_STREQ(para(&t, 0), "The end");
    bk_text_free(&t);
    ASSERT_TRUE(book_progress(&b, 0, 0, 100) == 0 && book_progress(&b, 2, 0, 0) > 0.9f);
    book_close(&b);
    an_epub(true);
    ASSERT_TRUE(book_open(&b, path));
    ASSERT_EQ(b.chapters_n, 1);
    ASSERT_STREQ(b.chapters[0].title, "From nav");
    ASSERT_EQ(b.chapters[0].part, 2);
    book_close(&b);
}

TEST(plain_texts)
{
    Book b;
    BkText t;
    const char *wrapped = "The Project\r\n\r\nChapter 1\r\n\r\nIt was a dark and stormy night, the rain fell in\r\ntorrents, except at occasional intervals, when it\r\nwas checked by a violent gust of wind which swept\r\nup the streets of a city, rattling along the roofs\r\n\r\nAnother one that goes on over more than one line,\r\nand then it ends here.\r\n\r\nChapter 2\r\n\r\nShort\r\n";
    save("w.txt", wrapped, strlen(wrapped));
    ASSERT_TRUE(book_open(&b, path));
    ASSERT_STREQ(b.title, "w");
    ASSERT_EQ(b.chapters_n, 2);
    ASSERT_STREQ(b.chapters[1].title, "Chapter 2");
    int found = 0;
    for (int i = 0; i < b.parts_n; i++) {
        ASSERT_TRUE(book_read(&b, i, &t));
        for (int k = 0; k < t.paras_n; k++)
            found += strstr(para(&t, k), "fell in torrents, except") != NULL;
        for (int k = 0; k < b.chapters_n; k++)
            if (b.chapters[k].part == i)
                ASSERT_TRUE(!strncmp(t.text + b.chapters[k].at, b.chapters[k].title, 9));
        bk_text_free(&t);
    }
    ASSERT_EQ(found, 1);
    book_close(&b);

    save("old.txt", "Citt\xE0 \x93" "bella\x94 \x96 \x80\n\nDue", 22);
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "Citt\xC3\xA0 \xE2\x80\x9C" "bella\xE2\x80\x9D \xE2\x80\x93 \xE2\x82\xAC");
    bk_text_free(&t);
    book_close(&b);

    // Damaged here and there, or cut in the middle of a letter: still UTF-8
    const char *hurt = "Citt\xC3\xA0 \xFF perch\xC3\xA9 \xC3";
    save("hurt.txt", hurt, strlen(hurt));
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "Citt\xC3\xA0 ? perch\xC3\xA9 ?");
    bk_text_free(&t);
    book_close(&b);

    // Where a word may be cut, written as it is
    save("shy.txt", "won\xC2\xAD" "der\xC2\xAD" "ful \xC2\xA9", 16);
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "wonderful \xC2\xA9");
    bk_text_free(&t);
    book_close(&b);

    // A name longer than the title's room: no dot in it, no half letter
    for (int whole = 0; whole < 2; whole++) {
        char name[256];
        strcpy(name, whole ? "a" : "ab");
        for (int i = 0; i < 118; i++)
            strcat(name, "\xC3\xA8");
        strcat(name, ".txt");
        save(name, "a", 1);
        ASSERT_TRUE(book_open(&b, path));
        ASSERT_EQ((int)strlen(b.title), 198 + whole);
        ASSERT_STREQ(b.title + 196 + whole, "\xC3\xA8");
        book_close(&b);
    }

    save("u16.txt", "\xFF\xFE" "a\0\xE8\0\x3D\xD8\x00\xDE", 10);
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "a\xC3\xA8\xF0\x9F\x98\x80");
    bk_text_free(&t);
    book_close(&b);

    const char *md = "# One\n\nSome **bold** and *leaning* `code` 2 * 3 * 4 snake_case_name\ngoes on\n\n- item\n- two\n\n1. first\n12) last\n\n> quoted\n\n---\n\n```\n# not a head\n  x\n```\n";
    save("a.md", md, strlen(md));
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_EQ(b.chapters_n, 1);
    ASSERT_STREQ(para(&t, 1), "Some bold and leaning code 2 * 3 * 4 snake_case_name goes on");
    ASSERT_EQ(style_at(&t, "bold"), BK_BOLD);
    ASSERT_EQ(style_at(&t, "leaning"), BK_ITALIC);
    ASSERT_EQ(style_at(&t, "code"), BK_CODE);
    ASSERT_STREQ(para(&t, 3), "\xE2\x80\xA2 two");
    ASSERT_STREQ(para(&t, 4), "1. first");
    ASSERT_STREQ(para(&t, 5), "12) last");
    ASSERT_TRUE(t.paras[6].kind == BK_QUOTE && t.paras[7].kind == BK_RULE);
    ASSERT_STREQ(para(&t, 8), "# not a head");
    bk_text_free(&t);
    book_close(&b);

    md = "See [the *site*](http://a.b/c_(d)) and ![a picture](p.png), [1] and [x] (no) [open\n\n[a](b\n\n[](x)end";
    save("b.md", md, strlen(md));
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(para(&t, 0), "See the site and a picture, [1] and [x] (no) [open");
    ASSERT_EQ(style_at(&t, "site"), BK_ITALIC);
    ASSERT_STREQ(para(&t, 1), "[a](b");
    ASSERT_STREQ(para(&t, 2), "end");
    bk_text_free(&t);
    book_close(&b);

    save("p.html", "<html><title>A &amp; B</title><p>x<p>y</html>", 45);
    ASSERT_TRUE(book_open(&b, path) && book_read(&b, 0, &t));
    ASSERT_STREQ(b.title, "A & B");
    ASSERT_EQ(t.paras_n, 2);
    bk_text_free(&t);
    book_close(&b);

    save("empty.txt", "", 0);
    ASSERT_TRUE(!book_open(&b, path));
    save("no.epub", "not an archive", 14);
    ASSERT_TRUE(!book_open(&b, path));
    ASSERT_TRUE(!book_open(&b, "/nowhere.epub"));
    ASSERT_EQ(book_kind("a.pdf"), -1);
}

TEST(a_long_text_in_pieces)
{
    Book b;
    BkText t;
    static char s[700000];
    size_t n = 0;
    while (n < sizeof(s) - 100)
        n += sprintf(s + n, "Paragraph %d is here.\n\n", (int)n);
    save("long.txt", s, n);
    ASSERT_TRUE(book_open(&b, path));
    ASSERT_TRUE(b.parts_n > 8 && b.chapters_n == b.parts_n);
    int paras = 0, want = 0;
    for (int i = 0; i < b.parts_n; i++) {
        book_read(&b, i, &t);
        paras += t.paras_n;
        bk_text_free(&t);
    }
    for (size_t i = 0; i + 1 < n; i++)
        want += s[i] == '\n' && s[i + 1] == '\n';
    ASSERT_EQ(paras, want);
    book_close(&b);
}

TEST(names_letters_and_places)
{
    char s[200];
    bk_path("OEBPS/Text/", "../Images/a%20b.jpg#x", s, sizeof(s));
    ASSERT_STREQ(s, "OEBPS/Images/a b.jpg");
    bk_path("", "../../a", s, sizeof(s));
    ASSERT_STREQ(s, "a");
    bk_path("a/", "./b", s, sizeof(s));
    ASSERT_STREQ(s, "a/b");
    mk_plain("&Agrave;&atilde;&Ouml;&uuml;&eacute;&#x41;&#66;&#151;&nope;&", 60, s, sizeof(s));
    ASSERT_STREQ(s, "\xC3\x80\xC3\xA3\xC3\x96\xC3\xBC\xC3\xA9"
                    "AB\xE2\x80\x94&nope;&");
    // Where the old reader left: six letters that are not spaces
    Book b = {0};
    BkText t = {0};
    const char *html = "<p>ab cd</p><img src='x'/><ul><li>\xC3\xA8" "fg</li></ul>";
    bk_from_html(&b, html, strlen(html), "", &t);
    ASSERT_EQ(book_place_of_old(&t, 0), 0);
    ASSERT_EQ(book_place_of_old(&t, 2), 3);
    ASSERT_TRUE(t.text[book_place_of_old(&t, 4)] == 'x');
    ASSERT_TRUE(!memcmp(t.text + book_place_of_old(&t, 6), "fg", 2));
    ASSERT_EQ(book_place_of_old(&t, 999), 0);
    bk_text_free(&t);
}

static float ten(uint32_t u, int style, int size)
{
    return u == 'i' ? 5 : (style & BK_BOLD ? 12 : 10) * size / 20.0f;
}

static bool square(const char *name, int *w, int *h)
{
    *w = 400;
    *h = 200;
    return name[0] == 'x';
}

static const char *line(const BkText *t, const Layout *l, int i)
{
    static char s[300];
    snprintf(s, sizeof(s), "%.*s", i < l->n ? l->lines[i].len : 0, i < l->n ? t->text + l->lines[i].at : "");
    return s;
}

TEST(lines_and_pages)
{
    Book b = {0};
    BkText t = {0};
    Layout l;
    LayLook k = {200, 100, 20, 1.25f, true, true, ten, square};
    const char *html = "<p>aaaa bbbb cccc dddd eeee</p><p>one well-known-thing here</p><p>abcdefghijklmnopqrstuvwxyz0123456789</p><p>\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE6\x97\xA5\xE6\x9C\xAC\xE3\x80\x82</p>";
    bk_from_html(&b, html, strlen(html), "", &t);
    lay_out(&l, &t, &k);
    ASSERT_STREQ(line(&t, &l, 0), "aaaa bbbb cccc dddd"); // 19 letters of 10
    ASSERT_STREQ(line(&t, &l, 1), "eeee");
    ASSERT_TRUE(!l.lines[0].last && l.lines[1].last && l.lines[0].x == 0 && l.lines[2].x == 26);
    ASSERT_STREQ(line(&t, &l, 2), "one well-known-");
    ASSERT_STREQ(line(&t, &l, 3), "thing here");
    ASSERT_STREQ(line(&t, &l, 4), "abcdefghijklmnopq"); // 174 wide, a word alone
    ASSERT_STREQ(line(&t, &l, 5), "rstuvwxyz0123456789");
    ASSERT_EQ(l.lines[6].len, 17 * 3);
    ASSERT_EQ(l.lines[7].len, 4 * 3);
    // Four lines of 25 in 100
    ASSERT_EQ(l.pages_n, 2);
    ASSERT_EQ(l.pages[1], 4);
    ASSERT_TRUE(l.lines[3].y == 75 && l.lines[4].y == 0);
    ASSERT_EQ(lay_page_of(&l, l.lines[5].at + 2), 1);
    ASSERT_EQ(lay_page_of(&l, 0), 0);
    lay_free(&l);
    bk_text_free(&t);

    // The heading goes with what follows it; a picture made to fit
    html = "<p>a</p><p>b</p><h3>Head</h3><p>text</p><img src='x'/><img src='y'/><p>end</p>";
    bk_from_html(&b, html, strlen(html), "", &t);
    lay_out(&l, &t, &k);
    ASSERT_STREQ(line(&t, &l, l.pages[1]), "Head");
    ASSERT_EQ(l.lines[l.pages[1]].y, 0);
    ASSERT_TRUE(l.lines[l.pages[1] + 1].y >= l.lines[l.pages[1]].height);
    ASSERT_EQ(l.pages_n, 4);
    ASSERT_TRUE(l.lines[l.pages[2]].height == 100 && l.lines[l.pages[2]].w == 200);
    ASSERT_STREQ(line(&t, &l, l.pages[3]), "end"); // the other picture is not there
    lay_free(&l);
    bk_text_free(&t);

    // A dividing line has no page of its own
    html = "<hr/><p>a</p><p>b</p><p>c</p><p>d</p><hr/><p>e</p><hr/>";
    bk_from_html(&b, html, strlen(html), "", &t);
    lay_out(&l, &t, &k);
    ASSERT_TRUE(l.pages_n == 2 && l.lines[1].y == 0);
    ASSERT_STREQ(line(&t, &l, l.pages[1]), "e");
    lay_free(&l);
    bk_text_free(&t);

    lay_out(&l, &t, &k); // nothing: a page, empty
    ASSERT_TRUE(l.pages_n == 1 && lay_page_end(&l, 0) == 0 && lay_page_at(&l, 0) == 0);
    lay_free(&l);
}

// All the text is on the pages, once, and nothing is out of them
TEST(nothing_is_lost)
{
    Book b = {0};
    unsigned seed = 3;
    int bad = 0, told = 0;
    for (int round = 0; round < 400; round++) {
        static char s[9000];
        size_t n = 0;
        while (n < sizeof(s) - 100) {
            seed = seed * 1103515245u + 12345u;
            const unsigned r = seed >> 12;
            if (r % 40 == 0)
                n += sprintf(s + n, r % 3 ? "</p><p>" : "<h2>H</h2>");
            else if (r % 23 == 0)
                n += sprintf(s + n, r % 2 ? "<b>" : "</b>");
            else
                s[n++] = r % 6 == 0 ? ' ' : r % 31 == 0 ? '-' : 'a' + r % 26;
        }
        BkText t = {0};
        Layout l;
        LayLook k = {60 + round, 80 + round % 300, 12 + round % 20, 1.4f, true, round % 2, ten, square};
        bk_from_html(&b, s, n, "", &t);
        lay_out(&l, &t, &k);
        int want = 0, got = 0;
        for (int i = 0; i < t.paras_n; i++)
            for (int c = 0; c < t.paras[i].len; c++)
                want += t.text[t.paras[i].at + c] != ' ';
        for (int i = 0; i < l.n; i++)
            for (int c = 0; c < l.lines[i].len; c++)
                got += t.text[l.lines[i].at + c] != ' ';
        bad += want != got;
        for (int p = 0; p < l.pages_n; p++)
            for (int i = l.pages[p]; i < lay_page_end(&l, p); i++) {
                const LayLine *m = &l.lines[i];
                bad += m->y < 0 || (m->y + m->height > k.height && i > l.pages[p]) || (i > l.pages[p] && m->y < m[-1].y + m[-1].height);
                bad += m->len > 1 && m->x + m->w > k.width + 0.5f;
                if (bad && !told++)
                    printf("round %d page %d line %d: x %d w %.1f y %d h %d len %d of %dx%d\n", round, p, i, m->x, m->w, m->y, m->height, m->len, k.width, k.height);
            }
        lay_free(&l);
        bk_text_free(&t);
    }
    ASSERT_EQ(bad, 0);
}

static int waited;

static bool wait_one(const char *name)
{
    (void)name;
    waited++;
    return true;
}

// A percentage chosen gives a place with the same percentage
TEST(a_percentage_gives_its_place)
{
    BkPart parts[6] = {{0}};
    static const long len[6] = {0, 100, 300, 0, 600, 0};
    for (int i = 0; i < 6; i++)
        parts[i].len = len[i];
    Book b = {.parts = parts, .parts_n = 6};
    float in;
    for (int i = 0; i <= 100; i++) {
        const int p = book_part_at(&b, i / 100.0f, &in);
        ASSERT_TRUE(p >= 0 && p < 6 && len[p] > 0 && in >= 0 && in <= 1);
        const float is = book_progress(&b, p, in * 10000 + 0.5f, 10000);
        ASSERT_TRUE(is > i / 100.0f - 0.001f && is < i / 100.0f + 0.001f);
    }
    ASSERT_EQ(book_part_at(&b, 0, &in), 1); // not the empty one before it
    ASSERT_EQ(book_part_at(&b, 0.25f, &in), 2);
    ASSERT_EQ(book_part_at(&b, 1, &in), 4); // nor the one after it
    ASSERT_TRUE(in == 1);
    ASSERT_EQ(book_part_at(&b, 7, &in), 4);
    ASSERT_EQ(book_part_at(&b, -1, &in), 1);
    Book none = {0};
    ASSERT_EQ(book_part_at(&none, 0.5f, &in), 0);
}

TEST(the_shelf)
{
    Shelf s = {0};
    char file[320], folder[320], cmd[1800];
    snprintf(folder, sizeof(folder), "%s/Books", card);
    snprintf(file, sizeof(file), "%s/library", card);
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s/In/.hidden'", folder);
    ASSERT_TRUE(system(cmd) == 0);
    an_epub(true);
    snprintf(cmd, sizeof(cmd), "cp '%s' '%s/In/whale.epub'; cp '%s' '%s/In/.hidden/x.epub'; echo hello > '%s/The zebra.txt'; echo a > '%s/apple.txt'; echo no > '%s/a.pdf'", path, folder, path, folder, folder, folder, folder);
    ASSERT_TRUE(system(cmd) == 0);
    ASSERT_TRUE(sh_look(&s, folder, 3, wait_one));
    ASSERT_TRUE(s.n == 3 && waited == 3);
    sh_sort(&s);
    ASSERT_STREQ(s.book[0].title, "apple");
    ASSERT_STREQ(s.book[1].title, "The Sea & the Whale"); // under S
    ShBook *w = &s.book[1];
    w->read = ++s.last;
    w->part = 2;
    w->at = 5;
    w->done = 0.5f;
    ASSERT_TRUE(sh_write(&s, file));
    sh_free(&s);
    // Moved, with another name: it is still where it was left
    snprintf(cmd, sizeof(cmd), "mv '%s/In/whale.epub' '%s/moby.epub'", folder, folder);
    ASSERT_TRUE(system(cmd) == 0);
    waited = 0;
    sh_read(&s, file);
    ASSERT_TRUE(sh_look(&s, folder, 3, wait_one));
    sh_sort(&s);
    ASSERT_TRUE(waited == 1 && s.n == 3 && sh_count(&s) == 3);
    ASSERT_TRUE(strstr(s.book[0].path, "moby.epub") && s.book[0].part == 2 && s.book[0].at == 5 && s.book[0].read == 1);
    ASSERT_TRUE(s.book[0].done > 0.49f && s.book[0].done < 0.51f);
    // Moved again and opened by itself, from File Explorer: it was a new one
    snprintf(cmd, sizeof(cmd), "mv '%s/moby.epub' '%s/In/again.epub'", folder, folder);
    ASSERT_TRUE(system(cmd) == 0);
    sh_free(&s);
    sh_read(&s, file); // still in In/whale.epub there
    char to[400];
    snprintf(to, sizeof(to), "%s/In/again.epub", folder);
    ShBook *n = sh_new(&s, to);
    strcpy(n->title, "The Sea & the Whale");
    struct stat st;
    stat(to, &st);
    n->size = st.st_size;
    n = sh_moved(&s);
    ASSERT_TRUE(s.n == 3 && n->part == 2 && n->at == 5 && strstr(n->path, "again.epub"));
    for (int i = 0; i < s.n; i++)
        s.book[i].here = true;
    sh_sort(&s);
    // Taken away: not shown, remembered
    unlink(s.book[0].path);
    sh_write(&s, file);
    sh_free(&s);
    sh_read(&s, file);
    sh_look(&s, folder, 3, NULL);
    sh_sort(&s);
    ASSERT_TRUE(s.n == 3 && sh_count(&s) == 2);
    sh_free(&s);
    // Marked as finished, never opened here, not looked for this time
    sh_read(&s, file);
    for (int i = 0; i < s.n; i++)
        s.book[i].finished = !strcmp(s.book[i].title, "apple");
    sh_write(&s, file);
    sh_free(&s);
    sh_read(&s, file);
    ASSERT_TRUE(s.n > 0);
    int done = 0;
    for (int i = 0; i < s.n; i++)
        done += s.book[i].finished;
    ASSERT_EQ(done, 1);
    sh_free(&s);
    // A file cut short, or written over
    FILE *f = fopen(file, "w");
    fprintf(f, "1\t2\n\n5\t1\t-3\t0\t0\t0\t/a\tA\tB\nx\ty\tz\t\t\t\t\t\t\n5\t1\t0\t0\t0\t0\t/b\tcut");
    fclose(f);
    sh_read(&s, file);
    ASSERT_TRUE(s.n == 1 && s.book[0].part == 0);

    ShMark m[3] = {{1, 20, 0.25f, "some words"}, {2, 0, 1, ""}}, r[3];
    char marks[400];
    sh_marks_file(card, &s.book[0], marks, sizeof(marks));
    ASSERT_TRUE(sh_marks_write(marks, m, 2));
    ASSERT_EQ(sh_marks_read(marks, r, 3), 2);
    ASSERT_STREQ(r[0].text, "some words");
    ASSERT_TRUE(r[0].at == 20 && r[0].done > 0.24f && r[1].part == 2);
    ASSERT_TRUE(sh_marks_write(marks, m, 0) && access(marks, F_OK) != 0);
    sh_free(&s);
}

// A text's title is its file's name, and the bookmarks are named after the
// size and the title
TEST(a_text_renamed_or_changed_keeps_its_place)
{
    Shelf s = {0};
    char folder[320], cmd[1800], marks[SH_PATH], own[320];
    ShMark m = {0, 40, 0.1f, "here"}, r[2];
    snprintf(folder, sizeof(folder), "%s/Texts", card);
    snprintf(own, sizeof(own), "%s/marks", card);
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s' '%s'; seq 1 1000 > '%s/old name.txt'; echo tiny > '%s/a.txt'", folder, own, folder, folder);
    ASSERT_TRUE(system(cmd) == 0);
    sh_marks = own;
    sh_look(&s, folder, 1, NULL);
    sh_sort(&s);
    ASSERT_EQ(s.n, 2);
    for (int i = 0; i < 2; i++) {
        s.book[i].read = ++s.last;
        s.book[i].at = 77;
        s.book[i].here = false;
    }
    sh_marks_file(own, &s.book[1], marks, sizeof(marks));
    ASSERT_TRUE(sh_marks_write(marks, &m, 1));
    snprintf(cmd, sizeof(cmd), "cd '%s' && mv 'old name.txt' new.txt && mv a.txt b.txt", folder);
    ASSERT_TRUE(system(cmd) == 0);
    sh_look(&s, folder, 1, NULL);
    int i = sh_find(&s, strcat(strcpy(cmd, folder), "/new.txt"));
    ASSERT_TRUE(i >= 0 && s.book[i].at == 77);
    ASSERT_STREQ(s.book[i].title, "new");
    sh_marks_file(own, &s.book[i], marks, sizeof(marks));
    ASSERT_EQ(sh_marks_read(marks, r, 2), 1);
    // A few letters can be anything: that one is new
    const int b = sh_find(&s, strcat(strcpy(cmd, folder), "/b.txt"));
    ASSERT_TRUE(b >= 0 && !s.book[b].read);
    // A line more at its end
    snprintf(cmd, sizeof(cmd), "echo more >> '%s/new.txt'", folder);
    ASSERT_TRUE(system(cmd) == 0);
    sh_look(&s, folder, 1, NULL);
    i = sh_find(&s, strcat(strcpy(cmd, folder), "/new.txt"));
    ASSERT_TRUE(i >= 0 && s.book[i].at == 77);
    sh_marks_file(own, &s.book[i], marks, sizeof(marks));
    ASSERT_EQ(sh_marks_read(marks, r, 2), 1);
    // The shelf only looked at, and left: the new name is to be written, or
    // the next one looks for the bookmarks under the old one (Guigacmt)
    char file[340];
    snprintf(file, sizeof(file), "%s/names-library", card);
    ASSERT_TRUE(s.changed);
    ASSERT_TRUE(sh_write(&s, file));
    for (int k = 0; k < 3; k++) {
        sh_free(&s);
        sh_read(&s, file);
        ASSERT_TRUE(!s.changed);
        sh_look(&s, folder, 1, NULL); // nothing new: nothing to write
        ASSERT_TRUE(!s.changed);
        for (int j = 0; j < s.n; j++)
            s.book[j].here = false;
        snprintf(cmd, sizeof(cmd), k == 1 ? "echo more >> '%s/n1.txt'" : k ? "mv '%s/n1.txt' '%s/n2.txt'" : "mv '%s/new.txt' '%s/n1.txt'", folder, folder);
        ASSERT_TRUE(system(cmd) == 0);
        sh_look(&s, folder, 1, NULL);
        ASSERT_TRUE(s.changed);
        ASSERT_TRUE(sh_write(&s, file));
    }
    i = sh_find(&s, strcat(strcpy(cmd, folder), "/n2.txt"));
    ASSERT_TRUE(i >= 0 && s.book[i].at == 77);
    sh_marks_file(own, &s.book[i], marks, sizeof(marks));
    ASSERT_EQ(sh_marks_read(marks, r, 2), 1);
    sh_marks = NULL;
    sh_free(&s);
}

// What both readers do with it: the bookmarks follow, and the shelf is written
TEST(taken_off_the_shelf_and_put_back)
{
    Shelf s = {0};
    char file[320], line[300];
    snprintf(file, sizeof(file), "%s/library.off", card);
    for (int i = 0; i < 4; i++) {
        snprintf(line, sizeof(line), "%s/book %d.txt", card, i);
        ShBook *b = sh_new(&s, line);
        ASSERT_TRUE(b != NULL);
        b->finished = i & 1;
        b->off = i & 2;
        b->part = 3;
        b->at = 40 + i;
    }
    // Written also when not on the card at the moment, or it would come back
    ASSERT_TRUE(sh_write(&s, file));
    sh_free(&s);
    sh_read(&s, file);
    ASSERT_EQ(s.n, 3); // the first has nothing to be remembered for
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(s.book[i].finished == (((i + 1) & 1) != 0));
        ASSERT_TRUE(s.book[i].off == (((i + 1) & 2) != 0));
        ASSERT_TRUE(s.book[i].part == 3 && s.book[i].at == 41 + i); // the place stays
    }
    ASSERT_EQ(sh_off(&s), 0); // none of them is on the card
    for (int i = 0; i < 3; i++)
        s.book[i].here = true;
    ASSERT_EQ(sh_off(&s), 2);
    sh_free(&s);
    unlink(file);
}

TEST(both_readers_let_the_bookmarks_follow)
{
    static const char *const file[] = {"../src/ebookReader/main.c", "../src/pdfReader/main.c"};
    for (int i = 0; i < 2; i++) {
        static char text[120000];
        FILE *f = fopen(file[i], "r");
        ASSERT_TRUE(f != NULL);
        text[fread(text, 1, sizeof(text) - 1, f)] = 0;
        fclose(f);
        ASSERT_TRUE(strstr(text, "    sh_marks = HOME_DIR \"/marks\";\n") != NULL);
        ASSERT_TRUE(strstr(text, "shelf.changed = !sh_write(&shelf, HOME_DIR \"/library\");") != NULL);
    }
}

// Closed on the page before a short last chapter it was "Finished"
TEST(a_short_last_chapter_is_still_to_read)
{
    for (int i = 0; i < 3; i++) {
        zip_start();
        zip_add("META-INF/container.xml", CONTAINER, true);
        zip_add("OEBPS/book.opf", "<package><manifest><item id='a' href='a.html'/><item id='b' href='b.html'/><item id='c' href='c.html'/></manifest><spine><itemref idref='a'/><itemref idref='b'/><itemref idref='c'/></spine></package>", true);
        zip_add("OEBPS/a.html", "<p>One</p>", true);
        zip_add("OEBPS/b.html", i == 1 ? "<div> </div>" : "<p>The end, short</p>", true);
        zip_add("OEBPS/c.html", i == 2 ? "<p><img src='x.png'/></p>" : "<html><body>\n<p>&nbsp;</p></body></html>", true);
        zip_end("short.epub");
        Book b;
        ASSERT_TRUE(book_open(&b, path) && b.parts_n == 3);
        ASSERT_EQ(book_last_part(&b), i == 0 ? 1 : i == 1 ? 0 : 2);
        book_close(&b);
    }
}

// A shop's lock on the chapters: random letters were shown. On the fonts
// alone it does not matter.
TEST(a_locked_book_is_not_opened)
{
    for (int i = 0; i < 2; i++) {
        zip_start();
        zip_add("META-INF/container.xml", CONTAINER, true);
        zip_add("META-INF/encryption.xml", i ? "<encryption><enc:EncryptedData><enc:CipherData><enc:CipherReference URI=\"OEBPS/Text/a%20b.html\"/></enc:CipherData></enc:EncryptedData></encryption>" : "<encryption><enc:EncryptedData><enc:CipherData><enc:CipherReference URI=\"OEBPS/x.ttf\"/></enc:CipherData></enc:EncryptedData></encryption>", true);
        zip_add("OEBPS/book.opf", "<package><manifest><item id='a' href='Text/a%20b.html'/></manifest><spine><itemref idref='a'/></spine></package>", true);
        zip_add("OEBPS/Text/a b.html", "<p>One</p>", true);
        zip_add("OEBPS/x.ttf", "font", true);
        zip_end("locked.epub");
        Book b;
        const bool opened = book_open(&b, path);
        ASSERT_EQ(opened, i == 0);
        if (opened)
            book_close(&b);
    }
}

TEST(the_old_reader_s_place)
{
    char hex[33], cmd[400];
    Book b;
    int part = 0, at = 0;
    sh_md5((const uint8_t *)"", 0, hex);
    ASSERT_STREQ(hex, "d41d8cd98f00b204e9800998ecf8427e");
    sh_md5((const uint8_t *)"The quick brown fox jumps over the lazy dog", 43, hex);
    ASSERT_STREQ(hex, "9e107d9d372bb6826bd81d3542a419d6");
    char long_one[130];
    memset(long_one, 'a', 119);
    sh_md5((const uint8_t *)long_one, 119, hex);
    ASSERT_STREQ(hex, "8a7bd0732ed6a28ce75f6dabc90e1613");
    an_epub(true);
    ASSERT_TRUE(book_open(&b, path));
    ASSERT_TRUE(!sh_old_place(&b, path, card, &part, &at));
    size_t len;
    char *s = zip_get(&b.zip, zip_find(&b.zip, b.opf), &len);
    sh_md5((uint8_t *)s, len, hex);
    free(s);
    // Part 2, after "The e"
    snprintf(cmd, sizeof(cmd), "printf 'address=0000000200000004\\n' > '%s/%s.address'", card, hex);
    ASSERT_TRUE(system(cmd) == 0);
    ASSERT_TRUE(sh_old_place(&b, path, card, &part, &at));
    ASSERT_TRUE(part == 2 && at == 5);
    book_close(&b);

    // A long text: counted from its start, found in the right part
    static char text[200000];
    size_t n = 0;
    while (n < sizeof(text) - 100)
        n += sprintf(text + n, "ab cd %06d\n\n", (int)n / 14);
    n--;
    save("count.txt", text, n - 1); // no line end after the last line
    sh_md5((const uint8_t *)text, n, hex);
    text[n - 1] = 0;
    ASSERT_TRUE(book_open(&b, path) && b.parts_n > 2);
    // Ten letters a paragraph: the start of the one with number 9000
    snprintf(cmd, sizeof(cmd), "printf 'address=%016x\\n' > '%s/%s.address'", 9000 * 10, card, hex);
    ASSERT_TRUE(system(cmd) == 0);
    sh_old_name(&b, path, long_one);
    ASSERT_TRUE(!strncmp(long_one, hex, 32));
    ASSERT_TRUE(sh_old_place(&b, path, card, &part, &at));
    BkText t;
    ASSERT_TRUE(part > 0 && book_read(&b, part, &t));
    ASSERT_TRUE(!strncmp(t.text + at, "ab cd 009000", 12));
    bk_text_free(&t);
    book_close(&b);
}

// Books damaged in every way: nothing breaks, whatever is read is text
// Found with files made at random: an empty file said to start after the end
// of the archive asked for 4 GB
TEST(an_empty_file_past_the_end)
{
    zip_start();
    zip_add("a.txt", "", false);
    w16(arc + 28, 9000); // its data 9000 further
    zip_end("past.epub");
    Zip z;
    size_t n;
    ASSERT_TRUE(zip_open(&z, path));
    asked = 0;
    ASSERT_TRUE(zip_get(&z, 0, &n) == NULL && n == 0);
    ASSERT_TRUE(asked < 100000);
    zip_close(&z);
}

TEST(damaged_books)
{
    unsigned seed = 7;
    static uint8_t good[400000], bad[400000];
    an_epub(true);
    const size_t n = arc_n;
    memcpy(good, arc, n);
    int opened = 0;
    for (int round = 0; round < 3000; round++) {
        memcpy(bad, good, n);
        size_t len = n;
        seed = seed * 1103515245u + 12345u;
        if (round % 4 == 0)
            len = (seed >> 8) % n;
        for (int i = 0; i < 1 + round % 12; i++) {
            seed = seed * 1103515245u + 12345u;
            bad[(seed >> 8) % n] = seed >> 3;
        }
        save("bad.epub", bad, len);
        Book b;
        if (book_open(&b, path)) {
            opened++;
            for (int i = 0; i < b.parts_n; i++) {
                BkText t;
                book_read(&b, i, &t);
                bk_text_free(&t);
            }
            book_close(&b);
        }
    }
    ASSERT_TRUE(opened > 100);
    // The markup alone, cut and mixed
    static const char *const bits[] = {"<p>", "</p>", "<b", ">", "</", "<div class=\"", "\"", "&", "&#", ";", "<ul><li>", "</ul>", "<pre>", "text ", "\n", "<img src=a>", "<!--", "-->", "<![CDATA[", "]]>", "<h1 id=x>", "</h1>", "\xC3", "<br/>", "<style>", "</style>", "<ol>", "</li>", "<table><tr><td>"};
    Book none = {0};
    for (int round = 0; round < 4000; round++) {
        char s[2000] = "";
        for (int i = 0; i < 60; i++) {
            seed = seed * 1103515245u + 12345u;
            strcat(s, bits[(seed >> 10) % (sizeof(bits) / sizeof(*bits))]);
        }
        BkText t = {0};
        bk_from_html(&none, s, strlen(s), "a/", &t);
        for (int i = 0; i < t.paras_n; i++)
            if (t.paras[i].at < 0 || t.paras[i].len < 0 || t.paras[i].at + t.paras[i].len > t.len)
                test_failures++;
        bk_text_free(&t);
        bk_from_plain(s, strlen(s), round & 1, round & 2, &t);
        bk_text_free(&t);
    }
}

int main(void)
{
    char cmd[100];
    if (!mkdtemp(card))
        return 1;
    RUN_TEST(an_epub_with_all_in_it);
    RUN_TEST(plain_texts);
    RUN_TEST(a_long_text_in_pieces);
    RUN_TEST(names_letters_and_places);
    RUN_TEST(lines_and_pages);
    RUN_TEST(nothing_is_lost);
    RUN_TEST(a_percentage_gives_its_place);
    RUN_TEST(the_shelf);
    RUN_TEST(a_text_renamed_or_changed_keeps_its_place);
    RUN_TEST(taken_off_the_shelf_and_put_back);
    RUN_TEST(both_readers_let_the_bookmarks_follow);
    RUN_TEST(a_short_last_chapter_is_still_to_read);
    RUN_TEST(a_locked_book_is_not_opened);
    RUN_TEST(the_old_reader_s_place);
    RUN_TEST(an_empty_file_past_the_end);
    RUN_TEST(damaged_books);
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", card);
    if (system(cmd) != 0)
        return 1;
    TEST_REPORT();
    return test_failures;
}
