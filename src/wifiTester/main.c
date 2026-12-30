#include "app.h"
#include "utils/menu_key.h"
#include "utils/swap_ab.h"
static int sock = -1;
static pid_t worker;
static bool testing;
volatile sig_atomic_t stop_download;
static void request_stop(int sig) {
  (void)sig;
  stop_download = 1;
}
// Let libcurl report the remaining bytes before stopping the worker.
// Bound the wait for stalled connections or DNS. A test that ended just before
// B keeps its result.
static void finish_partial(Report *r) {
  kill(worker, SIGUSR1);
  int64_t deadline = millis() + 150;
  struct pollfd fd = {sock, POLLIN, 0};
  for (;;) {
    int left = deadline - millis();
    if (left <= 0 || poll(&fd, 1, left) <= 0)
      break;
    if (recv(sock, r, sizeof *r, 0) != sizeof *r)
      break;
    if (!*r->phase)
      return;
  }
  put(r->speed, "Canceled");
}
static volatile sig_atomic_t quit;
// The signals the program has outside its wait: SIGTERM and SIGINT only arrive
// in ppoll, so that one between two waits is not noticed half a minute later.
static sigset_t normal_mask;
static void stop(int s) {
  (void)s;
  quit = 1;
}
void send_report(Report *r) {
  if (sock >= 0 && send(sock, r, sizeof *r, MSG_NOSIGNAL) != sizeof *r)
    _exit(1);
}
static void cancel_job(void) {
  if (worker > 0) {
    kill(-worker, SIGKILL);
    kill(worker, SIGKILL);
    while (waitpid(worker, NULL, 0) < 0 && errno == EINTR) {
    }
    worker = 0;
  }
  if (sock >= 0)
    close(sock);
  sock = -1;
}
static void test_ended(App *);
// No worker: the reason stays in the footer, the interrupted checks go on.
static void not_started(App *a, const char *why) {
  a->r.phase[0] = 0;
  if (testing) {
    put(a->r.speed, why);
    put(a->r.error, why);
    test_ended(a);
  }
  put(a->note, why);
}
static void begin(App *a, bool test) {
  a->queued = false;
  if (test) {
    a->page = SPEED;
    a->scroll = 0;
    if (!*a->r.f[IP]) {
      // The checks have only just started: the test follows as soon as they
      // know the console's address, without waiting for the scan and pings.
      if (worker && !testing)
        a->queued = true;
      else
        put(a->note, "No Wi-Fi connection. X checks again.");
      return;
    }
    a->unfinished = worker && !testing;
    memset(&a->r.meter, 0, sizeof a->r.meter);
    put(a->r.tested, a->servers[a->server].name);
    a->r.tested_mb = a->mb;
    put(a->r.speed, "Connecting...");
    *a->r.error = 0;
  } else {
    a->unfinished = false;
    link_now(a->link, sizeof a->link);
  }
  cancel_job();
  testing = test;
  int fds[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, fds)) {
    not_started(a, "Could not start worker");
    return;
  }
  put(a->r.phase, test ? "Downloading" : "Reading link");
  worker = fork();
  if (!worker) {
    setpgid(0, 0);
    signal(SIGTERM, SIG_DFL);
    signal(SIGINT, SIG_DFL);
    sigprocmask(SIG_SETMASK, &normal_mask, NULL);
    close(fds[0]);
    sock = fds[1];
    if (test) {
      signal(SIGUSR1, request_stop);
      download(&a->r, &a->servers[a->server], a->mb);
    } else {
      // Cleared here only: the screen keeps the old values until the new
      // ones arrive.
      memset(a->r.f, 0, sizeof a->r.f);
      memset(a->r.aps, 0, sizeof a->r.aps);
      a->r.count = 0;
      refresh(&a->r);
    }
    a->r.phase[0] = 0;
    send_report(&a->r);
    _exit(0);
  }
  close(fds[1]);
  sock = fds[0];
  if (worker < 0) {
    cancel_job();
    worker = 0;
    not_started(a, "No worker available");
    return;
  }
  setpgid(worker, worker);
}
// A test has ended or was stopped: its graph stays on the screen. The checks
// it interrupted start again behind it, and after an error too: the network or
// the address may have changed.
static void test_ended(App *a) {
  a->r.phase[0] = 0;
  if (a->unfinished || *a->r.error)
    begin(a, false);
}
// A report from the worker, or its end.
static void receive(App *a) {
  Report *r = &a->r;
  ssize_t n = recv(sock, r, sizeof *r, 0);
  bool ended = n != sizeof *r || !*r->phase;
  if (n != sizeof *r) {
    put(a->note, "Worker stopped");
    r->phase[0] = 0;
  }
  if (r->count - 8 < a->scroll)
    a->scroll = 0;
  if (ended) {
    cancel_job();
    if (testing) {
      a->ended = millis();
      test_ended(a);
    }
  }
  if (a->queued && (*r->f[IP] || ended))
    begin(a, true);
}
// All the reports that have arrived, then the screen is drawn once: a slow
// drawing would fill the socket and hold the download that is being measured.
static void receive_all(App *a) {
  struct pollfd fd;
  do {
    receive(a);
    fd = (struct pollfd){sock, POLLIN, 0};
  } while (sock >= 0 && poll(&fd, 1, 0) > 0);
}
// Nothing is running: "Connected" stayed on the screen after the Wi-Fi was
// gone (Guigacmt). Every half minute; another state starts the checks.
static void look_again(App *a) {
  char now[sizeof a->link];
  link_now(now, sizeof now);
  if (!worker && strcmp(now, a->link))
    begin(a, false);
}
// On Overview the signal follows the console, to walk around and find the best
// place (Guigacmt). Reading it costs nothing: no command, and nothing is drawn
// while it stays the same.
static bool walking(const App *a) {
  return a->page == OVERVIEW && !worker && *a->r.f[BSSID];
}
static bool follow_signal(App *a, int dbm) {
  char s[sizeof a->r.f[SIGNAL]];
  fmt(s, "%d dBm", dbm);
  if (!dbm || !strcmp(s, a->r.f[SIGNAL]))
    return false;
  put(a->r.f[SIGNAL], s);
  return true;
}
// Returns true when the screen has to be drawn again.
static bool event(App *a, struct input_event e) {
  if (e.type != EV_KEY)
    return false;
  // A and B exchanged as in RedOnion's other menus
  if (swapab_on()) {
    if (e.code == KEY_SPACE)
      e.code = KEY_LEFTCTRL;
    else if (e.code == KEY_LEFTCTRL)
      e.code = KEY_SPACE;
  }
  if (e.code == KEY_ENTER)
    a->start = e.value != 0;
  if (e.code == KEY_RIGHTCTRL)
    a->select = e.value != 0;
  static MenuKey menu;
  if ((a->start && a->select) || (e.value != 2 && menu_let_go(&menu, e.code == KEY_ESC, e.value == 1))) {
    quit = 1;
    return false;
  }
  if (e.value != 1 &&
      !(e.value == 2 && (e.code == KEY_UP || e.code == KEY_DOWN)))
    return false;
  bool busy = worker && testing;
  int d = (e.code == KEY_LEFT || e.code == KEY_E || e.code == KEY_UP) ? -1 : 1;
  bool noted = a->note[0];
  a->note[0] = 0;
  switch (e.code) {
  case KEY_ESC: // when it is let go: with the volume it is the brightness
    break;
  case KEY_SPACE:
    if (busy)
      a->page = SPEED;
    else
      begin(a, true);
    break;
  case KEY_LEFTSHIFT:
    if (!busy && !a->queued) {
      a->scroll = 0;
      begin(a, false);
    }
    break;
  case KEY_LEFTALT:
    save_log(a, LOGDIR);
    break;
  case KEY_LEFTCTRL:
    if (busy) {
      a->page = SPEED;
      finish_partial(&a->r);
      cancel_job();
      test_ended(a);
    } else if (a->queued)
      a->queued = false;
    else if (a->page != OVERVIEW)
      a->page = a->scroll = 0;
    else if (millis() - a->ended > 500) // else it was meant as STOP
      quit = 1;
    break;
  case KEY_LEFT:
  case KEY_RIGHT:
    if (a->page == SPEED && !busy)
      change_size(a, d);
    break;
  case KEY_E:
  case KEY_T:
    a->page = (a->page + NTABS + d) % NTABS;
    a->scroll = 0;
    break;
  case KEY_UP:
  case KEY_DOWN:
    if (a->page == SPEED && !busy && e.value == 1)
      change_server(a, d);
    if (a->page == NEARBY && a->scroll + d >= 0 &&
        a->scroll + d <= a->r.count - 8)
      a->scroll += d;
    break;
  default:
    return noted;
  }
  return true;
}
int main(void) {
  static App a;
  // Pin relative settings, temporary file and server list to the app directory
  // even when launched directly from another working directory.
  if (chdir(APPDIR) < 0) {
    perror("Wi-Fi Tester directory");
    return 1;
  }
  load_settings(&a);
  signal(SIGTERM, stop);
  signal(SIGINT, stop);
  sigset_t quitting;
  sigemptyset(&quitting);
  sigaddset(&quitting, SIGTERM);
  sigaddset(&quitting, SIGINT);
  sigprocmask(SIG_BLOCK, &quitting, &normal_mask);
  int input = open("/dev/input/event0", O_RDONLY | O_CLOEXEC);
  if (input < 0 || !screen_init()) {
    perror("Wi-Fi Tester startup");
    return 1;
  }
  begin(&a, false);
  bool changed = true;
  int64_t looked = millis();
  while (!quit) {
    if (changed) {
      draw(&a);
      present();
    }
    changed = false;
    struct pollfd p[] = {{input, POLLIN, 0}, {sock, POLLIN, 0}};
    int ready = ppoll(p, 2, &(struct timespec){1, 0}, &normal_mask);
    if (ready < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (!ready && walking(&a))
      changed = follow_signal(&a, signal_now());
    if (!ready && !changed && battery_again())
      present();
    // every half minute for the connection
    if (!ready && millis() - looked > 29000) {
      looked = millis();
      look_again(&a);
      changed = true;
    }
    if (p[1].revents) {
      receive_all(&a);
      changed = true;
    }
    if (p[0].revents) {
      struct input_event e[32];
      ssize_t n = read(input, e, sizeof e);
      if (n < (ssize_t)sizeof *e)
        break;
      for (int i = 0; i < (int)(n / sizeof *e) && !quit; i++)
        changed |= event(&a, e[i]);
    }
  }
  cancel_job();
  close(input);
  screen_close();
  return 0;
}
