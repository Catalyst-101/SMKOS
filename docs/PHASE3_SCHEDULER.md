# Phase 3: native scheduler

Phase 3 is complete for the main single-hart RV32IMA QEMU `virt` profile.
The legacy RV32E profile retains its upstream scheduler behavior. All tasks
run in User Mode and share one address space; full process isolation is later work.
The scheduler and demonstrations execute in the RISC-V guest.

## Context and task control blocks

`src/irq.s` saves x0-x31, `mepc`, `mstatus`, and `mcause` in a 35-word trap
frame. `kernel/scheduler.c` stores that frame in a static task control block
along with ID, name, parent ID, privilege, priority, state, entry PC, stack
bounds, created/first-run/exit ticks, CPU ticks, wait ticks, switches, exit
status, and wait event. Slot 0 is the shell, slot 1 is idle, and slots 2-7
hold six worker tasks on separate, aligned 4 KiB stacks. Terminated slots
can be reused. The task return trampoline exits the worker; the old exit
system call also terminates a worker with its exit status. Foreground app
exit cancels workers whose code resides in the app load region, before that
region is reused.

Timer interrupts can switch User Mode tasks. The selected frame is restored
by Assembly and returned through `mret`; kernel execution is not a separate
task context. Trap exit preserves the incoming task's `ra`. Invalid entry
addresses, priorities, names, task IDs, events, and output buffers are
rejected before kernel memory access. The entry/name/output checks use the
QEMU `virt` physical RAM range. Phase 4 later added owned page stacks and
PMP checks for other live task stacks; the kernel/app image remains shared.

## Policies and synchronization

Round robin is the default. FCFS and priority are cooperative; preemptive
priority can switch at a timer tick. READY tasks gain one effective priority
step every 32 waiting ticks, preventing starvation in the tested workload.
The policy is selected at runtime with `sched rr`, `sched fcfs`, `sched prio`,
or `sched pprio`. `sched stats` shows system and task counters.

The timer period is set at build time with `TICK_MS` (default 16, valid
1-1000). Timer setup, sleep conversion, and reported time use the same value.
ECALLs 90-92 yield, sleep, and exit; 93 selects policy; 94-95 block and wake;
96 creates a named task; 97-98 return task/system information; 99-100 wait
and signal a counting event. Events 1-8 are for tasks; event 0 is reserved
for external input wakeup. A signal wakes one blocked waiter, or remains
pending until a later wait. Shell input blocks so idle time can be counted.

System utilization is floor(100 * non-idle timer ticks / all scheduler
timer ticks). CPU time is task ticks multiplied by `TICK_MS`. Waiting time
counts READY ticks; response is first run minus creation; turnaround is
termination minus creation. These are timer-sampled scheduling statistics,
not cycle-accurate processor measurements. A worker that runs between ticks
can report zero CPU ticks.

## Guest programs

`sched-demo` creates six native workers: counter, CPU checksum, RTC clock,
tick sleeper, and producer/consumer pair using counting events. It prints
per-task measurements and checks its results before reporting `scheduler
demo PASS`. `sched-demo cancel` starts a worker and returns immediately; the
kernel cancels the worker before another foreground app can overwrite code.

`sched-lab` simulates SJF, SRTF, and MLFQ on explicit arrival and burst
inputs in the guest. Use `sched-lab` for its four-job example, or e.g.
`sched-lab 2:3,0:1` for two jobs. Its bounded workload accepts up to six
jobs, each `arrival:burst` in ticks (arrival 0-20, burst 1-20). MLFQ has
1/2/4-tick quanta and a 16-tick boost. The lab's scheduling results are
educational simulations; they do not predict real application bursts.

## Verification on 2026-12-01

Under Ubuntu WSL with `TOOL=riscv64-unknown-elf` and
`CC=riscv64-unknown-elf-gcc`:

- `make test TEST_TIMEOUT=12`: 16 suites, 218 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 121 assertions passed.
- `make test TESTS=scheduler_api TICK_MS=32 TEST_TIMEOUT=12`: 38 assertions passed.
- `make -C apps disc`: built the nine native Assembly/C apps including
  `sched-demo` and `sched-lab`.
- `make release`: optimized and stripped binary built.
- QEMU shell with the disc ran `sched-demo` (PASS), `sched-demo cancel`,
  `hello-c` (loaded and printed its greeting), and `sched-lab 2:3,0:1`
  (all three policies reported utilization 80%). Earlier in the same phase,
  QEMU also exercised `sched stats`, `sched fcfs`, and `sched rr`.
  A separate default workload run produced the expected SJF `3/5/3` and
  SRTF `2/4/0` average wait/turnaround/response values.

The original ddrcode/riscv-os Assembly and services remain attributed in
`LICENSE` and repository history. The Phase 3 scheduler, public task API,
statistics, demonstrations, and lab are SMKOS additions.
