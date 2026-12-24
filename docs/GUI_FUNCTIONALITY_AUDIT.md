# GUI functionality audit

## 2026-12-23 Desktop fixes

The [desktop guide](DESKTOP_GUIDE.md) supersedes the older terminal, file,
clock and lab notes below. The desktop forwards eligible commands to the
serialized foreground loader. Input supports 127 characters, scrollback
192 rows and capture 8,191 bytes per command. Files pages through up to
32 items per source. It checks app flags and ELF magic before offering
an action. The clock previously compared a stale tick count with itself.
The loop now samples the scheduler independently. Title controls draw
their own geometry inside the 18-pixel buttons. Lab models remain unchanged.

Updated 2026-12-03. This audit compares the attached GUI redesign brief with
the source and QEMU behavior. The underlying kernel, serial shell, and
Architecture Lab were retained.

| Area | Verified behavior and repair | Remaining limit |
|---|---|---|
| Input | VirtIO tablet absolute coordinates reach the cursor; the event ring grew from 32 to 128 entries and reports drops in `P7_INFO`. Mouse calculator keys have individual hit boxes. | Under extreme bursts a full ring still drops events; the desktop reports overflow. |
| Window manager | Topmost pointer routing, focus, drag, resize, minimize/restore, maximize, close, Alt+Tab, Alt+F4, and Escape are implemented. Geometry is clamped in state before drawing. A fifth app reports the four-window limit. | No double-click desktop shortcuts or right-click context menu. |
| Theme and font | Light blue default and requested dark palette, guest-drawn icons, punctuation, and distinct lowercase glyphs. Settings changes theme/accent and saves `gui.cfg` on mounted writable storage. | 640x480 and 5x7 text remain small; no font-size or resolution switch. |
| Calculator | Signed thousandth fixed-point decimal arithmetic, decimal point, sign toggle, percent, reciprocal, square, equals, clear, clear entry, backspace, mouse keypad, overflow and zero-divisor messages. Existing unsigned 32-bit programmer expressions remain available. | No parentheses, repeated equals, complete base/word-size programmer UI, or calculator history. |
| Editor | 511-byte multiline buffer, mouse cursor placement, arrows/Home/End/Delete/Backspace/Tab, Shift selection, Ctrl+A/C/X/V/Z/Y, Ctrl+N/O/S/Shift+S, Open and Save As dialogs, file-name validation, save/reopen through SFS1. | Undo/redo is one step; no host clipboard, multi-document tabs, syntax highlighting, or complete file picker. Opening a dirty document is blocked with an explanation. |
| File Manager | TAR/disk tabs, actual file sizes, selection/preview, create/open/delete, read-only explanations, and second-click delete confirmation. | Flat volumes only; no rename/copy/move/properties GUI. The serial shell offers more file commands. |
| Monitor | Actual scheduler, task, memory, interrupt and block telemetry. Graph uses recorded CPU samples. | No sorting or task controls; scheduler CPU usage is sampled, not processor-cycle measurement. |
| Terminal | Actual shell dispatcher for a bounded command set, history and scrollback, local clear and Ctrl+C input cancel, concurrent with serial shell. | Does not run the full serial command set or interactive TAR apps inside its pane. |
| Clock and Settings | RTC time, uptime, independent stopwatch and countdown controls with real remaining-time progress; theme/accent/scheduler controls; appearance persisted and restored from disk in QEMU. | No wallpaper or input preferences. |
| Architecture Lab | Existing guest models, live snapshots and trace remain; GUI pipeline, cache, code, registers, memory, branch, allocation, performance and datapath views passed QMP tests. The Performance button hit box now matches its drawn position. | The requested broad module/navigation redesign is outstanding. Simulated models remain explicitly educational. |

## Root causes found

The old calculator drew four long rows as buttons but had no calculator branch
in `click_window`, so mouse clicks could not operate it. Its parser accepted
only unsigned integers, making negative and decimal examples fail. Its tabs
always drew Programmer as selected. The monitor chart synthesized values from
switch count instead of recording CPU samples. The window renderer changed
out-of-bounds geometry locally while the input handler retained the original
coordinates, producing mismatched hit boxes. The bitmap font omitted common
operators, so expressions could appear blank. The editor stopped at 254
characters and rendered its entire buffer as one small wrapped text call.

The repairs are in `kernel/desktop_apps.c`, `kernel/desktop_render.c`,
`kernel/calculator.c`, `kernel/framebuffer.c`, and `kernel/virtio_graphics.c`. All guest
behavior remains native RISC-V; Python scripts only drive QEMU and inspect
actual guest pixels.
