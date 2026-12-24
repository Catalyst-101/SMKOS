# RISC-V implementation and privilege crossings

Native means the guest really executes RISC-V instructions on an emulated hart. Source references below are relative to riscv-os. The [source extracts](SOURCE_CODE_ANALYSIS.md) and [serial capture](TESTING_AND_RESULTS.md) give the code and observed values.

| Feature | Meaning and implementation evidence | Demonstration |
|---|---|---|
| RV32 | 32-bit integer registers and addresses, ILP32 pointers and longs. `Makefile` and `platforms/virt.mk`, ELF32 header, `lw/sw` frame words in `src/irq.s` | `make inspect`, `mem endian` |
| I | Base integer arithmetic, branches, loads and stores. `src/startup.s` advances and clears words with addi, sw and bltu | `disasm 0x80000000`, `archlab compiler` |
| M | Integer product, quotient and remainder instructions in the native ALU demonstration in `apps/apps/arch-lab/arch-lab.c` | `archlab alu 5 3` |
| A | Atomic read-modify-write and reservations in `arch/riscv/atomic.s` | `hw atomic` |
| Zicsr | CSR read/write instructions, e.g. hart ID and mepc in `src/startup.s`, high/low counter reads in `arch/riscv/csr.s` | `csr`, `cpuinfo` |
| Zifencei | `kernel/system_services.c` executes fence.i after preparing an ELF image so this hart fetches the new instructions | `spawn spawn-a.elf` exercises the loader, inspect source for the fence |
| x0 through x31 | x0 reads zero. The primary trap frame contains a slot per register. `kernel/scheduler.c` preserves that representation | `regs` prints saved values |
| PC | Separate instruction address. mepc captures the return location. `src/irq.s` and service handlers arrange the resume PC | `regs` next_pc, `csr` |
| M | Machine privilege owns PMP, trap vectors and MMIO drivers. `src/system.s::setup_pmp` configures permissions | `pmp`, `interrupts` |
| U | User privilege runs `src/main.s`, shell and workers. `headers/user_services.h` requests privileged operations | `regs`, `syscalls` |
| S | MISA advertises support. Supervisor execution is exercised in `advanced/supervisor_boot.S` only | `cpuinfo` for capability, `make test-vm` for execution |
| PMP | First matching physical range controls U access. `arch/riscv/pmp.s::pmp_set_stacks` refreshes permissions | `pmp` |
| Hart | Independent hardware thread. Hart 0 initializes the primary kernel. `src/startup.s` diverts other IDs to loop | `platform`, `cpuinfo` |

## Register and trap interpretation

Under the integer calling convention x1/ra holds a return address, x2/sp a downward-growing stack pointer, x3/gp the global base and x4/tp the thread pointer convention. x5-x7 and x28-x31 are temporaries. x8-x9 and x18-x27 are preserved s registers, with x8 also a possible frame pointer. x10-x17 are a0-a7 for arguments, with a0/a1 available for ordinary C results. A timer can arrive inside a function, so the trap preserves caller-saved registers too. The C entry checks 16-byte stack alignment. `regs` observes the saved ECALL context, including the wrapper's arguments.

`mhartid` identifies the executing hart. `misa` reports ISA capability. `mtvec` selects the trap base and vector mode. `mie` enables individual sources, `mip` indicates pending conditions. `mstatus` records interrupt enable history and previous privilege (MPP). `mcause` distinguishes interrupts by bit 31 and gives a cause code. `mtval` can supply fault details. `mepc` determines the resume address. `mcycle` and `minstret` are counters with high halves on RV32. These definitions describe architectural roles. A snapshot depends on where the handler reads the CSR.

## One request across the privilege boundary

```mermaid
sequenceDiagram
  participant U as U task
  participant A as irq.s in M-mode
  participant K as Service or scheduler
  U->>A: ecall with a5 service and a0-a2 arguments
  A->>A: Save frame and read mcause 8
  A->>K: Dispatch with saved frame
  K-->>A: Set result, status and resume PC
  A-->>U: Restore selected frame and mret
```

1. `p6_call` binds registers explicitly. This SMKOS interface uses a5 for the service number. A successful call can return data in a0 and status in a5.
2. Hardware enters M-mode through mtvec, records the trapping PC in mepc and previous privilege in MPP. Synchronous exceptions use the base even with vectored interrupts. `handle_exception_vector` saves state and recognizes U ECALL cause 8.
3. `phase6_record_syscall` counts the call. Saved a5 is reloaded after C can clobber temporaries. Examples include `memory_ecall` for 101-105, `phase5_ecall` for 106-108 and `phase6_ecall` for system services. Older services use `handle_syscall` and `src/sysfn.s`.
4. ECALL takes four bytes. The handler advances the caller's saved PC once so the instruction is not retried. `scheduler_ecall` does this before any frame substitution. A timer interrupt preserves the interrupted resume PC without this increment.
5. Assembly restores the selected state and executes mret, which applies the saved privilege and interrupt state. There is no interactive privilege toggle. `regs` itself demonstrates a U-to-M request and return.

See the [machine-level ISA specification](https://docs.riscv.org/reference/isa/priv/machine.html) for architectural semantics.
