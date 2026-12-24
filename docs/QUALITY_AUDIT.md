# SMKOS quality audit

## Desktop reboot

Before the fix, warm reboot faulted in the GPU MMIO read at address 0x70. Afterward, three in-process resets restored input, the saved test file and archive execution. A separate two-reset check used a copy of the current image and verified the original byte-for-byte. `make test TESTS="desktop hardware virtio_graphics memory"`, `make test-shell`, `make test-terminal-apps` and both profile inspections passed.

## 2026-12-23 Desktop fixes

After the GUI suite, the stopwatch and countdown switched from scheduler
ticks to RTC seconds. A separate QMP test confirmed full expiry at about
60.2 host seconds and a successful reset. The application checks passed
again with this timer source.

The previous clock check observed a redraw on a button press. The new
`tests/gui_apps_qmp.py` compares four independent clock text regions over
time and verifies both paused values remain stable. It also checks pipeline
and cache regions, the graphical shell, file selection and archive launch.
The final `make -s test-gui` passed including the GUI stress suite. Primary
and legacy `make -s inspect` passed. Test images are disposable. The
[desktop guide](DESKTOP_GUIDE.md) records the terminal capture limits,
the shared shell, unsupported applications and QEMU screenshots.

## 2026-12-23 Presentation audit

The [demo report](CS339_DEMO.md) includes baseline and corrected output.
`python3 tests/demo_session.py` passed from the WSL checkout. The PTY
changed from 120 to 80 and back to 120 columns. All command rows fit
within 80 columns, prompts were line-separated, ANSI modes and input
editing worked, and the note survived a fresh QEMU process on a private copy.
The physical Windows Terminal window and its scroll key bindings were
outside this test. `make -s inspect` and `make -s PROFILE=legacy inspect`
passed in the isolated WSL build. `make -s test TESTS=architecture_lab`
passed 114 checks. `make -s test-terminal-apps` passed long-output checks
and 20 game exits and cancellations. The scheduler ring contains 16 records,
so a sample can omit early switches. Full-run counters are separate.

The final `make -s test-all` run exited 0 in the isolated WSL checkout.
Coverage included shell, primary and legacy tests, block I/O, GUI and
desktop stress, terminal apps, advanced 1/2/4-hart profiles, release boot
and GDB stub. No original disk image was mounted in this suite.

## 2026-12-23 CLI update

The [CLI report](CLI_REPAIR_REPORT.md), [command inventory](CLI_COMMAND_REFERENCE.md)
and [test results](CLI_TEST_RESULTS.md) supersede earlier flat-storage and
shell coverage notes below. The final make test-all gate and both ELF inspections
passed. SFS2 supports directories and the primary launchers attach persistent
storage. All 66 built-in names received QEMU smoke coverage. The next validation
task is fault injection during metadata writes and GUI nested-path testing.


Audit checkpoint: 2026-12-04. Scope: the comprehensive system audit brief.
This audit is in progress. Passing existing suites does not establish that
every shell argument, game mechanic, or GUI control has been exercised.

## Baseline

The Windows working tree was clean at inspection. The baseline WSL native
test copy passed `make -s test-all`, including primary and legacy kernels,
GPU/GUI, disk, terminal apps, advanced 1/2/4-hart, release and debugger stub.
The old terminal-app test checked game launch and shutdown, not restoration.
Adding a restoration assertion failed against that baseline after Snake exit.

## Issue register

| ID | Component / severity | Reproduction and actual behavior | Expected behavior | Root cause / fix | Status and evidence |
|---|---|---|---|---|---|
| QA-001 | Text video / High | CLI, Snake, q, shell; width changes left terminal state and cached cells without a complete reset | Clean synchronized shell surface | `src/drivers/video_terminal.s:video_switch_mode` changed dimensions/glyphs while retaining the cache. Clearing only the narrow active surface leaves the hidden half of guest memory intact. Clear the full allocation, invalidate the entire cache, reset ANSI attributes/scroll region/cursor, clear host surface | Repaired and verified: 20 alternating game exits in `tests/terminal_apps_qemu.py`; new assertion failed on baseline |
| QA-002 | Games / Medium | Ctrl+C was ignored by both game input loops | Controlled exit to shell | Snake and Tetris switch statements lacked ASCII ETX; added case 3 to their existing quit paths | Repaired and verified: alternating q/ETX exit test |
| QA-003 | README / Low | README said desktop was future work | Describe implemented native desktop | Stale early-phase overview; replaced with current desktop link | Repaired; documentation inspection |
| QA-004 | Calculator layout / Medium | Resize calculator to minimum width: fixed 412-pixel keypad extended beyond the 280-pixel window, and the 210-pixel minimum height hid the last rows | Every visible key stays reachable at minimum size | Drawing and input now share `window_layout.h` geometry; calculator minimum height is 303 pixels | Repaired; `tests/gui_rework_qmp.py` clicked the fourth column and bottom row in QEMU; inspected `screenshots/calculator-minimum.png` |
| QA-005 | Calculator Clear Entry / Medium | Clear Entry on `-5` left `-`, and clearing a calculated operand retained its old result | Remove the current signed operand and stale result | Include a unary minus in the cleared operand and reset the displayed result | Repaired; QEMU mouse regression clears `-5`, starts a new calculation, and clears its answer |

The lifecycle repair preserves upstream Assembly and attribution. The width
transition policy is a clean shell surface rather than preserving prior text.
Serial-only builds have no text surface and skip the framebuffer reset block.
The initial repair link exposed that missing conditional; it was corrected
before runtime testing.

## Remaining work in execution order

1. Finish repository-wide source review and expand the inventory to all
   subcommands, arguments, syscalls, GUI controls and shortcuts. The generated
   source inventory is a discovery record, not runtime evidence.
2. Execute every CLI command's valid, invalid and boundary input cases on
   disposable fixtures; review parsers and terminal editing/long output.
3. Extend shared CLI formatting and validate all native app resource cleanup.
4. Verify game mechanics beyond launch/exit, including collision, score,
   restart and pause; validate legacy game runtime separately.
5. Audit every GUI control at minimum/restored/maximized sizes; repair layout
   clipping and geometry mismatches. Higher resolution is unsupported today.
6. Complete filesystem persistence/full-storage and cross-mode matrices,
   Architecture Lab independent mathematical checks, resource comparisons,
   screenshot review and long stress runs.
7. Update acceptance and final QA reports only from actual results.

See [acceptance checklist](SYSTEM_ACCEPTANCE_CHECKLIST.md) for current coverage.

## 2026-12-09 refinement checkpoint

The current working tree contained user modifications before this checkpoint;
they were preserved. An isolated WSL copy passed the unmodified
`make -s test-all TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc`
baseline. The calculator resize bug above was then repaired in the Windows
source and copied into that WSL test tree. The new QMP interaction passed,
including a click in the last column that would miss the old fixed hit box.
The resulting ELF is ELF32 RISC-V and disassembles to RISC-V instructions.
The final modified `make -s test-all` passed after both calculator fixes, and
`make -s inspect` passed for primary and legacy ELF files. No compiler
warnings were emitted in the final test log. Other minimum-size GUI controls,
the complete CLI argument matrix, and game mechanics remain pending.
