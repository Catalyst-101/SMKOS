# CS-339 evidence map

**Evidence boundary.** The local Computer Architecture course folder contains lectures, labs and the proposal. No authoritative Fall 2026 Section C outline with all three CLO statements was located. Lecture numbers below refer to the available slides. The student lab covers explicitly associate PLO5-CLO3 with Modern Tool Usage. This supports the third theme only. The first two groupings and their numbering are proposed for review. Do not quote them as official outcomes.

| Course topic and local evidence | SMKOS feature | Implementation | Demonstration | Learning outcome evidenced |
|---|---|---|---|---|
| Processor design, Lec 2 | Native instruction execution | QEMU virt plus ELF entry in `src/startup.s` | `make inspect`, `platform` | Explain the processor/software interface |
| Performance, Lec 4 | Model ratios and live counters | `p9_pipeline_step`, `arch/riscv/csr.s` | `archlab calc cpi 200 400`, `csr` | Distinguish modeled CPI and measured counters |
| Instruction formats, Lec 5 | RV32 encoding model | `p9_encode`, `p9_decode` | `decode 0x002081b3` | Recover fields and register operands |
| Assembly and ISA, Lec 6 | Native calls and stack | `src/main.s`, `headers/user_services.h` | `regs`, `archlab compiler` | Follow C into machine instructions |
| Logic and branching, Lec 7 | Native logic and predictor model | `arch-lab.c`, `p9_predict` | `archlab alu 5 3`, `archlab branch` | Contrast bit operations with predicted control flow |
| ALU, Lec 8 | Native arithmetic and ALU model | Inline asm and `p9_alu` | `archlab alu 5 3` | Explain signed arithmetic, shifts and comparison |
| Datapath, Lec 9 | Educational stage state | `p9_datapath_step` | `archlab datapath 0x002081b3` | Trace operands to write-back |
| Control, Lec 10 | Modeled mux and write enables | `P9Datapath` in `headers/architecture_lab.h` | Same add and control output | Explain RegWrite and memory enables |
| Pipelining, Lec 11 | Five-stage model | `P9Pipeline` | `archlab pipeline stall` | Explain overlap and fill/drain costs |
| Hazards and forwarding, Lec 12 | Dependency detection and bypass | `depends`, `operand` | `archlab pipeline forward` | Explain the remaining load-use stall |
| Memory hierarchy, Week 11 | Guest physical RAM and modeled locality | Linker ranges and `p9_cache_access` | `memmap`, repeat trace | Distinguish address allocation and cache placement |
| Cache writes, Week 12 | Simulated dirty eviction | `p9_cache_access` | `archlab cache 64 16 1 lru wb alloc seq` | Explain a write-back and write allocation |
| Associativity, Week 13 | Simulated set selection | `kernel/architecture_models.c` | Compare 1 and 2 ways | Explain equal hits despite different evictions |
| Memory protection and virtual memory, enrichment | Primary PMP and separate Sv32 | `arch/riscv/pmp.s`, `advanced/supervisor_boot.S` | `pmp`, `make test-vm` | Distinguish permissions from translation |
| Atomics, enrichment | Native RV32A | `arch/riscv/atomic.s` | `hw atomic` | Diagnose a lost update |
| Hardware I/O, proposal | MMIO and interrupt handling | `src/irq.s`, `kernel/hardware.c` | `devices`, `virtio` | Relate device registers and queues to kernel services |
| Concurrency and parallelism, enrichment | Native time slicing and separate multi-hart execution | `kernel/scheduler.c`, `advanced/` | `sched-demo`, `make test-vm` | Explain concurrent vs simultaneous work |

## Proposed three-outcome crosswalk

| Working grouping | Evidence to show | Assessment boundary |
|---|---|---|
| CLO1, provisional understanding of ISA and processor organization | Decode add, identify registers, explain ECALL, draw the datapath and control table | Students should explain why add writes a register and leaves data memory unchanged. |
| CLO2, provisional analysis of processor and memory performance | Calculate 16/11 speedup, explain the load-use bubble and derive 2.25-cycle AMAT | Results apply to a specific model, trace and cost assumption. |
| CLO3, modern tools theme supported by the rubric | Cross-compile, inspect ELF/disassembly, boot with QEMU, show the GDB-stub and QMP results | Tool evidence is available. Exact CLO wording and assessment level still need the instructor outline. |

The project demonstrates processor behavior at the ISA boundary. It does not implement a transistor design, a synthesizable processor or a physical cache. No equivalence to an RTL design assignment is assumed.
