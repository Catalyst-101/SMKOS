# SMKOS implementation status

## Desktop reboot

Startup clears the private NOLOAD region before device initialization. The GPU failure path skips MMIO when a timeout has reset the transport. Two menu reboots and a graphical Terminal reboot passed in `python3 -B tests/gui_apps_qmp.py`. Next check repeated resets during sustained device activity.

## 2026-12-23 Desktop fixes

`make run-gui` builds the archive by default. The [desktop guide](DESKTOP_GUIDE.md)
shows the guest windows. The GUI queues commands for the foreground shell,
recognizes executable files, refreshes the clock from the RTC and presents
the existing architecture models in revised views. `make -s test-gui`,
`make -s test TESTS=desktop`, both ELF inspections and the serial demo
regression passed. A full one-minute expiry and reset passed. The next task is to
exercise the remaining archive apps individually.

## 2026-12-23 CS-339 presentation

[Demo guide and change inventory](CS339_DEMO.md). The `make run-demo` target
boots the serial RV32IMA guest and builds its application archive. The live
scheduler reports saved and selected frames. The pipeline model now starts
with IF occupied. The PTY rehearsal (`python3 tests/demo_session.py`) passed
all 39 commands on a copy of the initialized disk and a fresh QEMU boot
read the note. The original disk checksum matched. Host scrollback depends
on terminal settings. The next check is a physical projector rehearsal at
120 columns with the presentation machine's scroll shortcuts.

## 2026-12-23 CLI update

The [CLI report](CLI_REPAIR_REPORT.md), [command inventory](CLI_COMMAND_REFERENCE.md)
and [test results](CLI_TEST_RESULTS.md) supersede earlier flat-storage and
shell coverage notes below. The final make test-all gate and both ELF inspections
passed. SFS2 supports directories and the primary launchers attach persistent
storage. All 66 built-in names received QEMU smoke coverage. The next validation
task is fault injection during metadata writes and GUI nested-path testing.


Updated 2026-12-04. Phases 1-9 are complete for their documented bounded
scope on the primary single-hart QEMU `virt` profile. Phase 10 has a separate
working advanced RV32 profile for Supervisor Mode, Sv32, and up to four harts.
Phase 11's regression, debugger-stub, ELF-inspection, stress, and release
workflow is complete within the bounded checks described below. A feature
inventory report has begun Phase 12 documentation; the broader final
documentation and presentation package remains unfinished.
The GUI repair work described below is uncommitted.

## Comprehensive quality audit checkpoint, 2026-12-04

The comprehensive audit has begun and is not complete. The working tree
was clean at entry. Baseline `make -s test-all` passed in the WSL native copy.
A new terminal restoration check then failed against the baseline.
The shared Assembly `video_switch_mode` now clears the full guest text
allocation, invalidates the cell cache, and resets ANSI attributes, scroll
region and cursor before clearing the terminal. Snake and Tetris now accept
Ctrl+C through their existing quit paths. Twenty alternating q/Ctrl+C
launch/exit cycles passed, without residual game glyphs after restoration.

After the repairs, `make -s test-all` passed the primary, legacy, block,
GPU/GUI, terminal applications, advanced 1/2/4-hart, release and debugger
gates. `make -s inspect` and `make -s inspect PROFILE=legacy` passed; native
`video_switch_mode` disassembly was inspected. No commit was made.

Audit details: [issue register](QUALITY_AUDIT.md),
[source inventory](SOURCE_AUDIT_INVENTORY.md), and
[acceptance checklist](SYSTEM_ACCEPTANCE_CHECKLIST.md). The exact next task
is to expand the inventory into every CLI subcommand and argument case and
execute that matrix before continuing the broader GUI/layout audit. Existing
regression passes do not establish exhaustive feature coverage.

## GUI repair checkpoint, 2026-12-03

