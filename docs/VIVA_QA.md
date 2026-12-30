# Mini Linux Task Manager · 20 viva questions

1. **Why read /proc directly?** Linux exposes current kernel data through virtual files. The program can sample these with standard file APIs without depending on command output.
2. **Why read until EOF?** A procfs file can report zero length even when a read returns useful data. The reader grows its buffer as data arrives.
3. **Why use the last closing parenthesis?** The command name may contain spaces and closing parentheses. Only the final delimiter reliably locates the state suffix.
4. **Which fields measure process CPU work?** Fields 14 and 15 contain user and system ticks. Child CPU counters are excluded.
5. **What are jiffies and clock ticks?** Jiffies count kernel timer units. Procfs exports CPU times in user-visible clock ticks. sysconf(_SC_CLK_TCK) supplies the conversion to seconds.
6. **Why take two samples?** Cumulative ticks describe past work. Subtracting successive values isolates work during the measured interval.
7. **Why can a busy thread show 12.5%?** One fully occupied logical CPU supplies one eighth of an eight-CPU system's aggregate capacity.
8. **Why exclude guest fields?** Guest time is already included in user counters. Adding it again would inflate the denominator.
9. **How is PID reuse detected?** account compares field 22 as well as PID. A different start tick resets the CPU baseline.
10. **How does selection survive sorting?** The UI keeps the selected PID and start tick and locates that pair in the newly sorted pointer array after refresh.
11. **What distinguishes RSS from VmSize?** RSS estimates resident physical pages. Virtual size also includes mapped regions that may have no resident pages.
12. **Why use MemAvailable?** It estimates how much memory can be allocated without swapping, including reclaimable memory beyond completely free pages.
13. **How do S and D differ?** S waits interruptibly. D normally waits for a kernel operation and may delay the visible effect of a signal.
14. **How do PRI and NI differ?** PRI is the scheduler value exported in field 18. NI is the nice adjustment in field 19 used for normal scheduling weight.
15. **What distinguishes a zombie from an orphan?** A zombie has exited and awaits collection. An orphan has lost its parent and is adopted by a subreaper or init.
16. **How does the demo create a zombie?** The child calls _exit immediately. The parent sleeps for 30 seconds before calling waitpid to collect the exit status.
17. **Why try SIGTERM first?** A process can handle it and release resources. SIGKILL cannot be caught, blocked or ignored.
18. **Why guard zero and negative PIDs?** kill uses special PID values for process groups or broader sets. The wrapper accepts only an individual PID above 1 and excludes self.
19. **What happens after pressing y?** send_checked rereads the identity and calls kill. The libc wrapper enters the kernel, which checks the target and permissions and queues an allowed signal. Success does not guarantee immediate exit.
20. **How are signal failures reported?** The wrapper translates EPERM to permission guidance, ESRCH to an exited process and EINVAL to an invalid signal. The UI displays the message in its status area.
