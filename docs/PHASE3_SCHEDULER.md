# Phase 3 scheduler: first working milestone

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
charges one tick to the outgoing task, chooses the next READY task in round
robin order, and copies its frame into the ISR frame. Assembly writes the
selected `mepc` and `mstatus`, restores the selected registers and stack
pointer, and returns with `mret`. A timer interrupt in Machine Mode does not
switch tasks: kernel execution has no independent schedulable context.

The 16 ms timer period is inherited from the platform code. `scheduler_ticks`
counts User Mode scheduling ticks; per-task tick and switch counters count
observed events. They are not cycle-accurate CPU utilization measurements.

## Yield, sleep, and exit

Private User Mode ECALLs 90–92 provide immediate yield, sleep for timer ticks,
and task exit. The existing `SYSFN_IDLE` and `SYSFN_SLEEP` services are routed
through the scheduler when it is live, so shell input waits and existing
program sleep calls cannot hold the CPU inside a Machine Mode `wfi`. Before
scheduling starts, those services keep their upstream behavior. Sleeping
tasks become READY after their deadline; exited tasks become TERMINATED and
their slots may be reused. The idle task supplies a runnable context while
all ordinary tasks are sleeping.

## Verification

`tests/test_scheduler.c` creates two CPU-bound tasks that never yield and a
third task that yields, sleeps, wakes, and exits. QEMU reported 12 passing
assertions: both busy tasks advanced, both were charged ticks, the scheduler
switched contexts, their stacks differed, the sleeper woke after at least two
ticks, and the exiting task reached TERMINATED. The workers hold different
`s2` values across switches and report a register fault if either changes.
The main 12-suite regression
run and legacy nine-suite regression run passed. A QEMU shell run with the
application disc accepted `platform`, `hello-asm`, `hello-c`, `date`, and `ls`.
ELF inspection confirmed ELF32 RISC-V, entry `0x80000000`, 16-byte stack
alignment, and the RV32IMA/Zicsr/Zifencei attributes. Disassembly showed
native `ecall`, CSR, and `mret` instructions.
The optimized release link also passed after adding a freestanding RISC-V
`memset` routine used by GCC at `-Os`.

## Remaining Phase 3 work

The current task table has no public creation syscall or shell task commands.
Priority is stored but not used for scheduling. FCFS and priority policies,
runtime policy selection, event blocking/wakeup, scheduler statistics beyond
ticks and switches, and the educational SJF/SRTF/MLFQ simulator remain to be
implemented. The shell and applications still share one address space; PMP
currently protects MMIO from User Mode, not tasks from one another. There is
no producer-consumer demonstration or full task lifecycle integration with
the existing program loader yet. These gaps prevent calling Phase 3 complete.
