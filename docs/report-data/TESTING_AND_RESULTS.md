# Verification record | 24 December 2026

The audit ran against the current working tree based on `9e33d13`, including local changes. Source was copied into an isolated Ubuntu workspace with generated trees, Git metadata, the archive and live disk excluded. The original image was separately copied. Rebuilds, writes, reboots and test-generated files stayed in disposable environments. The original image passed a SHA-256 comparison after the disk experiments. Its digest was `ae823623649c639fbb25ea8605f1a80ce8198b2410355082e275d44bc994e794`.

## Audit executions

`make -s test-all` returned exit status 0. The rows for its targets are breakdowns of the same suite. Counts describe test programs, with deliberate overlap between configurations. Exact program lists and script messages follow.

| Test | Purpose | Command in isolated checkout | Actual result | Status |
|---|---|---|---|---|
| ELF, primary and legacy | Entry, ISA, ABI, sections, symbols and freestanding runtime | `make -s inspect` and `make -s PROFILE=legacy inspect` | Both ELF inspections reported PASS | Passed |
| CLI integration | Editing, file errors, persistence, IPC and applications | `make test-shell` | Three boots, IPC sum 10 and scheduler PASS | Passed |
| Native primary | Arithmetic, strings, syscalls, time, interrupts, context, memory, scheduler, devices, desktop, lab and churn | `make test-cli` | 25 listed test programs completed | Passed |
| Legacy | Compatibility regressions | `make test-legacy` | 9 listed programs completed | Passed |
| Block | VirtIO disk transfers | `make test-block` | hardware_block passed on disposable image | Passed |
| GPU and desktop | Display, events, terminal, windows, controls and applications | `make test-gui` | graphics_gpu and five Python scripts completed. Three desktop reboots, 12 window lifecycles | Passed |
| Terminal apps | Game input, exit, cancellation and missing screen | `make test-terminal-apps` | 20 alternating exits/cancellations restored terminal | Passed |
| Advanced boot | S-mode, Sv32, ECALL, IPIs | `make test-vm` | 1, 2 and 4 harts passed independently | Passed |
| Release | Optimized boot | `make test-release` | Kernel check and serial shell reached | Passed |
| Debug | QEMU GDB stub | `make test-debug` | Halt, registers, memory, boot breakpoint | Passed |
| Presentation | Serial PTY, resize, ANSI, memory, lab, file and second boot | `python3 tests/demo_session.py original.img` | Demo PASS, file read after reboot | Passed |
| Instruction encoding | Cross-check assembler and objdump | `python3 tests/instruction_encoding.py` | 13 words, expected prefix matched | Passed |
| Standalone GPU/input | Pixel samples, keyboard and tablet | Build sequence below then `python3 tests/graphics_qmp.py` | Initial shell boot failed the harness. Corrected test ELF passed | Passed on retry |
| Additional serial probes | Race and cache variants | `tests/demo_session.py` run helper on extra image copy | 1 versus 2 increments, both seq traces 3 hits and 5 misses | Observed |
| Invalid cache selector | Check unsupported input | `archlab cache 64 16 1 lru wb alloc conflict` | Usage line exceeded the PTY helper's 79-column limit | Failed width assertion |

The initial `theme on extra` error and the unconfirmed `format` warning in the successful presentation transcript are expected validation checks. The single word `hello` after `theme off` is the response to the omitted cursor-edit sequence.

The last command is outside supported syntax. Do not cite it as a working conflict workload. The separate supported seq trace demonstrates mapping conflicts. No project code was changed to suppress this finding.

### Standalone graphics reproduction

A direct ELF target initially ran the normal shell and timed out waiting for `Testing phase7_input(render)`. Passing the test name with stale output was insufficient. The following sequence prepared the serial support objects, forced relinking and produced a test containing the phase7_input marker. Run in an isolated tree.

```bash
make -s TEST_NAME=graphics_input OUTPUT_DEV=2 build/rv32ima/obj-virt-2-tick16/{assert,helpers,test_graphics_input}.o
make -s -B TEST_NAME=graphics_input OUTPUT_DEV=2 build/rv32ima/test_graphics_input.elf
python3 tests/graphics_qmp.py
```

