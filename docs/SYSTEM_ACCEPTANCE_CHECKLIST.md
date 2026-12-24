# System acceptance checklist

## Desktop reboot

- [x] Two menu reboots and one GUI Terminal reboot in one QEMU process. Verified desktop pixels, keyboard, pointer, disk persistence and an archive program after each reset.

## 2026-12-23 Desktop fixes

- [x] `make -s test-gui` passed with native desktop, file, clock and lab coverage.
- [x] `make -s test TESTS=desktop` passed all 13 guest checks.
- [x] `python3 -B tests/gui_apps_qmp.py` passed from the WSL checkout.
- [x] `python3 -B tests/demo_session.py` passed and the user disk checksum matched.
- [x] Observed the one-minute countdown to zero and reset in QEMU.
- [ ] Exercise every archive application individually. See [verified examples](DESKTOP_GUIDE.md).

## 2026-12-23 CS-339 presentation checks

- [x] `python3 tests/demo_session.py` verified the [demo sequence](CS339_DEMO.md),
  resize events, prompt boundaries, themes, arithmetic and second-boot persistence.
- [x] `make -s test-terminal-apps` exercised guest grid scrolling through
  registers, compiler excerpts and the ALU, then game exits and Ctrl+C.
- [x] `make -s inspect` and `make -s PROFILE=legacy inspect` passed.
- [x] `make -s test-all` completed successfully on the final source.
- [ ] Check the projector font and host scroll shortcuts in Windows Terminal.
  The automated test uses a Linux PTY.

## 2026-12-23 CLI update

The [CLI report](CLI_REPAIR_REPORT.md), [command inventory](CLI_COMMAND_REFERENCE.md)
and [test results](CLI_TEST_RESULTS.md) supersede earlier flat-storage and
shell coverage notes below. The final make test-all gate and both ELF inspections
passed. SFS2 supports directories and the primary launchers attach persistent
storage. All 66 built-in names received QEMU smoke coverage. The next validation
task is fault injection during metadata writes and GUI nested-path testing.


2026-12-04 checkpoint. PASS refers to the bounded named check only. BLOCKED
below means pending audit work; it does not claim an external impediment.

| Item | Status | Evidence / exact remaining task |
|---|---|---|
| Baseline primary/debug CLI build and boot | PASS | `make test-all` CLI suites |
| Baseline GUI build/boot | PASS | GPU and QMP suites |
| Baseline legacy build/runtime | PASS | Nine legacy suites |
| Baseline advanced profile | PASS | 1/2/4-hart QEMU tests |
| Baseline release and debugger | PASS | Release ELF boot, GDB remote stub |
| Every CLI command and subcommand tested | BLOCKED | Generate matrix of arguments and execute each; existing suites cover subsets |
| History, special keys, long terminal output | BLOCKED | Review and extend dedicated shell/terminal runtime tests |
| Consistent formatting for all commands | BLOCKED | Review actual output and introduce shared formatting where needed |
| Snake/Tetris launch and normal/cancel exit | PASS | 20 alternating q/Ctrl+C lifecycles on primary CLI |
| No game glyphs on restored surface | PASS | Regression checks ANSI reset and post-clear rendered bytes |
| All game mechanics and all native apps | BLOCKED | Exercise movement, scoring, collision/restart and other apps individually |
| Fullscreen terminal state restoration | PASS | Width transition clears guest allocation, invalidates renderer and resets terminal |
| All resource counts stable after app exit | BLOCKED | Compare allocations/descriptors/tasks before and after |
| GUI coordinates/windows/calculator/editor | PASS | Existing desktop and rework QMP bounded tests |
| Every GUI control at every window size | BLOCKED | Calculator minimum-size fourth column and bottom row passed QEMU on 2026-12-09; complete remaining per-control matrix |
| Multiple display resolutions | NOT-APPLICABLE | Only 640x480 supported; audit adaptive client layout separately |
| Live monitor data, settings persistence, Clock | PASS | Existing QMP operations and fresh boot appearance test |
| Architecture Lab modules | PASS | Existing model suites and GUI module tests; independent exhaustive oracle checks pending |
| Context switching/scheduling/interrupts/memory/syscalls | PASS | Existing bounded primary suites |
| Disk and CLI/GUI integration | PASS | Block, editor, File Manager and background task QMP checks |
| Full storage persistence/error matrix | BLOCKED | Run dedicated persistent fixture and boundary/full-volume tests |
| Stress | PASS | Existing task/page/IPC and short GUI soak suites; longer resource audit pending |

The full audit is unfinished. The exact next action is to expand the source
inventory into a per-command/subcommand argument matrix and exercise it.
