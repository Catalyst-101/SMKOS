# Computer Architecture coverage

Status and evidence below are limited to behavior verified through the current
Phase 9 Architecture Lab foundation.
"Existing upstream" is not an original SMKOS contribution. A supported ISA
extension is not claimed as a demonstrated algorithm unless a test uses it.

| Concept | Status | Component and evidence | Nature |
|---|---|---|---|
| RV32I, 32 integer registers | Original extension | `Makefile` default profile, `src/irq.s` frame, `tests/test_context.s`; ELF attributes and ECALL/timer/UART tests | Real guest execution |
| RV32E compatibility | Existing upstream, preserved | `PROFILE=legacy`; nine `virt` suites and seven device-independent suites on each SiFive machine | Real guest execution |
| M extension | Existing upstream, preserved | `lib/math32.s`, `lib/math64.s`, `tests/test_math32.c`, `tests/test_math64.c`, `tests/test_irq.s` | Real guest execution |
| A extension | Phase 5 implementation | `arch/riscv/atomic.s`, `test_phase5`, `hw atomic`; objdump verified AMO and LR/SC | Real guest atomic instructions |
| Zicsr | Original extension | `arch/riscv/csr.s`, `src/startup.s`, `src/irq.s`; boot snapshot and panic tests | Real CSR instructions |
| Zifencei | Phase 6 implementation | ELF/QEMU profile and `fence.i` after loading fixed ELF app slots | Real guest instruction synchronization |
| R/I/S/B/U/J instruction formats | Existing upstream and original tests | Assembly across `src/`, `lib/`, `arch/riscv/`; inspect `objdump -d` | Real machine instructions |
| R-format decoding | Extended upstream | `src/reflection.s` `refl_decode_r_instr`, `refl_get_reg_id`; `tests/test_reflection.c` | Native guest computation |
| x0 write behavior | Extended upstream | `refl_set_reg` discards writes; `tests/test_reflection.c` | Native guest computation |
| ABI and stack alignment | Original extension | `kernel/boot.c` called by `src/main.s`; 16-byte check and ELF attributes | Real guest execution |
| Assembly-to-C calls | Original extension | `src/main.s` to `kernel_boot_check`; QEMU boot message | Real guest execution |
| Machine/User privilege transition | Existing upstream, preserved | `src/startup.s` `_start` / `mret`; shell executes in U-mode | Real guest execution |
| `mstatus`, `misa`, `mtvec`, `mie`, `mip`, `mhartid` | Original extension of upstream CSR use | `arch/riscv/csr.s`, `kernel/boot.c`; boot snapshot and checks | Real CSR values |
| `mepc`, `mcause`, `mtval`, `mscratch` | Extended upstream | `src/irq.s`, `src/system.s`; fault, PMP, and nested-trap panic output | Real trap state |
| `mcycle`, `minstret` on RV32 | Original implementation | High/low/high readers in `arch/riscv/csr.s`; nonzero boot snapshots | Real architectural counters; not cycle-accurate timing |
| ELF sections, entry, linker symbols | Original extension | `platforms/virt-rv32ima.ld`, `src/startup.s`; `readelf`, BSS and initialized-data boot checks | Real binary layout |
| Physical memory map | Phase 4 extension | Linker section and pool symbols, `mem map`, `tests/test_memory.c`; 64 MiB QEMU `virt` RAM | Real QEMU memory map |
| PMP and MMIO isolation | Extended upstream through Phase 4 | NAPOT entries in `src/system.s` and `arch/riscv/pmp.s`; controlled private-heap and other-task-stack load faults | Real hardware protection, shared kernel/app RAM remains accessible |
| ECALL and syscall ABI | Existing upstream, extended in Phase 6 | `src/irq.s` dispatch, `kernel/system_services.c`, `test_syscall` and `test_phase6` | Real privilege transition and validated guest buffers |
| Timer interrupt and register preservation | Original extension | `timer_tick_count`, `tests/test_context.s` waits for tick and checks x16–x31 | Real QEMU interrupt |
| PLIC/UART external interrupt | Extended upstream | `src/irq.s` `handle_ext_irq`, UART driver, injected-input `test_ext_context.s` | Real QEMU interrupt |
| Nested trap policy | Original implementation | `mscratch` sentinel in `src/irq.s`; `TEST_NAME=nested` | Real controlled fault |
| Timer-driven preemptive scheduling | Phase 3 milestone | `kernel/scheduler.c`, `src/irq.s`, `tests/test_scheduler.c`; two CPU-bound tasks progressed without yielding | Real QEMU context switching |
| Independent task stacks | Phase 4 extension | Owned 4 KiB page allocation/release in scheduler; `test_memory` and `test_scheduler` | Real guest memory layout, scoped PMP stack protection |
| Tick sleep and task exit | Phase 3 milestone | Scheduler ECALLs, wake and TERMINATED assertions | Real task state transitions |
| FCFS and priority scheduling | Phase 3 milestone | Runtime policy ECALL, `tests/test_scheduler_policy.c`; cooperative and preemptive behavior | Real guest dispatch decisions |
| Priority aging | Phase 3 milestone | Waiting-tick bonus, `tests/test_scheduler_aging.c` | Real starvation prevention; 32-tick aging step |
| Event block and wake | Phase 3 milestone | ECALLs 94–95, `tests/test_scheduler_block.c` | Real BLOCKED/READY transition |
| Task control blocks and public creation | Phase 3 implementation | `kernel/scheduler.c`, `headers/scheduler.h`, `tests/test_scheduler_api.c`; ID, parent, name, privilege, states, bounded stack | Real guest tasks, shared address space |
| Counting events and producer/consumer | Phase 3 implementation | ECALLs 99-100, `sched-demo`; producer and consumer each sum to 210 in QEMU | Real guest synchronization |
| CPU, response, wait, turnaround statistics | Phase 3 implementation | Timer-sampled counters, `sched stats`, `scheduler_api` assertions | Real scheduling observations, not cycle-accurate |
| Configurable timer interval | Phase 3 implementation | `TICK_MS=32` API test reported 32 ms | Build-time QEMU timer choice |
| RTC versus scheduler uptime | Phase 5 exposure | `hw stats` reports Goldfish RTC seconds and CLINT-derived ticks/uptime independently | Real guest device reads; tick uptime approximate |
| UART interrupt input and ring | Phase 5 extension of upstream | 256-byte ring, FIFO drain, wrap/full buffer tests, `hw stats` IRQ and drop counts | Real QEMU UART interrupts |
| PLIC claim/completion | Phase 5 extension of upstream | bounded vector dispatch, per-source counters, block and UART IRQ counts | Real QEMU interrupt controller |
| LR/SC, AMO and interrupt-safe lock | Phase 5 implementation | `atomic.s`, `test_phase5`, `hw atomic` race demo | Real RISC-V A extension, single hart |
| VirtIO MMIO split queue | Phase 5 implementation | descriptor/available/used rings and fences in `kernel/hardware.c`; QEMU block round trip | Real guest-driven DMA/device protocol |
| VirtIO block storage | Phase 5 implementation, used by Phase 6 | `hw test` sector I/O and `test_phase6_fs`/`test_phase6_persist` on a dedicated image | Real guest block I/O |
| VFS and persistent file descriptors | Phase 6 implementation | TAR plus SFS1 block files, per-task offsets, `test_phase6_fs` and second-boot persistence | Real guest file I/O; flat 16-file limit |
| Message queues and IPC | Phase 6 implementation | Four-message per-task queues, `test_phase6`, and native two-worker `ipc-demo` PASS | Real guest scheduling and data exchange |
| ELF32 executable loading | Phase 6 implementation | Validated two fixed app slots, `fence.i`, separate stacks, `test_phase6_spawn` | Real concurrent guest code; no relocation or address-space isolation |
| Native shell editing and diagnostics | Phase 6 implementation | Interactive QEMU history/arrows/tab, `regs`, `csr`, `pmp`, `syscalls` | Real guest shell and architectural state |
| SJF/SRTF/MLFQ simulator | Phase 3 implementation | Native `sched-lab` app; custom two-job QEMU workload returned 80% utilization | Educational guest simulation, not kernel dispatch |
| Kernel dynamic allocation | Phase 4 implementation | `kernel/memory.c`, `test_memory`; split, reuse, coalesce, aligned/calloc, invalid frees, canary, statistics | Real guest allocator in PMP-protected RAM |
| Physical page ownership | Phase 4 implementation | 512-page owner table, contiguous allocation, 16 reserved graphics pages, worker stack cleanup | Real guest physical pages; no page tables |
| Memory inspection | Phase 4 implementation | Native `mem` shell command; bounded map, dump, block and stack reports | Real guest inspection, protected addresses rejected |
| Virtual memory and full process isolation | Not implemented | Requires later privileged/user separation and Sv32 process model | No claim of full isolation |
| VirtIO GPU 2D scanout | Phase 7 implementation | Guest control queue, fenced completions, 640x480 QMP screenshot pixel checks | Real guest-driven QEMU pixels; fixed resolution |
| Pixel rendering and bitmap font | Phase 7 implementation | Back/front buffers, dirty transfer, clipped primitives, ASCII glyph sample in screenshot | Native RV32 software renderer |
| VirtIO input | Phase 7 implementation | Guest event queues, QMP key/Shift/text/tablet/button/wheel injection with 11 guest assertions | Real QEMU input interrupts and guest event processing |
| Desktop/window manager | Phase 8 implementation | Auto-started User Mode desktop task, QMP screenshots and input test for focus/move/minimize/restore/resize/close | Real guest compositor; four windows |
| Graphical shell terminal | Phase 8 implementation | `exec_cmd` called from desktop worker; guarded print capture and QMP `echo desktop` test | Actual native shell path for a bounded command subset |
| Live system monitor | Phase 8 implementation | Scheduler, memory, hardware ECALL snapshots in desktop worker | Real QEMU kernel/task statistics, not simulated cycles |
| Graphical file and editor I/O | Phase 8 implementation | QMP File Manager create and Text Editor save; serial shell verified stored content | Real guest VirtIO filesystem, flat storage limit |
| Concurrent GUI and guest tasks | Phase 8 implementation | QMP desktop remained visible while two independent ELF tasks ran | Real single-hart scheduling; desktop consumes one worker slot |
| Instruction encoder/decoder | Phase 9 implementation | `architecture_models.c`, 112 Phase 9 assertions across the lab, GNU assembler/objdump comparison | Guest educational computation, real encoding reference |
| Pipeline and datapath models | Phase 9 implementation | Editable 12-word guest pipeline plus explicit IF/ID/EX/MEM/WB single-instruction datapath; byte/halfword memory, load-use stalls, forwarding, structural conflicts and branch prediction | Educational simulation, not QEMU pipeline |
| Cache and branch predictor models | Phase 9 implementation | Configurable cache with block bytes/backing store, replacement/write policies; interactive predictors with target table and accuracy | Educational simulation, not QEMU cache or predictor |
| Heap and page laboratory | Phase 9 implementation | First-fit split/coalesce model in guest, separate actual task-owned page allocation and kernel fragmentation telemetry | Simulated heap beside real guest allocator |
| Bounded IRQ and task switch trace | Phase 9 implementation | `event_trace.c` records real timer/external/switch events and IRQ entry/ack/return cycle snapshots; validated User Mode copy | Real QEMU guest events, 16-entry ring |
| C-to-RISC-V compiler listing | Phase 9 implementation | GNU RV32 object disassembled at build and embedded in `arch-lab` | Actual compiler output, guest viewer |
| Multi-hart startup and work distribution | Phase 10 advanced profile | `advanced/supervisor_boot.S`, `make phase10-test`; per-hart M/S stacks, atomic job claims and per-hart accounting on 1/2/4 QEMU harts | Real emulated harts; no physical speedup claim |
| Supervisor privilege and delegation | Phase 10 advanced profile | MRET into S, SRET into U, `medeleg` for U ECALL/page faults, `mideleg` for SSIP, M/S trap handlers and CLINT IPI checks | Real QEMU privileged ISA behavior |
| Sv32 page tables and address spaces | Phase 10 advanced profile | Two roots, second-level 4 KiB code/data/stack leaves, `satp` switch, `sfence.vma`, distinct physical sentinels at one U VA | Real QEMU Sv32 translation in isolated profile |
| Sv32 permissions and faults | Phase 10 advanced profile | U code RX, data R, stack RW; expected kernel, read-only, execute, first-/second-level invalid mapping faults verified by cause/address/PC | Real delegated page faults, fixed mappings |
| Virtual page walk and TLB model | Phase 10 advanced profile | Guest UART prints VPN fields/PDE/PTE/PA; one-entry software TLB miss/hit/flush/miss check | Page-walk fields from guest tables; TLB example is explicitly simulated |
