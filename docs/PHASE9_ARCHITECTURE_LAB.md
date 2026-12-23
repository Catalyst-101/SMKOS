# Phase 9 Architecture Lab

The `archlab` shell command starts the original SMKOS `arch-lab` User Mode
application from the TAR disc. The desktop's **A** dock icon opens a managed
Architecture Lab window in the same native desktop task. Both execute RV32
guest code. The desktop has Pipeline, Cache, Code, Live, Registers, and Memory
tabs; **MORE** on Live opens Branch, Allocator, Performance, and Datapath views.

## Run

From WSL in the repository, with the RV32 cross toolchain and QEMU installed:

```sh
make -C apps disc TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
make run-gui DRIVE=apps/disc.tar TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
```

The GUI appears automatically. Use the **A** icon near the bottom of its left
dock. Enter these commands in the **serial shell** in the launching terminal:

```text
archlab help
archlab decode 0x002081b3
archlab encode addi 1 2 12
archlab alu 5 3
archlab bits 0xff
archlab pipeline
archlab pipeline stall
archlab pipeline structural 0x00002083,0x00100113,0x00200193
archlab pipeline predict 0x00300093,0xfff08093,0xfe009ee3,0x00700113
archlab hazards
archlab branch
archlab cache 64 16 2 lru wt noalloc repeat
archlab datapath 0x002081b3
archlab regs
archlab model 5 42
archlab memory 0x80100000
archlab alloc
archlab sync
archlab perf
archlab calc amdahl 80 4
archlab calc freq 10
archlab bench random
archlab live
archlab trace
archlab compiler
```

The graphical terminal runs a bounded shell command set and does not launch
foreground TAR apps. Use the serial shell for `archlab` commands, and the A
icon for the graphical lab.

## Measured state and simulations

`archlab regs`, `live`, `trace`, `memory`, `alloc`, `sync`, `alu`, and `perf`
obtain real guest state or execute actual RV32 instructions. Register and CSR
snapshots are read-only User Mode ECALL results. The memory command uses the
existing validated 16-byte dump service; protected addresses are denied.
The event ring stores the latest 16 timer, external interrupt, and task
switch records. Timer and external records also capture QEMU `mcycle`-low
samples at handler entry, acknowledgment, and return. It is recorded on the
single hart with interrupts masked; the GUI shows the newest four. `perf`
reports QEMU guest counter deltas for
a bounded arithmetic loop. These counts are not physical CPU timing.

`decode`/`encode` support representative R, I, S, B, U, and J encodings,
including split signed branch/jump offsets. `tests/instruction_encoding.py`
compares reference machine words against GNU assembler and objdump.
`compiler` shows actual GNU RV32 compiler output packaged during the app
build from `compiler_examples.c`, including arithmetic, loops, conditions,
arrays/pointers, structures, function calls, and recursion. The guest does
not run a C compiler.

The five-stage pipeline, multicycle datapath, cache, branch predictor, heap,
and editable register examples are **educational simulations**. The pipeline
executes a bounded editable sequence of up to 12 supported RV32 words with
register/memory effects, load-use stalls, forwarding, branch flushing, and
alignment fault reporting. It supports byte/halfword/word memory operations.
The serial app and GUI offer no-hazard, stall-only, forwarding, shared-memory
structural-hazard, and two-bit branch-prediction modes. The GUI can clear,
append a decoded word, step, run, reset, and change modes. The branch lab
compares always-not-taken,
always-taken, one-bit, and two-bit predictors on the same workload, with a
small target table and simulated two-cycle misprediction penalty. The cache
model has up to 32 lines with actual simulated block bytes and a separate
1 KiB backing store, configurable capacity/block size/associativity,
FIFO/LRU/random replacement, write-through/write-back, and allocation
policies; the serial demonstration accepts geometry, replacement, write,
allocation, and workload inputs. None of these models describes QEMU's real
pipeline or cache.

The GUI's Branch view takes individual taken/not-taken outcomes and shows
accuracy, penalty and target state. Its Allocator view can allocate/free one
real task-owned page and split/coalesce a separate 256-byte simulated heap.
Its Performance view runs a bounded native loop and reads QEMU counter deltas;
the Datapath view advances IF, ID, EX, MEM and WB for one selected word.
The GUI's Registers tab shows a selected live saved User Mode register and a
separate editable educational value. Its Memory tab requests validated
16-byte snapshots and displays ASCII, stack/app/heap addresses, and heap use.
The Live tab draws a bounded task allocation timeline from real switch events.
`bits` also explains Q16.16 and IEEE-754 binary32 fields; `calc` has bounded
CPI, IPC, time, frequency, period, speedup, Amdahl, and AMAT arithmetic.
`bench` runs bounded
arithmetic, branch, sequential/random memory, function call, syscall,
context-switch, copy, and multiplication/division loops in the guest. It
reports QEMU counter deltas with sampling overhead included.

## Verification and limits

On 2026-12-02, `make test TEST_TIMEOUT=12` passed 22 primary-profile suites,
including 112 Phase 9 assertions. `make test PROFILE=legacy TEST_TIMEOUT=12`
passed 9 suites. `python3 tests/instruction_encoding.py` checked 13 GNU assembly
instructions. Both `tests/desktop_qmp.py` and `tests/architecture_qmp.py` booted QEMU
with a guest GPU, keyboard, tablet, and TAR disc; Phase 9 exercised the native
lab commands and all ten graphical lab views. The `graphics_gpu` regression
suite passed 13 checks. `readelf -h -A` reported ELF32
RISC-V, 16-byte stack alignment, and RV32IMA/Zicsr/Zifencei attributes;
`objdump -d` showed the guest handler's CSR operations and `mret`.

The model executes a bounded RV32I subset, not arbitrary programs; the
multicycle view advances one selected word, while the pipeline accepts at most
12 words and 200 cycles. The heap model has 256 bytes; the cache backing store
has 1 KiB and uses a deterministic teaching write value. GUI cache geometry is
fixed at 64 bytes, 16-byte blocks and two ways; the serial command exposes
other supported configurations. The GUI timeline covers switch events still
present in the 16-record trace ring. `mcycle`/`minstret` values under QEMU are
emulated architectural counters and do not represent a physical processor's
timing. These are explicit bounds of the Phase 9 educational lab. Work remains
uncommitted.
