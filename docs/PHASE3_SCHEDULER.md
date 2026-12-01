# Phase 3 scheduler: policies and task lifecycle

This is the current single-hart RV32IMA scheduler, not the full Phase 3 design.
It runs on QEMU `virt`; the legacy profile keeps the original behavior.

## Context and task layout

`kernel/scheduler.c` stores one 35-word interrupted frame per task: x0–x31,
`mepc`, `mstatus`, and `mcause`. This matches the frame constructed in
`src/irq.s`. Each created task has its own static, 16-byte-aligned 4 KiB stack.
Slot 0 is the shell on the existing top-of-RAM stack. Slot 1 is an idle loop.
The remaining four slots can host native User Mode entry functions. Task
creation rejects a missing entry point, invalid priority, or a full table.

On a timer interrupt from User Mode, Assembly saves all registers on the ISR
stack. The C scheduler checks the interrupted stack pointer, records the frame,
charges one tick to the outgoing task, chooses the next READY task under the
selected policy, and copies its frame into the ISR frame. Assembly writes the
selected `mepc` and `mstatus`, restores the selected registers and stack
pointer, and returns with `mret`. A timer interrupt in Machine Mode does not
switch tasks: kernel execution has no independent schedulable context.
Trap exit increments `sp` directly after restoring the chosen registers;
the old `stack_free` macro would reload the outgoing task's `ra` and corrupt
a switched-in task. The policy test exercises a task returning normally.

The 16 ms timer period is inherited from the platform code. `scheduler_ticks`
counts User Mode scheduling ticks; per-task tick and switch counters count
observed events. They are not cycle-accurate CPU utilization measurements.

## Policies and task state

The default policy is round robin. Runtime ECALL 93 selects FCFS, cooperative
priority, or preemptive priority using the constants in `headers/scheduler.h`.
FCFS and cooperative priority keep a running task until it yields, sleeps,
blocks, or exits. Preemptive priority switches on a timer tick when a READY
task has higher effective priority. READY tasks other than idle gain one
priority level per 32 waiting ticks, so a lower-priority CPU-bound task or
the shell can eventually run. The idle task has priority zero and yields to
useful work, including tasks whose sleep deadline has arrived. Invalid
policy values return error 4 without changing the active policy.

## Yield, sleep, block, wake, and exit

Private User Mode ECALLs 90–92 provide immediate yield, sleep for timer ticks,
and task exit. The existing `SYSFN_IDLE` and `SYSFN_SLEEP` services are routed
through the scheduler when it is live, so shell input waits and existing
program sleep calls cannot hold the CPU inside a Machine Mode `wfi`. Before
scheduling starts, those services keep their upstream behavior. Sleeping
tasks become READY after their deadline; exited tasks become TERMINATED and
their slots may be reused. The idle task supplies a runnable context while
all ordinary tasks are sleeping.
ECALLs 94 and 95 block the current task and wake a specified BLOCKED task.
Wake rejects invalid IDs and tasks that are not blocked. The task table uses
READY, RUNNING, SLEEPING, BLOCKED, and TERMINATED states; entry slots can be
reused after termination. A task returning from its entry function reaches
the exit trampoline and becomes TERMINATED. The shell and idle task cannot
exit through the private task-exit ECALL; idle cannot block.

## Verification

`tests/test_scheduler.c` creates two CPU-bound tasks that never yield and a
third task that yields, sleeps, wakes, and exits. QEMU reported 12 passing
assertions: both busy tasks advanced, both were charged ticks, the scheduler
switched contexts, their stacks differed, the sleeper woke after at least two
ticks, and the exiting task reached TERMINATED. The workers hold different
`s2` values across switches and report a register fault if either changes.
`tests/test_scheduler_policy.c` passed 19 assertions for FCFS, cooperative
priority, preemptive priority, task return, idle wakeup, and invalid policy
selection. `tests/test_scheduler_block.c` passed eight assertions for block,
wake, return, and invalid wake requests. `tests/test_scheduler_aging.c` passed
five assertions while a higher-priority CPU-bound task ran without yielding.
The main 15-suite regression run passed 180 assertions, and the legacy nine
suite regression passed 121. A QEMU shell run with the
application disc accepted `platform`, `hello-asm`, `hello-c`, `date`, and `ls`.
ELF inspection confirmed ELF32 RISC-V, entry `0x80000000`, 16-byte stack
alignment, and the RV32IMA/Zicsr/Zifencei attributes. Disassembly showed
native `ecall`, CSR, and `mret` instructions.
The optimized release link also passed after adding a freestanding RISC-V
`memset` routine used by GCC at `-Os`.

## Remaining Phase 3 work

The current task table has no public creation syscall or shell task commands.
The event block/wake interface has no wait queue or producer-consumer example.
Scheduler statistics beyond ticks and switches, configurable time quantum,
and the educational SJF/SRTF/MLFQ simulator remain to be implemented. The
shell and applications still share one address space; PMP
currently protects MMIO from User Mode, not tasks from one another. There is
no producer-consumer demonstration or full task lifecycle integration with
the existing program loader yet. These gaps prevent calling Phase 3 complete.
