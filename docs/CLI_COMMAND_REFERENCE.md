# SMKOS command reference

For the [CS-339 demonstration](CS339_DEMO.md), launch `make run-demo` from
Ubuntu. Use `theme on`, `theme status` and `theme off` inside the guest.
The text-screen launcher remains available for games.

Enter commands at the guest prompt. Use help NAME or NAME --help. Examples use single spaces. Names containing spaces use double quotes. Formatting erases the attached disk.

|Command|Example|Purpose and options|
|---|---|---|
|cls|`cls`|Clear display|
|prompt|`prompt $`|Change prompt marker|
|print|`print hello`|Print text|
|platform|`platform`|Show platform|
|screenmode|`screenmode 1`|Text width 0 or 1|
|sched|`sched stats`|Statistics or rr fcfs prio pprio|
|mem|`mem map`|map stats blocks stack dump endian test|
|hw|`hw stats`|stats atomic or test (compares two reads of sector zero)|
|help|`help mkdir`|List commands or explain one|
|clear|`clear`|Clear display|
|about|`about`|System description|
|version|`version`|System version|
|echo|`echo hello`|Print text|
|history|`history`|Last eight commands|
|date|`date`|Read clock|
|uptime|`uptime`|Ticks and elapsed time|
|ps|`ps`|List tasks|
|tasks|`tasks`|List tasks|
|cpuinfo|`cpuinfo`|CPU and ISA extensions|
|memmap|`memmap`|Memory regions|
|meminfo|`meminfo`|Heap and pages|
|heapinfo|`heapinfo`|Allocator statistics|
|stackinfo|`stackinfo`|Task stack|
|interrupts|`interrupts`|Interrupt counters|
|devices|`devices`|Device counters|
|diskinfo|`diskinfo`|Disk and filesystem state|
|syscalls|`syscalls`|ECALL counters|
|ls|`ls -l /`|List current or specified directory|
|cat|`cat note`|Read text|
|touch|`touch note`|Create without truncating|
|write|`write note Hello world`|Create or replace text|
|rm|`rm note`|Remove writable file|
|df|`df`|Storage slots and capacity|
|pwd|`pwd`|Working directory|
|cd|`cd ..`|Change directory using / . or ..|
|sleep|`sleep 10`|Wait in ticks|
|scheduler|`scheduler rr`|Same options as sched|
|uart|`uart`|UART and IRQ statistics|
|virtio|`virtio`|Device statistics|
|timer|`timer`|Timer statistics|
|top|`top`|Task snapshot|
|cp|`cp note copy`|Copy to new file|
|mv|`mv copy moved`|Move to new file|
|format|`format yes`|Erase attached disk and initialize SFS2|
|reboot|`reboot`|Restart guest|
|shutdown|`shutdown`|Exit QEMU|
|spawn|`spawn spawn-a.elf`|Launch background ELF|
|kill|`kill 3`|Stop worker by task ID|
|priority|`priority 3 10`|Set worker priority 0-255|
|regs|`regs`|Saved User registers|
|csr|`csr`|Machine control registers|
|pmp|`pmp`|Memory protection registers|
|memdump|`memdump 0x80000000`|Read 16 allowed bytes|
|decode|`decode 0x002081b3`|Instruction fields|
|disasm|`disasm 0x80000000`|Inspect four instruction words|
|benchmark|`benchmark`|100000 atomic increments|
|theme|`theme status`|Serial ANSI colors. Accepts on, off or status.|
|settings|`settings`|Prompt and color|
|run|`run hello-c`|Run TAR app with optional arguments|
|archlab|`archlab help`|Native observations and simulated models|
|gui|`gui`|Check desktop availability|
|mkdir|`mkdir -p a/b`|Create directory, optional -p for parents|
|rmdir|`rmdir a/b`|Remove empty directory|
|disk|`disk`|Show storage status|
|stat|`stat documents/note`|Show file source, type and bytes|
|append|`append note more text`|Add text to an existing file without an automatic separator|

## Input and paths

Use Up and Down for eight history entries and the unfinished line. Use Left,
Right, Delete, Backspace, Home, End, Ctrl+A/E, Ctrl+U/K, Ctrl+C, Ctrl+L
and Tab for unique command prefixes. Commands are limited to 127 ASCII bytes.
Use `help write` or `write --help`. Use `prompt $` to change the marker.
The prompt abbreviates long paths. `pwd` always prints the full path.

Use `cd /`, `cd ..`, `cd .`, absolute or relative paths. Quote a name
containing spaces. `write "my file" "hello world"` replaces the content.
`touch` preserves existing bytes. `cp` and `mv` require a new destination.
`rmdir` only removes empty, inactive directories. Disk limits are 16 entries
including directories, 19 bytes per component, 51 bytes per stored path,
and 512 bytes per file. The archive is read-only. `format yes` erases
the attached filesystem and accepts any capitalization of yes.

## Subcommands and applications

- `sched` and `scheduler` accept help, stats, rr, fcfs, prio and pprio.
  `sched rr` restores round robin. `sleep 10` waits ten scheduler ticks.
- `mem` accepts help, stats, map, stack, blocks, endian, test and
  `dump 0x80000000`. The self-test deliberately exercises invalid frees.
- `hw stats` shows timers and device counters. `hw atomic` runs two workers.
  `hw test` compares repeated sector reads. Use `make test-block` in Ubuntu for write testing.
- `hello-asm` and `hello-c Saad` run foreground programs. `run ls` and
  `run date` select the archive versions. `fbdump` depends on output mode.
  `spawn spawn-a.elf` and `spawn spawn-b.elf` start independent jobs.
  Use the returned ID with priority or kill while that task is active.
- `ipc-demo` checks four messages. `sched-demo` runs six workers.
  `sched-demo cancel` tests cleanup. `sched-lab 0:5,1:3,2:1` simulates scheduling.
- `snake` uses WASD. `tetris` uses A/D, W to rotate, S to fall and Space
  to drop. P pauses, R restarts after losing and Q exits. Use the text CLI.
- `archlab` invokes `arch-lab`. See [lab examples](PHASE9_ARCHITECTURE_LAB.md).
  Try `archlab decode 0x002081b3`, `archlab encode addi 1 2 12`, `archlab alu 5 3`,
  `archlab bits 255`, `archlab regs`, `archlab live`, `archlab memory 0x80000000`,
  `archlab trace`, `archlab compiler`, `archlab sync`, `archlab alloc` or `archlab perf`.
  Models include `archlab model 5 42`, `archlab datapath 0x002081b3`, `archlab hazards`,
  `archlab branch`, `archlab pipeline forward` (also none, stall, structural, predict)
  and `archlab cache 64 16 2 lru wb alloc repeat`. The cache accepts fifo/lru/random,
  wb/wt, alloc/noalloc and seq/repeat/random. Use `archlab calc cpi 200 400`
  or calc amdahl, amat, speedup, time, freq, period. Bench workloads are
  arithmetic, branch, sequential, random, calls, syscalls, context, copy and muldiv.
  Guest counters describe emulation. The pipeline and cache are teaching models.