### Selected suite output and standalone graphics result

```text
IPC demo PASS: 4 messages, sum=10
scheduler demo PASS
block test PASS
CLI editing, disk, paths, capacity and three boots PASS
Testing phase5(LR/SC compare mismatch): 0xa=>0xa	[OK]
Testing phase5(LR/SC failed unchanged): 0xa=>0xa	[OK]
Testing phase5(LR/SC compare success): 0xa=>0xa	[OK]
Testing phase5(LR/SC changed): 0x19=>0x19	[OK]
Testing phase11 stress(thirty workers created and terminated): 0x0=>0x0	[OK]
All tests passed: bit32 buffer math32 math64 rtc string syscall time irq context reflection scheduler scheduler_policy scheduler_block scheduler_aging scheduler_api memory hardware system_services virtio_graphics desktop calculator architecture_lab memmove kernel_stress
All tests passed: bit32 buffer math32 math64 rtc string syscall time irq
All tests passed: hardware_block
All tests passed: graphics_gpu
Graphical terminal history and scrollback passed
Window minimize, restore, resize, and close passed
Mouse keypad digits and 8+2=10 passed
Mouse sign toggle and negative result passed
Mouse arithmetic, decimal, percent, reciprocal, square, clear entry and backspace passed
Programmer tab and hexadecimal bit operation passed
Minimum-size calculator keypad and bottom row passed
Editor multiline, navigation, Delete, clipboard, undo/redo and save passed
Editor Save As and Open passed
Window maximize passed
GUI native shell, archive app, scrollback and disk commands passed
Archive pagination, launch and graphical pipeline/cache updates passed
Clock, uptime, stopwatch, countdown and pause passed
Desktop reboot, input, persistent file and archive passed 1
Desktop reboot, input, persistent file and archive passed 2
Desktop reboot, input, persistent file and archive passed 3
Native lab encoding, ALU, datapath, pipeline, hazards, branch, cache, allocation, atomic, counters and trace passed
GUI Architecture Lab pipeline, cache contents, code, registers, memory, live, branch, allocation, performance and datapath views passed
Phase 11 GUI/disk stress PASS: 8 create/remove cycles, 12 window lifecycles, 80 rapid keys, 8-second soak
20 alternating game exits/cancellations restored the terminal
Terminal apps PASS: readable status, Snake/Tetris, no-screen errors
Phase 10 advanced RV32 QEMU 1-hart profile PASS: S-mode, Sv32 permissions, ECALL, M/S IPIs, {0: 16}
Phase 10 advanced RV32 QEMU 2-hart profile PASS: S-mode, Sv32 permissions, ECALL, M/S IPIs, {0: 4, 1: 12}
Phase 10 advanced RV32 QEMU 4-hart profile PASS: S-mode, Sv32 permissions, ECALL, M/S IPIs, {0: 2, 1: 2, 2: 2, 3: 10}
Phase 11 release ELF boot PASS: kernel check and serial shell
Phase 11 QEMU GDB-stub PASS: halt, registers, memory, boot breakpoint
QEMU screenshot: 640x480, sampled guest RGB pixels match
VirtIO keys, text, modifiers, tablet motion, buttons, and wheel: guest assertions passed
```

## Coverage and unexecuted items

`Makefile` is the execution authority. The existing [final QA](../FINAL_QA_REPORT.md), [CLI](../CLI_TEST_RESULTS.md), [GUI](../GUI_TEST_REPORT.md), [applications](../APPLICATION_TEST_REPORT.md) and [debug notes](../PHASE11_DEBUGGING.md) describe other runs. An archived claim does not give a new test a pass. UART received bytes in the PTY and CLI sessions. This is narrower than a dedicated UART saturation test. Terminal and desktop tests used automated input. No fresh manual visual sign-off, physical board run, real hardware timing measurement or production security assessment took place.

### Script inventory

