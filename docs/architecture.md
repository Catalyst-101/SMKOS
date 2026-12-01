# Architecture

SMKOS is a 32-bit RISC-V operating system based on ddrcode/riscv-os. It
retains upstream Assembly and adds freestanding C subsystems. One foreground
program is loaded at a time; on the main profile it can create native tasks.
The kernel now has physical allocators and a scheduler, but no MMU or full
process isolation.

SMKOS now defaults to an RV32IMA + Zicsr + Zifencei `ilp32` build on QEMU
`virt`. `PROFILE=legacy` retains the upstream RV32E/`ilp32e` build. The two
profiles have separate build directories. The main profile implements
multitasking and physical memory management; virtual memory is future work.

## Boot sequence

1. `src/startup.s` (`_start`): sets `gp` and `sp`, parks all harts except hart 0,
   clears `.bss` on the main profile
2. `platform_start` (`src/platforms/<machine>.s`): initializes interrupts and the
   PLIC, configures the drivers, registers devices, fills the system config
3. `sysinit` (`src/system.s`): sets up PMP and the output devices
4. `memory_init` initializes the PMP-protected kernel heap and page owners
   in Machine Mode; `csr_capture_boot` records privileged CPU state
5. `mret` drops to User Mode into `main`, which runs the freestanding C boot
   check, starts the main profile's scheduler, and starts the shell

## Memory layout (virt)

| Address       | Content                                             |
|---------------|-----------------------------------------------------|
| `0x0010_1000` | Goldfish RTC                                        |
| `0x0C00_0000` | PLIC                                                |
| `0x1000_0000` | UART0 (NS16550A)                                    |
| `0x2200_0000` | FLASH1 - the disc image (TAR)                       |
| `0x8000_0000` | RAM start; linker-defined kernel sections         |
| `0x8010_0000` | program area, 256 KB (`PROGRAM_RAM` in `headers/config.s`) |
| `0x8020_0000` | PMP-protected private kernel region, 256 KiB       |
| `0x8080_0000` | 2 MiB physical page pool; first 64 KiB reserved    |
| `0x8400_0000` | Main profile RAM end; stack grows down from here    |

The legacy `virt` stack starts at `0x8040_0000`. The shell and programs it
loads share the top-of-RAM 4 KiB stack. Worker and idle tasks receive owned
4 KiB pages from the page pool; the scheduler releases them on exit.
Interrupt handlers use a separate 4 KiB stack. The timer validates the
interrupted task stack before switching. See [Phase 4 memory](PHASE4_MEMORY.md).

## Privilege modes and memory protection

- **Machine Mode** - trap handlers, system functions, drivers
- **User Mode** - the shell and the programs
- **PMP** - the main profile denies its private kernel heap and other live
  task stacks to User Mode, allows the rest of RAM, and leaves MMIO and flash
  unmatched and Machine-only. PMP stack permissions change on context
  switches. Much of the kernel image and task table remain shared, so this
  does not provide full process isolation. Supervisor Mode is not used.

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