The attached GUI redesign brief is in progress. The calculator's missing
mouse handler was repaired with individual keypad hit boxes and a native
signed fixed-point decimal engine, including percent, reciprocal and square.
Its original programmer parser remains available. The default is now the
requested light blue theme, with a dark
alternative, native icon drawings, distinct lowercase/punctuation glyphs,
and larger seven-segment calculator results. The System Monitor graph now
uses 12 actual scheduler CPU samples. The VirtIO input event ring has 128
entries and reports overflow instead of silently losing all evidence of it.

Window focus and geometry now align with drawing; maximize/restore, Alt+Tab,
Alt+F4 and a graceful four-window limit work. The editor now supports 511
editable bytes, multiline cursor/navigation, Delete, selection, guest
clipboard, one-step undo/redo, New, Open, Save and Save As, with clear file
size and name limits. File Manager displays sizes, distinguishes read-only
TAR from disk, and requires a second Delete click. Theme/accent settings are
saved to `gui.cfg` when writable disk storage is available; QMP verified a
fresh guest boot restored them. The GUI terminal now has local clear and
Ctrl+C input cancellation.
The Architecture Lab Performance action now responds at its visible button.

Commands in the WSL native test copy: `make test TESTS=calculator TEST_TIMEOUT=20`
passed 13 assertions; `make test-gui` passed Phase 7 GPU,
desktop QMP, calculator/editor QMP, Architecture Lab QMP and GUI stress;
`make test-all` passed the complete primary, legacy, block, GUI, terminal
apps, advanced, release and debugger-stub gates after an optimized-link
repair to the calculator divider. `make inspect` passed and `readelf -A`
confirmed 16-byte alignment and RV32IMA/Zicsr/Zifencei attributes. Genuine
QMP screenshots are in `docs/screenshots/`. See
[GUI test report](GUI_TEST_REPORT.md), [design system](GUI_DESIGN_SYSTEM.md),
and [functionality audit](GUI_FUNCTIONALITY_AUDIT.md).

The exact next task is to complete the remaining redesign brief: higher
resolution with relocated framebuffers and adaptive layout, richer widget
states and launcher, full programmer calculator controls, File Manager
rename/copy/move, improved terminal integration, and the larger Architecture
Lab navigation redesign. Keep the fixed 640x480 profile working throughout.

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

Phase 4 added a linker-defined physical map, a 128 KiB reusable protected
kernel heap, a 512-page physical allocator with 16 pages reserved for future
graphics, scrubbed owned task stack pages, stack guard and sampled usage,
PMP permissions selected with each task, and bounded `mem` shell inspection.
The kernel heap and other live task stacks fault on direct User Mode reads.
See [Phase 4 memory and protection](PHASE4_MEMORY.md) for allocator rules,
memory accounting, PMP layout, and remaining isolation limits.

Phase 5 extended UART IRQ buffering, PLIC source accounting, timer/RTC
inspection, RV32A atomic primitives and interrupt-safe locking, and a native
modern VirtIO MMIO split-queue block driver. Its `hw` shell command reports
device state, demonstrates a controlled atomic race, and checks a disposable
block image. See [Phase 5 hardware](PHASE5_HARDWARE.md) for the architecture,
manual command, test fixture rules, and supported limits.

Phase 6 adds a bounded User Mode ECALL ABI (110-130) with pointer validation
and counters, per-task message queues and file descriptors, read-only TAR
files, a small persistent VirtIO block filesystem, owned page allocation,
validated fixed-address ELF32 app spawning, and an editable native shell.
The original TAR foreground loader and inherited shell commands remain
available. `ipc-demo` exchanges real messages between two guest tasks;
`spawn-a.elf` and `spawn-b.elf` run as independent concurrent tasks. See
[Phase 6 system](PHASE6_SYSTEM.md) and [API](api.md).

Phase 7 adds a native VirtIO GPU 2D control queue, 640x480 B8G8R8X8 guest
framebuffers, a software renderer and embedded bitmap font, and
VirtIO keyboard/tablet input queues. The serial shell remains available with
or without those devices. The Phase 7 diagnostic `gui`/`gui watch` path is
superseded by the Phase 8 desktop when it is running. See
[Phase 7 graphics](PHASE7_GRAPHICS.md).

