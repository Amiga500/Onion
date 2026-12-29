#include "app.h"
#include "cjson/cJSON.h"
static const int sizes[] = {2, 10, 25, 50};
static cJSON *read_json(const char *file) {
  char buf[16384];
  FILE *f = fopen(file, "r");
  if (!f)
    return NULL;
  size_t len = fread(buf, 1, sizeof buf - 1, f);
  fclose(f);
  buf[len] = 0;
  return cJSON_Parse(buf);
}
static const char *string(const cJSON *object, const char *key) {
  const cJSON *item = cJSON_GetObjectItem(object, key);
  return cJSON_IsString(item) && item->valuestring ? item->valuestring : "";
}
static int number(const cJSON *object, const char *key) {
  const cJSON *item = cJSON_GetObjectItem(object, key);
  return cJSON_IsNumber(item) ? item->valueint : -1;
}
void load_settings(App *a) {
  cJSON *json = read_json("servers.json"), *item;
  cJSON_ArrayForEach(item, json) {
    const char *name = string(item, "name"), *url = string(item, "url");
    if (a->nservers == COUNT(a->servers))
      break;
    if (!*name || strncmp(url, "https://", 8) ||
        strlen(url) >= sizeof a->servers[0].url)
      continue;
    Server *s = &a->servers[a->nservers++];
    put(s->name, name);
    clean_text(s->name);
    put(s->url, url);
  }
  if (!json && !access("servers.json", F_OK))
    put(a->note, "servers.json has a mistake: not used");
  cJSON_Delete(json);
  if (!a->nservers)
    a->servers[a->nservers++] = (Server){
        "Cloudflare", "https://speed.cloudflare.com/__down?bytes={bytes}"};
  json = read_json("settings.json");
  int server = number(json, "Server"), mb = number(json, "MB");
  cJSON_Delete(json);
  if (server >= 0 && server < a->nservers)
    a->server = server;
  a->mb = 10;
  for (int i = 0; i < COUNT(sizes); i++)
    if (mb == sizes[i])
      a->mb = mb;
}
static void save_settings(App *a) {
  FILE *f = fopen("settings.tmp", "w");
  if (f) {
    int rc = fprintf(f, "{\"Server\":%d,\"MB\":%d}\n", a->server, a->mb);
    if (!fclose(f) && rc > 0 && !rename("settings.tmp", "settings.json"))
      return;
  }
  put(a->note, "Unable to save settings");
}
void change_server(App *a, int d) {
  a->server = (a->server + a->nservers + d) % a->nservers;
  save_settings(a);
}
void change_size(App *a, int d) {
  for (int i = 0; i < COUNT(sizes); i++)
    if (a->mb == sizes[i]) {
      a->mb = sizes[(i + d + COUNT(sizes)) % COUNT(sizes)];
      break;
    }
  save_settings(a);
}
static void quote(FILE *f, const char *s) {
  fputc('"', f);
  for (; *s; s++) {
    unsigned char c = *s;
    if (c == '"' || c == '\\')
      fputc('\\', f);
    if (c < 32)
      fprintf(f, "\\u%04x", c);
    else
      fputc(c, f);
  }
  fputc('"', f);
}
static void pair(FILE *f, const char *k, const char *v) {
  fprintf(f, "\"%s\": ", k);
  quote(f, v);
}
void save_log(App *a, const char *dir) {
  const char *names[] = {"State", "SSID",     "BSSID",  "IP",    "Gateway",
                         "DNS",   "Lookup",   "Signal", "Power", "Frequency",
                         "Rate",  "Security", "Drops",  "Local", "Remote",
                         "Scan",  "Time"};
  Report *r = &a->r;
  char path[512], name[96], stamp[64];
  const char *in = strncmp(dir, "/mnt/SDCARD/", 12) ? dir : dir + 12;
  time_t now = time(NULL);
  strftime(name, sizeof name, "wifi-test-%Y%m%d-%H%M%S.log", localtime(&now));
  strftime(stamp, sizeof stamp, "%FT%T%z", localtime(&now));
  mkdir(dir, 0755);
  fmt(path, "%s/%s", dir, name);
  FILE *f = fopen(path, "wx");
  // A reset clock can produce the same timestamp on every boot.
  for (int i = 1; !f && errno == EEXIST && i <= 999; i++) {
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", localtime(&now));
    fmt(name, "wifi-test-%s-%d.log", stamp, i);
    fmt(path, "%s/%s", dir, name);
    f = fopen(path, "wx");
  }
  strftime(stamp, sizeof stamp, "%FT%T%z", localtime(&now));
  if (!f) {
    fmt(a->note, "Save failed: %s", strerror(errno));
    return;
  }
  fprintf(f, "{\n\"Version\": \"%s\",\n", VERSION);
  pair(f, "Saved", stamp);
  fputs(",\n", f);
  pair(f, "Phase", r->phase);
  fputs(",\n\"Report\": {\n", f);
  for (int i = 0; i < NFIELDS; i++) {
    pair(f, names[i], r->f[i]);
    fputs(",\n", f);
  }
  fputs("\"Networks\": [", f);
  for (int i = 0; i < r->count; i++) {
    AP *p = &r->aps[i];
    fprintf(f, "%s\n{", i ? "," : "");
    pair(f, "Name", p->name);
    fputs(", ", f);
    pair(f, "MAC", p->mac);
    fputs(", ", f);
    pair(f, "Security", p->security);
    fprintf(f, ", \"MHz\": %d, \"DBM\": %d}", p->freq, p->dbm);
  }
  fputs("]},\n", f);
  pair(f, "Server", a->servers[a->server].name);
  fprintf(f, ", \"MB\": %d, \"TestedMB\": %d,\n", a->mb, r->tested_mb);
  fprintf(f,
          "\"Bytes\": %lu, \"Seconds\": %.3f, \"PeakMbps\": %.2f, "
          "\"AverageMbps\": %.2f, \"TLSVerified\": false,\n",
          (unsigned long)r->meter.bytes, r->meter.elapsed, r->meter.peak,
          r->meter.average);
  pair(f, "LastTest", r->tested);
  fputs(",\n", f);
  pair(f, "Result", r->speed);
  fputs(",\n", f);
  pair(f, "Error", r->error);
  fputs("\n}\n", f);
  bool failed = ferror(f);
  if (fclose(f) || failed) {
    unlink(path);
    put(a->note, "Write failed");
  } else
    fmt(a->note, "Saved in %s: %s", in, name);
}
