#include "app.h"
#include "curl_min.h"
#include <dlfcn.h>
typedef struct {
  Report *r;
  size_t received, limit, previous;
  int64_t start, last;
} Transfer;
static void sample(Transfer *t, int64_t now) {
  if (now - t->last < 200)
    return;
  if (now - t->last > 3000) { // the console slept: that time is not measured
    t->start += now - t->last;
    t->last = now;
    t->previous = t->received;
    return;
  }
  Report *r = t->r;
  double recent = (t->received - t->previous) * .008 / (now - t->last);
  r->meter.current = (!t->previous || recent == 0)
                         ? recent
                         : .6 * recent + .4 * r->meter.current;
  r->meter.elapsed = (now - t->start) / 1000.;
  r->meter.bytes = t->received;
  r->meter.average = t->received * 8e-6 / r->meter.elapsed;
  if (r->meter.current > r->meter.peak)
    r->meter.peak = r->meter.current;
  typeof(r->meter) *m = &r->meter;
  if (m->used < COUNT(m->points))
    m->points[m->used++] = (typeof(m->points[0])){m->elapsed, m->current};
  if (t->received)
    fmt(r->speed, "%.1f / %d MB   %.2f Mbps", t->received / 1e6, r->tested_mb,
        r->meter.average);
  t->previous = t->received;
  t->last = now;
  send_report(r);
}
// Keep the display current when data stops arriving.
static int progress(void *arg, wt_curl_off_t a, wt_curl_off_t b,
                    wt_curl_off_t c, wt_curl_off_t d) {
  (void)a;
  (void)b;
  (void)c;
  (void)d;
  if (stop_download)
    return 1;
  sample(arg, millis());
  return 0;
}
static size_t discard(char *data, size_t size, size_t count, void *arg) {
  (void)data;
  Transfer *t = arg;
  size_t n = size * count;
  size_t left = t->limit - t->received;
  if (!t->received && n) {
    // The measure starts with the first data. A name server that answers at
    // the second try takes 5 s: counted in, 41 Mbps became 11.
    t->start = t->last = millis();
    memset(&t->r->meter, 0, sizeof t->r->meter);
    t->r->meter.used = 1;
  }
  t->received += n < left ? n : left;
  sample(t, millis());
  // Stop even when a server ignored the Range header.
  return stop_download || t->received == t->limit ? 0 : n;
}
void download(Report *r, const Server *s, int mb) {
  char url[600], range[40], error[WT_ERROR_SIZE] = {0};
  const char *mark = strstr(s->url, "{bytes}");
  int bytes = mb * 1000000;
  if (mark)
    fmt(url, "%.*s%d%s", (int)(mark - s->url), s->url, bytes, mark + 7);
  else
    put(url, s->url);
  fmt(range, "0-%d", bytes - 1);
  r->tested_mb = mb;
  put(r->tested, s->name);
  *r->error = 0;
  put(r->speed, "Connecting...");
  send_report(r);
  // RedOnion's own libcurl, only when a test starts: opening it with its TLS
  // library takes a while, and the other tabs do not need it.
  void *lib = dlopen("libcurl.so.4", RTLD_NOW);
  WT_CURL *(*create)(void) = lib ? dlsym(lib, "curl_easy_init") : NULL;
  int (*setopt)(WT_CURL *, int, ...) = lib ? dlsym(lib, "curl_easy_setopt") : NULL;
  int (*perform)(WT_CURL *) = lib ? dlsym(lib, "curl_easy_perform") : NULL;
  int (*getinfo)(WT_CURL *, int, ...) =
      lib ? dlsym(lib, "curl_easy_getinfo") : NULL;
  void (*cleanup)(WT_CURL *) = lib ? dlsym(lib, "curl_easy_cleanup") : NULL;
  const char *(*text)(int) = lib ? dlsym(lib, "curl_easy_strerror") : NULL;
  WT_CURL *h = create && setopt && perform && getinfo && cleanup && text
                   ? create()
                   : NULL;
  if (!h) {
    put(r->speed, "Unable to start libcurl");
    put(r->error, lib ? "libcurl did not start" : dlerror());
    return;
  }
  Transfer x = {.r = r, .limit = bytes};
  setopt(h, WT_OPT_URL, url);
  // This handle is used only for the disposable public speed-test payload.
  // Handheld clocks can reset on boot. Server identity is not verified.
  setopt(h, WT_OPT_SSL_VERIFYPEER, 0L);
  setopt(h, WT_OPT_SSL_VERIFYHOST, 0L);
  setopt(h, WT_OPT_FOLLOWLOCATION, 0L);
  setopt(h, WT_OPT_XFERINFOFUNCTION, progress);
  setopt(h, WT_OPT_XFERINFODATA, &x);
  setopt(h, WT_OPT_NOPROGRESS, 0L);
  setopt(h, WT_OPT_CONNECTTIMEOUT, 15L);
  setopt(h, WT_OPT_TIMEOUT, 120L);
  setopt(h, WT_OPT_IPRESOLVE, (long)WT_IPRESOLVE_V4);
  if (*r->f[IP])
    setopt(h, WT_OPT_INTERFACE, r->f[IP]);
  if (!mark)
    setopt(h, WT_OPT_RANGE, range);
  setopt(h, WT_OPT_ERRORBUFFER, error);
  setopt(h, WT_OPT_WRITEFUNCTION, discard);
  setopt(h, WT_OPT_WRITEDATA, &x);
  setopt(h, WT_OPT_FAILONERROR, 1L);
  x.start = x.last = millis();
  int code = perform(h);
  double elapsed = (millis() - x.start) / 1000.;
  if (x.received && elapsed < .001)
    elapsed = .001;
  r->meter.bytes = x.received;
  r->meter.elapsed = elapsed;
  r->meter.average = elapsed > 0 ? x.received * 8e-6 / elapsed : 0;
  // Include a final partial sample without treating a tiny tail as a burst.
  double tail = elapsed * 1000 - (x.last - x.start);
  if (tail >= 100) {
    double rate = (x.received - x.previous) * 8e-3 / tail;
    if (x.previous)
      rate = .6 * rate + .4 * r->meter.current;
    if (rate > r->meter.peak)
      r->meter.peak = rate;
  }
  if (r->meter.average > r->meter.peak)
    r->meter.peak = r->meter.average;
  if (stop_download && x.received < x.limit) {
    put(r->speed, "Canceled");
    cleanup(h);
    return;
  }
  long status = 0;
  char *type = NULL;
  getinfo(h, WT_INFO_RESPONSE_CODE, &status);
  getinfo(h, WT_INFO_CONTENT_TYPE, &type);
  if (status && status != 200 && status != 206)
    fmt(r->speed, "HTTP %ld", status);
  else if (type && !strncasecmp(type, "text/", 5))
    put(r->speed, "Unexpected text response");
  else if ((code == WT_E_WRITE_ERROR || code == WT_E_OK) &&
           x.received == x.limit && elapsed > 0) {
    fmt(r->speed, "%.2f Mbps   %d MB in %.2fs", mb * 8. / elapsed, mb, elapsed);
    cleanup(h);
    return;
  } else if (code == WT_E_OPERATION_TIMEDOUT && x.received) {
    // A slow network: what arrived in the 120 s is the result.
    fmt(r->speed, "%.2f Mbps   %.1f MB in %.0fs", r->meter.average,
        x.received / 1e6, elapsed);
    cleanup(h);
    return;
  } else if (code == WT_E_OK)
    fmt(r->speed, "Short response (%lu bytes)", (unsigned long)x.received);
  else
    put(r->speed, text(code));
  put(r->error, *error ? error : r->speed);
  cleanup(h);
}