Phase 8 adds a graphical boot splash based on real device readiness, a native
desktop that starts automatically when a GPU is attached, a four-window
manager with mouse focus/move/minimize/restore/maximize/resize/close,
centralized light and dark palettes, reusable guest widgets, and managed Terminal, System
Monitor, File Manager, Calculator, Text Editor, Clock, and Settings views.
The desktop is one scheduled User Mode task; the serial shell remains a
separate live task. The graphical terminal calls the actual native shell
dispatcher for a safe subset of commands and mirrors its serial output into
the window. The terminal has eight-command Up/Down history and 32-line wheel
scrollback. The Architecture Lab starts in Phase 9. See
[Phase 8 desktop](PHASE8_DESKTOP.md).

Phase 9 adds the native `arch-lab` TAR app and an eighth GUI Architecture Lab
view. It implements RV32 instruction encoding/decoding, native ALU demos,
safe register/memory/counter snapshots, a bounded real interrupt/task-switch
trace with handler entry/acknowledgment/return timestamps, and educational
pipeline/cache/branch/multicycle-datapath/heap models. Build-time GNU
compiler disassembly is packaged into the guest app. Model values are labeled
as simulations; guest counters are labeled as QEMU measurements. See
[Phase 9 Architecture Lab](PHASE9_ARCHITECTURE_LAB.md).

Phase 10 adds an isolated native `advanced/` build profile. Hart 0 constructs
two-level Sv32 page tables and two distinct User address spaces. M-mode boot
sets PMP/delegation and per-hart trap stacks; S-mode handles User ECALLs,
expected page faults, delegated software interrupts, and a real `satp` switch
with `sfence.vma`. Separate User code/data/stack permissions are tested.
One-, two-, and four-hart builds distribute 16 jobs through RV32A atomics,
record per-hart scheduler state and accounting, and verify Machine and
Supervisor software interrupt acknowledgments. A guest page-walk display and
explicitly simulated TLB example explain translation without claiming QEMU
internal TLB measurements. The normal desktop and legacy profile remain
unchanged. See [Phase 10 advanced profile](PHASE10_ADVANCED.md).

Phase 11 adds separate CLI, GUI, legacy, disposable-block, advanced VM,
release-boot, and QEMU debugger-stub test targets, plus one combined target.
The new guest stress suite checks bounded task turnover, page exhaustion and
recovery, IPC queue saturation, and syscall accounting. GUI/QMP stress checks
disk file turnover, window opens and closes, rapid keyboard input, and a short
soak. An ELF inspector verifies native profile attributes and disassembly.
Release artifacts now have a separate build directory, and a native Assembly
`memmove` implements the standard freestanding ABI required by optimized C.
The original upstream `memcpy` implementation and attribution remain intact.
See [Phase 11 debugging and regression](PHASE11_DEBUGGING.md).

## Terminal game and shell verification on 2026-12-02

A reported `snake` launch from `make run-cli` faulted with `mcause=7` at
`memfill` while writing address zero. The old `run-cli` target built with
`OUTPUT_DEV=2` (serial only), so the game's `scr_init` received no text
framebuffer. `run-cli` now uses `OUTPUT_DEV=5`, the text-screen-over-serial
profile required by the inherited games. Snake and Tetris also check for a
missing framebuffer and return an explanatory message instead of faulting if
launched from a serial-only build, including the serial side of GUI mode.

