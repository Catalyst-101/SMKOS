# Quality assurance checkpoint — audit unfinished

## 2026-12-23 CLI update

The [CLI report](CLI_REPAIR_REPORT.md), [command inventory](CLI_COMMAND_REFERENCE.md)
and [test results](CLI_TEST_RESULTS.md) supersede earlier flat-storage and
shell coverage notes below. The final make test-all gate and both ELF inspections
passed. SFS2 supports directories and the primary launchers attach persistent
storage. All 66 built-in names received QEMU smoke coverage. The next validation
task is fault injection during metadata writes and GUI nested-path testing.


2026-12-04. The current repository passes the complete existing regression
gate, including the new game lifecycle regression. This is an interim
checkpoint, not certification that all requested acceptance items passed.

The confirmed functional repair is terminal restoration across full-screen
game character-width changes. The renderer had reused a cell cache despite
changed column geometry and left the hidden portion of the guest surface
uncleared. The shared Assembly transition now clears guest storage and
invalidates the cache, then resets the terminal state. Both games also
recognize Ctrl+C as a normal exit request. Twenty alternating exits and
cancellations passed. README's obsolete statement that the desktop was
future work was corrected.

Baseline and final `make -s test-all` both passed. The added restoration check
failed before repair and passed afterward. Primary and legacy ELF inspection
passed, and the modified Assembly disassembly contains native RV32
instructions. Initial repair linking failed in the serial-only profile
because `screen` is absent there; the reset block is now conditional on the
text framebuffer configuration. No failed test was suppressed.

Existing GUI, calculator/editor, settings-persistence, lab and stress checks
passed in the final run. No new GUI screenshots or universal resize coverage
are claimed in this checkpoint. The known fixed resolution remains 640x480.

For remaining tasks and exact next action, see
[quality audit](QUALITY_AUDIT.md) and
[acceptance checklist](SYSTEM_ACCEPTANCE_CHECKLIST.md). Run instructions are
in [desktop documentation](PHASE8_DESKTOP.md) and the root README. Use WSL:

```sh
make -C apps disc
make run-cli DRIVE=apps/disc.tar
make run-gui DRIVE=apps/disc.tar
make test-all
make inspect
make inspect PROFILE=legacy
make release
make phase10-test
```

For writable tests create a fresh disposable image with
`truncate -s 1M /tmp/smkos-qa.img`, attach
`BLOCK_IMAGE=/tmp/smkos-qa.img` to `make run-gui`, and use `format YES` only
inside that disposable guest fixture. Debugger checks use `make test-debug`;
interactive `make debug` requires a separate compatible debugger client.

## 2026-12-09 refinement addendum

The calculator had two newly confirmed issues. At minimum window width its
fixed keypad extended beyond the client area, with mouse hit boxes at the old
positions; the short minimum height also hid the bottom rows. Drawing and
input now use shared width calculations, and the calculator requires 303
pixels of height. Clear Entry now removes a unary minus with its operand and
clears a stale answer. The QEMU mouse test resizes the window, clicks the
fourth column and bottom row, clears `-5`, calculates again, then clears the
displayed answer. It passed on the native guest. The actual QEMU capture
[`calculator-minimum.png`](screenshots/calculator-minimum.png) was inspected.

The unmodified baseline and the final modified
`make -s test-all TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc`
both exited 0 in an isolated WSL copy. `make -s inspect` passed for primary
RV32IMA and legacy RV32E. The final log contained no compiler warnings.
There is no measured performance improvement in this checkpoint. CLI command
coverage, the full GUI control matrix, game mechanics, persistence limits and
long resource stress remain incomplete; see the
[refinement tracker](FINAL_REFINEMENT_TRACKER.md).
