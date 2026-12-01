# SMKOS implementation status

Updated 2026-12-01. Phase 2 is complete for the primary QEMU `virt` profile.
The working tree changes for this phase are uncommitted. The primary profile
is RV32IMA/Zicsr/Zifencei with the `ilp32` ABI, 64 MiB RAM, and one active
hart. `PROFILE=legacy` retains RV32E/M/Zicsr with `ilp32e` and 4 MiB RAM on
`virt`. Phase 3 is in progress; Phases 4–12 remain future work.

## Phase 1 foundation

- Original upstream base: `b3d93caa2fc142f87e28acd1c5f2b82af8a82df9`.
- Starting commit for this Phase 2 continuation: `bb115e0`.
- The upstream `virt` kernel and nine automated suites passed before migration
  (121 assertions). See the original project history for its license and
  attribution.
- WSL Ubuntu supplies `riscv64-unknown-elf-gcc` and QEMU. The checkout is on
  Windows with CRLF line endings, so tests were run from a Linux-native copy.

## Phase 2 implementation

- The default build and QEMU CPU use RV32IMA, Zicsr, Zifencei, and `ilp32`.
  The linker script, QEMU RAM size, PMP NAPOT region, stack top, and platform
  RAM constants agree on 64 MiB (`0x80000000`–`0x83ffffff`). The legacy build
  uses separate artifacts and keeps its original memory map.
- Assembly boot initializes `gp` and `sp`, parks secondary harts, clears BSS,
  initializes platform devices and interrupts, captures Machine Mode CSRs,
  then enters User Mode with `mret`. QEMU loads initialized ELF `.data`.
  A freestanding C check validates ABI stack alignment, BSS, data, ISA bits,
  trap vector, hart ID, interrupt enables, and counter snapshots.
- `arch/riscv/csr.s` provides privileged CSR read and selected write/set/clear
  routines. Both 64-bit counter readers use stable high/low/high RV32 reads.
- The primary trap frame saves x0–x31, the interrupted stack pointer, `mepc`,
  `mstatus`, and `mcause`. It uses a 16-byte aligned ISR stack. ECALLs advance
  `mepc` only after handling; faults halt. Interrupts are deferred during
  handlers, and a synchronous nested trap produces a specific panic.
- Machine timer and UART external interrupt paths count actual events.
  Controlled tests verified x16–x31 preservation through ECALL, timer, and
  externally injected UART interrupts. PMP blocks direct User Mode MMIO.
- Panic output gives reason, cause, PC, fault address, `mstatus`, `misa`, hart,
  stack pointer, and `task=none` because there is no scheduler yet.
- R-format reflection decoding and x0–x31 frame access are exercised by 12
  new assertions. Existing native Assembly and C applications still load.

## Verification

- Primary automated QEMU suite: 11 suites, 136 assertions passed.
- Legacy `virt`: nine suites, 121 assertions passed.
- Legacy `sifive_u` and `sifive_e`: seven device-independent suites each
  passed. Their full `syscall` suite is `virt`-specific: it hardcodes the
  platform ID, 80-column screen, and presence of an RTC, so it is excluded
  on SiFive. A direct run on `sifive_u` produced seven expected assertion
  mismatches from those assumptions; this is not counted as a pass.
- Manual QEMU tests: UART external interrupt context passed; illegal
  instruction, direct User Mode UART access, and nested syscall fault each
  produced the expected panic. The PMP fault reported `mcause=5` and
  `mtval=0x10000000`.
- The primary ELF was inspected as ELF32 RISC-V with entry `0x80000000` and
  RV32I/M/A/Zicsr/Zifencei attributes. QEMU booted the shell and ran
  `hello-asm`, `hello-c`, `date`, and `ls` from an Assembly/C application disc.
- The optimized, stripped `make release` binary built successfully.

See [Phase 2 architecture](PHASE2_ARCHITECTURE.md) for the exact layout and
trap policy, and [Computer Architecture coverage](CA_CONCEPTS.md) for the
verified concept matrix. Reproduce checks with the commands in
[Building and Running](building.md), adding
`TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc` under WSL.

## Phase 3: scheduler progress

The prior milestone added a static single-hart round-robin scheduler in
`kernel/scheduler.c`. Timer interrupts from User Mode can now save and select
full RV32IMA contexts on separate task stacks. The shell starts the scheduler
with an idle task. Private ECALLs handle yield, tick sleep, and exit; existing
idle and sleep services use the scheduler once it starts. A QEMU test ran two
CPU-bound tasks without voluntary yields and a third task that yielded,
slept, woke, and exited. Both busy tasks kept distinct `s2` values through
switches. The original scheduler test passed 12 assertions. A normal QEMU
shell run with scheduling
enabled launched Assembly/C applications and listed the disc.
The optimized `make release` image also built after adding the missing
freestanding `memset` routine that GCC emits at `-Os`.

The next increment adds FCFS, cooperative priority, and preemptive priority
while keeping round robin as default. ECALL 93 changes policy at runtime;
READY tasks age while waiting under preemptive priority. ECALLs 94–95 block
and wake tasks. The policy test exposed a trap-exit bug: `stack_free` overwrote
the selected task's `ra` with the outgoing task's value. The RV32IMA exit
path now preserves the selected `ra`, and a task-return test passes.

The primary suite now has 15 suites and 180 passing assertions, including
19 policy, eight block/wake, and five starvation-prevention assertions. The
legacy `virt` suite still has nine suites and 121 passing assertions. QEMU
booted the shell and ran `platform`, `hello-asm`, `hello-c`, `date`, and `ls`
with the new scheduler. The optimized release binary built, and ELF inspection
confirmed ELF32 RISC-V, entry `0x80000000`, 16-byte stack alignment, and
RV32IMA/Zicsr/Zifencei attributes. Disassembly showed native CSR and ECALL
instructions in the scheduler path.

See [Phase 3 scheduler](PHASE3_SCHEDULER.md) for the context format, tests,
and remaining requirements. Phase 3 is not complete: public task creation,
wait queues, richer statistics, and native multi-task demonstrations remain.

## Phase 2 limits and later phases

The 64 MiB primary memory size is a build-profile choice; runtime memory
sizing is not implemented. The shell and applications share RAM and a stack.
There is no allocator, independent task isolation, Supervisor Mode,
Sv32, VirtIO graphics, or native desktop. The main profile's Rust apps and GDB
flow were not validated in the available toolchain. These are not counted as
Phase 2 features. Continue Phase 3 with task creation through a validated
kernel interface, wait queues, and measurable task statistics.
