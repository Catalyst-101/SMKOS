# Phase 4: physical memory and protection

Phase 4 is implemented for the main RV32IMA, single-hart QEMU `virt`
profile. The legacy RV32E profile retains its previous memory layout and
behavior. This is physical allocation and scoped PMP protection; there is
no virtual memory or full process address space isolation.

## Physical layout

`platforms/virt-rv32ima.ld` defines the image sections and provides their
boundaries to guest C code. It asserts that the kernel image ends before the
foreground app load region. The private section is `NOLOAD` and is
initialized in Machine Mode before the first `mret`.

| Physical range | Purpose | User Mode access |
|---|---|---|
| `0x80000000` to linker `__kernel_image_end` | Text, read-only data, data, BSS, ISR stack, task table | Shared legacy image; accessible |
| `0x80100000`-`0x8013ffff` | Foreground app image and data | Accessible |
| `0x80200000`-`0x8023ffff` | Kernel heap, free-list headers, page owners, counters | Denied by PMP |
| `0x80800000`-`0x8080ffff` | 16 reserved 4 KiB pages for future guest graphics buffers | Reserved by allocator; no graphics device yet |
| `0x80810000`-`0x809fffff` | 496 allocatable 4 KiB physical pages | Task pages have dynamic PMP permissions |
| `0x83fff000`-`0x83ffffff` | Shell stack | Denied to other tasks while live |
| Outside RAM | QEMU MMIO, flash and reserved device space | Unmatched PMP addresses are M-only |

The `.text`, `.rodata`, `.data`, `.bss`, private, app, page-pool, graphics
reserve, and stack symbols are returned by memory-map ECALL 102. `mem map`
also lists representative UART, RTC, and CLINT MMIO bases. Other unused
RAM gaps are reserved for later layout decisions; they are not allocator
capacity.

## Kernel allocator

`kernel/memory.c` manages a 128 KiB heap in the PMP-protected section.
`kmalloc`, `kcalloc`, `kmemalign`, and `kfree` use 16-byte-aligned physical
blocks with first-fit search, splitting, and adjacent coalescing. Alignment
requests must be powers of two from 16 through 4096 bytes. Zero-size,
overflowing, invalid-alignment and out-of-memory requests return null.
Invalid and double frees return error 4 without altering the free list.

Every allocation has a four-byte canary after the requested bytes. A full
physical walk verifies header magic, block adjacency, links, bounds, and
canaries before allocation or release. A corrupt list is refused and its
event counted. `heap_used_bytes` counts occupied payload capacity including
alignment and canary padding; `heap_free_bytes` counts free payload capacity.
Their sum may be less than 128 KiB because block headers consume space.
Fragmentation is total free payload minus the largest free block. Active
block count, allocation/free totals, error counters, and peak used bytes
support leak and corruption diagnosis. `mem blocks` lists headers and sizes
without exposing protected contents.

These functions are kernel services and must run in Machine Mode. A User
Mode call into their code cannot access the protected metadata. ECALL 104
runs a bounded allocator and page self-check in Machine Mode without
returning raw protected pointers.

## Physical pages and task ownership

The page allocator keeps a protected 512-entry owner table. The first 16
pages are reserved. It scans for contiguous free pages, zeroes new and
released pages, records owner ID and peak count, and rejects misaligned,
out-of-range, wrong-owner, reserved, and double releases. Statistics report
free, allocated, reserved, and peak page counts. The owner table itself is
PMP-protected; ordinary task pages are in RAM and have separate PMP rules.

The scheduler obtains one 4 KiB page for each idle or worker task and
releases it on task termination or foreground app cancellation. A 32-byte
bottom sentinel is checked at each context switch. The lowest interrupted
stack pointer gives a sampled high-water mark, exposed as
`stack_used_bytes`; `stack_allocated_bytes` becomes zero after a worker page
is released. The shell retains its top-of-RAM stack. The sentinel detects
some overflows but cannot prevent every out-of-bounds write.

## PMP and inspection boundary

On tested QEMU `virt`, PMP entry 0 denies the private 256 KiB kernel region,
entries 1-8 deny each *other* live task's 4 KiB stack, and entry 9 grants
the remaining 64 MiB RAM. The Assembly routine `arch/riscv/pmp.s` restores
stack permissions before returning to the selected User Mode task. Entries
are unlocked so Machine Mode can update them; User Mode cannot write PMP
CSRs. Controlled User Mode loads of the private heap and another live task's
stack produced load-access faults (`mcause=5`) at the expected addresses.
`TEST_NAME=pmp_shell` also confirmed a worker could not read the shell stack.
The existing MMIO fault test still checks direct UART access.

The task table, much of the kernel image, app region, and unused page-pool
RAM remain shared and User Mode accessible. A hostile task could tamper with
shared kernel state; these PMP checks do **not** establish full kernel or
process isolation. The current design is appropriate for the educational
single-address-space checkpoint. Full isolation requires separating
privileged code/data and a stronger process model in later phases.

Memory inspection ECALLs 101-105 return only bounded metadata or bytes from
RAM that User Mode could already read. Output must be in the app region or
the caller's own stack. Dumps of private memory and MMIO are rejected.
`mem map`, `mem stats`, `mem blocks`, `mem stack`, `mem endian`, `mem dump
0xADDRESS`, and `mem test` are native guest shell commands. `mem test`
intentionally performs invalid/double frees and canary corruption, so the
diagnostic error counters increase even when it reports zero failures.

## Verification on 2026-12-01

In the WSL Linux-native test copy, with `TOOL=riscv64-unknown-elf` and
`CC=riscv64-unknown-elf-gcc`:

- `make test TEST_TIMEOUT=12`: 17 suites, 266 assertions passed.
- `make test PROFILE=legacy TEST_TIMEOUT=12`: 9 suites, 121 assertions passed.
- `make test TESTS="memory scheduler_api" TICK_MS=32 TEST_TIMEOUT=12`:
  48 memory and 38 scheduler API assertions passed.
- `make -C apps disc` and `make release`: both built successfully.
- QEMU shell: map, stats, blocks, stack, endian, denied private dump,
  `mem test` with zero failures, `sched-demo` PASS, `sched-demo cancel`,
  page count back to one idle page, and `hello-c` greeting.
- `TEST_NAME=pmp_private` faulted with `mcause=5`,
  `mtval=0x80200000`. `TEST_NAME=pmp_task` faulted with `mcause=5`,
  `mtval=0x80811000` when shell read a live worker stack.
  `TEST_NAME=pmp_shell` faulted with `mcause=5`, `mtval=0x83fff000`
  when the worker read the shell stack.
- `readelf` reported ELF32 RISC-V, 16-byte stack alignment and the
  RV32IMA/Zicsr/Zifencei attributes; `.kernel_private` was `NOBITS` at
  `0x80200000`. Disassembly showed native PMP CSR writes and `mret`.

Early checks exposed a linker placement error, an overly narrow worker
output-buffer check, and a self-check that assumed no idle page. Each was
corrected and the affected tests and QEMU demonstrations rerun successfully.

The allocator, page ownership, dynamic task stacks, PMP switching, and
inspection tools are SMKOS additions. Preserve upstream ddrcode/riscv-os
copyright and license notices in inherited Assembly and drivers.