`uptime`, `cpuinfo`, and `meminfo` now show readable summaries; detailed raw
values remain under `hw stats`, `csr`, and `mem stats`. `make test-terminal-apps`
booted both QEMU builds with the TAR archive, checked the summaries, observed
Snake and Tetris screen content, sent `q` to each, checked clean shutdown,
and checked the serial-only capability messages without a kernel panic.
`make test-all` then passed all CLI, legacy, block, GPU, GUI QMP, terminal-app,
advanced, release-boot, and debugger-stub targets. An initial combined run
found a premature screenshot assertion in the GUI stress test; it now waits
up to three seconds for the actual open/close frame and passed on rerun.
`make inspect` and `make inspect PROFILE=legacy` passed ELF/ISA/disassembly
checks; `readelf -h -A` on Snake showed ELF32 RISC-V, RV32IMA extensions, and
16-byte stack alignment. These changes are uncommitted.

## Phase 11 verification on 2026-12-02

Commands used the Linux-native WSL test copy with
`TOOL=riscv64-unknown-elf` and `CC=riscv64-unknown-elf-gcc`. All listed
changes are uncommitted.

- `make test-all`: passed end to end. The primary CLI run passed 24 suites and
  492 assertions; the legacy run passed nine suites and 140 assertions. The
  disposable block suite passed 13 assertions, and the GPU suite passed 13.
  Phase 8 and 9 QMP GUI runs passed. The Phase 11 GUI stress run passed eight
  disk create/remove cycles, 12 lab window open/close cycles, 80 rapid keys,
  and an eight-second desktop soak. The advanced QEMU 1-, 2-, and 4-hart
  runs, optimized ELF serial boot, and debugger-stub test also passed.
- `make test PROFILE=legacy TESTS=memmove`: nine additional RV32E
  assertions passed. `objdump -d --disassemble=memmove` on that test ELF
  showed native RV32 instructions, including both copy directions.
- `make inspect`, `make inspect PROFILE=legacy`, and the inspector on
  `advanced/build/phase10-h4.elf` and `build/rv32ima-release/virt.elf`:
  ELF32 RISC-V headers, architecture/ABI attributes, entry, sections,
  symbols, native disassembly, and no dynamic runtime checks passed.
- `make release`: optimized ELF and raw image built in the separate release
  directory. A first optimized link exposed an undefined `memmove`; the new
  native implementation fixed it, and the release boot passed afterward.
  The default raw image was 162,912 bytes and the release raw image was
  96,800 bytes, 40.6% smaller. No runtime speed improvement is claimed.
- `make test-debug`: QEMU halted at boot and its GDB remote stub returned
  RV32 registers, entry memory, and a breakpoint stop at `_start`.
  `gdb-multiarch` was unavailable in the verification WSL environment, so
  an interactive GDB session was not executed. `git diff --check` passed.

This Phase 11 work verifies bounded workloads and a short soak; it does not
prove indefinite uptime, exhaustive fault injection, or cycle-accurate speed.
The raw release `.bin` was built but only the release `.elf` was booted through
QEMU's `-kernel` path.

## Phase 10 verification on 2026-12-02

- `make phase10-test TOOL=riscv64-unknown-elf`: QEMU 1-, 2-, and 4-hart
  advanced builds all exited successfully after checking S-mode/Sv32 entry,
  two User address spaces, permission and invalid-mapping faults, controlled
  ECALL handling, per-hart jobs, and Machine/Supervisor IPIs.
- `make test TEST_TIMEOUT=12 TOOL=riscv64-unknown-elf
  CC=riscv64-unknown-elf-gcc`: 22 original primary suites, 470 assertions
  passed. `make test PROFILE=legacy TEST_TIMEOUT=12` passed nine suites and
  140 assertions.
- `python3 tests/desktop_qmp.py` and `python3 tests/architecture_qmp.py`: desktop
  and Architecture Lab boots and interactions passed.
- `make test TESTS=graphics_gpu GRAPHICS_DEVICES=1 TEST_TIMEOUT=20`: 13 guest
  GPU assertions passed.
- `readelf -h -A advanced/build/phase10-h4.elf`: ELF32 RISC-V, RV32IMA with
  Zicsr/Zifencei, and 16-byte stack alignment. `objdump -d` showed `mret`,
  `sret`, `satp`, `sfence.vma`, and `amoadd.w.aqrl`. `git diff --check`
  passed. All Phase 10 changes remain uncommitted.

