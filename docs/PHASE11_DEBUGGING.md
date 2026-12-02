# Phase 11 debugging and regression workflow

The commands below run in Ubuntu WSL from the Linux view of this repository.
Use `cd "/mnt/c/Users/skyis/OneDrive/Documents/5th Semester/Computer Architecture/Project/CA_Project/riscv-os"` for a normal WSL shell. The verified automated run used a Linux-native copy at `/home/skyis/smkos-baseline-test` because Windows line endings can break `tests/run.sh`.

## Build and inspect

```sh
make TOOL=riscv64-unknown-elf
make inspect TOOL=riscv64-unknown-elf
make disasm TOOL=riscv64-unknown-elf > build/rv32ima/virt.disasm
make inspect PROFILE=legacy TOOL=riscv64-unknown-elf
make phase10-test TOOL=riscv64-unknown-elf
```

The inspection check reads ELF headers, attributes, sections, symbols, linkage, and RISC-V disassembly. The default profile must be ELF32 RV32IMA/Zicsr/Zifencei with `ilp32` and entry `0x80000000`; legacy must be RV32E with `ilp32e`. The advanced profile has its own build and test under `advanced/`. Disassembly is a host view of actual guest instructions, not a guest processor trace.

## QEMU and GDB

Install `gdb-multiarch` in WSL if it is missing. In terminal 1, start QEMU stopped at boot:

```sh
make debug OUTPUT_DEV=2 TOOL=riscv64-unknown-elf
```

In terminal 2, from the same directory:

```sh
make gdb OUTPUT_DEV=2 TOOL=riscv64-unknown-elf GDB=gdb-multiarch
```

The Makefile connects to QEMU's port 1234 and selects RV32. Useful GDB commands:

```gdb
break _start
break main
continue
info registers
x/12i $pc
x/16wx $sp
p/x $mstatus
p/x $mepc
p/x $mcause
break handle_timer
break handle_ext_irq
break phase6_ecall
break scheduler_tick
break scheduler_start
break panic
continue
bt
```

`handle_timer` and `handle_ext_irq` are Assembly labels; `scheduler_tick`, `phase6_ecall`, and `panic` are kernel symbols. `info registers` exposes the current hart's architectural state. Break at `scheduler_tick` and inspect `$mepc`, `$mstatus`, and the saved task context to follow a switch. A timer interrupt may halt frequently; use `disable` on a breakpoint when done. For device behavior, break at `virtio_block_irq` or `phase7_irq`; for boot, use `memory_init` and `shell_init`. For application behavior, break at `shell_run_named` or `phase6_ecall`, then inspect the guest PC and syscall registers. A kernel panic is a failure to investigate; do not skip the faulting PC blindly.

The automated `make test-debug` test starts QEMU with its GDB remote stub, checks the stopped RV32 registers and entry memory, inserts a breakpoint on `_start`, and verifies the stop address. A full interactive GDB session was not run in the Phase 11 verification environment because `gdb-multiarch` was not installed there.

## Regression targets

```sh
make test-cli TOOL=riscv64-unknown-elf
make test-gui TOOL=riscv64-unknown-elf
make test-legacy TOOL=riscv64-unknown-elf
make test-block TOOL=riscv64-unknown-elf
make test-vm TOOL=riscv64-unknown-elf
make release TOOL=riscv64-unknown-elf
make test-release TOOL=riscv64-unknown-elf
make test-debug TOOL=riscv64-unknown-elf
make test-all TOOL=riscv64-unknown-elf
```

`test-block` creates a disposable 1 MiB image under `build/rv32ima/`; `test-gui` creates its own temporary disk and drives QEMU's guest graphics/input via QMP. Both can write to their test images. `test-cli` includes bounded task lifecycle, page allocation exhaustion and recovery, IPC queue saturation, and syscall counter checks. `test-gui` exercises file creation/removal, Architecture Lab window lifecycles, rapid keyboard input, and a short desktop soak. `test-vm` runs the separate one-, two-, and four-hart advanced checks. `test-all` runs these targets in order and stops on failure.

`make release` places optimized ELF and raw binary artifacts in `build/rv32ima-release/` and keeps the debug artifacts in `build/rv32ima/`. `test-release` boots the optimized **ELF** in QEMU. The raw `.bin` is for an explicit raw-image loader and was not verified as a QEMU `-kernel` input. The release size comparison is a build artifact comparison, not a speed measurement; QEMU counters are not cycle-accurate hardware performance data.
