# Phase 9 Architecture Lab: current implementation

The `archlab` shell command starts the original SMKOS `arch-lab` User Mode
application from the TAR disc. The desktop's **A** dock icon opens a managed
Architecture Lab window in the same native desktop task. Both execute RV32
guest code. The desktop has Pipeline, Cache, Encoding, and Live tabs.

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
archlab hazards
archlab branch
archlab cache 64 16 2 lru
archlab datapath 0x002081b3
archlab regs
archlab model 5 42
archlab memory 0x80100000
archlab alloc
archlab sync
archlab perf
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
switch records. It is recorded on the single hart with interrupts masked;
the GUI shows the newest four. `perf` reports QEMU guest counter deltas for
a bounded arithmetic loop. These counts are not physical CPU timing.

`decode`/`encode` support representative R, I, S, B, U, and J encodings,
including split signed branch/jump offsets. `tests/phase9_encoding.py`
compares reference machine words against GNU assembler and objdump.
`compiler` shows actual GNU RV32 compiler output packaged during the app
build from `compiler_examples.c`, including arithmetic, loops, conditions,
arrays/pointers, structures, function calls, and recursion. The guest does
not run a C compiler.

The five-stage pipeline, datapath controls, cache, branch predictor, and
editable register example are **educational simulations**. The pipeline
executes a six-instruction RV32 example with register/memory effects,
load-use stalls, forwarding, and branch flushing. It offers no-hazard,
stall-only, and forwarding modes in the serial app; the GUI steps, runs, and
resets the forwarding example. The branch lab compares always-not-taken,
always-taken, one-bit, and two-bit predictors on the same workload, with a
small target table and simulated two-cycle misprediction penalty. The cache
model has up to 32 lines, configurable capacity/block size/associativity,
FIFO/LRU/random replacement, write-through/write-back, and allocation
policies; the serial demonstration accepts geometry/replacement inputs and
uses write-back/write-allocate. None of these models describes QEMU's real
pipeline or cache.

## Verification

On 2026-12-02, `make test` passed 22 primary-profile suites and 423
assertions, including 65 Phase 9 assertions. `make test PROFILE=legacy`
passed 9 suites and 140 assertions. The separate GPU test passed 13
assertions. `python3 tests/phase9_encoding.py` verified 13 GNU assembly
instructions. `python3 tests/phase9_qmp.py` booted with a real guest GPU,
keyboard, tablet, and TAR disc; it ran the native lab commands and exercised
the graphical Pipeline/Cache/Encoding/Live tabs. All work is uncommitted.

## Remaining Phase 9 scope

This is a working Architecture Lab foundation, not the entire Phase 9 brief.
The simulator still needs editable instruction sequences, broader RV32I
execution, explicit structural-hazard and branch-prediction pipeline modes,
multicycle datapath steps, a richer register editor, fixed-point/IEEE-754
representation, graphical memory/stack and allocator views, more benchmark
families and performance calculators, and a full scheduling Gantt view.
The bounded event trace shows entry/source/task/PC, but does not timestamp
handler acknowledgment and return as separate events. GUI model controls are
limited to the four current tabs.
