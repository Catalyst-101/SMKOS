# Architecture

RISC-V OS is a minimalistic operating system for 32-bit RISC-V, mostly written in
assembly with a freestanding C boot check. It resembles C64's Kernal: a single program runs at a time, on top of
a small set of system services. There is no scheduler, no MMU and no dynamic
memory (yet - see [#101](https://github.com/ddrcode/riscv-os/issues/101)).

SMKOS now defaults to an RV32IMA + Zicsr + Zifencei `ilp32` build on QEMU
`virt`. `PROFILE=legacy` retains the upstream RV32E/`ilp32e` build. The two
profiles have separate build directories. This migration does not introduce
multitasking or virtual memory.

## Boot sequence

1. `src/startup.s` (`_start`): sets `gp` and `sp`, parks all harts except hart 0,
   clears `.bss` on the main profile
2. `platform_start` (`src/platforms/<machine>.s`): initializes interrupts and the
   PLIC, configures the drivers, registers devices, fills the system config
3. `sysinit` (`src/system.s`): sets up PMP and the output devices
4. `csr_capture_boot` records privileged CPU state for the C boot check
5. `mret` drops to User Mode into `main`, which runs the freestanding C boot
   check, starts the main profile's scheduler, and starts the shell

## Memory layout (virt)

| Address       | Content                                             |
|---------------|-----------------------------------------------------|
| `0x0010_1000` | Goldfish RTC                                        |
| `0x0C00_0000` | PLIC                                                |
| `0x1000_0000` | UART0 (NS16550A)                                    |
| `0x2200_0000` | FLASH1 - the disc image (TAR)                       |
| `0x8000_0000` | RAM start; kernel code and data (~24 KB)            |
| `0x8010_0000` | program area, 256 KB (`PROGRAM_RAM` in `headers/config.s`) |
| `0x8400_0000` | Main profile RAM end; stack grows down from here    |

The legacy `virt` stack starts at `0x8040_0000`. The shell and programs it
loads share the top-of-RAM 4 KiB stack. Phase 3 task slots use separate static
4 KiB stacks. Interrupt handlers use another 4 KiB stack. The timer validates
the interrupted task stack before switching.

## Privilege modes and memory protection

- **Machine Mode** - trap handlers, system functions, drivers
- **User Mode** - the shell and the programs
- **PMP** - RAM is readable/writable/executable for User Mode; everything outside
  RAM (devices, flash) is machine-only, so hardware is reachable only through
  system calls. Supervisor mode is not used
  ([#42](https://github.com/ddrcode/riscv-os/issues/42)).

## Interrupts and exceptions (`src/irq.s`)

- vectored `mtvec`; handled interrupts: machine timer (16 ms tick), machine
  external (PLIC) and machine software
- external interrupts are routed through a per-platform `external_irq_vector`
- exceptions go through `exceptions_vector`: `ecall` from User Mode is the system
  call entry; illegal M-extension instructions (div, rem, ...) are emulated in
  software when the hardware lacks the extension (`HAS_EXTENSION_M=0`)
- in the RV32IMA profile, trap entry saves x0–x31, the interrupted stack
  pointer, and snapshots of `mepc`, `mstatus`, and `mcause` on the ISR stack.
  Only handled ECALLs advance `mepc`; other exceptions halt with UART
  diagnostics. Nested synchronous traps halt with a specific panic; interrupts
  remain disabled while a handler runs.
- the timer tick also drives the terminal repaint (with `OUTPUT_DEV=5`)
- on the main profile, the timer can switch between independent User Mode
  task stacks; see [Phase 3 scheduler](PHASE3_SCHEDULER.md). It does not
  preempt Machine Mode kernel code as a schedulable task.

## System calls

`ecall` with the function id in `a5`, arguments in `a0`-`a4`, result in `a0` and
the error code in `a5`. The complete reference is in [api.md](api.md).

## Hardware abstraction layer

A driver is a structure: base address plus function pointers, registered in the
device manager under a well-known id (`DEV_UART_0`, `DEV_RTC_0`, ...). The system
configuration (`cfg_get`/`cfg_set`) stores pointers to the standard input/output
devices, the platform name and the screen settings. Details in
[api.md](api.md#device-manager-and-hal).

## File system

A read-only TAR archive ("TarFS") mapped at `FLASH1_BASE`; a file id is the
offset of the file's tar header. `run` copies a program to `PROGRAM_RAM` and
executes it in User Mode; `exit` returns to the shell.

## Video pipeline

Programs print into a text framebuffer (one byte per character cell). With
`OUTPUT_DEV=5` the video driver compares the framebuffer with its previous state
on every timer tick and sends only the changed cells to the terminal as escape
codes. A 256-entry screen-code table maps cell values to Unicode glyphs; the wide
mode (40x25) renders every cell as a double-width glyph.

## Platforms

|            | virt      | sifive_u  | sifive_e                  |
|------------|-----------|-----------|---------------------------|
| RAM        | 64 MiB main, 4 MiB legacy | 4 MB | 16 KB (code runs from flash) |
| Screen     | 80x25     | 40x25     | 40x25                     |
| UART       | NS16550A  | SiFive x2 | SiFive x2                 |
| RTC        | Goldfish  | -         | -                         |
| Disc       | pflash    | loader    | -                         |

Per-machine code and configuration: `src/platforms/<machine>.s`,
`headers/platforms/config-<machine>.s`, `platforms/<machine>.ld` and
`platforms/<machine>.mk`.