## Phase 9 verification on 2026-12-02

All new work remains uncommitted. Commands used the WSL native test copy,
`TOOL=riscv64-unknown-elf`, and `CC=riscv64-unknown-elf-gcc`.

- `make test TEST_TIMEOUT=12`: 22 primary-profile suites, 423 assertions
  passed, including 65 Phase 9 model/trace assertions.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 140 assertions passed.
- `make test TESTS=graphics_gpu GRAPHICS_DEVICES=1 TEST_TIMEOUT=20`: 13 passed.
- `python3 tests/instruction_encoding.py`: 13 GNU assembler/objdump instructions
  checked against the reference encodings.
- `make -C apps disc` packaged `arch-lab` and generated the C compiler
  listing from an actual RV32 object. `python3 tests/architecture_qmp.py` booted
  QEMU with GPU/input/TAR, ran native lab commands for decoding, encoding,
  ALU, representation, datapath, pipeline, hazards, prediction, cache,
  allocation, synchronization, counters, trace, memory and compiler output,
  then opened and interacted with the GUI lab.

Phase 9 continuation on 2026-12-02 added bounded editable pipeline programs,
byte/halfword memory simulation with alignment checks, shared-memory
structural hazards, two-bit branch prediction integrated with speculative
fetch, GUI model registers and safe memory snapshots, Q16.16/IEEE-754 field
views, configurable cache policies/workloads, bounded performance calculators
and benchmark families, and a real switch-event timeline. The final
`make test TEST_TIMEOUT=12` passed 22 primary suites and 439 assertions,
including 81 Phase 9 assertions. The legacy suite passed 9 suites and 140
assertions; `graphics_gpu` passed 13. GNU encoding comparison verified 13
instructions. Both `desktop_qmp.py` and `architecture_qmp.py` passed after the
changes, including custom-program and safe-memory GUI interactions.

Phase 9 completion on 2026-12-02 added explicit five-phase single-instruction
datapath execution, simulated cache block bytes and a 1 KiB backing store,
interactive GUI branch/allocator/performance/datapath views, first-fit heap
split/coalesce simulation beside real page controls, grouped memory values,
frequency/period calculations, and actual IRQ entry/acknowledgment/return
counter snapshots. The final `make test TEST_TIMEOUT=12` passed 22 primary
suites, including 112 Phase 9 assertions (470 assertions total); the legacy
suite passed 9 suites and 140 assertions. `make -C apps disc`, both
`desktop_qmp.py` and `architecture_qmp.py`, and `instruction_encoding.py` passed; the
encoding check covered 13 GNU assembler references. `readelf -h -A` showed
ELF32 RISC-V, 16-byte stack alignment, and RV32IMA/Zicsr/Zifencei attributes;
`objdump -d --disassemble=handle_ext_irq` showed native `csrr`, PLIC
completion, Phase 9 note calls, and `mret`. The Phase 7 GPU regression suite
also passed 13 checks in the final completion pass. All work remains
uncommitted.

## Phase 8 verification on 2026-12-01

All Phase 8 changes are uncommitted. Commands used the WSL native test copy
with `TOOL=riscv64-unknown-elf` and `CC=riscv64-unknown-elf-gcc`.

- `make test TEST_TIMEOUT=12`: 21 primary-profile suites, 358 assertions
  passed, including 13 new Phase 8 service, capture, stats, and task-lifetime checks.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 140 assertions passed.
- `make test TESTS=graphics_gpu GRAPHICS_DEVICES=1 TEST_TIMEOUT=20`:
  13 assertions passed; `python3 tests/graphics_qmp.py` again confirmed native
  GPU pixels and guest keyboard, tablet, button, and wheel input.
