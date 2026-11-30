# SMKOS implementation status

Updated 2026-11-30. This file records verified work in the current checkout. The
repository now defaults to RV32IMA/`ilp32` on QEMU `virt`; RV32E/`ilp32e`
remains as `PROFILE=legacy`. Phase 2 is in progress and Phases 3–12 have not
started.

## Phase 1 foundation

- Upstream commit before changes: `b3d93caa2fc142f87e28acd1c5f2b82af8a82df9`.
- Current base commit for this milestone: `d6f32c0` (`changes made`).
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

## RV32IMA migration milestone

The current main profile builds for `rv32ima_zicsr_zifencei` with ABI `ilp32`
and QEMU `virt`; `PROFILE=legacy` retains the original RV32E/`ilp32e` path.
Output directories are separate. The RV32IMA trap frame saves x0–x31, the
interrupted stack pointer, and snapshots of `mepc`, `mstatus`, and `mcause`.
The x16–x31 and stack-pointer preservation test passes after an ECALL. The
service ID remains in `a5` as an OS-specific convention in both profiles.

The RV32IMA exception path now advances `mepc` only for handled ECALLs. An
illegal-instruction test halted with a UART panic line including `mcause=0x2`,
`mepc`, and `mtval=0xffffffff`. Strict fault handling exposed pre-existing
UART pointer mistakes, an uninitialized framebuffer pointer in tests, and an
invalid User Mode CSR write in the IRQ test; these were corrected.

Verification in Ubuntu WSL: the main ELF is ELF32 RISC-V with RV32I, M, A,
Zicsr, and Zifencei attributes and 16-byte stack alignment. All ten main
automated suites passed (123 assertions); all nine legacy suites passed (121
assertions). Seven Assembly/C applications built for `ilp32` and were packaged
in `apps/disc.tar`; QEMU ran `hello-asm`, `hello-c`, `date`, and `ls` from it.
The default stripped kernel binary also built. The Rust apps were not included
in the RV32IMA disc because their target and runtime have not been validated.
The seven device-independent suites also passed on the legacy `sifive_u` and
`sifive_e` machines. Those platforms have no RTC driver, so their full default
suite is not expected to pass the RTC-dependent cases.

Remaining Phase 2 work includes configurable 64 MB RAM and PMP review,
testing timer and external interrupt register preservation, explicit nested
trap policy, stronger panic context, and migration of the experimental
`src/reflection.s` register helpers beyond x15. No multitasking, allocator,
VirtIO graphics, or GUI is implemented yet.

## Reproduce the current checks in WSL

Run from a Linux-native copy of this working tree (the Windows checkout has
CRLF line endings). The exact compiler prefix may differ in another shell.

```sh
make build/rv32ima/virt.elf TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc OUTPUT_DEV=2
make test TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
make test PROFILE=legacy TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
cd apps && make disc TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
cd ..
riscv64-unknown-elf-readelf -h build/rv32ima/virt.elf
riscv64-unknown-elf-readelf -A build/rv32ima/virt.elf
riscv64-unknown-elf-objdump -d build/rv32ima/virt.elf
```

## Next implementation task

Extend the RV32IMA trap tests to timer and external interrupts, then make the
`virt` RAM size configurable (target 64 MB) and align the linker, QEMU, PMP,
stack, and application regions. Run both profiles' suites and the application
disc after each change. Keep the Rust apps and experimental reflection helpers
listed as limitations until independently validated.
