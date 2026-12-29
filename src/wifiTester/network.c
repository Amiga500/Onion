#include "app.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <net/if.h>
#include <netdb.h>
#include <sys/prctl.h>

// These commands run inside the diagnostic worker's process group.
static char output[160 * 1024];
static char *run(int timeout, char *const argv[]) {
  int p[2];
  output[0] = 0;
  if (pipe2(p, O_CLOEXEC))
    return output;
  pid_t pid = fork();
  if (!pid) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    dup2(p[1], 1);
    int fd = open("/dev/null", O_WRONLY);
    if (fd >= 0)
      dup2(fd, 2);
    execvp(argv[0], argv);
    _exit(127);
  }
  close(p[1]);
  if (pid > 0) {
    int64_t end = millis() + timeout * 1000;
    size_t n = 0;
    struct pollfd fd = {p[0], POLLIN, 0};
    while (n < sizeof output - 1) {
      int left = end - millis();
      if (left <= 0 || poll(&fd, 1, left) <= 0)
        break;
      ssize_t k = read(p[0], output + n, sizeof output - 1 - n);
      if (k <= 0)
        break;
      n += k;
    }
    output[n] = 0;
    if (waitpid(pid, NULL, WNOHANG) == 0) {
      kill(pid, SIGKILL);
      waitpid(pid, NULL, 0);
    }
  }
  close(p[0]);
  return output;
}
#define cmd(t, ...) run(t, (char *[]){__VA_ARGS__, NULL})
static char *readfile(const char *path) {
  FILE *f = fopen(path, "r");
  size_t n = f ? fread(output, 1, sizeof output - 1, f) : 0;
  if (f)
    fclose(f);
  while (n && isspace((unsigned char)output[n - 1]))
    n--;
  output[n] = 0;
  return output;
}
static char *skip(char *s) { return s + strspn(s, " \t"); }
// iw and wpa_cli write a byte that is not a plain letter as \xNN and double
// a backslash: back to the network's name as it is.
static int hex(char c) {
  return c >= '0' && c <= '9' ? c - '0'
         : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10
                                              : -1;
}
// A network's name is 32 free bytes: what is not UTF-8 becomes "?" and what
// would move the cursor a space, or the screen shows no name at all and the
// log is not valid JSON.
void clean_text(char *s) {
  unsigned char *p = (unsigned char *)s, *d = p;
  while (*p) {
    int n = *p < 0x80                  ? 1
            : *p >= 0xc2 && *p <= 0xdf ? 2
            : (*p & 0xf0) == 0xe0      ? 3
            : *p >= 0xf0 && *p <= 0xf4 ? 4
                                       : 0;
    for (int i = 1; i < n; i++)
      if ((p[i] & 0xc0) != 0x80)
        n = 0;
    // longer than needed, half of a pair, above the last character
    if ((n == 3 && ((*p == 0xe0 && p[1] < 0xa0) || (*p == 0xed && p[1] > 0x9f))) ||
        (n == 4 && ((*p == 0xf0 && p[1] < 0x90) || (*p == 0xf4 && p[1] > 0x8f))))
      n = 0;
    if (n > 1) {
      while (n--)
        *d++ = *p++;
    } else {
      *d++ = !n ? '?' : *p < 32 || *p == 127 ? ' ' : *p;
      p++;
    }
  }
  *d = 0;
}
void decode_ssid(char *s) {
  char *start = s, *d = s;
  while (*s) {
    if (s[0] == '\\' && s[1] == 'x' && hex(s[2]) >= 0 && hex(s[3]) >= 0) {
      int byte = hex(s[2]) << 4 | hex(s[3]);
      // A hidden network can be a row of zeros: nothing to show.
      if (byte)
        *d++ = byte;
      s += 4;
    } else if (s[0] == '\\' && (s[1] == '\\' || s[1] == '"')) {
      *d++ = s[1];
      s += 2;
    } else if (s[0] == '\\' && s[1] && strchr("nrte", s[1])) {
      *d++ = ' '; // wpa_cli's line end, tab and escape
      s += 2;
    } else
      *d++ = *s++;
  }
  *d = 0;
  clean_text(start);
}
static void field(char *dst, const char *key) {
  if (*dst)
    return;
  size_t n = strlen(key);
  for (char *l = output; *l;) {
    l = skip(l);
    if (!strncmp(l, key, n)) {
      l = skip(l + n);
      size_t len = strcspn(l, "\r\n");
      if (len > 191)
        len = 191;
      memcpy(dst, l, len);
      dst[len] = 0;
      return;
    }
    l = strchr(l, '\n');
    if (!l)
      break;
    l++;
  }
}
void route(Report *r, const char *rows) {
  unsigned best = ~0u;
  while (rows && *rows) {
    unsigned dst, gw, flags, metric, mask;
    if (sscanf(rows, "wlan0 %x %x %x %*d %*d %u %x", &dst, &gw, &flags, &metric,
               &mask) == 5 &&
        !dst && !mask && (flags & 3) == 3 && metric < best) {
      best = metric;
      inet_ntop(AF_INET, &gw, r->f[GATEWAY], 192);
    }
    rows = strchr(rows, '\n');
    if (rows)
      rows++;
  }
}
static void read_address(char *dest) {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0)
    return;
  struct ifreq ifr = {.ifr_name = "wlan0"};
  if (!ioctl(fd, SIOCGIFADDR, &ifr))
    inet_ntop(AF_INET, &((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr, dest,
              192);
  close(fd);
}
// Joined to a network or not, and the address: no command is started for it.
void link_now(char *out, size_t size) {
  char ip[192] = "";
  read_address(ip);
  snprintf(out, size, "%.8s %.60s",
           readfile("/sys/class/net/wlan0/carrier"), ip);
}
// The dBm of the network we are on in /proc/net/wireless, 0 without one.
int signal_of(const char *table) {
  const char *p = strstr(table, "wlan0:");
  int level;
  return p && sscanf(p, "wlan0: %*s %*s %d", &level) == 1 && level < 0 &&
                 level > -200
             ? level
             : 0;
}
int signal_now(void) { return signal_of(readfile("/proc/net/wireless")); }
static void status(Report *r) {
  char (*f)[192] = r->f;
  put(f[POWER], "Unknown");
  char *list = readfile("/etc/resolv.conf"), *l;
  while ((l = strsep(&list, "\n"))) {
    char ip[64];
    if (sscanf(l, " nameserver %63s", ip) == 1) {
      size_t n = strlen(f[DNS]);
      snprintf(f[DNS] + n, 192 - n, "%s%s", n ? ", " : "", ip);
    }
  }
  if (access("/sys/class/net/wlan0", F_OK)) {
    put(f[STATE], "Wi-Fi is off");
    return;
  }
  read_address(f[IP]);
  route(r, readfile("/proc/net/route"));
  cmd(2, "iw", "dev", "wlan0", "link");
  field(f[SSID], "SSID:");
  field(f[BSSID], "Connected to ");
  f[BSSID][17] = 0;
  field(f[FREQ], "freq:");
  field(f[SIGNAL], "signal:");
  field(f[RATE], "tx bitrate:");
  cmd(2, "wpa_cli", "-i", "wlan0", "status");
  field(f[STATE], "wpa_state=");
  field(f[SSID], "ssid=");
  decode_ssid(f[SSID]);
  field(f[BSSID], "bssid=");
  field(f[IP], "ip_address=");
  field(f[SECURITY], "key_mgmt=");
  field(f[FREQ], "freq=");
  if (!*f[STATE])
    put(f[STATE], readfile("/sys/class/net/wlan0/operstate"));
  if (!*f[SIGNAL]) {
    cmd(2, "wpa_cli", "-i", "wlan0", "signal_poll");
    char rss[192] = {0};
    field(rss, "RSSI=");
    if (atoi(rss) < 0)
      fmt(f[SIGNAL], "%d dBm", atoi(rss));
    else {
      char *p = strstr(readfile("/proc/net/wireless"), "wlan0:");
      int level;
      if (p && sscanf(p, "wlan0: %*s %*s %d", &level) == 1)
        fmt(f[SIGNAL], "%d (driver)", level);
    }
  }
  cmd(2, "iw", "dev", "wlan0", "get", "power_save");
  char mode[192] = {0};
  field(mode, "Power save:");
  if (!strcmp(mode, "on"))
    put(f[POWER], "Enabled");
  else if (!strcmp(mode, "off"))
    put(f[POWER], "Disabled");
  char rx[32];
  put(rx, readfile("/sys/class/net/wlan0/statistics/rx_dropped"));
  char *tx = readfile("/sys/class/net/wlan0/statistics/tx_dropped");
  fmt(f[DROPS], "RX %s    TX %.32s", *rx ? rx : "?", *tx ? tx : "?");
}
// No connection: what it is, and what to do about it. NULL: there is one, or
// it cannot be told.
const char *no_link(const Report *r, const char **advice) {
  const char *s = r->f[STATE];
  if (*r->f[BSSID] || !strcmp(s, "COMPLETED"))
    return NULL;
  if (!strcmp(s, "Wi-Fi is off") || !strcmp(s, "INTERFACE_DISABLED")) {
    *advice = "Turn Wi-Fi on in Settings, then press X.";
    return "Wi-Fi is off";
  }
  if (!strcmp(s, "DISCONNECTED") || !strcmp(s, "INACTIVE") ||
      !strcmp(s, "SCANNING") || !strcmp(s, "down")) {
    *advice = "Choose one in Settings, then press X.";
    return "Not connected to a network";
  }
  if (strstr(s, "ASSOCIAT") || strstr(s, "AUTHENTICAT") ||
      strstr(s, "HANDSHAKE")) {
    *advice = "Wait a moment, then press X.";
    return "Still connecting";
  }
  return NULL;
}
int channel(int mhz) {
  if (mhz == 2484)
    return 14;
  if (mhz >= 2412 && mhz <= 2472)
    return (mhz - 2407) / 5;
  if (mhz >= 5000 && mhz < 5900)
    return (mhz - 5000) / 5;
  return 0;
}
static int stronger(const void *a, const void *b) {
  return ((const AP *)b)->dbm - ((const AP *)a)->dbm;
}
void parse_scan(Report *r, char *data) {
  AP *p = NULL;
  char *l;
  while ((l = strsep(&data, "\n"))) {
    if (!strncmp(l, "BSS ", 4) && strlen(l) >= 21) {
      if (r->count == COUNT(r->aps))
        break;
      p = &r->aps[r->count++];
      fmt(p->mac, "%.17s", l + 4);
      put(p->name, "(hidden)");
      put(p->security, "Open");
      continue;
    }
    if (!p) {
      if (strlen(l) < 18 || l[17] != '\t' || r->count == COUNT(r->aps))
        continue;
      char *mac = strsep(&l, "\t"), *freq = strsep(&l, "\t"),
           *dbm = strsep(&l, "\t"), *flags = strsep(&l, "\t");
      if (!l)
        continue;
      AP *q = &r->aps[r->count++];
      put(q->mac, mac);
      q->freq = atoi(freq);
      q->dbm = atoi(dbm);
      put(q->name, *l ? l : "(hidden)");
      put(q->security, strstr(flags, "SAE") && strstr(flags, "PSK")
                           ? "WPA2/WPA3"
                       : strstr(flags, "SAE")  ? "WPA3/SAE"
                       : strstr(flags, "WPA2") ? "WPA2"
                       : strstr(flags, "WPA")  ? "WPA"
                       : strstr(flags, "WEP")  ? "WEP"
                       : strstr(flags, "OWE")  ? "OWE"
                                               : "Open");
      continue;
    }
    l = skip(l);
    if (!strncmp(l, "SSID:", 5)) {
      char *v = skip(l + 5);
      if (*v)
        put(p->name, v);
    } else if (!strncmp(l, "signal:", 7))
      p->dbm = atoi(l + 7);
    else if (!strncmp(l, "freq:", 5))
      p->freq = atoi(l + 5);
    else if (!strncmp(l, "capability:", 11) && strstr(l, "Privacy"))
      put(p->security, "Private");
    else if (!strncmp(l, "RSN:", 4))
      put(p->security, "WPA2");
    else if (!strncmp(l, "WPA:", 4) && strcmp(p->security, "WPA2"))
      put(p->security, "WPA");
    else if (strstr(l, "Authentication suites:") && strstr(l, "SAE"))
      put(p->security, strstr(l, "PSK") ? "WPA2/WPA3" : "WPA3/SAE");
  }
  for (int i = 0; i < r->count; i++) {
    decode_ssid(r->aps[i].name);
    if (!*r->aps[i].name)
      put(r->aps[i].name, "(hidden)");
  }
  qsort(r->aps, r->count, sizeof(AP), stronger);
}
static void scan(Report *r) {
  parse_scan(r, cmd(8, "iw", "dev", "wlan0", "scan"));
  if (r->count) {
    put(r->f[SCAN], "Active scan");
    return;
  }
  if (strstr(cmd(2, "wpa_cli", "-i", "wlan0", "scan"), "OK"))
    usleep(2500000);
  parse_scan(r, cmd(2, "wpa_cli", "-i", "wlan0", "scan_results"));
  if (!r->count)
    parse_scan(r, cmd(2, "iw", "dev", "wlan0", "scan", "dump"));
  put(r->f[SCAN],
      r->count ? "Cached results" : "No results or scan unavailable");
}
void parse_ping(char *dest, const char *s) {
  const char *loss = strstr(s, "% packet loss");
  if (!loss) {
    copystr(dest, 192, "Ping unavailable");
    return;
  }
  const char *p = loss;
  while (p > s && (isdigit((unsigned char)p[-1]) || p[-1] == '.'))
    p--;
  const char *avg = strstr(loss, "= ");
  double ms;
  if (avg && sscanf(avg, "= %*f/%lf/", &ms) == 1)
    snprintf(dest, 192, "%.2f ms    %g%% loss", ms, atof(p));
  else
    snprintf(dest, 192, "No replies    %g%% loss", atof(p));
}
static void probe(int idx, const char *ip, char *dest) {
  if (idx == LOOKUP) {
    struct addrinfo hint = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM},
                    *result;
    int64_t start = millis();
    if (getaddrinfo("example.com", NULL, &hint, &result))
      return;
    char addr[32] = "";
    inet_ntop(AF_INET, &((struct sockaddr_in *)result->ai_addr)->sin_addr, addr,
              sizeof addr);
    freeaddrinfo(result);
    snprintf(dest, 192, "%s    %ld ms", addr, (long)(millis() - start));
    return;
  }
  if (!*ip) {
    copystr(dest, 192, "No router");
    return;
  }
  cmd(10, "ping", "-I", "wlan0", "-c", "5", "-W", "2", (char *)ip);
  if (!*output)
    cmd(16, "ping", "-c", "5", (char *)ip);
  parse_ping(dest, output);
}
void refresh(Report *r) {
  time_t t = time(NULL);
  strftime(r->f[STAMP], 192, "%FT%T%z", localtime(&t));
  status(r);
  if (access("/sys/class/net/wlan0", F_OK))
    return;
  put(r->phase, "Scanning");
  send_report(r);
  scan(r);
  if (!*r->f[IP]) { // it may have come during the scan
    read_address(r->f[IP]);
    route(r, readfile("/proc/net/route"));
  }
  if (!*r->f[IP])
    return;
  put(r->phase, "Pinging");
  send_report(r);
  // Run both pings concurrently, after the radio has finished scanning.
  int fields[] = {LOCAL, REMOTE, LOOKUP}, pipes[3] = {-1, -1, -1};
  pid_t ids[3] = {0};
  for (int i = 0; i < 3; i++) {
    int p[2];
    if (pipe2(p, O_CLOEXEC))
      continue;
    ids[i] = fork();
    if (!ids[i]) {
      close(p[0]);
      alarm(i == 2 ? 6 : 28);
      char value[192] = {0};
      probe(fields[i], i ? "1.1.1.1" : r->f[GATEWAY], value);
      if (write(p[1], value, sizeof value) < 0)
        _exit(1);
      _exit(0);
    }
    close(p[1]);
    pipes[i] = p[0];
  }
  for (int i = 0; i < 3; i++) {
    char *v = r->f[fields[i]];
    if (pipes[i] >= 0) {
      ssize_t n = read(pipes[i], v, 191);
      if (n < 1)
        v[0] = 0;
      close(pipes[i]);
    }
    if (ids[i] > 0)
      waitpid(ids[i], NULL, 0);
    if (!*v)
      copystr(v, 192, i == 2 ? "Lookup failed" : "Ping unavailable");
    send_report(r);
  }
}
