# Final refinement tracker

## 2026-12-23 CLI update

The [CLI report](CLI_REPAIR_REPORT.md), [command inventory](CLI_COMMAND_REFERENCE.md)
and [test results](CLI_TEST_RESULTS.md) supersede earlier flat-storage and
shell coverage notes below. The final make test-all gate and both ELF inspections
passed. SFS2 supports directories and the primary launchers attach persistent
storage. All 66 built-in names received QEMU smoke coverage. The next validation
task is fault injection during metadata writes and GUI nested-path testing.


Checkpoint: 2026-12-09. This is an execution record for the comprehensive
SMKOS refinement request. A pass applies only to the named evidence, not to
all controls or inputs in that component.

| Area | Current state | Evidence / next work |
|---|---|---|
| Repository and build baseline | Verified bounded baseline | Existing `make -s test-all` passed on an isolated WSL copy; source inventory and acceptance checklist identify gaps |
| Native RISC-V identity | Verified for tested kernel | `readelf -h` reports ELF32 RISC-V; `objdump -d` shows RISC-V boot and CSR instructions |
| CLI commands and formatting | Incomplete audit | Build argument matrix for every command/subcommand, run valid and invalid cases, inspect actual output |
| Terminal and games | Lifecycle repaired; mechanics pending | 20 alternating Snake/Tetris exits and Ctrl+C restoration checks passed; movement, collision, scoring and pause need dedicated runtime checks |
| Calculator resize and Clear Entry | Repaired and QEMU verified | Shared geometry in `headers/window_layout.h`; minimum-size QMP clicks reach last column and bottom row; signed Clear Entry and stale result checks passed; screenshot inspected |
| Other GUI apps and global visual design | Pending | Audit every control at restored, minimum and maximized sizes; compare screenshots to supplied design reference |
| Architecture Lab | Existing bounded tests pass | Add independent mathematical oracles for each simulation and check GUI labels/units |
| Kernel and storage | Existing bounded tests pass | Extend persistence, full-volume, cleanup and long-run resource checks |
| Full modified regression gate | Passed | `make -s test-all` exited 0 in the isolated WSL test tree after both calculator fixes; primary and legacy `make -s inspect` passed |

The desktop remains a 640x480 native VirtIO GPU display. The supplied design
image is a visual reference; it is not a screenshot of a running SMKOS build.
No resolution change or complete visual redesign is claimed in this checkpoint.
