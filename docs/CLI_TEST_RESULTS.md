# CLI regression evidence, 2026-12-23

Ubuntu WSL, QEMU virt, native RV32IMA and legacy RV32E. The source tree was
copied to Linux without build products. No existing user disk was used.

|Check|Result|Scope|
|---|---|---|
|make test-all|PASS, exit 0|36 guest test summaries, 671 assertions passed, zero failed. Integration checks counted separately.|
|make inspect and make inspect PROFILE=legacy|PASS|ELF32, ISA, ABI, symbols, native disassembly and static runtime checks|
|make test-shell|PASS|66 distinct registered command names sent over UART, including reboot and shutdown. Includes expected device errors.|
|Disk integration|PASS|Create, touch without truncation, copy, move, read nested files, change directory, remove, persist updates across three QEMU launches, fill all 16 slots, reject overflow, format confirmation and cancellation|
|Compatibility|PASS|Known SFS1 contents read back. SFS1 and invalid-signature image bytes compared equal after rejected writes.|
|Text CLI|PASS|Reconstructed visible text for insertion, Backspace, Delete and draft recall. Twenty alternating Snake and Tetris exits via q or Ctrl+C.|
|Interactive launcher|PASS|Two make run-cli boots with DRIVE and a fresh BLOCK_IMAGE override. Second boot read guest-ok from docs/note and echoed restored after Snake.|
|GUI|PASS|VirtIO GPU/input, shell echo/history, file creation, editor save/reopen, monitor, settings persistence, lab, eight file cycles and twelve window lifecycles|
|Advanced and release|PASS|1, 2 and 4 harts, Sv32, release startup and debugger stub|
|Additional UART probes|Completed|45 cases including missing arguments, malformed numbers, Home/End, recalled drafts, all benchmark workloads and further encoder inputs|

No final gate failure or externally blocked suite. Smoke tests check return to
the prompt. Only commands with explicit output assertions establish the named
semantics. The full cross-product of invalid inputs, hardware I/O faults,
every GUI path interaction and every app control remains unverified. No
claim of crash consistency or physical performance measurement is made.

During development a serial-only mode change faulted, a larger desktop
snapshot tripped the task stack guard, and an old df output check failed.
The fix retained the original df diagnostic alongside the readable summary.
The final run used the existing assertions plus added tests. Intermediate
test harness issues included sampling a redrawn prompt, interleaved worker
output and a Delete test positioned one character too far right.

Run from the repository root in WSL with make test-shell, make test-terminal-apps,
make test-all, make inspect and make inspect PROFILE=legacy. See
[repair report](CLI_REPAIR_REPORT.md) for actual guest excerpts.
