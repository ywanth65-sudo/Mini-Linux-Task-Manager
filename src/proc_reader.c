#include "proc_reader.h"
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void printable(char *s, size_t n) {
  for (size_t i = 0; i < n; i++)
    if ((unsigned char)s[i] < 32 || s[i] == 127)
      s[i] = ' ';
}

// comm may contain whitespace, newlines and even unmatched parentheses.
bool parse_stat(char *s, ProcessInfo *p) {
  char *left = strchr(s, '('), *right = strrchr(s, ')'), *end;
  errno = 0;
  long id = strtol(s, &end, 10);
  if (errno || id <= 0 || id > INT_MAX || !left || !right || right <= left ||
      end >= left || end[0] != ' ' || end + 1 != left || right[1] != ' ')
    return false;
  size_t len = right - left - 1;
  if (len >= sizeof p->name)
    return false;
  *p = (ProcessInfo){.pid = (pid_t)id};
  memcpy(p->name, left + 1, len);
  printable(p->name, len);
  char *save = NULL, *t = strtok_r(right + 2, " \n", &save);
  if (!t || t[1])
    return false;
  p->state = *t;
  Counter user = 0;
  for (int field = 4; field <= 24; field++) {
    t = strtok_r(NULL, " \n", &save);
    if (!t)
      return false;
    errno = 0;
    if (field == 4 || field == 18 || field == 19 || field == 20) {
      long x = strtol(t, &end, 10);
      if (errno || *end || x < INT_MIN || x > INT_MAX)
        return false;
      if (field == 4)
        p->ppid = x;
      if (field == 18)
        p->pri = x;
      if (field == 19)
        p->nice = x;
      if (field == 20)
        p->threads = x;
    } else if (field == 14 || field == 15 || field >= 22) {
      Counter x = strtoull(t, &end, 10);
      if (errno || *end || *t == '-')
        return false;
      if (field == 14)
        user = x;
      if (field == 15) {
        if (x > ULLONG_MAX - user)
          return false;
        p->ticks = user + x;
      }
      if (field == 22)
        p->start = x;
      if (field == 23)
        p->vsize = x / 1048576.;
      if (field == 24) {
        long page = sysconf(_SC_PAGESIZE);
        if (page <= 0)
          return false;
        p->rss = x * (double)page / 1048576.;
      }
    }
  }
  return true;
}

// Read through EOF because procfs reports a nominal file size of zero.
static char *contents(pid_t id, const char *file) {
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/%s", id, file);
  FILE *f = fopen(path, "r");
  if (!f)
    return NULL;
  char *s = NULL;
  size_t n = 0;
  for (;;) {
    char *next = realloc(s, n + 4097);
    if (!next) {
      free(s);
      fclose(f);
      return NULL;
    }
    s = next;
    size_t got = fread(s + n, 1, 4096, f);
    n += got;
    if (got < 4096)
      break;
  }
  bool bad = ferror(f);
  fclose(f);
  if (!n || bad) {
    free(s);
    return NULL;
  }
  s[n] = 0;
  if (!strcmp(file, "cmdline"))
    printable(s, n);
  return s;
}
char *read_command(pid_t id) { return contents(id, "cmdline"); }
char *read_exe(pid_t id) {
  char path[64];
  snprintf(path, sizeof path, "/proc/%d/exe", id);
  for (size_t cap = 256; cap <= 1048576; cap *= 2) {
    char *s = malloc(cap + 1);
    if (!s)
      return NULL;
    ssize_t n = readlink(path, s, cap);
    if (n >= 0 && (size_t)n < cap) {
      s[n] = 0;
      printable(s, n);
      return s;
    }
    free(s);
    if (n < 0)
      break;
  }
  return NULL;
}
bool read_process(pid_t id, ProcessInfo *p) {
  char path[64];
  struct stat st;
  snprintf(path, sizeof path, "/proc/%d", id);
  if (stat(path, &st))
    return false;
  char *s = contents(id, "stat");
  bool ok = s && parse_stat(s, p) && p->pid == id;
  free(s);
  if (!ok)
    return false;
  struct passwd *pw = getpwuid(st.st_uid);
  if (pw)
    snprintf(p->user, sizeof p->user, "%.63s", pw->pw_name);
  else
    snprintf(p->user, sizeof p->user, "%lu", (unsigned long)st.st_uid);
  return true;
}
static bool summary(SystemStats *s) {
  FILE *f = fopen("/proc/stat", "r");
  if (!f)
    return false;
  Counter v[8];
  int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", v, v + 1,
                 v + 2, v + 3, v + 4, v + 5, v + 6, v + 7);
  fclose(f);
  if (n != 8)
    return false;
  // Guest ticks already contribute to user and nice.
  for (int i = 0; i < 8; i++)
    s->total += v[i];
  s->idle = v[3] + v[4];
  f = fopen("/proc/meminfo", "r");
  if (!f)
    return false;
  char line[256];
  bool available = false;
  while (fgets(line, sizeof line, f)) {
    if (sscanf(line, "MemTotal: %llu", &s->mem) == 1)
      continue;
    if (sscanf(line, "MemAvailable: %llu", &s->avail) == 1) {
      available = true;
      break;
    }
  }
  fclose(f);
  if (!available || !s->mem || s->avail > s->mem)
    return false;
  f = fopen("/proc/loadavg", "r");
  if (!f)
    return false;
  n = fscanf(f, "%lf %lf %lf", s->load, s->load + 1, s->load + 2);
  fclose(f);
  if (n != 3)
    return false;
  f = fopen("/proc/uptime", "r");
  if (!f)
    return false;
  n = fscanf(f, "%lf", &s->uptime);
  fclose(f);
  return n == 1;
}
bool scan(Snapshot *s) {
  *s = (Snapshot){0};
  if (!summary(&s->sys))
    return false;
  DIR *dir = opendir("/proc");
  if (!dir)
    return false;
  size_t cap = 0;
  bool ok = false;
  for (;;) {
    errno = 0;
    struct dirent *e = readdir(dir);
    if (!e) {
      ok = !errno;
      break;
    }
    char *end;
    long id = strtol(e->d_name, &end, 10);
    ProcessInfo p;
    if (*end || id <= 0 || id > INT_MAX || !read_process(id, &p))
      continue;
    if (s->count == cap) {
      cap = cap ? cap * 2 : 128;
      ProcessInfo *rows = realloc(s->rows, cap * sizeof p);
      if (!rows)
        break;
      s->rows = rows;
    }
    s->rows[s->count++] = p;
    switch (p.state) {
    case 'R':
      s->sys.running++;
      break;
    case 'S':
    case 'D':
    case 'I':
      s->sys.sleeping++;
      break;
    case 'T':
    case 't':
      s->sys.stopped++;
      break;
    case 'Z':
      s->sys.zombie++;
      break;
    }
  }
  closedir(dir);
  if (!ok) {
    free(s->rows);
    s->rows = NULL;
  }
  return ok;
}
