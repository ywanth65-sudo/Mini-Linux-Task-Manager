# Mini Linux Task Manager

BMSIT&M • Operating Systems • 1BCS304 CCA • Problem statement 3

## Abstract

The monitor presents Linux process records as a searchable terminal table. Two samples reveal each process's share of total CPU capacity. A detail view connects a command to its parent, memory use and scheduler values. A separate worker creates observable changes in CPU, memory and process state, including a terminated child awaiting collection.

## Objectives

- Relate ordinary file operations to kernel-maintained process information.
- Distinguish a cumulative counter, an interval rate and an instantaneous memory measurement.
- Track a process safely through sorting and refresh, then request termination with explicit confirmation.
- Demonstrate process creation, exit and collection using fork, _exit and waitpid.

## Architecture and responsibilities

```
 Linux kernel
    | procfs records                                  ^ kill(pid, sig)
    v                                                 |
 proc_reader.c --> metrics.c --> AppState --> ui.c --> process_mgr.c
    ^                  |            ^           |       identity check
    |                  v            |           v
    +---- main.c   previous PID   input      ncurses
          timer    ordered rows     ^           |
                                    +-- user <--+
```

The headers expose module interfaces. types.h defines counters, rows, snapshots and UI state. main.c uses a monotonic deadline and timed keyboard reads. SIGINT and SIGTERM set a sig_atomic_t flag. Normal exit releases buffers and invokes endwin through atexit. ncurses handles SIGWINCH and returns KEY_RESIZE. Small terminals show a resize notice.

proc_reader.c walks numeric /proc directories. stat supplies directory ownership and getpwuid resolves UID names with a numeric fallback. Unreadable or disappearing entries are skipped. The summary reads /proc/stat, meminfo, loadavg and uptime. The three load averages describe demand over 1, 5 and 15 minutes, including runnable tasks and tasks in uninterruptible sleep.

metrics.c retains PID order for comparison and sorts a separate array of pointers for display. ui.c holds a copy of the confirmed target so movement in the live table cannot redirect a prompt. process_mgr.c rejects nonpositive PIDs, PID 1 and self. A parent target triggers a warning. Immediately before kill, it verifies the start tick again and rejects zombies. The kernel decides permission. A successful call reports signal submission. Later samples show whether the target exited.

## Algorithms and kernel concepts

### Record boundaries

Field 2 of /proc/PID/stat can include blanks and parentheses. Find the first opening and last closing parenthesis before splitting the suffix. Field 3 is state, 4 PPID, 14 and 15 user and kernel ticks, 18 priority, 19 nice, 20 thread count, 22 start ticks, 23 virtual bytes and 24 resident pages. The inspector converts NUL argument separators to spaces and reads exe with readlink.

R includes running or runnable work. S is interruptible sleep, D uninterruptible sleep, I an idle kernel thread, T a stopped task, t a tracing stop and Z a zombie. The summary groups S/D/I and T/t. Other rare states still contribute to total. PRI is the kernel's exported scheduling value. For normal tasks it typically equals nice + 20. Lower nice increases relative CPU weight under contention. Real-time policies use different priority semantics.

### CPU accounting

```
total = user + nice + system + idle + iowait + irq + softirq + steal
busy % = 100 × (1 − Δ(idle + iowait) / Δtotal)
process ticks = utime + stime
process % = clamp(100 × Δprocess ticks / Δtotal, 0, 100)
```

Guest counters overlap user and nice. The denominator spans all logical CPUs. For example, 75 process ticks over 600 aggregate ticks yields 12.5%. The first sample, a changed start tick, missing history, a counter rollback or zero elapsed ticks yields zero for the affected rate. Sorting by PID followed by a linear merge checks starttime before subtraction. Sorting costs O(n log n) for n rows under typical qsort performance. Snapshot and pointer storage scale linearly.

### Memory and time

```
RSS in MiB = resident pages × sysconf(_SC_PAGESIZE) / 1048576
MEM % = 100 × RSS in MiB × 1024 / MemTotal in KiB
used in KiB = MemTotal − MemAvailable
elapsed seconds = uptime − starttime / sysconf(_SC_CLK_TCK)
```

The MB columns use binary MiB. Available memory includes an estimate of reclaimable pages. RAM is measured at each sample. Comparing consecutive readings shows allocation changes. Shared pages may count in multiple resident sets. Elapsed lifetime includes time asleep.

## Verification plan and expected results

| Exercise | Expected observation |
|---|---|
| make test | PASS for nested names, incomplete records, field offsets, CPU bounds, changed starttime, formatting and protected PIDs |
| CPU worker, two refreshes | Nonzero normalized CPU on a scheduled worker |
| Memory worker | Approximately 100 MiB of touched pages plus program overhead |
| Search, change sort, let table refresh | Filter persists and automatic updates retain the selected PID and start tick |
| Sleep worker, Enter | Executable and arguments identify demo_worker sleep |
| Cancel then confirm TERM on sleeper | First prompt preserves worker. Second submits TERM and sleeper exits |
| Fresh sleeper and confirmed KILL | Worker exits without a cleanup handler |
| Zombie mode | Child remains Z for about 30 seconds before waitpid collects it |
| Select PID 1 or manager and press k | Protection message without a signal |
| Close a worker from its own terminal during confirmation | Stale target rejected on confirmation |
| Resize below minimum then enlarge | Resize notice followed by restored table |
| Ctrl+C in manager | Shell resumes with normal echo and cursor |

## Limitations and future scope

Procfs records are sampled sequentially. Brief processes may go unseen. Container namespaces, hidepid and permissions can restrict visibility. Directory UID can differ from effective UID for protected programs. A narrow race remains between identity verification and kill. Linux pidfd_open and pidfd_send_signal could bind delivery to a stable handle. Other extensions include proportional memory from smaps_rollup, per-core history and cgroup-aware CPU limits. The current table clips long labels and uses byte-based text widths.

## Conclusion

The same identity pair supports CPU measurement, selection and signal checks. The worker experiments make the differences between execution, sleeping, termination and collection directly observable.

## References

Linux manual pages proc_pid_stat(5), proc_stat(5), proc_meminfo(5), proc_pid_cmdline(5), kill(2), waitpid(2), sysconf(3) and ncurses(3X).