- `make OUTPUT_DEV=2 build/rv32ima/virt-serial.elf` followed by
  `python3 tests/desktop_qmp.py` booted QEMU with GPU, keyboard, tablet, TAR,
  and a disposable VirtIO block image. QMP screenshots verified the 640x480
  desktop and palette pixels. Input moved a window, launched File Manager
  alongside other windows, created a disk file, executed `echo desktop` through
  the graphical terminal and native shell, verified command recall and wheel
  scrollback, launched two concurrent ELF tasks
  while the desktop stayed responsive, evaluated `2-1` in Calculator, switched
  to the light theme and blue accent, saved editor text to disk and read it from the serial
  shell, exercised minimize/restore/resize/close, and shut QEMU down from the
  power menu with exit status 0.
- `make run-cli OUTPUT_DEV=2` booted without a GPU; `gui` reported no device
  and `shutdown` exited cleanly. `make run-gui OUTPUT_DEV=2
  DRIVE=apps/disc.tar` opened WSLg GTK; `gui` reported the active desktop and
  `shutdown` exited cleanly.
- The production kernel compiled; `readelf -h -A` showed ELF32 RISC-V,
  RV32IMA/Zicsr/Zifencei and 16-byte stack alignment. `objdump -d` showed
  native `ecall`, `mret`, `fence.i`, and RV32A instructions.

## Phase 7 verification on 2026-12-01

All work remains uncommitted. Commands below used the WSL native test copy,
`TOOL=riscv64-unknown-elf`, and `CC=riscv64-unknown-elf-gcc`.

- `make test TEST_TIMEOUT=12`: 20 primary-profile suites, 345 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 140 assertions passed.
- `make test TESTS=graphics_gpu GRAPHICS_DEVICES=1 TEST_TIMEOUT=20`:
  13 assertions passed, including GPU queue completion, format, renderer,
  cursor, and zero reported GPU errors.
- `make TEST_NAME=graphics_input build/rv32ima/test_graphics_input.elf`, then
  `python3 tests/graphics_qmp.py`: QEMU screenshot was 640x480 with sampled
  guest text, line, title bar, and background RGB pixels matching the
  renderer; 11 guest assertions passed for key press/release, ASCII text,
  Shift, tablet X movement, button, and wheel input.
- With `GRAPHICS_DEVICES=1` and a disposable 1 MiB `BLOCK_IMAGE`,
  `TESTS=hardware_block`, `TESTS=system_services_fs`, then `TESTS=system_services_persist`
  passed 13, 26, and 12 assertions respectively. The block test now checks
  counter deltas because the Phase 6 mount legitimately reads the disk at boot.
- `make run-gui OUTPUT_DEV=2 DRIVE=apps/disc.tar` launched the WSLg GTK
  display; entering `gui` printed `640x480 B8G8R8X8; pixels presented`,
  then `shutdown` exited QEMU with status 0. `make run-cli` booted the same
  kernel without GPU devices; `gui` reported no VirtIO GPU and the serial
  shell stayed active through `shutdown`. `make run` with graphics devices
  attached also worked under `-nographic`.
- `readelf -h -A` and `objdump -d` on the final kernel confirmed ELF32
  RV32IMA/Zicsr/Zifencei, 16-byte stack alignment, native ECALL, `mret`,
  `fence.i`, and RV32A instructions.

## Phase 6 verification on 2026-12-01

Commands used `TOOL=riscv64-unknown-elf` and
`CC=riscv64-unknown-elf-gcc` in the WSL native test copy. All results below
were observed after the final source sync; no commit was made.

- `make test TEST_TIMEOUT=12`: 19 suites, 333 assertions passed, including
  34 Phase 6 syscall, validation, IPC and VFS assertions.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 140 assertions passed.
- `make -C apps disc`: native archive built with `ipc-demo`, `spawn-a.elf`,
  and `spawn-b.elf` alongside inherited and earlier SMKOS apps.
