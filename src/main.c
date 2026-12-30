#include "metrics.h"
#include "ui.h"
#include <curses.h>
#include <locale.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>

static volatile sig_atomic_t stop;
static void request_stop(int sig) {
  (void)sig;
  stop = 1;
}
static void restore(void) { endwin(); }
static long long millis(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}
int main(void) {
  setlocale(LC_CTYPE, "");
  AppState app = {.interval = 1500, .desc = true, .refresh = true};
  struct sigaction sa = {.sa_handler = request_stop};
  sigemptyset(&sa.sa_mask);
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);
  if (atexit(restore))
    return 1;
  ui_init();
  long long due = 0;
  while (!stop && !app.quit) {
    if (app.refresh || (!app.paused && millis() >= due)) {
      if (!update(&app))
        snprintf(app.status, sizeof app.status, "Unable to sample /proc");
      due = millis() + app.interval;
      app.refresh = false;
    }
    draw(&app);
    int ch = getch();
    if (ch != ERR)
      input(&app, ch);
  }
  free(app.command);
  free(app.exe);
  free(app.view);
  free(app.snap.rows);
  return 0;
}
