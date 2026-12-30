#pragma once
#include "types.h"
bool parse_stat(char *, ProcessInfo *);
bool read_process(pid_t, ProcessInfo *);
bool scan(Snapshot *);
char *read_command(pid_t);
char *read_exe(pid_t);
