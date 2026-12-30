# Mini Linux Task Manager

**BMSIT&M · Operating Systems · 1BCS304 CCA · Problem statement 3**

A Linux terminal monitor written in C11. It samples procfs directly and uses ncurses for display and POSIX signals for process control. Run as an ordinary user in a terminal at least 78 columns by 13 rows.

## Fedora quick start

From the directory containing the extracted project, run

```sh
sudo dnf install gcc make ncurses-devel
cd mini_linux_task_manager
make clean
make
make test
./task_manager
```

Expect a PASS line. CPU readings start at zero until the second sample. The default refresh interval is 1.50 seconds. `make demo` builds only the worker and `make install-hint` prints the package command.

## Controls

| Key | Action |
|---|---|
| ↑ / ↓ or u / j | Previous / next process |
| PgUp / PgDn, Home / End | Page or jump to an endpoint |
| + / - | Faster / slower by 0.25 s within 0.25–10 s |
| p or Space | Pause or resume sampling |
| 1 / c, 2 / m, 3 / P | Sort by CPU, RSS, PID |
| 4 / n, 5 / s, 6 / r | Sort by name, state, kernel priority |
| / | Filter by case-insensitive name substring or PID digits. Enter keeps it and Esc clears it |
| Enter | Inspect selected snapshot. Scroll with arrows and close with Enter or Esc |
| k or t / K | Request SIGTERM / SIGKILL. Only y sends. n or Esc cancels |
| v | Toggle alternate bindings with k up, j down, p PID sort, Space pause and t SIGTERM |
| q | Quit from the table |

Two requested shortcuts overlap. The footer shows the current bindings. Repeat a sort to reverse it. ^ indicates ascending and v descending. A manual sort selects the first result. Automatic refresh preserves the selected identity even if its position changes.

## Safe demonstration

Keep the manager open. In another terminal in the project directory, run these one at a time, in the foreground.

```sh
./demo_worker cpu
./demo_worker mem
./demo_worker sleep
./demo_worker zombie
```

1. Press 1 and check the direction. Wait two samples. A busy thread can approach 25% on four equally available logical CPUs. Stop it with Ctrl+C in the worker terminal before starting the next mode.
2. Press 2 and look for about 100 MB under RSS. Stop this worker with Ctrl+C. It also exits after five minutes.
3. Type / followed by the sleeper's printed PID and press Enter. Verify the exact PID and inspect the command. Close details, press k then n to demonstrate cancellation. Repeat with k then y. Launch another sleeper for K then y. Never practice on system tasks. Esc clears each filter.
4. Run zombie last. Search for demo_worker and find the printed child PID in state Z. Leave the parent running for 30 seconds so it can reap the child. Signal delivery cannot reap zombies.

## Suggested team split

| Member | Responsibility |
|---|---|
| 1 | Procfs input, field validation, memory units |
| 2 | Delta accounting, ordering, filtering and tests |
| 3 | ncurses layout, input, timer and terminal restoration |
| 4 | Signal validation, worker experiments, report and viva |

For three members, assign signal handling to member 1, worker tests to member 2 and demo coordination to member 3. Review the [report](docs/REPORT_CONTENT.md) and [20 viva questions](docs/VIVA_QA.md) together.
