# Phase 10 advanced RV32 profile

Phase 10 is an **independent native RISC-V build profile** in `advanced/`.
The normal Machine Mode desktop and `PROFILE=legacy` retain their existing
boot, scheduler, and device paths. This profile demonstrates multicore work
distribution, Machine-to-Supervisor-to-User transitions, delegated traps,
two-level Sv32, and permission failures on QEMU `virt`.

## Run

From Ubuntu/WSL in the repository, with the RV32 cross toolchain and QEMU:

```sh
make phase10-test TOOL=riscv64-unknown-elf
make phase10-advanced HARTS=4 TOOL=riscv64-unknown-elf
qemu-system-riscv32 -machine virt -bios none -cpu rv32,pmp=true -m 64 \
  -smp 4 -nographic -serial stdio -monitor none \
  -kernel advanced/build/phase10-h4.elf
```

The guest reports page walks, both User address-space checks, each hart's
completed jobs, and `P10 ADVANCED PROFILE PASS`, then exits QEMU through the
`virt` test device. `HARTS=1`, `2`, and `4` are supported build/test values.
The `make phase10-test` target boots all three independently.

## Boot, traps, and work distribution

Every hart starts in Machine Mode and reads `mhartid`. Hart 0 clears BSS,
constructs both Sv32 roots, copies the User code, and releases the other
harts with a release fence. Each active hart gets a 4 KiB Machine trap stack
and a separate 4 KiB Supervisor stack. `mscratch` selects the Machine trap
stack. The M runtime sets PMP, `medeleg`, `mideleg`, `mie`, `mtvec`, and
`mstatus.MPP`, then enters S mode with `mret`. S mode sets `stvec`, `sie`,
`sstatus.SIE`, and `satp`, runs `sfence.vma`, and uses `sret` to enter User
Mode on hart 0.

Sixteen bounded jobs are executed by a per-hart cooperative job scheduler.
Each hart starts with one job, then atomically claims remaining jobs from a
shared queue using `amoadd.w.aqrl`. Per-hart READY/RUNNING/DONE state, job
counts, the shared total, and completion count are checked before success.
Hart 0 sends CLINT Machine software interrupts to secondary harts. The
per-hart M trap clears MSIP, records it, and raises delegated SSIP; the
Supervisor trap clears and records SSIP. The test waits for both acknowledgments
for each secondary hart. These are separate QEMU harts performing work, while
the default scheduler uses time slicing on one hart. No physical parallel
speedup claim is made from QEMU timing.

## Sv32 and the virtual-memory walkthrough

Both roots map the kernel and UART/CLINT/test MMIO as Supervisor-only pages.
The User program has separate 4 KiB code (RX), data (R), and stack (RW)
pages through a second-level page table. A separate 4 MiB User read-only
mapping and invalid first- and second-level entries exercise other outcomes.

| User VA | Space 0 physical | Space 1 physical | Permissions |
| --- | --- | --- | --- |
| `0x40000000` | `0x80400000` | `0x80c00000` | User RX code |
| `0x40001000` | `0x80401000` | `0x80c01000` | User R data |
| `0x40002000` | `0x80402000` | `0x80c02000` | User RW stack |
| `0x40400000` | `0x80800000` | `0x80800000` | User R superpage |

The same User virtual data address contains distinct sentinels in the two
spaces. A User ECALL reports each sentinel to the Supervisor trap. S mode
switches `satp` to the second root, executes `sfence.vma`, and runs the same
User code again. A passing run therefore checks actual changed translation.
The trap handler checks `scause`, `stval`, and the expected faulting `sepc`
before redirecting a deliberately faulting lab instruction. It verifies
kernel-only, read-only, non-executable, and invalid page accesses; unexpected
traps fail the profile. Only the known 32-bit `ecall` advances `sepc` by four.

The guest prints VA, VPN[1], VPN[0], offset, page-directory entry, page-table
entry, and translated PA or fault for selected addresses. Its one-entry TLB
exercise is explicitly a **software teaching model**: miss, hit, modeled
flush, miss. `sfence.vma` is a real executed RISC-V instruction, but no QEMU
internal TLB contents or physical timing are claimed.

## Verification and boundaries

On 2026-12-02, `make phase10-test TOOL=riscv64-unknown-elf` passed native
QEMU boots for 1, 2, and 4 harts. The original `make test TEST_TIMEOUT=12`
passed 22 primary suites and 470 assertions; the legacy profile passed nine
suites and 140 assertions. Both `desktop_qmp.py` and `architecture_qmp.py` passed
with the unchanged desktop kernel; `graphics_gpu` passed 13 guest assertions.
`readelf -h -A` confirmed ELF32 RISC-V,
16-byte stack alignment, and RV32IMA/Zicsr/Zifencei attributes. `objdump -d`
confirmed `mret`, `sret`, `sfence.vma`, `satp` CSR access, and RV32A atomics.
`git diff --check` passed. No work was committed.

This is a fixed educational advanced profile: at most four harts, two static
User address spaces, 16 jobs, one User program, and a single-hart User
execution path. The per-hart scheduler handles jobs cooperatively; it does
not provide preemptive process scheduling, a general page allocator, ELF
loading, or desktop/device support under S mode. The stable M-mode desktop
continues to provide those existing services on its own profile. Additional
ISA/device features in the original Phase 10 brief remain optional and were
not claimed as implemented.