| Python file in tests/ | Role and execution |
|---|---|
| [architecture_qmp.py](../../tests/architecture_qmp.py) | Lab command checks and graphical views via test-gui |
| [cli_session.py](../../tests/cli_session.py) | Editing, storage and boots via test-shell |
| [debug_stub.py](../../tests/debug_stub.py) | Remote debug protocol via test-debug |
| [demo_session.py](../../tests/demo_session.py) | Presentation and extra probes, directly run |
| [desktop_qmp.py](../../tests/desktop_qmp.py) | Desktop interaction via test-gui |
| [desktop_stress.py](../../tests/desktop_stress.py) | Soak and window churn via test-gui |
| [graphics_qmp.py](../../tests/graphics_qmp.py) | Dedicated input and pixel test, directly run after corrected build |
| [gui_apps_qmp.py](../../tests/gui_apps_qmp.py) | Shell, files, clock and reboot checks via test-gui |
| [gui_rework_qmp.py](../../tests/gui_rework_qmp.py) | Window and application interaction via test-gui |
| [inspect_elf.py](../../tests/inspect_elf.py) | Both profiles via inspect |
| [instruction_encoding.py](../../tests/instruction_encoding.py) | Independent GNU assembler check, directly run |
| [ppm_to_png.py](../../tests/ppm_to_png.py) | Image conversion helper, no independent test result claimed |
| [release_boot.py](../../tests/release_boot.py) | Optimized boot via test-release |
| [supervisor_qemu.py](../../tests/supervisor_qemu.py) | Advanced profiles via test-vm |
| [terminal_apps_qemu.py](../../tests/terminal_apps_qemu.py) | Text games via test-terminal-apps |

The following source files were outside the named ELF test runs. Their features may have integration coverage. No standalone pass is asserted for them. Some are fault probes that require checking the expected trap.

`test_ext_context.s`, `test_fault.s`, `test_nested.s`, `test_pmp.s`, `test_pmp_private.s`, `test_pmp_shell.s`, `test_pmp_task.c`, `test_shell.s`, `test_stack.s`, `test_system_services_fs.c`, `test_system_services_persist.c`, `test_system_services_spawn.c`, `test_terminal.c`, `test_uart.c`.

## Serial transcript

Actual PTY output follows. ANSI colors, prompts, trailing whitespace and the cursor-edit escape sequence are omitted from the presentation copy. Times, task counts, register addresses and switch counts are observations of one build and session. The format command without confirmation only emitted a warning. The second launch read the file created on the first. The additional probe used a fresh image copy.

### Presentation run

