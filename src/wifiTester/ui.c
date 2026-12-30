#include "app.h"
#include "theme/render/canvas_ui.h"
#include <linux/fb.h>
#include <sys/mman.h>
uint32_t canvas_px[640 * 480];
static CuiCanvas ui = {canvas_px, 640};
static struct fb_var_screeninfo v;
static struct fb_fix_screeninfo fix;
static unsigned char *mem;
static unsigned pages;
static size_t bytes;
#define INSET CUI_RGB(38, 38, 41)
bool screen_init(void) {
  int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
  if (fd < 0)
    return false;
  if (ioctl(fd, FBIOGET_VSCREENINFO, &v) ||
      ioctl(fd, FBIOGET_FSCREENINFO, &fix) || !v.xres || !v.yres ||
      v.xres > 1920 || v.yres > 1920 ||
      (v.bits_per_pixel != 32 && v.bits_per_pixel != 16)) {
    close(fd);
    return false;
  }
  unsigned pitch = v.xres * (v.bits_per_pixel / 8);
  if (fix.line_length < pitch)
    fix.line_length = pitch;
  pages = v.yres_virtual / v.yres;
  unsigned available = fix.smem_len / fix.line_length / v.yres;
  if (pages > available)
    pages = available;
  bytes = pages * fix.line_length * v.yres;
  mem = pages ? mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)
              : MAP_FAILED;
  close(fd);
  return mem != MAP_FAILED;
}
void screen_close(void) {
  if (mem && mem != MAP_FAILED)
    munmap(mem, bytes);
  TTF_Quit();
}
void present(void) {
  // RedOnion exposes a rotated framebuffer. Honour pitch and update all pages.
  unsigned cols[1920];
  for (unsigned x = 0; x < v.xres; x++)
    cols[x] = 639 - x * 640 / v.xres;
  for (unsigned y = 0; y < v.yres; y++) {
    const uint32_t *src = canvas_px + (479 - y * 480 / v.yres) * 640;
    uint8_t *line = mem + y * fix.line_length;
    if (v.bits_per_pixel == 32 && v.red.offset == 16 && v.green.offset == 8 &&
        !v.blue.offset) {
      for (unsigned x = 0; x < v.xres; x++)
        ((uint32_t *)line)[x] = src[cols[x]] | 0xff000000;
    } else
      for (unsigned x = 0; x < v.xres; x++) {
        unsigned c = src[cols[x]], r = c >> 16 & 255, g = c >> 8 & 255,
                 b = c & 255;
        if (v.bits_per_pixel == 32)
          ((uint32_t *)line)[x] = 0xff000000 | (r << v.red.offset) |
                                  (g << v.green.offset) | (b << v.blue.offset);
        else
          ((uint16_t *)line)[x] = ((r >> 3) << v.red.offset) |
                                  ((g >> 2) << v.green.offset) |
                                  ((b >> 3) << v.blue.offset);
      }
  }
  size_t page = bytes / pages;
  for (unsigned i = 1; i < pages; i++)
    memcpy(mem + i * page, mem, page);
}
// The page at rest: a new level, or the cable
bool battery_again(void) { return cui_battery_again(&ui); }
// One line of text, cut with "..." at width; "--" when there is none.
static void text(int x, int y, int size, uint32_t color, int width,
                 const char *s) {
  char line[256];
  cui_fit(*s ? s : "--", size, width, line, sizeof line);
  cui_text(&ui, x, y, line, size, color, CUI_LEFT);
}
static void row(int i, const char *k, const char *value, uint32_t color) {
  int y = 128 + i * 30;
  if (!(i % 2))
    cui_rrect(&ui, 16, y - 15, 608, 30, 8, INSET);
  text(28, y, 18, CUI_GREY, 170, k);
  text(206, y, 18, color, 408, value);
}
// What the checks have not found yet, while they run.
static const char *pending(const App *a, const char *value) {
  return *value || !*a->r.phase || !strcmp(a->r.phase, "Downloading")
             ? value
             : "Checking...";
}
// What the first report already has, or never will: no router, no DNS server.
static const char *known(const App *a, const char *value, const char *none) {
  return *value || !*a->r.f[STAMP] ? pending(a, value) : none;
}
static void draw_overview(const App *a) {
  const Report *r = &a->r;
  const char (*f)[192] = r->f;
  char s[230];
  const char *advice = NULL, *none = no_link(r, &advice);
  if ((none || !*f[IP]) && !*r->phase) {
    bool joined = !strcmp(f[STATE], "COMPLETED");
    cui_text(&ui, 320, 220,
             none        ? none
             : joined    ? "No IP address yet"
             : *f[STATE] ? f[STATE]
                         : "Not checked yet",
             25, CUI_WHITE, CUI_CENTER);
    cui_text(&ui, 320, 256,
             none     ? advice
             : joined ? "The router has not given one. X checks again."
                      : "X checks again.",
             18, CUI_GREY, CUI_CENTER);
    return;
  }
  int dbm = atoi(f[SIGNAL]);
  bool measured = strstr(f[SIGNAL], "dBm") && dbm < 0;
  if (measured)
    fmt(s, "%d dBm    %s", dbm,
        dbm >= -60   ? "Strong"
        : dbm >= -72 ? "Fair"
                     : "Weak");
  else
    put(s, known(a, f[SIGNAL], "Unknown"));
  row(0, "Network", known(a, f[SSID], ""), CUI_WHITE);
  row(1, "Signal", s,
      !measured    ? CUI_WHITE
      : dbm >= -60 ? CUI_GOOD
      : dbm >= -72 ? CUI_WARN
                   : CUI_BAD);
  if (measured) // from -90 to -30 dBm
    cui_progress(&ui, 404, 154, 200, 8,
                 dbm <= -90 ? 0.02 : dbm >= -30 ? 1 : (dbm + 90) / 60.0);
  row(2, "IP address", pending(a, f[IP]), CUI_WHITE);
  row(3, "Router", known(a, f[GATEWAY], "None"), CUI_WHITE);
  row(4, "Router ping", pending(a, f[LOCAL]), CUI_WHITE);
  row(5, "Internet ping", pending(a, f[REMOTE]), CUI_WHITE);
  row(6, "DNS servers", known(a, f[DNS], "None"), CUI_WHITE);
  row(7, "Power save", pending(a, f[POWER]), CUI_WHITE);
  bool failed = *r->error && *r->phase != 'D';
  if (failed)
    put(s, r->error);
  else if (r->meter.bytes)
    fmt(s, "%.1f Mbps    peak %.1f", r->meter.average, r->meter.peak);
  else
    fmt(s, "Press %s to start", swapab_letter(SW_BTN_A));
  row(8, "Speed test", s,
      failed           ? CUI_BAD
      : r->meter.bytes ? CUI_WHITE
                       : CUI_GREY);
}
// The speed over time. While the test runs, the newest 20 seconds; when it
// has ended, all of it.
static void graph(const Report *r, bool running) {
  const typeof(r->meter) *m = &r->meter;
  const int left = 72, right = 608, top = 206, bottom = 306;
  double scale = 5, end = m->used ? m->points[m->used - 1].seconds : 0,
         start = 0;
  while (scale < m->peak)
    scale *= 2;
  if (end < 2)
    end = 2;
  if (running && end > 20)
    start = end - 20;
  char s[40];
  for (int i = 0; i < 3; i++) {
    int y = top + (bottom - top) * i / 2;
    fmt(s, "%g", scale * (2 - i) / 2);
    cui_text(&ui, left - 10, y, s, 16, CUI_GREY, CUI_RIGHT);
    cui_rect(&ui, left, y, right - left, 1, CUI_TRACK);
  }
  for (int i = 0; i <= 4; i++) {
    fmt(s, end - start < 10 ? "%.1f s" : "%.0f s",
        start + (end - start) * i / 4);
    cui_text(&ui, left + (right - left) * i / 4, bottom + 16, s, 16, CUI_GREY,
             i == 4   ? CUI_RIGHT
             : i == 0 ? CUI_LEFT
                      : CUI_CENTER);
  }
  if (!m->used)
    return;
#define PX(t) (left + ((t)-start) * (right - left) / (end - start))
#define PY(mbps) (bottom - (mbps) * (bottom - top) / scale)
  uint32_t fill = cui_mix(CUI_PANEL, CUI_ACCENT, 0.35f);
  double t0 = 0, v0 = 0;
  // the area under the line first, then the line over it
  for (int pass = 0; pass < 2; pass++) {
    t0 = v0 = 0;
    for (int i = 0; i < m->used; i++) {
      double t1 = m->points[i].seconds, v1 = m->points[i].mbps;
      if (t1 > start) {
        double from = t0 < start ? start : t0,
               at = t1 > t0 ? v0 + (v1 - v0) * (from - t0) / (t1 - t0) : v1;
        if (pass)
          cui_line(&ui, PX(from), PY(at), PX(t1), PY(v1), 3, CUI_ACCENT_LIGHT);
        else
          for (int x = PX(from); x < (int)PX(t1); x++) {
            double part = PX(t1) > PX(from)
                              ? (x - PX(from)) / (PX(t1) - PX(from))
                              : 0;
            int y = PY(at + (v1 - at) * (part < 0 ? 0 : part));
            cui_rect(&ui, x, y, 1, bottom - y, fill);
          }
      }
      t0 = t1;
      v0 = v1;
    }
  }
  if (running)
    cui_disc(&ui, PX(t0), PY(v0), 5, CUI_WHITE);
  // the peak, as a dotted line
  for (int x = left; m->peak > 0 && x < right; x += 10)
    cui_rect(&ui, x, PY(m->peak), 5, 1, CUI_WARN);
}
static void draw_speed(const App *a) {
  const Report *r = &a->r;
  const typeof(r->meter) *m = &r->meter;
  bool running = !strcmp(r->phase, "Downloading");
  char s[320];
  cui_rrect(&ui, 16, 112, 608, 232, 12, CUI_PANEL);
  if (a->queued || !r->tested_mb || (!running && !m->bytes)) {
    fmt(s, "Press %s to start", swapab_letter(SW_BTN_A));
    cui_text(&ui, 320, 160,
             a->queued       ? "Waiting for the connection..."
             : r->tested_mb ? "No result"
                            : s,
             25, CUI_WHITE, CUI_CENTER);
    graph(r, false);
  } else {
    fmt(s, "%.1f", running ? m->current : m->average);
    bool connecting = running && !m->bytes;
    int w = connecting ? 0
                       : cui_text(&ui, 32, 154, s, 44, CUI_WHITE, CUI_LEFT);
    if (connecting)
      cui_text(&ui, 32, 154, "Connecting...", 25, CUI_WHITE, CUI_LEFT);
    else
      cui_text(&ui, 32 + w + 10, 163, running ? "Mbps" : "Mbps average", 18,
               CUI_GREY, CUI_LEFT);
    text(400, 136, 17, CUI_GREY, 208, r->tested);
    if (running)
      fmt(s, "Average %.1f", m->average);
    else
      fmt(s, "%.1f MB in %.1f s", m->bytes / 1e6, m->elapsed);
    text(400, 159, 17, CUI_WHITE, 208, s);
    fmt(s, "Peak %.1f", m->peak);
    text(400, 182, 17, CUI_WARN, 208, s);
    graph(r, running);
  }
  // the test's progress, or how it ended
  double part = r->tested_mb ? m->bytes / (r->tested_mb * 1e6) : 0;
  if (running || !r->tested_mb || (!*r->error && part >= 1)) {
    cui_progress(&ui, 16, 356, 608, 8, part);
  } else {
    bool failed = *r->error;
    bool stopped = !strcmp(r->speed, "Canceled");
    put(s, failed    ? r->error
           : stopped ? "Stopped before the end"
                     : "Ended after 120 s, the result is valid");
    text(28, 360, 17, failed ? CUI_BAD : stopped ? CUI_WARN : CUI_WHITE, 584, s);
  }
  // server and size: chosen here, for the next test
  uint32_t arrow = running ? CUI_DIM : CUI_WHITE;
  cui_rrect(&ui, 16, 376, 370, 36, 10, INSET);
  text(28, 394, 17, CUI_GREY, 70, "Server");
  text(100, 394, 18, arrow, 236, a->servers[a->server].name);
  cui_line(&ui, 356, 390, 362, 384, 2.5f, arrow);
  cui_line(&ui, 362, 384, 368, 390, 2.5f, arrow);
  cui_line(&ui, 356, 398, 362, 404, 2.5f, arrow);
  cui_line(&ui, 362, 404, 368, 398, 2.5f, arrow);
  cui_rrect(&ui, 396, 376, 228, 36, 10, INSET);
  text(408, 394, 17, CUI_GREY, 50, "Size");
  fmt(s, "%d MB", a->mb);
  cui_text(&ui, 540, 394, s, 18, arrow, CUI_CENTER);
  cui_chevron(&ui, 480, 394, -1, arrow);
  cui_chevron(&ui, 602, 394, 1, arrow);
}
static void draw_nearby(const App *a) {
  const Report *r = &a->r;
  char s[64];
  if (!r->count) {
    cui_text(&ui, 320, 240, *r->phase ? "Searching..." : "No networks found",
             25, CUI_WHITE, CUI_CENTER);
    return;
  }
  int last = a->scroll + 8 < r->count ? a->scroll + 8 : r->count;
  fmt(s, "%d-%d of %d", a->scroll + 1, last, r->count);
  text(28, 124, 16, CUI_GREY, 290, s);
  text(340, 124, 16, CUI_GREY, 120, "Security");
  text(470, 124, 16, CUI_GREY, 76, "Channel");
  text(560, 124, 16, CUI_GREY, 60, "dBm");
  for (int i = a->scroll; i < last; i++) {
    const AP *p = &r->aps[i];
    int y = 152 + (i - a->scroll) * 32;
    bool ours = *p->mac && !strcasecmp(p->mac, r->f[BSSID]);
    if (ours)
      cui_rrect(&ui, 16, y - 15, 608, 30, 8, CUI_ACCENT);
    else if (!((i - a->scroll) % 2))
      cui_rrect(&ui, 16, y - 15, 608, 30, 8, INSET);
    uint32_t dim = ours ? CUI_WHITE : CUI_GREY;
    text(28, y, 18, CUI_WHITE, 300, p->name);
    text(340, y, 17, dim, 120, p->security);
    fmt(s, "%d", channel(p->freq));
    text(470, y, 17, dim, 60, channel(p->freq) ? s : "?");
    fmt(s, "%d", p->dbm);
    text(560, y, 17, dim, 60, p->dbm ? s : "?");
  }
}
static void draw_details(const App *a) {
  const char (*f)[192] = a->r.f;
  char s[64] = "";
  if (*f[FREQ])
    fmt(s, "%d MHz    channel %d", atoi(f[FREQ]), channel(atoi(f[FREQ])));
  row(0, "Wi-Fi state",
      strcmp(f[STATE], "COMPLETED") ? pending(a, f[STATE]) : "Connected",
      CUI_WHITE);
  row(1, "Access point", known(a, f[BSSID], ""), CUI_WHITE);
  row(2, "Security", known(a, f[SECURITY], ""), CUI_WHITE);
  row(3, "Frequency", known(a, s, ""), CUI_WHITE);
  row(4, "Link rate", known(a, f[RATE], ""), CUI_WHITE);
  row(5, "Dropped packets", pending(a, f[DROPS]), CUI_WHITE);
  row(6, "DNS lookup", pending(a, f[LOOKUP]), CUI_WHITE);
  row(7, "Network scan", pending(a, f[SCAN]), CUI_WHITE);
  // 2026-12-27T18:32:10+0100: without the T and the zone
  fmt(s, "%.10s  %.8s", f[STAMP], strlen(f[STAMP]) > 11 ? f[STAMP] + 11 : "");
  row(8, "Checked at", pending(a, *f[STAMP] ? s : ""), CUI_WHITE);
}
static void draw_tabs(const App *a) {
  static const char *const names[] = {"Overview", "Speed test", "Nearby",
                                      "Details"};
  cui_text(&ui, 24, 86, "L", 17, CUI_GREY, CUI_CENTER);
  cui_text(&ui, 616, 86, "R", 17, CUI_GREY, CUI_CENTER);
  for (int i = 0; i < NTABS; i++) {
    int x = 42 + i * 140;
    bool on = i == a->page;
    cui_rrect(&ui, x, 70, 134, 32, 16, on ? CUI_ACCENT : CUI_PANEL);
    cui_text(&ui, x + 67, 86, names[i], 18, on ? CUI_WHITE : CUI_GREY,
             CUI_CENTER);
  }
}
void draw(const App *a) {
  const Report *r = &a->r;
  bool running = !strcmp(r->phase, "Downloading");
  bool joined = *r->f[BSSID] || !strcmp(r->f[STATE], "COMPLETED");
  const char *status = running                   ? "Testing"
                       : *r->phase               ? "Checking"
                       : joined && *r->f[IP]     ? "Connected"
                                                 : "Offline";
  cui_rect(&ui, 0, 0, CUI_W, CUI_H, CUI_BG);
  cui_header(&ui, "wifi", "Wi-Fi Tester", status, cui_batteryLevel());
  draw_tabs(a);
  switch (a->page) {
  case OVERVIEW:
    draw_overview(a);
    break;
  case SPEED:
    draw_speed(a);
    break;
  case NEARBY:
    draw_nearby(a);
    break;
  case DETAILS:
    draw_details(a);
    break;
  }
  cui_rect(&ui, 0, 428, CUI_W, 52, CUI_HEAD);
  // a message takes the footer's place until the next button
  if (*a->note) {
    text(16, 454, 18, CUI_WARN, 608, a->note);
    return;
  }
  int x = 16;
  if (running) {
    cui_hint(&ui, x, 454, "B", "STOP", 20);
    return;
  }
  x += cui_hint(&ui, x, 454, "A", r->tested_mb ? "TEST AGAIN" : "SPEED TEST",
                20);
  x += cui_hint(&ui, x, 454, "B", a->page == OVERVIEW ? "EXIT" : "BACK", 20);
  x += cui_hint(&ui, x, 454, "X", "CHECK", 20);
  cui_hint(&ui, x, 454, "Y", "SAVE LOG", 20);
}
