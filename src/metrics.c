#include "metrics.h"
#include "proc_reader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

double percent(Counter now, Counter old, Counter elapsed) {
  if (!elapsed || now <= old)
    return 0;
  return now - old >= elapsed ? 100 : 100. * (now - old) / elapsed;
}
const char *label(char c) {
  switch (c) {
  case 'R':
    return "Running";
  case 'S':
    return "Sleeping";
  case 'D':
    return "Disk Sleep";
  case 'Z':
    return "Zombie";
  case 'T':
    return "Stopped";
  case 't':
    return "Tracing";
  case 'I':
    return "Idle";
  case 'X':
  case 'x':
    return "Dead";
  case 'P':
    return "Parked";
  case 'W':
    return "Waking";
  default:
    return "Unknown";
  }
}
void duration(char out[32], double seconds) {
  Counter t = seconds > 0 && seconds < 1e18 ? (Counter)seconds : 0;
  snprintf(out, 32, "%llud %02llu:%02llu:%02llu", t / 86400, t / 3600 % 24,
           t / 60 % 60, t % 60);
}
#define CMP(a, b) (((a) > (b)) - ((a) < (b)))
static int by_pid(const void *x, const void *y) {
  const ProcessInfo *a = x, *b = y;
  return CMP(a->pid, b->pid);
}
// Keep the underlying array PID-ordered even when the visible table changes.
void account(Snapshot *cur, Snapshot *old) {
  if (cur->count)
    qsort(cur->rows, cur->count, sizeof(ProcessInfo), by_pid);
  Counter dt =
      cur->sys.total > old->sys.total ? cur->sys.total - old->sys.total : 0;
  if (old->sys.total && dt && cur->sys.idle >= old->sys.idle)
    cur->sys.cpu = 100 - percent(cur->sys.idle, old->sys.idle, dt);
  size_t j = 0;
  for (size_t i = 0; i < cur->count; i++) {
    ProcessInfo *p = cur->rows + i;
    while (j < old->count && old->rows[j].pid < p->pid)
      j++;
    p->cpu = 0;
    if (j < old->count) {
      ProcessInfo *prev = old->rows + j;
      // Both counters use clock ticks. The denominator spans all cores.
      if (prev->pid == p->pid && prev->start == p->start)
        p->cpu = percent(p->ticks, prev->ticks, dt);
    }
  }
}
static SortMode key;
static bool reverse;
static int compare(const void *x, const void *y) {
  const ProcessInfo *a = *(ProcessInfo *const *)x,
                    *b = *(ProcessInfo *const *)y;
  int d = 0;
  switch (key) {
  case CPU:
    d = CMP(a->cpu, b->cpu);
    break;
  case MEM:
    d = CMP(a->rss, b->rss);
    break;
  case PID:
    d = by_pid(a, b);
    break;
  case NAME:
    d = strcasecmp(a->name, b->name);
    d = CMP(d, 0);
    break;
  case STATE:
    d = CMP(a->state, b->state);
    break;
  case PRI:
    d = CMP(a->pri, b->pri);
    break;
  }
  return d ? (reverse ? -d : d) : by_pid(a, b);
}
static void build(AppState *a, ProcessInfo selected) {
  a->count = 0;
  size_t len = strlen(a->filter);
  for (size_t i = 0; i < a->snap.count; i++) {
    ProcessInfo *p = a->snap.rows + i;
    char id[32];
    snprintf(id, sizeof id, "%d", p->pid);
    bool match = strstr(id, a->filter) != NULL;
    for (char *s = p->name; !match && *s; s++)
      match = !strncasecmp(s, a->filter, len);
    if (match)
      a->view[a->count++] = p;
  }
  key = a->sort;
  reverse = a->desc;
  if (a->count)
    qsort(a->view, a->count, sizeof *a->view, compare);
  if (a->index >= a->count)
    a->index = a->count ? a->count - 1 : 0;
  for (size_t i = 0; i < a->count; i++)
    if (a->view[i]->pid == selected.pid && a->view[i]->start == selected.start)
      a->index = i;
}
static ProcessInfo current(AppState *a) {
  return a->count ? *a->view[a->index] : (ProcessInfo){0};
}
void rebuild(AppState *a) { build(a, current(a)); }
bool update(AppState *a) {
  Snapshot next;
  if (!scan(&next))
    return false;
  ProcessInfo **view = calloc(next.count + 1, sizeof *view);
  if (!view) {
    free(next.rows);
    return false;
  }
  ProcessInfo selected = current(a);
  account(&next, &a->snap);
  free(a->view);
  free(a->snap.rows);
  a->snap = next;
  a->view = view;
  build(a, selected);
  return true;
}