```text
Building SMKOS and the app archive for the serial console...
SMKOS: C kernel boot check passed
Welcome to RISC-V OS v0.1
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 13/16  Free slots: 3  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
SMKOS ready. Type help for commands.
theme on
ANSI color on for serial output
theme status
ANSI color on for serial output
theme on extra
Error: Unexpected extra argument.
Usage example: theme on|off|status  -  Serial ANSI colors
format
Formatting erases the writable disk. Type format yes to confirm.
about
SMKOS native RV32IMA educational OS
Architecture  RV32IMA + Zicsr + Zifencei
Platform      QEMU virt / one hart / Machine and User mode
Base project  ddrcode/riscv-os
cpuinfo
CPU INFORMATION
CPU: RISC-V 32-bit, hart 0
MISA flags (selected): A I M S U   (S/U indicate supported modes)
I integer   M multiply/divide   A atomic
platform
PLATFORM  /  QEMU
CPU      RV32IMA, one hart
Machine  virt
regs
Saved User Mode ECALL trap frame:
Reg   ABI    Hex          Unsigned decimal
x0    zero   0x00000000                  0
x1    ra     0x8000d170         2147537264
x2    sp     0x83fffaf0         2214591216
x3    gp     0x80034660         2147698272
x4    tp     0x00000000                  0
x5    t0     0x00000200                512
x6    t1     0x00000009                  9
x7    t2     0x00000001                  1
x8    s0     0x83fffb20         2214591264
x9    s1     0x00000000                  0
x10   a0     0x83fffc5c         2214591580
x11   a1     0x00000000                  0
x12   a2     0x00000000                  0
x13   a3     0x00000000                  0
x14   a4     0x00000000                  0
x15   a5     0x00000082                130
x16   a6     0x00000000                  0
x17   a7     0x00000000                  0
x18   s2     0x00000000                  0
x19   s3     0x00000000                  0
x20   s4     0x00000000                  0
x21   s5     0x00000000                  0
x22   s6     0x00000000                  0
x23   s7     0x00000000                  0
x24   s8     0x00000000                  0
x25   s9     0x00000000                  0
x26   s10    0x00000000                  0
x27   s11    0x00000000                  0
x28   t3     0x00000000                  0
x29   t4     0x00000000                  0
x30   t5     0x00000000                  0
x31   t6     0x00000000                  0
next_pc=0x80008754
decode 0x002081b3
INSTRUCTION DECODE
0x002081b3  add  R-type   opcode=0110011
funct7   rs2    rs1    funct3  rd     opcode
0000000  00010  00001  000     00011  0110011
rd=x3  rs1=x1  rs2=x2  register ALU result
archlab encode addi 1 2 12
ARCHITECTURE LAB
I-type  rd=x1 (ra)  rs1=x2 (sp)  immediate=12
imm[11:0]     rs1    funct3  rd     opcode
000000001100  00010  000     00001  0010011
ENCODED: 0x00c10093 bits=0000_0000_1100_0001_0000_0000_1001_0011
archlab compiler
ARCHITECTURE LAB
GNU RV32 cross-compiler output (object excerpts, up to six instructions)

C lab_arithmetic: return (a+b)*3-b;
  0: 00b50533 add a0,a0,a1
  4: 00151793 slli a5,a0,0x1
  8: 00a78533 add a0,a5,a0
  c: 40b50533 sub a0,a0,a1
  10: 00008067 ret
  a0 and a1 carry inputs. The result returns in a0.

C lab_loop: for (i=0; i<count; ++i) sum+=i;
  14: 00050713 mv a4,a0
  18: 00a05e63 blez a0,34 <.L5>
  1c: 00000793 li a5,0
  20: 00000513 li a0,0
  A branch tests the bound as the index and sum change.

C lab_condition: return a>b ? a-b : b-a;
  3c: 00a5d663 bge a1,a0,48 <.L8>
  40: 40b50533 sub a0,a0,a1
  44: 00008067 ret
  The comparison selects the order of subtraction.

C lab_array_pointer: for(int i=0;i<count;++i)sum+=values[i];
  50: 02b05463 blez a1,78 <.L13>
  54: 00050793 mv a5,a0
  58: 00259593 slli a1,a1,0x2
  5c: 00b506b3 add a3,a0,a1
  60: 00000513 li a0,0
  Each 32-bit load reads one element. The stride is four bytes.

C lab_structure: return value.x+value.y;
  80: ff010113 addi sp,sp,-16
  84: 00b50533 add a0,a0,a1
  88: 01010113 addi sp,sp,16
  8c: 00008067 ret
  The two integer fields arrive in argument registers.

C lab_call: return lab_arithmetic(a,2)+lab_condition(a,4);
  90: ff010113 addi sp,sp,-16
  94: 00112623 sw ra,12(sp)
  98: 00812423 sw s0,8(sp)
  9c: 00912223 sw s1,4(sp)
  a0: 00050493 mv s1,a0
  a4: 00200593 li a1,2
  The caller saves ra so it can return after nested calls.

C lab_recursion: return n<2?n:n*lab_recursion(n-1);
  dc: ff010113 addi sp,sp,-16
  e0: 00112623 sw ra,12(sp)
  e4: 00812423 sw s0,8(sp)
  e8: 00050413 mv s0,a0
  ec: 00100793 li a5,1
  f0: 00a7cc63 blt a5,a0,108 <.L22>
  The base case ends recursion. Multiply combines the results.
Register choices and instructions change with optimization settings.
csr
Machine CSR snapshot during authorized User ECALL:
misa         0x40141101   ISA and supported extensions
mtvec        0x800007e1   Trap vector base and mode
mie          0x00000880   Enabled machine interrupts
mip          0x00000000   Pending machine interrupts
mstatus      0x00000080   Saved privilege and interrupt state
mcycleh      0x000000a4   Cycle counter, high 32 bits
mcycle       0x52807631   Cycle counter, low 32 bits
minstreth    0x000000a4   Retired instructions, high 32 bits
minstret     0x52808cb1   Retired instructions, low 32 bits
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
ps
TASKS
ID  Name             State         CPU ticks   Priority
0   shell            running              4          1
1   idle             ready               15          0
sched-demo
NATIVE  /  Round-robin scheduling
Recent live events  /  timestamps are QEMU mcycle low
tick 35  timer IRQ on task 2  entry=2259815552  pre-mret=2260136672
tick 36  saved task 2@2260022114  selected task 0@2260033856
tick 36  saved task 0@2260270686  selected task 2@2260277456
tick 36  timer IRQ on task 2  entry=2303365597  pre-mret=2303645641
tick 37  saved task 2@2303536057  selected task 0@2303545239
tick 37  saved task 0@2303757453  selected task 2@2303761821
tick 37  timer IRQ on task 2  entry=2347199588  pre-mret=2347518886
tick 38  saved task 2@2347400914  selected task 0@2347411432
tick 38  saved task 0@2347652246  selected task 2@2347657856
tick 38  timer IRQ on task 2  entry=2390919902  pre-mret=2391204056
tick 39  saved task 2@2391096998  selected task 0@2391107992
tick 39  saved task 0@2391311566  selected task 2@2391316292
tick 39  timer IRQ on task 2  entry=2434642548  pre-mret=2434912464
tick 40  saved task 2@2434811062  selected task 0@2434822938
tick 40  saved task 0@2435012228  selected task 2@2435016640
tick 40  saved task 2@2443632864  selected task 0@2443639468
User code observed sleeper task 5 resumed at tick 24
Elapsed ticks=20
Six native tasks completed:
counter=200000
cpu checksum=4165725152
clock samples=3
RTC seconds=1798090433
sleeper ticks=3
producer sum=210
consumer sum=210
context switches=55
CPU use percent=60
2 counter cpu/wait/turnaround/response: 20/0/20/0
3 cpu cpu/wait/turnaround/response: 0/1/1/1
4 clock cpu/wait/turnaround/response: 0/1/7/1
5 sleeper cpu/wait/turnaround/response: 0/1/4/1
6 producer cpu/wait/turnaround/response: 0/3/3/1
7 consumer cpu/wait/turnaround/response: 0/1/3/1
scheduler demo PASS
sched stats
SCHEDULER
Policy  round robin
Task times in ticks  /  turn = turnaround, resp = first response
ticks=42 busy=25 idle=17 switches=89 use%=59 policy=0
0 shell state=running cpu=5 wait=20 turn=- resp=0
1 idle state=ready cpu=17 wait=0 turn=- resp=1
2 counter state=terminated cpu=20 wait=0 turn=20 resp=0
3 cpu state=terminated cpu=0 wait=1 turn=1 resp=1
4 clock state=terminated cpu=0 wait=1 turn=7 resp=1
5 sleeper state=terminated cpu=0 wait=1 turn=4 resp=1
6 producer state=terminated cpu=0 wait=3 turn=3 resp=1
7 consumer state=terminated cpu=0 wait=1 turn=3 resp=1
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
devices
EXTERNAL INTERRUPTS  /  PLIC 0x0c000000
Total IRQs=53  UART=50  Block=3
TIMER  /  CLINT 0x02000000
Ticks=50  Interval=16 ms  Tick uptime=800 ms
RTC 0x00101000  Unix seconds=1798090433
UART  /  NS16550A 0x10000000  Serial console
Receive IRQs=50  Dropped bytes=0
VIRTIO  /  Block storage  MMIO slots 0x10001000..0x10008000
Online  Sectors=2048  Reads=3  Writes=0  Errors=0
uart
UART  /  NS16550A 0x10000000  Serial console
Receive IRQs=52  Dropped bytes=0
virtio
VIRTIO  /  Block storage  MMIO slots 0x10001000..0x10008000
Online  Sectors=2048  Reads=3  Writes=0  Errors=0
diskinfo
STORAGE  /  SFS
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 13/16  Free slots: 3  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
mkdir ca339
Directory created.
cd ca339
pwd
/ca339
touch note
OK /ca339/note
write note Hello RV32
OK /ca339/note
cat note
Hello RV32
ls -l
Directory /ca339
FILE  note  10 B
stat note
File /ca339/note
Disk  bytes: 10
df
STORAGE  /  SFS
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 15/16  Free slots: 1  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
disk mounted=1 files=15/16
archlab alu 5 3
ARCHITECTURE LAB
Native RV32 operands   A=5   B=3
LIVE RV32 add=0x00000008  signed=8
LIVE RV32 sub=0x00000002  signed=2
LIVE RV32 and=0x00000001  signed=1
LIVE RV32 or=0x00000007   signed=7
LIVE RV32 xor=0x00000006  signed=6
LIVE RV32 sll=0x00000028  signed=40
LIVE RV32 sra=0x00000000  signed=0
LIVE RV32 slt=0x00000000  signed=0
LIVE RV32 sltu=0x00000000 signed=0
LIVE RV32 mul=0x0000000f  signed=15
LIVE RV32 div=0x00000001  signed=1
LIVE RV32 rem=0x00000002  signed=2
LIVE RV32 not=0xfffffffa  signed=-6
archlab datapath 0x002081b3
ARCHITECTURE LAB
SIMULATED datapath for add
IR=0x002081b3   R-type   opcode=0x00000033   register ALU result
x1=0x00000005  x2=0x00000003  Before WB  x3=0x00000000
RegWrite=1 ALUSrc=0 MemRead=0 MemWrite=0 MemToReg=0 Branch=0 Jump=0
IF  PC=0x00000000 ALU=0x00000000 MDR=0x00000000 NEXT=0x00000004
ID  PC=0x00000000 ALU=0x00000000 MDR=0x00000000 NEXT=0x00000004
EX  PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
MEM PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
WB  PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
SIMULATED x3=0x00000008 memory[0]=0x12345678 cycles=5
archlab pipeline stall
ARCHITECTURE LAB
SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB
hazard mode=stall
Cycle   IF       ID       EX       MEM      WB       Events
1       addi     -        -        -        -
2       addi     addi     -        -        -
3       add      addi     addi     -        -
4       sw       add      addi     addi     -        STALL
5       sw       add      -        addi     addi     STALL
6       sw       add      -        -        addi
7       lw       sw       add      -        -        STALL
8       lw       sw       -        add      -        STALL
9       lw       sw       -        -        add
10      add      lw       sw       -        -
11      -        add      lw       sw       -        STALL
12      -        add      -        lw       sw       STALL
13      -        add      -        -        lw
14      -        -        add      -        -
15      -        -        -        add      -
16      -        -        -        -        add
Total cycles=16
SIMULATED retired=6 stalls=6 forwards=0 faults=0
structural=0 predictions=0 misses=0 x3=8 x5=16
SIMULATED CPI=2.67 IPC=0.38
archlab pipeline forward
ARCHITECTURE LAB
SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB
hazard mode=forward
Cycle   IF       ID       EX       MEM      WB       Events
1       addi     -        -        -        -
2       addi     addi     -        -        -
3       add      addi     addi     -        -
4       sw       add      addi     addi     -
5       lw       sw       add      addi     addi     FORWARD x2
6       add      lw       sw       add      addi     FORWARD x1
7       -        add      lw       sw       add      STALL
8       -        add      -        lw       sw
9       -        -        add      -        lw       FORWARD x1
10      -        -        -        add      -
11      -        -        -        -        add
Total cycles=11
SIMULATED retired=6 stalls=1 forwards=4 faults=0
structural=0 predictions=0 misses=0 x3=8 x5=16
SIMULATED CPI=1.83 IPC=0.55
archlab cache 64 16 1 lru wb alloc repeat
ARCHITECTURE LAB
SIMULATED software cache, write-back/write-allocate
capacity=64 block=16 ways=1
sets=4 replacement=LRU
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 W tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
SIMULATED hits=7 misses=1 evictions=0 memory writes=0
hit%=87.50 AMAT centicycles=225
set=0 way=0 valid=1 dirty=1 tag=0x00000000
  bytes=0x000000a5 0x00000001 0x00000002 0x00000003
set=1 way=0 valid=0 dirty=0 tag=0x00000000
set=2 way=0 valid=0 dirty=0 tag=0x00000000
set=3 way=0 valid=0 dirty=0 tag=0x00000000
archlab cache 64 16 2 lru wb alloc repeat
ARCHITECTURE LAB
SIMULATED software cache, write-back/write-allocate
capacity=64 block=16 ways=2
sets=2 replacement=LRU
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 W tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
SIMULATED hits=7 misses=1 evictions=0 memory writes=0
hit%=87.50 AMAT centicycles=225
set=0 way=0 valid=1 dirty=1 tag=0x00000000
  bytes=0x000000a5 0x00000001 0x00000002 0x00000003
set=0 way=1 valid=0 dirty=0 tag=0x00000000
set=1 way=0 valid=0 dirty=0 tag=0x00000000
set=1 way=1 valid=0 dirty=0 tag=0x00000000
archlab calc cpi 200 400
ARCHITECTURE LAB
Retired instructions=200 cycles=400
SIMULATED CPI=2.00 IPC=0.50
theme off
ANSI color off
hello
Building SMKOS and the app archive for the serial console...
SMKOS: C kernel boot check passed
Welcome to RISC-V OS v0.1
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 15/16  Free slots: 1  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
SMKOS ready. Type help for commands.
cat /ca339/note
Hello RV32
Demo PASS including resize, arithmetic, ANSI and second boot
```

