#include "metrics.h"
#include "proc_reader.h"
#include "process_mgr.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void parser(void) {
  char good[] = "42 (a ) b (nested (task))) S 7 5 6 7 8 9 10 11 12 13 140 15 "
                "16 17 18 -3 20 21 220 1048576 24 25";
  ProcessInfo p;
  assert(parse_stat(good, &p));
  assert(!strcmp(p.name, "a ) b (nested (task))") && p.state == 'S');
  assert(p.pid == 42 && p.ppid == 7 && p.pri == 18 && p.nice == -3);
  assert(p.ticks == 155 && p.start == 220 && p.threads == 20 && p.vsize == 1);
  assert(p.rss == 24. * sysconf(_SC_PAGESIZE) / 1048576.);
  char short_line[] = "1 (two words) R 2";
  char broken[] = "3 (bad R 0";
  char invalid[] = "4 (a) S xyz";
  assert(!parse_stat(short_line, &p) && !parse_stat(broken, &p) &&
         !parse_stat(invalid, &p));
}
static void deltas(void) {
  assert(percent(35, 10, 100) == 25 && percent(99, 10, 0) == 0);
  assert(percent(1, 2, 10) == 0 && percent(25, 1, 10) == 100);
  ProcessInfo before[] = {{.pid = 2, .start = 10, .ticks = 4},
                          {.pid = 3, .start = 5, .ticks = 6}};
  ProcessInfo after[] = {{.pid = 3, .start = 55, .ticks = 99},
                         {.pid = 2, .start = 10, .ticks = 24}};
  Snapshot old = {
      .rows = before, .count = 2, .sys = {.total = 100, .idle = 80}};
  Snapshot now = {
      .rows = after, .count = 2, .sys = {.total = 200, .idle = 110}};
  account(&now, &old);
  assert(now.sys.cpu == 70 && after[0].cpu == 20 && after[1].cpu == 0);
}
int main(void) {
  parser();
  deltas();
  char out[32];
  duration(out, 90061);
  assert(!strcmp(out, "1d 01:01:01"));
  duration(out, -1);
  assert(!strcmp(out, "0d 00:00:00"));
  assert(!strcmp(label('D'), "Disk Sleep") && !strcmp(label('?'), "Unknown"));
  assert(guard(-2) && guard(0) && guard(1) && guard(getpid()));
  puts("PASS  stat parsing | CPU deltas | PID reuse | formatting | signal "
       "guards");
}
