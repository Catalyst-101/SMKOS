# SMKOS implementation status

Updated 2026-12-01. Phase 1 foundation, Phase 2 RV32IMA migration, and
Phase 3 scheduler are complete on the primary single-hart QEMU `virt`
profile. Phases 4-12 remain future work. This turn's changes are uncommitted.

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

## Verification on 2026-12-01

All commands below used `TOOL=riscv64-unknown-elf`
`CC=riscv64-unknown-elf-gcc` in the WSL native copy:

- `make test TEST_TIMEOUT=12`: 16 suites, 218 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 121 assertions passed.
- `make test TESTS=scheduler_api TICK_MS=32 TEST_TIMEOUT=12`: 38 assertions
  passed, including the configured tick interval, full task table, FIFO event
  waiter, and terminated-slot reuse.
- `make -C apps disc`: all nine native Assembly/C apps built into the disc.
- `make release`: optimized stripped binary built.
- `readelf -h/-A` on the debug kernel: ELF32 RISC-V, entry `0x80000000`,
  16-byte stack alignment, RV32IMA/Zicsr/Zifencei attributes. `objdump -d`
  showed native CSR and `mret` instructions in the boot/trap path.
- Interactive QEMU boot with the disc: `sched-demo` printed `scheduler demo
  PASS`; `sched-demo cancel` followed by `hello-c` loaded the next app and
  printed its greeting; `sched-lab 2:3,0:1` reported SJF/SRTF/MLFQ results.
  The default four-job `sched-lab` workload reported SJF averages `3/5/3`
  and SRTF averages `2/4/0` for wait/turnaround/response, matching manual
  calculation. A first scripted input attempt started during a kernel rebuild
  and reached the shell incomplete; it passed after rebuilding before input.
  `sched stats`, `sched fcfs`, and `sched rr` were also exercised in QEMU.

The Phase 2 verification also included manual UART context, illegal
instruction, PMP fault, and nested trap checks, plus RV32E SiFive
device-independent tests. These were not rerun in this Phase 3 turn.

## Limits and exact next task

Tasks still share RAM and foreground app storage. Static slots and stacks are
bounded; there is no independent process address space, heap, Supervisor
Mode, Sv32, VirtIO graphics, or desktop. Scheduler statistics are timer
samples; the lab simulates supplied jobs and is not cycle accurate.

The exact next task is Phase 4's protected memory and process foundation:
define a memory ownership model, implement a bounded allocator and process
image/stack layout, then enforce address checks before extending app loading.
Keep both build profiles working and verify QEMU behavior after each step.
