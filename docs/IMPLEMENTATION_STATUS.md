# SMKOS implementation status

Updated 2026-12-01. Phases 1-4 are complete for their documented scope on
the primary single-hart QEMU `virt` profile. Phases 5-12 remain future work.
This turn's changes are uncommitted.

## Origin and profiles

- Original upstream base: `b3d93caa2fc142f87e28acd1c5f2b82af8a82df9`
  from ddrcode/riscv-os; preserve its license, notices, and attribution.
- Primary: RV32IMA/Zicsr/Zifencei, `ilp32`, 64 MiB RAM, one active hart.
- Legacy: RV32E/M/Zicsr, `ilp32e`, 4 MiB `virt` RAM. Its upstream behavior
  remains available through `PROFILE=legacy`.
- Ubuntu WSL supplies `riscv64-unknown-elf-gcc` and QEMU. A Linux-native
  test copy avoids Windows checkout CRLF damage to the test runner.

## Completed architecture

Phase 2 added full-register trap frames, aligned ISR stack, CSR helpers,
stable RV32 counter reads, checked Machine-to-User boot, QEMU PMP protection
of MMIO, external/timer IRQ accounting, and controlled fault diagnostics.
Kernel faults halt rather than skipping arbitrary faulting instructions.
See [Phase 2 architecture](PHASE2_ARCHITECTURE.md).

Phase 3 added the single-hart native scheduler with six worker slots, separate
4 KiB stacks, full context switching, round robin/FCFS/cooperative priority/
preemptive priority, priority aging, tick sleep, task return/exit, block/wake,
counting events, validated public task creation, task and system statistics,
build-time `TICK_MS`, and `sched` shell controls. `sched-demo` exercises six
real guest workers including producer/consumer; `sched-lab` runs guest-side
SJF/SRTF/MLFQ educational simulations. Foreground app exit cancels workers
whose entry points are in the app load region. See
[Phase 3 scheduler](PHASE3_SCHEDULER.md) and
[Computer Architecture coverage](CA_CONCEPTS.md).

Phase 4 added a linker-defined physical map, a 128 KiB reusable protected
kernel heap, a 512-page physical allocator with 16 pages reserved for future
graphics, scrubbed owned task stack pages, stack guard and sampled usage,
PMP permissions selected with each task, and bounded `mem` shell inspection.
The kernel heap and other live task stacks fault on direct User Mode reads.
See [Phase 4 memory and protection](PHASE4_MEMORY.md) for allocator rules,
memory accounting, PMP layout, and remaining isolation limits.

## Verification on 2026-12-01

All commands below used `TOOL=riscv64-unknown-elf`
`CC=riscv64-unknown-elf-gcc` in the WSL native copy:

- `make test TEST_TIMEOUT=12`: 17 suites, 266 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 121 assertions passed.
- `make test TESTS="memory scheduler_api" TICK_MS=32 TEST_TIMEOUT=12`:
  48 memory and 38 scheduler API assertions passed.
- `make -C apps disc`: all nine native Assembly/C apps built into the disc.
- `make release`: optimized stripped binary built.
- `readelf -h/-A` on the debug kernel: ELF32 RISC-V, entry `0x80000000`,
  16-byte stack alignment, RV32IMA/Zicsr/Zifencei attributes. `objdump -d`
  showed native PMP CSR and `mret` instructions. `.kernel_private` was
  `NOBITS` at `0x80200000`.
- Interactive QEMU boot with the disc: `sched-demo` printed `scheduler demo
  PASS`; `sched-demo cancel` followed by `hello-c` loaded the next app and
  printed its greeting; `sched-lab 2:3,0:1` reported SJF/SRTF/MLFQ results.
  The default four-job `sched-lab` workload reported SJF averages `3/5/3`
  and SRTF averages `2/4/0` for wait/turnaround/response, matching manual
  calculation. A first scripted input attempt started during a kernel rebuild
  and reached the shell incomplete; it passed after rebuilding before input.
  `sched stats`, `sched fcfs`, and `sched rr` were also exercised in QEMU.
- Phase 4 QEMU shell run: `mem map`, `mem stats`, `mem blocks`, `mem stack`,
  `mem endian`, denied private dump, `mem test` with zero failures,
  `sched-demo` PASS, canceled child stack cleanup, then `hello-c` greeting.
- Controlled `pmp_private`, `pmp_task`, and `pmp_shell` runs produced
  load-access faults (`mcause=5`) at `0x80200000`, `0x80811000`, and
  `0x83fff000` respectively. These intentionally panic and were stopped
  with a QEMU timeout.

The Phase 2 verification also included manual UART context, illegal
instruction, PMP fault, and nested trap checks, plus RV32E SiFive
device-independent tests. These were not rerun in this Phase 3 turn.

## Limits and exact next task

Tasks still share the kernel image, task table, app region, and unused RAM.
PMP protects the private heap and other live task stacks, but full kernel or
process isolation is not established. The heap, page pool, task slots, and
stacks are bounded. There is no Supervisor Mode, Sv32, VirtIO graphics, or
desktop. Scheduler statistics are timer samples; the lab is not cycle
accurate.

The exact next task is Phase 5's native hardware/device expansion, starting
with the required driver and synchronization prerequisites in the original
phase specification. Keep the main and legacy profiles working and verify
QEMU behavior after each increment.
