# SMKOS | Report data index

**CS-339 Computer Architecture, SEECS, NUST, Fall 2026, Section C**  
**Saad Muhammad Khan** (503774) and **Muhammad Kaif Bin Abubakr** (502578)  
Audit of the riscv-os working tree based on `9e33d13` on 24 December 2026. This package contains evidence and writing notes for the later report.

SMKOS extends David de Rosier's MIT-licensed riscv-os. Its primary guest is a single-hart RV32IMA system with Zicsr and Zifencei, 64 MiB of physical RAM, M-mode services, U-mode tasks, PMP, timer scheduling and VirtIO devices. The Architecture Lab includes software models. The separate advanced boot demonstrates S-mode, Sv32 and several hart counts.

## Reading order

| Evidence file | Best use |
|---|---|
| [01 Proposal comparison](PROJECT_OVERVIEW.md) | Scope, changes, additions and partial delivery |
| [02 System architecture](SYSTEM_ARCHITECTURE.md) | Build chain, boot, launch modes, advanced boundary and diagram |
| [03 Source analysis](SOURCE_CODE_ANALYSIS.md) | C and assembly responsibilities, symbols, linked excerpts |
| [04 RISC-V implementation](RISCV_IMPLEMENTATION.md) | ISA, ABI, CSRs, U/M and ECALL sequence |
| [05 Memory and interrupts](MEMORY_AND_INTERRUPTS.md) | Actual addresses, allocator statistics, PMP, CLINT and PLIC |
| [06 Scheduler](SCHEDULER_AND_CONTEXT_SWITCHING.md) | Frame transfer, policies, state diagram, six-task evidence |
| [07 Hardware and I/O](HARDWARE_AND_IO.md) | Devices, MMIO, queue ownership, atomics and race result |
| [08 Architecture Lab](ARCHITECTURE_LAB.md) | Encoding, ALU, datapath, timing tables, cache traces and formulas |
| [09 GUI and applications](GUI_AND_APPLICATIONS.md) | 66 built-in examples, archive programs, SFS2 and desktop interaction |
| [10 Testing and results](TESTING_AND_RESULTS.md) | Test matrix, script inventory, limitations and cleaned command transcripts |
| [11 Course correlation](COURSE_CORRELATION.md) | Topic mapping and provisional CLO crosswalk |
| [12 Challenges](CHALLENGES_AND_FUTURE_WORK.md) | Issues, evidence, limitations and possible improvements |
| [13 Contributions](TEAM_CONTRIBUTIONS.md) | Git evidence and questions for both students |
| [14 References](REFERENCES.md) | Upstream baseline, acknowledgment and technical sources |

## Findings worth quoting with their conditions

| Observation | Evidence and meaning |
|---|---|
| `SMKOS: C kernel boot check passed` | `src/startup.s::_start` enters `src/main.s::main` through mret. `kernel/boot.c` checks initial state. |
| `scheduler demo PASS` | Six workers on one hart. Counter 200000, checksum 4165725152, three clock samples, three sleeper ticks, sums 210/210, 55 switches in the sampled run. `src/irq.s::handle_timer` and `kernel/scheduler.c::schedule` share the saved frame. |
| `memory selftest failures: 0` | `kernel/memory.c` reported 495 free, one allocated and 16 reserved pages after the run. |
| `unprotected=1 atomic=2` | `kernel/hardware.c::demo_worker` and `arch/riscv/atomic.s::atomic_fetch_add` exposed a controlled lost update. |
| `Hello RV32` after the second boot | SFS2, `kernel/system_services.c` and `kernel/hardware.c::transfer` on a copied image. |
| Six instructions, 16 to 11 cycles | `kernel/architecture_models.c::p9_pipeline_step`. Simulated stalls fell from 6 to 1. CPI 2.67 to 1.83. Calculated 1.455x at equal modeled periods. |
| 7 hits in 8 accesses | `p9_cache_access` repeat trace, 64-byte capacity and 16-byte blocks. Both configurations produced 2.25 model cycles AMAT. |
| `make test-all` exited 0 | Includes primary, legacy, storage, graphical, games, advanced, release and debug tests. The standalone input check needed a corrected build. An unsupported cache option triggered a separate help-width failure. |

## Figures to prepare

1. Reuse the Mermaid build and runtime diagram from file 02. Label Windows, WSL, QEMU and guest boundaries.
2. Pair the ECALL sequence in file 04 with the actual register snapshot in file 10. Highlight saved a5, mepc and mret.
3. Draw nested memory ranges from file 05. Keep the active drawing and GPU buffers separate from the allocator reservation.
4. Pair the state diagram from file 06 with three consecutive timer, save and selection events. Label the timestamps as low counter words.
5. Show the input-to-scanout diagram from file 09. Select historical [desktop images](../screenshots/desktop/) only after comparing them with the submission build.
6. Plot the two pipeline schedules and four cache rows in file 08. Caption both figures as educational models. Include the six-word program and cache traces.
7. Keep the separate advanced 1/2/4-hart output in an experiment panel. Never label the main desktop as multicore.

## Before writing the final report

* Obtain the exact Fall 2026 CLO statements and ordering. The lecture and lab evidence supports a provisional mapping.
* Confirm individual design, implementation, testing and paired work with both students. Git author counts cannot settle this.
* Identify the final submission revision including local changes. Confirm which screenshots and textbook edition the team will cite.
* Keep the upstream acknowledgment. Avoid claims of hardware speedup, complete process isolation, integrated Sv39 or comprehensive manual testing.
