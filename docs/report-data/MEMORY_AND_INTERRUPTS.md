# Physical memory, traps and interrupts

## Measured layout

The following snapshot comes from `make run-demo` after sched-demo. End addresses are exclusive. Section boundaries vary with the image. `platforms/virt-rv32ima.ld` supplies linker boundaries and `kernel/memory.c::get_map` exports ranges.

```text
memmap
PHYSICAL MEMORY MAP
Region             Start       End (excl)     Size    Purpose
text               0x80000000  0x8002db58   187224 B   Instructions
rodata             0x8002db60  0x80032e7e    21278 B   Constants
data               0x80033e60  0x80034dc4     3940 B   Initialized globals
bss                0x80034de0  0x8003e8a4    39620 B   Zeroed globals
kernel private     0x80200000  0x80240000      256 KiB Protected kernel
kernel heap        0x80203380  0x80223380      128 KiB Dynamic allocation
ISR stack          0x80034e30  0x80035e30        4 KiB Trap frames
app                0x80100000  0x80140000      256 KiB User program
graphics reserved  0x80800000  0x80810000       64 KiB Display pages
page pool          0x80800000  0x80a00000        2 MiB Task pages
RAM                0x80000000  0x84000000       64 MiB Physical memory
Stack top  0x84000000  (grows down)
Subregions overlap. RAM includes the heap and page pool.
MMIO: UART 0x10000000; RTC 0x00101000; CLINT 0x02000000
```

Text contains instructions, rodata constants, data initialized globals and BSS zero-filled globals. Kernel private includes the heap. BSS includes the ISR stack. The shell's stack grows down from the top of physical RAM. Graphics-reserved pages are part of the pool. Summing these rows would double count them.

| Additional detail | Evidence and significance |
|---|---|
| Main foreground application | Raw program window starts at 0x80100000, loaded through `src/sysfn.s` |
| Spawned applications | Two 256 KiB ELF slots at 0x81000000 and 0x81040000 in `kernel/system_services.c` |
| Active graphics | `kernel/framebuffer.c` and `kernel/virtio_graphics.c` use GPU backing at 0x82000000 and drawing at 0x82200000. Each 640 x 480 x 4 image takes 1,228,800 bytes. Neither is the pool's 64 KiB reservation. |
| Worker stacks | `kernel/scheduler.c` allocates 4 KiB pages. Saved sp starts near the high boundary. A stack stores activation records and saved registers. |
| Interrupt stack | The machine handler uses the dedicated 4 KiB range shown above. Its address is outside the private window. Do not claim all kernel data is hidden. |

## Allocation and accounting

* Physical memory is the guest RAM address range. The heap is a subrange serving variable-size requests. `kmalloc` defaults to 16-byte alignment. `kmemalign` requires a power of two from 16 through 4096, checks block integrity, scans for a fitting free block, aligns the payload, splits usable remainders and writes a four-byte canary. `kcalloc` clears storage. `kfree` checks validity and merges free neighbors.
* The physical page pool contains 512 units of 4096 bytes. `memory_init` reserves the first 16. `page_alloc` searches for consecutive available pages and records owners. `page_free` checks range, alignment and ownership. Stack reclamation returns worker pages. A contiguous run can fail despite enough scattered space.
* The shell window is distinct from the pool. `stackinfo` measures the current stack, so its peak is specific to the sampled task and workload. The heap starts with a 32-byte metadata cost. Zero active heap usage can coexist with live tasks and static data.
* `setup_pmp` sets NAPOT entry 0 to deny U access to private memory. Entries 1-8 deny other active task stacks. Entry 9 permits the remaining RAM RWX. Unmatched MMIO is inaccessible to U. `pmp_select_task` updates entries at switches. Shared writable RAM limits isolation. Virtual memory would translate virtual addresses through page tables, as in the separate Sv32 experiment. Allocating a physical page performs no translation.

## Commands and measured values

`memmap` (also `mem map`) reports addresses. `meminfo` summarizes capacity. `heapinfo` separates live allocations, free space, largest block and error counters. `stackinfo` shows bounds and peak. `mem endian` demonstrates byte order with a known word. `mem test` runs the built-in checks. All values below belong to the same session.

```text
meminfo
MEMORY INFORMATION
Physical RAM: 64 MiB
Page pool: 2048 KiB (includes reserved graphics pages)
Kernel heap: 0 of 131072 bytes used; 131040 bytes free after metadata.
Physical pages (4 KiB each): 495 free, 1 in use, 16 reserved.

heapinfo
KERNEL HEAP  /  Bytes and allocation counts
Heap capacity / used / free / largest (B)   131072/0/131040/131040
Active blocks / allocations / frees          0/0/0
Peak use / fragmented free space (B)        0/0
Invalid frees / double frees / corruption   0/0/0
Pages free / allocated / reserved / peak    495/1/16/7

stackinfo
CURRENT TASK STACK
task 0 stack 0x83fff000..0x84000000  (end exclusive)
Capacity / peak used / allocated (B)  4096/1648/4096

mem endian
MEMORY
little endian, 32-bit words
0x01020304 in ascending address order   04 03 02 01
Heap alignment 16 B   Physical page 4 KiB

mem test
MEMORY
memory selftest failures: 0
```

## Interrupt path

`src/platforms/virt.s` and `src/irq.s` establish a vectored mtvec. For an interrupt the vector offset is four times the cause. MTIE enables the machine timer, MEIE enables machine external interrupts and mstatus.MIE gates M-level interrupts while executing in M-mode.

* **Local timer**. `headers/platforms/config-virt.s` supplies a 10 MHz timebase. `init_timer` and `_set_mtimecmp` use mtime at 0x0200bff8 and hart 0 mtimecmp at 0x02004000. 10,000,000 x 16 / 1000 gives 160,000 timer counts per nominal interval. These are timer counts, independent of the guest instruction count. Cause 7 enters `handle_timer`, records a trace, rearms the comparator, increments the timer count and invokes `scheduler_tick` on the saved state. Rearming relative to current time permits drift under load.
* **External**. Cause 11 enters `handle_ext_irq`. The PLIC supplies a source number via claim. The corresponding driver drains or acknowledges its device before completion allows further requests. The UART may supply multiple bytes per IRQ. The timer does not go through the PLIC.
* **Synchronous**. ECALL and faults enter `handle_exception_vector`. The faulting instruction and the interrupt return address have different meanings. See [privilege flow](RISCV_IMPLEMENTATION.md).

```text
interrupts
EXTERNAL INTERRUPTS  /  PLIC 0x0c000000
Total IRQs=30  UART=27  Block=3
TIMER  /  CLINT 0x02000000
Ticks=17  Interval=16 ms  Tick uptime=272 ms
RTC 0x00101000  Unix seconds=1798090433

timer
TIMER  /  CLINT 0x02000000
Ticks=18  Interval=16 ms  Tick uptime=288 ms
RTC 0x00101000  Unix seconds=1798090433
```
