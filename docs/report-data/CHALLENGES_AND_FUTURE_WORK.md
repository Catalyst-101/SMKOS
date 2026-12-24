# Engineering challenges, limits and future experiments

The evidence below comes from defensive code, tests and repository notes. A safeguard documents a risk. It is insufficient by itself to date a past failure or assign its cause to a student.

| Challenge | Concrete evidence and existing response | Remaining limit or follow-up |
|---|---|---|
| C/assembly ABI | `kernel_boot_check` verifies stack and initialization. ECALL dispatch reloads saved a5 after C calls. | Validate new wrappers against frame offsets and calling conventions. |
| Warm reboot | `src/startup.s` explicitly clears retained NOLOAD state before queues are initialized. QMP checked three desktop reboots. | More power-loss and reset sequences needed for durability claims. |
| Trap and context integrity | `src/irq.s` preserves interrupted state. `kernel/scheduler.c` copies 35 frame words. Context and scheduler tests passed. | Fixed stack sizes and assembly offsets constrain changes. |
| Timekeeping | `desktop_apps.c` measures elapsed clock features with RTC seconds because painting can defer ticks. | Coarse sampling and repaint latency. Future work could use monotonic elapsed-time accounting. |
| Memory safety | Heap metadata and canaries, owner checks and dynamic PMP reduce accidental damage. | Shared writable guest RAM, finite PMP ranges and static address windows. Extend isolation with per-process tables. |
| UART | RX interrupt ring and drop counters handle bursts. `tests/cli_session.py` checks editing and repeated boots. | Fixed queue capacity. Test sustained saturation separately. |
| VirtIO | Descriptor fences, bounded polling, queue lock and status checks. | Single outstanding block request. Future interrupt-driven batching needs ownership and cancellation tests. |
| Filesystem | `valid_path` checks components. Tests exercise capacity and persistence. | 16 slots, 512 bytes per file and no verified crash recovery. Consider multi-sector files and metadata recovery. |
| GUI | Capture bridge serializes foreground execution. The clock uses elapsed RTC seconds. QMP checks calculator, files, editor and windows. | Four windows, shared task, screen-only games and restricted terminal commands. Add visual reviews and broader focus/resize tests. |
| Debugging | ELF inspection, serial PTY, GDB and QMP expose different failures. The standalone input harness initially reached the normal shell. | Check the actual ELF and test marker before diagnosing device failures. Unsupported cache selector produced an overlong usage line. |
| Pipeline and cache | Stage traces and line contents make model assumptions visible. | Limited instruction set, fixed example costs and finite traces. Add trace-driven comparisons and explicit miss classification. |
| Multicore | The advanced boot verified independent 1/2/4-hart profiles. | Primary startup parks extra harts. Integration would need per-hart trap stacks, scheduling, synchronization and TLB coordination. |

### Suggested sequence after submission

First improve repeatability by automating the standalone test build and narrow-terminal edge cases. Next separate latency measurements from scheduler sampling and extend filesystem recovery tests. Treat integrating S-mode and Sv32 as a distinct research milestone before trying a multicore desktop. Further drivers, richer applications and configurable pipeline/cache costs are future ideas. None is counted as completed work here.
