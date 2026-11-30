# Phase 2 architecture: verified RV32 foundation

This document describes the Phase 2 kernel as tested on QEMU `virt`. It does
not describe a multitasking kernel. The upstream Assembly implementation and
license remain in place; `arch/riscv/csr.s`, `kernel/boot.c`, the RV32IMA trap
frame, and the tests described below are SMKOS additions.

## Build profiles and boot

| Profile | ISA and ABI | QEMU RAM | Linker script | Tested machines |
|---|---|---:|---|---|
| `rv32ima` (default) | `rv32ima_zicsr_zifencei`, `ilp32` | 64 MiB | `platforms/virt-rv32ima.ld` | `virt` |
| `legacy` | `rv32em_zicsr`, `ilp32e` | 4 MiB on `virt` | `platforms/virt.ld` | `virt`, `sifive_u`, `sifive_e` |

`src/startup.s` `_start` parks nonzero harts, sets `gp` and the linker-defined
`__stack_top`, clears the primary profile's `.bss`, then calls
`platform_start` and `sysinit`. QEMU's ELF loader supplies initialized `.data`;
`kernel_boot_check` confirms a known initialized value. `platform_start`
initializes the timer, PLIC, UART, RTC, and device registry. `sysinit` configures
PMP and output. `csr_capture_boot` reads privileged CPU state before `_start`
sets `mepc` and executes `mret` into the User Mode `main`. `main` calls the
freestanding C boot check before the shell.

The C check verifies stack alignment, BSS, initialized data, the `misa` I/M/A
bits, vectored `mtvec`, hart zero, timer and external interrupt enables, and
nonzero snapshots of the RV32 cycle and instruction-retired counters. The
actual C function compiles to RISC-V machine code; inspect it with
`riscv64-unknown-elf-objdump -d build/rv32ima/virt.elf`.

## Memory and protection

The main `virt` profile has RAM at `0x8000_0000` through `0x83ff_ffff`.
`.text`, `.rodata`, `.data`, and `.bss` are placed at the low end by the linker;
the ELF entry point is `0x8000_0000`. The existing external application region
begins at `0x8010_0000` and is limited to 256 KiB by `apps/platforms/virt.ld`.
The shared 4 KiB stack grows down from `0x8400_0000`. The separate 4 KiB ISR
stack lives in kernel `.bss`. The TAR disc maps at `0x2200_0000`; UART is at
`0x1000_0000`, PLIC at `0x0c00_0000`, and timer MMIO at `0x0200_4000` and
`0x0200_bff8`.

`setup_pmp` in `src/system.s` programs one locked 64 MiB NAPOT region granting
User Mode RWX access to RAM. Unmatched MMIO and flash addresses are denied to
User Mode. The test `TEST_NAME=pmp` attempted a direct UART read and produced
`mcause=5`, `mtval=0x10000000` in QEMU. This is hardware access control, **not
process isolation**: the shell and applications still share RAM and a stack.

## Trap frame and return policy

`src/irq.s` exchanges `sp` with `mscratch` on entry. The RV32IMA ISR frame is
160 bytes and remains 16-byte aligned. Relative to the frame's `sp`, `xN` is
at `12 + 4*N`; `x2` at offset 20 contains the **interrupted** stack pointer.
`mepc`, `mstatus`, and `mcause` snapshots are at offsets 140, 144, and 148.
The return address also has a copy at offset 156 for the Assembly stack macro.
The handler restores registers and the interrupted `sp` before `mret`.

The processor clears MIE on Machine Mode trap entry. Handlers keep it clear,
so additional interrupts are deferred. `mscratch=0` marks an active handler;
a synchronous nested trap restores the ISR stack and halts with a `nested
trap` panic. `TEST_NAME=nested` verified this by passing an invalid pointer to
the existing print syscall. This policy is suitable for the single-hart Phase
2 kernel; Phase 3 scheduling will require a richer per-task trap state.

Only handled User Mode and Machine Mode ECALLs advance `mepc` by four bytes.
Other synchronous faults halt. Panic output uses the UART driver directly,
without another ECALL, and reports a reason, `mcause`, `mepc`, `mtval`,
`mstatus`, `misa`, hart, stack pointer, and `task=none` (no task system exists).
The machine timer and UART external interrupt paths each have a real event
counter. `tests/test_context.s` waits for an actual timer tick and checks
`x16`–`x31`; `tests/test_ext_context.s` waits for an injected UART interrupt
and checks the same registers.

## CSR and syscall boundaries

`arch/riscv/csr.s` provides Machine Mode read wrappers for `mstatus`, `misa`,
`mtvec`, `mepc`, `mcause`, `mtval`, `mie`, `mip`, `mscratch`, and `mhartid`.
Writable control CSRs have explicit write/set/clear wrappers as appropriate.
The `mcycle` and `minstret` readers use a high/low/high retry loop on RV32.
The boot snapshot exercises the relevant read wrappers and both counters.
These routines are privileged and are not exposed as unrestricted user calls.

The existing syscall convention remains an OS-specific ABI: `a5` is the
service ID, `a0`–`a4` carry arguments, `a0` carries the main result, and `a5`
is the error code. The full RV32IMA trap frame preserves `a6`, `a7`, and all
other new registers around ECALL. The existing application loader, sleep, and
idle services still adjust `mepc` expecting the handler's ECALL increment;
the regression suite and disc run exercised them.

## Verified checks and limits

On Ubuntu WSL, `make test TOOL=riscv64-unknown-elf
CC=riscv64-unknown-elf-gcc` passed the primary suites, including context and
reflection tests. The legacy `virt` suite and the seven device-independent
SiFive suites also passed. A QEMU disc run exercised `hello-asm`, `hello-c`,
`date`, and `ls`. ELF inspection confirmed ELF32 RISC-V, entry point
`0x80000000`, RV32IMA/Zicsr/Zifencei attributes, and stack top `0x84000000`.
`TEST_NAME=fault`, `pmp`, and `nested` produced the expected panic diagnostics.

Phase 2 intentionally has no scheduler, independent task stacks, allocator,
Supervisor Mode, Sv32, VirtIO-GPU, or graphical desktop. The two Rust apps have
not been validated for the main `ilp32` profile. GDB was unavailable in the
tested WSL shell. See `docs/IMPLEMENTATION_STATUS.md` for exact results and the
next phase.
