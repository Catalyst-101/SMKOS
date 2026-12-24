# System architecture and execution

Windows holds the working tree. Ubuntu under WSL supplies Make, Python, cross tools and QEMU. In this audit Ubuntu 26.04.1 ran GCC 14.2.0 (`riscv64-unknown-elf-gcc` targeting 32 bits) and QEMU 10.2.1. The Nix environment is an alternative build path. The guest uses its own bare-metal services.

```mermaid
flowchart TD
  W[Windows checkout] --> L[Ubuntu under WSL]
  L --> C[C compiler and RISC-V assembler]
  C --> K[Link with virt-rv32ima.ld]
  K --> E[ELF32 kernel]
  C --> A[App binaries and ELFs in disc.tar]
  L --> Q[QEMU virt]
  E --> Q
  A --> F[Read-only flash]
  Q --> M[RV32 hart 0 in M-mode]
  M --> B[Boot, PMP, traps, drivers]
  B -->|mret| U[U-mode main and shell]
  U --> D[Desktop task if GPU present]
  U --> P[Foreground program or spawned task]
  D -->|ECALL| T[M-mode trap dispatcher]
  P -->|ECALL| T
  U -->|ECALL| T
  I[CLINT and PLIC] --> T
  T --> S[Scheduler and services]
  S -->|restore frame and mret| U
  S --> F
  S --> V[VirtIO disk, graphics, input and serial drivers]
```

The return arrow represents the selected user context, which may be a worker. `Makefile`, `platforms/virt.mk` and `platforms/virt-rv32ima.ld` define the build and placement. GCC emits freestanding RV32IMA code with Zicsr and Zifencei and the ILP32 ABI. Assembly and C objects link into a static ELF with code, data and entry information. QEMU loads the kernel with `-bios none` on `virt`, 64 MiB RAM, one hart, PMP enabled. The virt reset stub hands control to the ELF entry. The tool prefix describes a cross toolchain capable of RV32. `make inspect` verifies the linked product. The legacy RV32EM configuration with 4 MiB is a compatibility path.

## From reset to prompt

1. `src/startup.s::_start` checks `mhartid`, parks others, sets gp from the linker symbol, sp to RAM top and s0 from sp. Startup explicitly clears BSS and the NOLOAD private range. It does not promise every general register starts at zero.
2. `platform_start` takes the board path including interrupt setup. `src/irq.s` sets vectored mtvec and enables interrupt sources. `src/system.s::sysinit` installs PMP and configures output. The text framebuffer is conditional. `src/platforms/virt.s` calls `irq_init`, `plic_init`, `buff_init` and `ns16550a_init` and binds standard streams to the UART.
3. Still in M-mode, `memory_init`, `phase5_init`, `phase6_init`, `phase7_init` and `phase8_boot_splash` establish allocator, block transport, IPC/filesystem, optional GPU/input and splash. `csr_capture_boot` preserves privileged evidence.
4. Startup sets mepc to main, clears MPP and executes mret. `src/main.s` calls `kernel_boot_check` with sp. The C checks cover stack alignment, BSS zeroing, an initialized data sentinel and, on the primary profile, ISA bits, hart and interrupt configuration and counter snapshots. Failed checks print a failure and loop. On success `scheduler_start` initializes scheduling, `phase8_autostart` can launch the desktop, then `shell_init` starts the interactive shell. A filename under kernel/ alone cannot establish execution privilege.
5. Timer and external traps can interrupt user work. Synchronous requests use ECALL. [Privilege flow](RISCV_IMPLEMENTATION.md) and [memory layout](MEMORY_AND_INTERRUPTS.md) give the detailed paths.

## Launch paths in the repository root

Use a disposable checkout and disk for experiments. Build the archive with `make -C apps disc` before directly attaching it.

| Command | Interface | When to use |
|---|---|---|
| `make run-demo` | Serial, OUTPUT_DEV=2 | Resizable presentation console and six-worker demo |
| `make run-cli DRIVE=apps/disc.tar` | Terminal text grid, OUTPUT_DEV=5 | Screen-based applications such as Snake and Tetris |
| `make run-gui` | QEMU graphics plus serial | GPU and input devices, managed desktop, requires graphical host support |
| `make test-vm` | Independent advanced test ELF family | S-mode, paging and inter-hart experiments |

## Advanced boundary

`advanced/supervisor_boot.S` sets up PMP and exception delegation in M-mode, sets MPP=S and returns to supervisor code. Sv32 selects a physical root via satp, with `sfence.vma` on changes. Upper-level entries map supervisor RAM and devices. Lower-level user entries give RX code, read-only data and writable stack. Two mappings let virtual 0x40001000 refer to physical 0x80401000 or 0x80c01000 with distinct sentinel words 0x1111 and 0x2222. User ECALL and fault probes exercise supervisor traps. CLINT software interrupts and supervisor notification exercise interprocessor signaling. `tests/supervisor_qemu.py` checks 1, 2 and 4 harts. These boots establish a separate experiment. The desktop, SFS2 and main scheduler were never demonstrated under those page tables.