- `make test TESTS=system_services_spawn DRIVE=apps/disc.tar TEST_TIMEOUT=12`:
  18 assertions passed for two independent ELF tasks, priority and kill.
- `make test TESTS=system_services_fs BLOCK_IMAGE=build/rv32ima/phase6-disposable.img
  DRIVE=apps/disc.tar TEST_TIMEOUT=12`: 26 assertions passed using an
  isolated 1 MiB image. Immediately following, `TESTS=system_services_persist` with
  the same image passed 12 assertions across a fresh QEMU boot.
- `readelf -h -A build/rv32ima/virt.elf`: ELF32 RISC-V executable at
  `0x80000000`, 16-byte stack alignment, RV32IMA/Zicsr/Zifencei attributes.
  `objdump -d` showed native ECALL and `mret` paths; QEMU boots and runs
  exercised the guest code.
- Interactive QEMU runs: `ipc-demo` printed PASS; `spawn spawn-a.elf` and
  `spawn spawn-b.elf` ran concurrently in separate task slots and exited;
  `write note hello-phase-six` then `cat note` returned the written content;
  history, cursor editing, tab completion, diagnostics, `run hello-c`, and
  `archlab 2:3,0:1` worked. `reboot` displayed a second boot banner and
  `shutdown` exited QEMU with status 0.

## Verification on 2026-12-01

Phase 5 verification (the earlier Phase 4 evidence remains below):
Commands used `TOOL=riscv64-unknown-elf` and
`CC=riscv64-unknown-elf-gcc` in the WSL native copy.

- `make test TEST_TIMEOUT=12`: 18 suites, 299 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 140 assertions passed.
- `make test TESTS=hardware_block BLOCK_IMAGE=build/rv32ima/phase5-disposable.img
  TEST_TIMEOUT=12`: 13 assertions passed for a dedicated 1 MiB image.
- `readelf -h -A build/rv32ima/virt.elf`: ELF32 RISC-V, 16-byte stack
  alignment, RV32IMA/Zicsr/Zifencei attributes. `objdump -d` showed
  `amoadd.w.aqrl`, `lr.w.aq`, `sc.w.rl`, `amoswap.w`, and `fence`.
- QEMU boot with a dedicated 1 MiB modern VirtIO MMIO raw disk: `hw stats`
  detected 2048 sectors; `hw atomic` printed `unprotected=1 atomic=2`;
  `hw test` printed `block test PASS`; final stats showed one read, one write,
  two block IRQs, zero dropped UART bytes and zero block errors. The test
  runner deliberately terminated QEMU after the interactive commands.

All commands below used `TOOL=riscv64-unknown-elf`
`CC=riscv64-unknown-elf-gcc` in the WSL native copy:

- `make test TEST_TIMEOUT=12`: 17 suites, 266 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 121 assertions passed.
- `make test TESTS="memory scheduler_api" TICK_MS=32 TEST_TIMEOUT=12`:
  48 memory and 38 scheduler API assertions passed.
- `make -C apps disc`: all nine native Assembly/C apps built into the disc.
- `make release`: optimized stripped binary built.
- `readelf -h/-A` on the debug kernel: ELF32 RISC-V, entry `0x80000000`,
  16-byte stack alignment, RV32IMA/Zicsr/Zifencei attributes. `objdump -d`
  showed native PMP CSR and `mret` instructions. `.kernel_private` was
  `NOBITS` at `0x80200000`.
- Interactive QEMU boot with the disc: `sched-demo` printed `scheduler demo
  PASS`; `sched-demo cancel` followed by `hello-c` loaded the next app and
  printed its greeting; `sched-lab 2:3,0:1` reported SJF/SRTF/MLFQ results.
  The default four-job `sched-lab` workload reported SJF averages `3/5/3`
  and SRTF averages `2/4/0` for wait/turnaround/response, matching manual
  calculation. A first scripted input attempt started during a kernel rebuild
  and reached the shell incomplete; it passed after rebuilding before input.
  `sched stats`, `sched fcfs`, and `sched rr` were also exercised in QEMU.
