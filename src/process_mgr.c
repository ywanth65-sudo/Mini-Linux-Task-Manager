#include "process_mgr.h"
#include "proc_reader.h"
#include <errno.h>
#include <signal.h>
#include <unistd.h>

const char *guard(pid_t pid) {
  if (pid <= 1)
    return "Protected PID (must be greater than 1)";
  if (pid == getpid())
    return "Cannot signal the task manager itself";
  return NULL;
}
const char *send_checked(ProcessInfo target, int sig) {
  const char *blocked = guard(target.pid);
  if (blocked)
    return blocked;
  if (sig != SIGTERM && sig != SIGKILL)
    return "Invalid signal";
  ProcessInfo live;
  if (!read_process(target.pid, &live) || live.start != target.start)
    return "Process already exited or inaccessible";
  if (live.state == 'Z')
    return "Zombie already exited. Parent must reap it.";
  // TERM permits cleanup. KILL cannot be caught or ignored.
  if (!kill(target.pid, sig))
    return sig == SIGTERM ? "SIGTERM sent" : "SIGKILL sent";
  switch (errno) {
  case EPERM:
    return "Permission denied — select your own process or run with sudo";
  case ESRCH:
    return "Process already exited";
  case EINVAL:
    return "Invalid signal";
  default:
    return "Could not deliver signal";
  }
}
