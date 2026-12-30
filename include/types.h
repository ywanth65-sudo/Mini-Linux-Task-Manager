#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
typedef unsigned long long Counter;
typedef struct {
  Counter total, idle, mem, avail;
  double cpu, load[3], uptime;
  size_t running, sleeping, zombie, stopped;
} SystemStats;
typedef struct {
  pid_t pid, ppid;
  char name[256], user[64], state;
  int pri, nice, threads;
  Counter ticks, start;
  double rss, vsize, cpu;
} ProcessInfo;
typedef struct {
  SystemStats sys;
  ProcessInfo *rows;
  size_t count;
} Snapshot;
typedef enum { CPU, MEM, PID, NAME, STATE, PRI } SortMode;
typedef enum { TABLE, SEARCH, DETAIL, CONFIRM } Mode;
typedef struct {
  Snapshot snap;
  ProcessInfo **view, target;
  size_t count, index, top, offset;
  SortMode sort;
  Mode mode;
  int interval, sig;
  bool desc, paused, quit, refresh, vim;
  char filter[96], status[256], *command, *exe;
} AppState;
