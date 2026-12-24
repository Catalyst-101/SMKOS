# SMKOS | Proposal audit

**CS-339 Computer Architecture, SEECS, NUST, Fall 2026, Section C**  
Saad Muhammad Khan (503774) and Muhammad Kaif Bin Abubakr (502578)

The proposal in `../../CA_Project_Proposal_Saad_Kaif_SecC.pdf` (relative to the repository root) asks how C programs, registers, traps and devices cooperate in a running RISC-V system. Its primary deliverable was a teaching kernel. The current working tree extends David de Rosier's MIT-licensed riscv-os. It demonstrates preemption of native RV32 tasks under QEMU and adds a separate set of instructional CPU models. The neighboring mini-riscv-os lessons are outside this audit.

| Proposal item | Assessment | Evidence and scope |
|---|---|---|
| Boot, UART | Implemented, inherited and extended | `src/startup.s`, `src/drivers/uart_ns16550a.s`, C boot checks and buffered input. Serial prompt reached. |
| Context switch and multitasking | Implemented | `src/irq.s` saves state, `kernel/scheduler.c` selects and copies frames. Six workers finished on one hart. |
| Timer preemption | Implemented | Machine timer cause 7, 16 ms nominal interval, default round robin. Some selectable policies are cooperative. |
| Spinlocks | Implemented | `arch/riscv/atomic.s` protects the block queue. Controlled lost update reproduced. Primary test exercises interleaving on one hart. |
| PLIC external interrupts | Implemented on inherited driver | Claim and complete with observable UART and block counts. |
| Simple VirtIO driver | Exceeded | Block, display and input on virt. QEMU integration tested. |
| Kernel and task allocation | Implemented with limits | Aligned heap, owned page runs and worker stacks. Fixed regions and bounded task count. |
| Controlled service interface | Implemented, extended upstream | ECALL dispatch with scheduler, memory, device, IPC and filesystem services. |
| Time and task information | Implemented | `timer`, `date`, `ps`, `sched stats`, `stackinfo`. |
| One table for state, ticks and memory | Partial | Scheduling fields and current stack/allocator measurements are split. No comprehensive per-process memory footprint. |
| User programs and keyboard | Implemented | TAR applications, ELF workers, serial shell, graphical keyboard and pointer. |
| Optional UI | Implemented | GPU framebuffer, drawing primitives, managed windows, clock, monitor, calculator and more. |
| Optional S-mode and Sv39 | Changed and separate | S-mode and Sv32 tested in `advanced/`. Sv39 was not implemented. Main OS uses M/U and PMP. |
| Compiler and pipeline discussion | Expanded | Embedded disassembly plus executable datapath, pipeline, branch and cache models. No hardware processor design is claimed. |

Additional work includes writable SFS2 beside the original archive, messaging, scheduler policies, trap tracing, a graphical shell bridge, warm-reset handling, QMP automation and GDB-stub checks. The project remains a bounded educational environment. See [attribution](REFERENCES.md) and [experimental evidence](TESTING_AND_RESULTS.md).
