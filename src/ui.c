#include "ui.h"
#include "metrics.h"
#include "proc_reader.h"
#include "process_mgr.h"
#include <curses.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool color;
void ui_init(void) {
  initscr();
  cbreak();
  noecho();
  keypad(stdscr, TRUE);
  timeout(120);
  curs_set(0);
  set_escdelay(40);
  color =
      has_colors() && start_color() == OK && COLOR_PAIRS >= 5 && COLORS >= 8;
  if (color) {
    int bg = use_default_colors() == OK ? -1 : COLOR_BLACK;
    init_pair(1, COLOR_CYAN, bg);
    init_pair(2, COLOR_GREEN, bg);
    init_pair(3, COLOR_YELLOW, bg);
    init_pair(4, COLOR_RED, bg);
  }
}
static int ink(int pair) { return color ? COLOR_PAIR(pair) : 0; }
static void line(int y, int attr, const char *fmt, ...) {
  if (y < 0 || y >= LINES || COLS < 2)
    return;
  char buf[2048];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  attrset(attr);
  mvhline(y, 0, ' ', COLS - 1);
  mvaddnstr(y, 0, buf, COLS - 1);
  attrset(A_NORMAL);
}
static void gauge(char bar[21], double value) {
  for (int i = 0; i < 20; i++)
    bar[i] = i * 5 + 2.5 <= value ? '#' : '.';
  bar[20] = 0;
}
static int shade(char state) {
  switch (state) {
  case 'R':
    return ink(2) | A_BOLD;
  case 'T':
  case 't':
  case 'D':
    return ink(3) | A_BOLD;
  case 'Z':
    return ink(4) | A_BOLD;
  default:
    return A_DIM;
  }
}
static int height(void) { return LINES > 9 ? LINES - 9 : 1; }
static void detail(AppState *a) {
  ProcessInfo p = a->target;
  long hz = sysconf(_SC_CLK_TCK);
  // starttime counts exported clock ticks since boot.
  double start = hz > 0 ? (double)p.start / hz : 0;
  char age[32];
  duration(age, a->snap.sys.uptime - start);
  line(1, A_BOLD, " %s   PID %d   PPID %d   USER %s", p.name, p.pid, p.ppid,
       p.user);
  line(2, shade(p.state), " %c %s   Threads %d   PRI %d   NI %d", p.state,
       label(p.state), p.threads, p.pri, p.nice);
  line(3, 0, " RSS %.2f MB    VmSize %.2f MB    CPU %.2f%%", p.rss, p.vsize,
       p.cpu);
  line(4, 0, " Start %llu ticks (+%.2fs)   Runtime %s", p.start, start, age);
  int y = 5;
  size_t row = 0, width = COLS - 3;
  const char *parts[] = {"EXECUTABLE", a->exe ? a->exe : "[unavailable]",
                         "COMMAND LINE",
                         a->command ? a->command : "[empty or unavailable]"};
  for (int i = 0; i < 4; i++) {
    size_t len = strlen(parts[i]);
    for (size_t j = 0; j < len; j += width) {
      if (row++ >= a->offset && y < LINES - 1)
        line(y++, i % 2 ? 0 : ink(1) | A_BOLD, " %.*s", (int)width,
             parts[i] + j);
    }
  }
  if (a->offset >= row)
    a->offset = row ? row - 1 : 0;
  line(LINES - 1, A_REVERSE, " Snapshot   Up/Down scroll   Enter/Esc close");
}
void draw(AppState *a) {
  erase();
  if (COLS < 78 || LINES < 13) {
    line(0, A_BOLD, "Resize to 78 x 13 or larger | q quits");
    refresh();
    return;
  }
  SystemStats s = a->snap.sys;
  char bar[21], up[32];
  duration(up, s.uptime);
  line(0, ink(1) | A_BOLD | A_REVERSE,
       " MINI LINUX TASK MANAGER    %s  %.2fs    UP %s",
       a->paused ? "PAUSED" : "LIVE", a->interval / 1000., up);
  if (a->mode == DETAIL) {
    detail(a);
    refresh();
    return;
  }
  gauge(bar, s.cpu);
  line(1, ink(2), " CPU [%s] %5.1f%%   Load  %.2f  %.2f  %.2f", bar, s.cpu,
       s.load[0], s.load[1], s.load[2]);
  double ram = s.mem ? 100. * (s.mem - s.avail) / s.mem : 0;
  gauge(bar, ram);
  line(2, ink(1), " RAM [%s] %5.1f%%   %.1f / %.1f GiB   %.1f GiB avail", bar,
       ram, (s.mem - s.avail) / 1048576., s.mem / 1048576., s.avail / 1048576.);
  line(3, 0,
       " Tasks %zu   Running %zu   Sleeping %zu   Stopped %zu   Zombie %zu",
       a->snap.count, s.running, s.sleeping, s.stopped, s.zombie);
  const char *names[] = {"CPU", "RSS", "PID", "NAME", "STATE", "PRI"};
  line(4, A_BOLD, " %s %s   %zu/%zu   Filter %s%s", names[a->sort],
       a->desc ? "v" : "^", a->count ? a->index + 1 : 0, a->count,
       *a->filter ? a->filter : "all", a->mode == SEARCH ? "_" : "");
  int w = COLS - 64;
  if (w > 32)
    w = 32;
  line(5, A_REVERSE, " %7s %-*s %-9s %6s %8s %5s %-12s %4s %3s", "PID", w,
       "NAME", "USER", "CPU%", "RSS MB", "MEM%", "STATE", "PRI", "NI");
  size_t h = height();
  if (a->index < a->top)
    a->top = a->index;
  if (a->index >= a->top + h)
    a->top = a->index - h + 1;
  if (a->top + h > a->count)
    a->top = a->count > h ? a->count - h : 0;
  for (size_t i = a->top; i < a->count && i < a->top + h; i++) {
    ProcessInfo p = *a->view[i];
    int attr = shade(p.state);
    if (i == a->index)
      attr = (attr & ~A_DIM) | A_REVERSE | A_BOLD;
    line(6 + i - a->top, attr,
         "%c%7d %-*.*s %-9.9s %6.2f %8.1f %5.1f %c %-10s %4d %3d",
         i == a->index ? '>' : ' ', p.pid, w, w, p.name, p.user, p.cpu, p.rss,
         102400. * p.rss / s.mem, p.state, label(p.state), p.pri, p.nice);
  }
  if (!a->count)
    line(6, A_DIM, " No matching processes");
  line(LINES - 3, ink(3), " %s", a->status);
  line(LINES - 2, ink(1),
       " 1 CPU  2 RSS  3/%c PID  4 Name  5 State  6 PRI   +/- rate  %s pause",
       a->vim ? 'p' : 'P', a->vim ? "Space" : "p");
  line(LINES - 1, A_REVERSE,
       " %s move  / find  Esc clear  Enter info  %c TERM  K KILL  v keys  q "
       "quit",
       a->vim ? "k/j" : "u/j", a->vim ? 't' : 'k');
  if (a->mode == SEARCH)
    line(LINES - 1, A_REVERSE, " Find (Enter accepts, Esc clears) > %.40s",
         a->filter + (strlen(a->filter) > 40 ? strlen(a->filter) - 40 : 0));
  if (a->mode == CONFIRM) {
    line(LINES - 3, A_BOLD | ink(4), "%s",
         a->target.pid == getppid()
             ? " WARNING: PARENT PROCESS - may close this terminal!"
             : " Confirm signal delivery");
    line(LINES - 2, A_REVERSE | A_BOLD, " %s PID %d (%.32s)?  y = send",
         a->sig == SIGTERM ? "SIGTERM" : "SIGKILL", a->target.pid,
         a->target.name);
    line(LINES - 1, 0, " n / Esc cancel");
  }
  refresh();
}
void input(AppState *a, int ch) {
  // ncurses handles SIGWINCH and updates LINES/COLS on KEY_RESIZE.
  if (ch == KEY_RESIZE)
    return;
  if (COLS < 78 || LINES < 13) {
    if (ch == 'q')
      a->quit = true;
    return;
  }
  if (a->mode == CONFIRM) {
    if (ch == 'y' || ch == 'n' || ch == 27) {
      snprintf(a->status, sizeof a->status, "%s",
               ch == 'y' ? send_checked(a->target, a->sig) : "Cancelled");
      a->mode = TABLE;
      a->refresh = true;
    }
    return;
  }
  if (a->mode == DETAIL) {
    if (ch == KEY_DOWN || ch == 'j')
      a->offset++;
    if ((ch == KEY_UP || ch == 'u' || ch == 'k') && a->offset)
      a->offset--;
    if (ch == 27 || ch == '\n' || ch == KEY_ENTER || ch == 'q') {
      free(a->command);
      free(a->exe);
      a->command = a->exe = NULL;
      a->mode = TABLE;
    }
    return;
  }
  if (a->mode == SEARCH) {
    size_t n = strlen(a->filter);
    if (ch == 27) {
      *a->filter = 0;
      a->mode = TABLE;
    } else if (ch == '\n' || ch == KEY_ENTER)
      a->mode = TABLE;
    else if ((ch == KEY_BACKSPACE || ch == 127 || ch == 8) && n)
      a->filter[n - 1] = 0;
    else if (ch >= 32 && ch < 127 && n + 1 < sizeof a->filter) {
      a->filter[n] = ch;
      a->filter[n + 1] = 0;
    }
    rebuild(a);
    return;
  }
  *a->status = 0;
  if (ch == 'v') {
    a->vim = !a->vim;
    return;
  }
  if (a->vim && ch == 'k')
    ch = KEY_UP;
  if (a->vim && ch == 'p')
    ch = 'P';
  if (ch == 't')
    ch = 'k';
  if (ch == ' ')
    ch = 'p';
  const char *keys = "cmPnsr";
  const char *hit = ch > 0 && ch < 128 ? strchr(keys, ch) : NULL;
  if (hit || (ch >= '1' && ch <= '6')) {
    SortMode mode = hit ? hit - keys : ch - '1';
    a->desc = mode == a->sort ? !a->desc : mode <= MEM;
    a->sort = mode;
    rebuild(a);
    a->index = 0;
    return;
  }
  size_t step = height();
  switch (ch) {
  case 'q':
    a->quit = true;
    break;
  case 'p':
    a->paused = !a->paused;
    a->refresh = !a->paused;
    break;
  case '+':
    if (a->interval > 250)
      a->interval -= 250;
    a->refresh = !a->paused;
    break;
  case '-':
    if (a->interval < 10000)
      a->interval += 250;
    a->refresh = !a->paused;
    break;
  case '/':
    a->mode = SEARCH;
    break;
  case 27:
    *a->filter = 0;
    rebuild(a);
    break;
  case KEY_HOME:
    a->index = 0;
    break;
  case KEY_END:
    a->index = a->count ? a->count - 1 : 0;
    break;
  case KEY_UP:
  case 'u':
    if (a->index)
      a->index--;
    break;
  case KEY_DOWN:
  case 'j':
    if (a->index + 1 < a->count)
      a->index++;
    break;
  case KEY_PPAGE:
    a->index = a->index > step ? a->index - step : 0;
    break;
  case KEY_NPAGE:
    if (a->count)
      a->index = a->index + step < a->count ? a->index + step : a->count - 1;
    break;
  case 'k':
  case 'K':
  case '\n':
  case KEY_ENTER: {
    if (!a->count)
      break;
    a->target = *a->view[a->index];
    pid_t id = a->target.pid;
    if (ch == 'k' || ch == 'K') {
      const char *msg = guard(id);
      if (msg)
        snprintf(a->status, sizeof a->status, "%s", msg);
      else {
        a->sig = ch == 'k' ? SIGTERM : SIGKILL;
        a->mode = CONFIRM;
      }
    } else {
      a->command = read_command(id);
      a->exe = read_exe(id);
      ProcessInfo live;
      if (!read_process(id, &live) || live.start != a->target.start) {
        free(a->command);
        free(a->exe);
        a->command = a->exe = NULL;
        snprintf(a->status, sizeof a->status,
                 "Process already exited or inaccessible");
      } else {
        a->offset = 0;
        a->mode = DETAIL;
      }
    }
    break;
  }
  }
}
