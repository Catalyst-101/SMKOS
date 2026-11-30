# SMKOS implementation status

Updated 2026-11-30. This file records verified work in the current checkout. The
repository still contains the original upstream RV32E kernel; Phase 2 is in
progress and Phases 3–12 have not started.

## Phase 1 foundation

- Upstream commit before changes: `b3d93caa2fc142f87e28acd1c5f2b82af8a82df9`.
- The upstream `virt` kernel built and its nine automated suites passed (121
  assertions). Its Assembly/C applications built; four were exercised in QEMU.
- `AGENTS.md` was added with development rules. This checkout still lacks the
  Phase 1 analysis, roadmap, and coverage documents described in the brief.
  Do not treat those as completed.
- WSL provides `riscv64-unknown-elf-gcc` and QEMU, while the upstream Makefile
  defaults to `riscv64-none-elf` and `riscv64-none-elf-cc`. The commands below
  override both variables. Rust, bindgen, and GDB were unavailable in the
  tested shell, so the full Rust application disc and GDB flow remain unverified.

## Phase 2: in progress

Files changed: `Makefile`, `src/main.s`, `src/irq.s`, `tests/test_irq.s`.
File added: `kernel/boot.c`.
Foundation files added: `AGENTS.md`, `docs/IMPLEMENTATION_STATUS.md`.

- `main` now calls a freestanding C boot check using the existing RV32E ABI. It
  verifies 16-byte stack alignment, zero-initialized BSS, and initialized data
  before starting the shell. QEMU printed `SMKOS: C kernel boot check passed`.
- The machine timer comparison routine now reads `mtime` using a stable
  high/low/high RV32 snapshot. An external interrupt with claim ID zero no
  longer pops an absent saved ID or writes a completion for it.
- The IRQ test no longer invokes privileged timer initialization from User Mode;
  `platform_start` already performs that initialization in Machine Mode.
- The modified kernel built as an ELF32 RISC-V executable with RVE and
  `rv32e_m_zicsr` attributes. Disassembly confirmed native instructions in
  `kernel_boot_check`. QEMU booted the shell, and `platform` and `print tested`
  returned the expected output. The nine automated `virt` suites passed again
  (121 assertions). The default stripped binary also built. With a disc of
  the seven Assembly/C applications, `hello-asm`, `hello-c`, and `ls` ran in
  QEMU on the modified kernel.

The main profile is **not yet RV32IMA/ilp32**. Full 32-register trap frames,
user stack preservation, syscall ABI review, application rebuilding, and memory
map changes remain required. The existing trap handler advances `mepc` after
every exception; this requires a careful fix because application loading,
sleep, and idle currently depend on that behavior. No multitasking, allocator,
VirtIO graphics, or GUI is implemented by this milestone.

## Reproduce the current checks in WSL

Run from a Linux-native copy of this working tree (the Windows checkout has
CRLF line endings). The exact compiler prefix may differ in another shell.

```sh
make build/virt.elf TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc OUTPUT_DEV=2
make test TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
riscv64-unknown-elf-readelf -h build/virt.elf
riscv64-unknown-elf-readelf -A build/virt.elf
riscv64-unknown-elf-objdump -d build/virt.elf
```

## Next implementation task

Complete the Phase 2 RV32IMA migration as one coherent change: define a separate
profile, expand and test trap frames for all 32 registers and the original user
stack pointer, update syscall and illegal-instruction register indexing, rebuild
applications for `ilp32`, and verify exception return behavior in QEMU. Keep
the current RV32E profile working until that profile passes its regression suite.
