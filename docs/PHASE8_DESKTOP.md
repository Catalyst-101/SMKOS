# Phase 8: native graphical desktop

SMKOS extends [ddrcode/riscv-os](https://github.com/ddrcode/riscv-os).
The upstream serial shell and app archive are preserved. The desktop,
window manager, widgets, graphical app components, and capture bridge are
original SMKOS work. They execute in the RISC-V guest on the same kernel
used by terminal mode.

## Architecture

On a QEMU `virt` boot with the VirtIO GPU attached, the kernel draws a short
boot splash. It reports the initialized kernel, GPU, keyboard, and pointer
states actually observed; it does not invent progress. After the scheduler
starts, task 0 continues the serial shell and one User Mode worker task
starts the graphical desktop. GUI applications are **managed components of
that desktop task**, not independent graphical processes. Other native ELF
tasks can execute concurrently; the desktop sleeps between input polls and
periodic status refreshes.

The desktop worker owns window geometry, focus, z-order, app data, and input
routing. The window manager supports opening, moving, focusing, minimizing,
restoring, maximizing, resizing, and closing up to four windows. The worker passes a
bounded `P8DesktopState` to the kernel through ECALL 136. The kernel checks
the entire source range, copies and terminates text fields, clips content to
window bounds, renders into the Phase 7 back buffer, and presents it through
the guest VirtIO GPU. Rendering and privileged power requests are authorized
only for the registered desktop task. Its authority is cleared on task exit
so a reused task ID cannot inherit it.

The palette is centralized in `kernel/desktop_render.c`, with light (default) and dark
variants and selectable accent colors. The dock marks open applications.
Reusable guest widgets include buttons, labels, text fields and
areas, checkboxes, radio choices, sliders, progress bars, tabs, menus,
scroll panels, tables, dialogs, status dots, and a simple chart. Input comes
from the Phase 7 VirtIO keyboard and tablet queues. The desktop maintains a
software cursor and routes keyboard input to the focused window.

## Applications

| App | Guest behavior |
|---|---|
| Terminal | Runs a bounded subset of the actual `exec_cmd` shell dispatcher. A guarded mirror of its print syscalls copies output to the GUI terminal while serial output remains available. Up/Down recall eight commands; the wheel scrolls through 32 retained lines. |
| System Monitor | Reads real scheduler task states/ticks, CPU timer samples, context switches, uptime, heap use, interrupts, and block-device presence. Its chart uses recorded CPU samples. |
| File Manager | Browses read-only TAR and writable disk volumes; previews names/sizes, creates, opens, and confirms deletion where permitted. |
| Calculator | Mouse keypad and signed thousandth fixed-point `+ - * /` with negatives, decimals, percent, clear, and overflow checks. Programmer view retains unsigned 32-bit decimal/hex `& | ^ ~` and shifts. |
| Text Editor | 511-byte multiline buffer, cursor/navigation, guest selection/clipboard, one-step undo/redo, Open/Save/Save As through Phase 6 VFS on writable disk. |
| Clock | RTC-derived UTC time of day, scheduler uptime, independent stopwatch and countdown controls with remaining-time progress. |
| Settings | Changes dark/light theme, accent color, and safe scheduler policies; saves appearance in `gui.cfg` when disk is writable. |

The Architecture Lab now opens from the A dock icon. The native serial-shell
`archlab` application and its remaining scope are in
[Phase 9 Architecture Lab](PHASE9_ARCHITECTURE_LAB.md). The existing
`sched-lab` command remains separately available.

The GUI terminal accepts `help`, `date`, `uptime`, `ps`, `tasks`, `cpuinfo`,
`meminfo`, `interrupts`, `devices`, `diskinfo`, `syscalls`, `ls`, `cat`,
`echo`, `about`, `version`, `pwd`, `df`, `history`, `benchmark`, `hw stats`,
`mem stats`, `mem map`, `sched stats`, and `scheduler` commands. Use the
serial shell for the full command set and foreground TAR apps.
Command capture is limited to 512 bytes; the terminal shows up to six lines at
a time and retains the latest 32. Click its window before typing or scrolling.

## Run manually

From WSL with the RISC-V toolchain and QEMU:

```sh
make -C apps disc TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
make run-gui OUTPUT_DEV=2 DRIVE=apps/disc.tar \
  TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
```

The desktop opens automatically. Focus the QEMU window and click the left
app dock or the `SMKOS` launcher. Drag a window by its title, use the top
right controls to minimize, maximize or close it, and drag its bottom right corner to
resize. Click the `P` menu in the top panel for reboot/shutdown. The serial
shell stays in the launching terminal; `gui` reports that the desktop is
active. To test writable apps, attach a **disposable** block image with
`BLOCK_IMAGE=...` and initialize it once with `format YES` in the serial
shell. Use `shutdown` in the serial shell or the desktop power menu to exit.

`make run-cli` boots the same kernel without graphics devices and retains
the serial shell. In that mode `gui` reports that no VirtIO GPU is present.

## Verification and limits

The main profile passed 21 QEMU suites with 358 assertions; legacy passed
9 suites with 140 assertions. Build `build/rv32ima/virt-serial.elf` with
`OUTPUT_DEV=2`, then run `python3 tests/desktop_qmp.py` to verify actual desktop
pixels and mouse-driven window operations, native shell output in the GUI,
two concurrent ELF tasks, Calculator, theme switching, File Manager disk
creation, Text Editor persistence, and power-menu shutdown. The Phase 7
GPU and input tests also passed after this integration. Exact commands and
results are in [implementation status](IMPLEMENTATION_STATUS.md).

The display is fixed at 640x480. GUI text is ASCII-only. File Manager lists files by root-relative path, showing the end of long names.
Use the CLI to manage directories. The editor accepts root-relative paths. The desktop uses one of six worker slots and supports four
windows. GUI terminal command capture is bounded to 512 bytes per command.
The editor has a guest-only clipboard and appearance settings can persist to
disk. Resizable QEMU scanout, full programmer controls, and a desktop-wide
clipboard are not implemented. See [GUI audit](GUI_FUNCTIONALITY_AUDIT.md).
QEMU is not a cycle-accurate processor model.
