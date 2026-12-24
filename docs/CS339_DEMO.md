# SMKOS | CS-339 live demonstration

## Start in Ubuntu under WSL

Maximize Windows Terminal and aim for 120 columns. Keep at least 80 columns for line editing. Use the mouse wheel or the host's scroll-page-up and scroll-page-down shortcuts, often Shift+Page Up and Shift+Page Down. The host owns scrollback and keyboard bindings. If the shortcuts reach the guest, use the wheel. Enter the following in Ubuntu.

~~~sh
cd "/mnt/c/Users/skyis/OneDrive/Documents/5th Semester/Computer Architecture/Project/CA_Project/riscv-os"
make run-demo
~~~

This builds the serial ELF and app archive, boots QEMU virt with one RV32 hart and 64 MiB of RAM, and attaches the existing `smkos.img` through VirtIO. Wait for `SMKOS ready` and `/> `. Enter guest commands one at a time. To stop QEMU normally, type `shutdown`.

The serial demo streams lines to the host. The input editor uses a conservative 80-column viewport. Longer lines pan while editing. The separate `make run-cli DRIVE=apps/disc.tar` launcher uses an 80x25 guest text grid by default and absolute cursor positioning for games. Resizing the host leaves that grid unchanged. The graphical desktop uses `make run-gui DRIVE=apps/disc.tar`. Shut down one session before launching another on the same disk.

## 1. Identify the live machine

~~~text
theme on
theme status
about
cpuinfo
platform
~~~

Point out hart 0. I supplies integer instructions, M adds multiply and divide, and A adds atomic instructions. S and U in MISA indicate CPU capabilities. The primary demo uses Machine and User modes. `theme off` restores plain data while editing still works.

## 2. Connect C, registers and instruction fields

~~~text
regs
decode 0x002081b3
archlab encode addi 1 2 12
archlab compiler
~~~

The register table is a saved User ECALL frame. x0 stays zero. x1 is ra and x2 is sp by ABI convention. Decode the R-type instruction as `add x3,x1,x2`. The addi encoding `0x00c10093` has a 12-bit immediate of 12. These examples only decode or encode words. They leave the live stack pointer unchanged.

In the first compiler excerpt point to `add`, `slli`, `add`, `sub` and `ret`. Doubling the sum and adding it again implements multiplication by three. The generated listing uses the actual object file, so a different compiler can choose different instructions.

## 3. Follow an interrupt through a context switch

~~~text
csr
interrupts
timer
ps
sched-demo
sched stats
~~~

Point to mtvec, mie and mip. The timer enters a trap, the handler rearms the comparator, and the scheduler accounts for a tick. It saves the old frame and installs the selected frame. Assembly restores the registers and executes mret. The demo runs six workers under round robin. The counters in `sched stats` cover the system since boot.

One observed run produced these entries.

~~~text
tick 20  timer IRQ on task 2  entry=387689287  pre-mret=387852311
tick 21  saved task 2@387777201  selected task 4@387784139
~~~

The timer row spans the handler. The switch fell between its entry and return markers. The tick changes because the timer increments it after entry. Timestamps are the low 32 bits of QEMU mcycle and can wrap. The pre-mret sample precedes register restoration. The sleeper separately reads the tick after resuming in User mode. The log holds the latest 16 events and also includes voluntary switches. In this run the sleeper observed tick 20 and the six-worker interval covered 8 ticks and 31 switches. Actual values vary.

## 4. Explain the memory layout

~~~text
memmap
meminfo
heapinfo
stackinfo
mem endian
mem test
~~~

RAM spans `0x80000000` through `0x83ffffff`. Map ends are exclusive. The 128 KiB heap and 2 MiB page pool are both inside RAM. Allocator metadata takes space even when requested bytes are zero. The pool has 512 pages of 4 KiB each, including 16 reserved graphics pages. Stack usage is the high-water mark observed by the scheduler. On little-endian RV32 the lowest address of `0x01020304` contains `04`. Look for zero self-test failures.

## 5. Demonstrate real device I/O and persistence

~~~text
devices
uart
virtio
diskinfo
~~~

Check for a writable SFS2 mount and at least two free slots. The inspected image had 2,048 sectors of 512 bytes and 7 of 16 slots occupied. The fixed 512-byte file limit and directory slots explain why free slots matter. UART receives keyboard input and PLIC routes external interrupts. The VirtIO row lists the MMIO transport range.

Use a fresh directory name. If `mkdir` reports an existing directory, choose another name and substitute it throughout. Stop this part if the disk is unavailable or read-only. **Do not format the disk.**

