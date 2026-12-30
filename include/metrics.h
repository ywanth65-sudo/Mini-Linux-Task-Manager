#pragma once
#include "types.h"
double percent(Counter, Counter, Counter);
const char *label(char);
void duration(char[32], double);
void account(Snapshot *, Snapshot *);
bool update(AppState *);
void rebuild(AppState *);
