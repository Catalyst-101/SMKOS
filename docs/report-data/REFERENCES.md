# References and attribution record

## Provenance

**Suggested acknowledgment.** SMKOS extends David de Rosier's [riscv-os](https://github.com/ddrcode/riscv-os), distributed under the MIT License, copyright (c) 2024 David de Rosier. The project retained boot, assembly, device, library and application infrastructure and developed a larger RV32IMA teaching environment on that base. Preserve the [license and permission notice](../../LICENSE) when distributing source or substantial portions.

The inspected Git remote is [Catalyst-101/SMKOS](https://github.com/Catalyst-101/SMKOS). The working tree contained local changes. The public remote alone cannot reproduce this audit. The upstream comparison uses [the historical baseline README](https://github.com/ddrcode/riscv-os/blob/ab51a942275792bcac3a84ff0035d97c1822ccbb/README.md) and `git show ab51a94:README.md`. The upstream default branch can change.

| Area | Already described in the baseline | Evidence of development in SMKOS |
|---|---|---|
| ISA and boot | 32-bit assembly OS, minimal E/M/Zicsr profile, 4 MiB and one core | Main I/M/A profile with Zicsr and Zifencei, 64 MiB virt, C initialization checks and legacy profile |
| Privilege and interrupts | U programs, M services, PMP, ECALL, interrupt and exception handlers | Complete worker frames, scheduler dispatch, changing stack permissions and event trace |
| I/O | UART, RTC, PLIC, HAL and keyboard input | Block queue, GPU, tablet and keyboard transport, new diagnostics |
| Programs and storage | One foreground program, read-only TAR, external C/assembly/Rust support | Scheduled tasks, fixed-slot ELF workers, messaging, SFS2 write support |
| Interface | Terminal text framebuffer, shell, math, string and time libraries | Extended shell, managed graphical desktop, architecture exercises and automated GUI checks |
| Experiments | Baseline describes single-program operation | Separate paged multi-hart implementation under `advanced/` |

The distinction concerns features of two trees. It does not assign authorship of each line. Use `git diff ab51a94 -- src/irq.s` to illustrate a modified inherited file and `git log --follow -- kernel/scheduler.c` for a developed subsystem.

## Technical reference list

1. David de Rosier. [riscv-os, source and README](https://github.com/ddrcode/riscv-os). Use for upstream feature scope together with the historical version above.
2. RISC-V International. [Unprivileged ISA](https://docs.riscv.org/reference/isa/unpriv/rv32.html) and [ISA specification library](https://docs.riscv.org/reference/isa/). Use the RV32I, M, A, Zicsr and Zifencei chapters for instruction formats, arithmetic, synchronization and instruction fetch.
3. RISC-V International. [Machine-level ISA](https://docs.riscv.org/reference/isa/priv/machine.html) and [Supervisor-level ISA](https://docs.riscv.org/reference/isa/priv/supervisor.html). Use for traps, CSRs, PMP, satp and Sv32.
4. RISC-V International. [RISC-V ELF psABI](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/). Use for integer registers, stack alignment and ELF conventions. The local a5 service convention is defined by SMKOS.
5. QEMU Project. [RISC-V system emulator](https://www.qemu.org/docs/master/system/target-riscv.html) and [virt generic platform](https://www.qemu.org/docs/master/system/riscv/virt.html). Use for board capabilities. Actual guest options come from the local Makefiles.
6. OASIS. [Virtual I/O Device specification, version 1.2](https://docs.oasis-open.org/virtio/virtio/v1.2/virtio-v1.2.html). Relevant sections cover split queues, MMIO, block, GPU and input. The project implements a subset.
7. David A. Patterson and John L. Hennessy. *Computer Organization and Design RISC-V Edition. The Hardware/Software Interface*. Morgan Kaufmann, 2017. Use for performance, instructions, arithmetic, processor design and memory hierarchy. Confirm the assigned edition before adding page numbers.
8. QEMU Project. [QEMU Monitor Protocol](https://www.qemu.org/docs/master/interop/qmp-spec.html) and [GDB usage](https://www.qemu.org/docs/master/system/gdb.html). Use for the distinction between external test control and guest behavior.

## Local primary materials

* Saad Muhammad Khan and Muhammad Kaif Bin Abubakr, *Mini RISC-V Operating System*, CS-339 proposal, Fall 2026, pages 1-2. Local file `../../CA_Project_Proposal_Saad_Kaif_SecC.pdf` from the repository root.
* CS-339 course slides in `../../../Slides/` and local lab covers under `../../../Labs/`. See [course evidence](COURSE_CORRELATION.md) for limits.
* [Build](../../Makefile), [board](../../platforms/virt.mk), [linker](../../platforms/virt-rv32ima.ld), [test sources](../../tests/) and [executed results](TESTING_AND_RESULTS.md) establish implementation details.
* [Demo guide](../CS339_DEMO.md), [scheduler notes](../PHASE3_SCHEDULER.md), [memory notes](../PHASE4_MEMORY.md), [hardware notes](../PHASE5_HARDWARE.md), [system services](../PHASE6_SYSTEM.md), [graphics](../PHASE7_GRAPHICS.md), [desktop](../DESKTOP_GUIDE.md), [lab](../PHASE9_ARCHITECTURE_LAB.md), [advanced](../PHASE10_ADVANCED.md) and [debugging](../PHASE11_DEBUGGING.md) provide historical context. Older phase documents describe intermediate systems. Prefer current source and measured output for final numbers.