### Additional probes

```text
Building SMKOS and the app archive for the serial console...
SMKOS: C kernel boot check passed
Welcome to RISC-V OS v0.1
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 13/16  Free slots: 3  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
SMKOS ready. Type help for commands.
hw atomic
HARDWARE
unprotected=1 atomic=2
archlab cache 64 16 1 lru wb alloc seq
ARCHITECTURE LAB
SIMULATED software cache, write-back/write-allocate
capacity=64 block=16 ways=1
sets=4 replacement=LRU
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000010 R tag=0x00000000 index=1 offset=0 miss
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000040 W tag=0x00000001 index=0 offset=0 miss
addr=0x00000080 R tag=0x00000002 index=0 offset=0 miss
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
SIMULATED hits=3 misses=5 evictions=3 memory writes=1
hit%=37.50 AMAT centicycles=725
set=0 way=0 valid=1 dirty=0 tag=0x00000000
  bytes=0x00000000 0x00000001 0x00000002 0x00000003
set=1 way=0 valid=1 dirty=0 tag=0x00000000
  bytes=0x00000010 0x00000011 0x00000012 0x00000013
set=2 way=0 valid=0 dirty=0 tag=0x00000000
set=3 way=0 valid=0 dirty=0 tag=0x00000000
archlab cache 64 16 2 lru wb alloc seq
ARCHITECTURE LAB
SIMULATED software cache, write-back/write-allocate
capacity=64 block=16 ways=2
sets=2 replacement=LRU
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
addr=0x00000010 R tag=0x00000000 index=1 offset=0 miss
addr=0x00000000 R tag=0x00000000 index=0 offset=0 hit
addr=0x00000040 W tag=0x00000002 index=0 offset=0 miss
addr=0x00000080 R tag=0x00000004 index=0 offset=0 miss
addr=0x00000000 R tag=0x00000000 index=0 offset=0 miss
addr=0x00000004 R tag=0x00000000 index=0 offset=4 hit
SIMULATED hits=3 misses=5 evictions=2 memory writes=1
hit%=37.50 AMAT centicycles=725
set=0 way=0 valid=1 dirty=0 tag=0x00000004
  bytes=0x00000080 0x00000081 0x00000082 0x00000083
set=0 way=1 valid=1 dirty=0 tag=0x00000000
  bytes=0x00000000 0x00000001 0x00000002 0x00000003
set=1 way=0 valid=1 dirty=0 tag=0x00000000
  bytes=0x00000010 0x00000011 0x00000012 0x00000013
set=1 way=1 valid=0 dirty=0 tag=0x00000000
pmp
PMP CSR snapshot for current task:
pmpcfg0=0x00180018 pmpcfg1=0x00000000 pmpcfg2=0x00001f00
pmpaddr0=0x20087fff pmpaddr9=0x207fffff
```
