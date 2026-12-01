# Building and Running

## Prerequisites

The nix shell provides everything: RISC-V binutils and gcc, QEMU, rustup,
bindgen, minicom, dtc and ccls. Run `nix-shell` (or `direnv allow`) in the
repository root - it covers `apps/` too. The nixpkgs revision is pinned in
`nixpkgs.nix`; GDB is included on Linux.

Without nix: install RISC-V binutils/gcc and qemu-system-riscv32 manually,
plus rustup for the Rust programs (the toolchain is pinned in
`apps/rust-toolchain.toml` and installed by rustup automatically).

## Building

The default profile is `rv32ima` on `virt` with ABI `ilp32`. The upstream
RV32E/`ilp32e` configuration remains available with `PROFILE=legacy`. Builds
are separated under `build/<profile>/`. On Ubuntu WSL with the
`riscv64-unknown-elf` toolchain, add
`TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc` to each `make` command.

```bash
make                    # OS binary for the default machine (virt)
cd apps && make disc    # applications disc image (apps/disc.tar)
cd ..
make PROFILE=legacy     # RV32E compatibility build
make TICK_MS=32          # choose a 32 ms scheduler/timer tick (default 16)
```

## Running

```bash
make run                            # just the OS
make run DRIVE=apps/disc.tar        # with the applications disc
make run MACHINE=sifive_u DRIVE=apps/disc.tar
```

Machines: `virt` (default), `sifive_u`, `sifive_e` (no disc support).
Inside QEMU press `Ctrl-Q C` for the QEMU console; `quit` exits.

With the primary profile and application disc, try these at the OS prompt:

```text
sched stats
sched fcfs
sched rr
sched-demo
sched-demo cancel
hello-c
sched-lab
sched-lab 2:3,0:1
mem map
mem stats
mem blocks
mem stack
mem endian
mem dump 0x80000000
mem test
```

`sched` also accepts `prio` and `pprio`. `sched-demo` reports `scheduler
demo PASS` after six native workers finish. `sched-lab` shows SJF, SRTF,
and MLFQ results for supplied arrival/burst pairs. See
[Phase 3 scheduler](PHASE3_SCHEDULER.md) for how to interpret the counters.
`mem test` runs privileged allocator checks and prints zero failures when
they pass. It deliberately tries invalid and double frees, so the diagnostic
error counts then increase. See [Phase 4 memory](PHASE4_MEMORY.md).

The `OUTPUT_DEV` option selects the output device(s) - see the
[README](../README.md#output-options). The default is `5` (screen rendered on
the terminal); tests use `3` (plain text on the serial console).

Build artifacts land in `build/`, with object files separated per machine and
output device, so switching `MACHINE` or `OUTPUT_DEV` needs no `make clean`.

## Tests

```bash
make test                           # all self-terminating tests
make test PROFILE=legacy            # original RV32E compatibility suites
make test TESTS="math64 string"     # a subset
make run TEST_NAME=math64           # a single test, output on the console
```

The remaining tests (`uart`, `terminal`, `shell`, `stack`) are interactive -
run them with `make run TEST_NAME=...`.

The main `virt` profile uses 64 MiB of RAM. The `rv32ima` profile adds
`context`, `reflection`, and `scheduler` to the automated tests. `context`
checks x16–x31
and the interrupted stack pointer after an ECALL and a real timer interrupt.
`reflection` checks the register helpers and R-format decoder. `scheduler`
checks timer-driven preemption of two CPU-bound tasks, separate stacks,
yielding, tick sleep, wakeup, and exit. `scheduler_policy`, `scheduler_block`,
and `scheduler_aging` exercise dispatch policies, block/wake, and starvation
prevention. `scheduler_api` checks creation, validation, events, statistics,
and worker exit. `memory` checks the heap, physical pages, section map,
inspection bounds, task stack ownership, and cleanup. The manual
`ext_context` test requires a character sent to QEMU's serial input; it checks
x16–x31 after a real UART interrupt. The manual `fault`, `pmp`, and `nested`
tests deliberately panic after an illegal instruction, a User Mode MMIO read,
and a fault inside a syscall, respectively. The main profile also has
`pmp_private`, `pmp_task`, and `pmp_shell`, which deliberately fault on a
protected heap, a worker stack, and the shell stack. Stop these QEMU
sessions manually.

The `rv32ima` application disc includes seven inherited Assembly/C apps plus
`sched-demo` and `sched-lab`.
The Rust apps remain on the legacy target until an RV32IMA Rust target and
runtime are validated; `make build-rust` in `apps/` reports this limitation.

## Debugging

```bash
make debug TEST_NAME=math64         # terminal 1: QEMU waits for GDB
make gdb TEST_NAME=math64           # terminal 2: connect GDB
```

The same works for the whole system: `make debug` and `make gdb`.

## Release build

```bash
make release                        # optimized, stripped build/rv32ima/virt.bin
```
