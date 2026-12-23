# SMKOS development instructions

SMKOS is a native RV32 educational operating system based on
[ddrcode/riscv-os](https://github.com/ddrcode/riscv-os). Preserve `LICENSE`,
copyright notices, and clear upstream attribution. Identify original work
separately from inherited functionality.

## Architecture and code

- Keep the guest kernel and applications native RISC-V. All Assembly must use
  RISC-V instructions. Do not implement guest features with host-side scripts
  or a browser interface.
- The main profile is RV32IMA with Zicsr and Zifencei, `ilp32`, on QEMU
  `virt`. `PROFILE=legacy` retains RV32E and `ilp32e`. Keep both profiles
  working while extending memory protection and applications.
- Preserve useful upstream Assembly. Use Assembly for boot, CSR operations,
  trap entry and exit, context switching, atomic primitives, and privilege
  transitions. Use freestanding C for algorithms and complex subsystems.
- Follow the applicable RISC-V calling convention, including stack alignment
  and callee-saved registers. Do not depend on a host C runtime in guest code.
- Treat MMIO, physical addresses, PMP regions, and interrupt state as
  platform-specific. Keep hardware assumptions in platform code or the HAL.
- Check bounds, alignment, overflow, and privilege before accessing memory.
  Kernel faults must not be hidden by advancing a faulting `mepc` blindly.
- The GUI must render through the guest VirtIO GPU and share the kernel with
  the serial terminal. Distinguish measured architecture state from
  educational simulations; do not present QEMU as a cycle-accurate processor.

## GUI development

- Keep palette values in `kernel/desktop_render.c`. Light mode is the default.
  Draw icons and widgets in the RISC-V guest; host QMP scripts only test them.
- Keep each pointer hit box aligned with its drawn control. Route events to
  the topmost visible window, and preserve focus when a window is minimized,
  closed, restored, or maximized.
- Every visible action must work or explicitly explain why it is unavailable.
  Use actual kernel telemetry for charts. Label Architecture Lab models as
  simulations and keep live counters separate.
- Check the 640x480 framebuffer bounds and the physical gap between front
  and back buffers before increasing display resolution. Record actual QEMU
  screenshots and exercise mouse and keyboard paths after GUI changes.

## Workflow

- Read current source and `docs/IMPLEMENTATION_STATUS.md` before implementing
  a phase. Complete prerequisites in order, with working kernel checkpoints.
- Use clear names consistent with nearby code; explain CSR, trap-frame, MMIO,
  and memory-ordering decisions in comments.
- After code changes, compile, inspect ELF attributes and RISC-V disassembly,
  run the relevant automated tests, and boot in QEMU when behavior changes.
  Never suppress failed tests or claim unexecuted checks passed.
- Update the status document with actual commands, results, limitations, and
  the exact next task. Update architecture and coverage documentation as
  features become real. Do not add placeholder modules or fake screenshots.
- Preserve user changes and Git history. Never push to the upstream repository.
  Do not commit unless the user authorizes it for the current work.
- Text-mode changes must clear the complete guest text surface and invalidate
  the serial renderer cache. Verify full-screen app exit and Ctrl+C using
  `make test-terminal-apps`; keep unsupported capabilities explicit.
- Record audit evidence and pending coverage in `docs/QUALITY_AUDIT.md` and
  `docs/SYSTEM_ACCEPTANCE_CHECKLIST.md`. Compilation alone is not a pass.