~~~text
mkdir ca339
cd ca339
pwd
touch note
write note Hello RV32
cat note
ls -l
stat note
df
~~~

The note contains 10 bytes. To prove persistence, enter `shutdown`, run `make run-demo` from Ubuntu again and type `cat /ca339/note`. You should see `Hello RV32`. Turn colors back on with `theme on` after a restart.

## 6. Compare native execution with teaching models

~~~text
archlab alu 5 3
archlab datapath 0x002081b3
archlab pipeline stall
archlab pipeline forward
archlab cache 64 16 1 lru wb alloc repeat
archlab cache 64 16 2 lru wb alloc repeat
archlab calc cpi 200 400
~~~

| Demonstration | What to point out |
|---|---|
| Native ALU | 5 + 3 = 8, 5 - 3 = 2, 5 x 3 = 15, quotient 1, remainder 2. AND, OR and XOR give 1, 7 and 6. Left shift gives 40, arithmetic right shift gives 0, both less-than results are 0 and bitwise NOT gives -6. |
| Datapath model | x1 and x2 are initialized to 5 and 3 in simulated registers. RegWrite is 1, memory controls are 0. EX computes 8 and WB changes x3 from 0 to 8. |
| Stall model | 6 instructions + 4 fill/drain cycles + 6 bubbles = 16 cycles. CPI 2.67, IPC 0.38. |
| Forwarding model | Four forwarded operands remove five bubbles. One load-use stall remains. 11 cycles, CPI 1.83, IPC 0.55. Both modes end with x3 = 8 and x5 = 16. |
| Cache models | 64 B / 16 B = 4 lines. One way gives 4 sets and two ways give 2 sets. Addresses 0 and 4 have tag and index 0, offsets 0 and 4. Both fit in the first line, so both runs have 7 hits, 1 cold miss, 0 evictions and 87.50% hits. AMAT is 1 + 10/8 = 2.25 model cycles. |
| CPI calculation | 400 cycles / 200 instructions = 2.00 CPI. The reciprocal is 0.50 IPC. |

These models explain architecture concepts. QEMU provides functional guest execution and does not measure a physical pipeline or cache. Finish with `shutdown`.

## Repair evidence

The baseline UART capture contained invalid numeric results even without a guest screen. The ALU bound its operands to caller-saved a0 and a1 across output calls. GCC now chooses registers and preserves the inputs. Before and after excerpts from `archlab alu 5 3` follow.

~~~text
LIVE sub=0x0ffffff6
LIVE mul=0xa0000000
~~~

~~~text
LIVE RV32 sub=0x00000002  signed=2
LIVE RV32 mul=0x0000000f  signed=15
~~~

The older pipeline printed an empty final row and counted 17 and 12 cycles. Priming IF on reset and printing the active stages before each step counts through final WB. The compiler packaging step replaces objdump tabs with spaces and adds a note for each of seven examples.

The guest text renderer used to store embedded control bytes as cells. The bottom-row path reused a saved s1 slot for the cursor and could lose the new cursor position. The new writer bounds every cell, processes line breaks and wraps, and preserves s0 and s1 across scrolling. The prompt checks the current cursor or last UART byte after app exit. The serial test did not reproduce every visual artifact reported on the original host. No UART baud change or general scheduler locking change was needed.

### Files and verification

| Area | Files |
|---|---|
| Boot command and output | `Makefile`, `lib/io.s`, `lib/screen.s`, `src/hal/uart.s`, `src/shell.s` |
| Shell, device reports and memory | `kernel/command_shell.c`, `kernel/memory.c` |
| Scheduler trace | `kernel/scheduler.c`, `kernel/event_trace.c`, `headers/architecture_lab.h`, `apps/apps/sched-demo/sched-demo.c` |
| Architecture Lab | `apps/apps/arch-lab/arch-lab.c`, `kernel/architecture_models.c`, `tools/embed_disassembly.py` |
| Regression checks | `tests/demo_session.py`, `tests/terminal_apps_qemu.py`, `tests/test_architecture_lab.c` |

From the project directory, `python3 tests/demo_session.py` runs the 39 commands with ANSI, editing, resizing and a second boot on a temporary copy. It needs Linux Python 3.11+, a mounted SFS2 image with room and an unused `ca339` name. Pass a different image path as its first argument if needed. Shut down any running VM first. The original image checksum was unchanged. See [quality audit](QUALITY_AUDIT.md) for the other checks.