- Phase 4 QEMU shell run: `mem map`, `mem stats`, `mem blocks`, `mem stack`,
  `mem endian`, denied private dump, `mem test` with zero failures,
  `sched-demo` PASS, canceled child stack cleanup, then `hello-c` greeting.
- Controlled `pmp_private`, `pmp_task`, and `pmp_shell` runs produced
  load-access faults (`mcause=5`) at `0x80200000`, `0x80811000`, and
  `0x83fff000` respectively. These intentionally panic and were stopped
  with a QEMU timeout.

The Phase 2 verification also included manual UART context, illegal
instruction, PMP fault, and nested trap checks, plus RV32E SiFive
device-independent tests. These were not rerun in this Phase 3 turn.

## Limits and exact next task

Tasks in the default M-mode profile still share the kernel image, task table,
app region, and unused RAM.
PMP protects the private heap and other live task stacks, but full kernel or
process isolation is not established. The heap, page pool, task slots, and
stacks are bounded. Supervisor Mode and Sv32 are available only in the
separate advanced profile, which does not run the desktop.
Scheduler statistics are timer samples; the lab is not cycle
accurate.

Phase 6 limits: the flat writable filesystem stores 16 files of at most
512 bytes each, with names under 20 bytes and no directories; each task has
four descriptors and a four-message queue. ELF spawning supports two fixed
load slots and validated ELF32 executables, without relocation or full
process address-space isolation. `disasm` reports instruction fields, not
complete mnemonics. Phase 7 graphics is a fixed 640x480 software-rendered
device path now used by the Phase 8 desktop. No GPU hotplug, resize handling, or
Unicode glyphs in the graphics font are implemented; the serial terminal
retains its existing text behavior. A single GPU scanout and two input
devices are supported on the primary QEMU profile.
Architectural counters reported under QEMU are not physical CPU timing.

Phase 8 limits: GUI applications are managed components of one desktop task,
not independent graphical processes. Four windows can be live at once; the
desktop occupies one of six worker task slots. The graphical terminal runs a
bounded command subset; the serial shell remains the full interface. File
Manager shows the TAR archive and flat disk as two root volumes; no directory
hierarchy exists. The graphics font is ASCII only; the editor now has
guest-only selection and clipboard, and theme/accent can persist to writable
disk. Dynamic display modes and full desktop-wide selection are not implemented.
The Phase 9 lab is bounded: its simulated pipeline accepts up to 12 words and
200 cycles, its heap simulation has 256 bytes, its cache backing store has
1 KiB, and its event trace retains 16 records. The GUI shows a fixed cache
geometry; the serial lab exposes configurable geometry. These bounds and the
QEMU measurement limits are detailed in
[Phase 9 Architecture Lab](PHASE9_ARCHITECTURE_LAB.md).

Phase 10's advanced profile is intentionally fixed: four harts maximum, two
static User spaces, 16 cooperative jobs, and no general S-mode ELF loader,
preemptive process scheduler, or desktop. These boundaries are detailed in
[Phase 10 advanced profile](PHASE10_ADVANCED.md).

The Phase 12 presentation package and the remaining GUI redesign work above
are unfinished; the feature inventory report exists.

## 2026-12-09 refinement checkpoint

The calculator keypad now derives button width and pointer hit boxes from the
window width. Its minimum height is 303 pixels so the bottom row remains in
the client area. A native QEMU mouse test resized the calculator to its
minimum and exercised the last column and bottom row. The 640x480 screenshot
is `docs/screenshots/calculator-minimum.png`. The unmodified baseline passed
`make -s test-all` in an isolated WSL copy. Clear Entry now removes a unary
negative operand and the old answer. The final `make -s test-all` passed after
both fixes, as did `make -s inspect` for primary and legacy ELF files. Next:
complete the CLI command
and subcommand argument matrix, then extend minimum-size GUI control testing
to the other apps.
