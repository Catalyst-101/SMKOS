# SMKOS CLI repair report

## A. Root causes

The serial shell tried to redraw the prompt with CR and BS through both
output devices. The guest text renderer copies these bytes as cells. Redrawing
a recalled line therefore printed another prompt. Its history also discarded
unfinished input. The old UART transcript shows the repeated prompt during
editing. The original user's exact full screen sequence was not independently
captured before repair. A separate serial-only screenmode switch caused a
store fault at address zero. The new guard rejects that operation.

The original CLI launcher only attached the TAR flash archive. No writable
VirtIO device existed unless the caller supplied a block image. The shell
reported a single unavailable error for missing files, a missing device and
an unmounted volume. The original SFS1 entries had no directory type. The
mkdir dispatcher always returned unsupported and pwd always printed root.
The game residue fix already existed at baseline. The old width-dependent
cache and hidden cells needed clearing on mode changes. The existing shared
Assembly reset was retained. No new game residue was reproduced.

## B. Command inventory and repair matrix

All names below ran in QEMU. Smoke means the named command returned control
or performed its power action. It does not certify every argument combination.
The [reference](CLI_COMMAND_REFERENCE.md) gives syntax and options.

|Command|Purpose|Previous problem or review|Cause and change|Main source|Evidence|
|---|---|---|---|---|---|
|cls|Clear display|Prompt, cursor or device handling|Use screen cursor API, guard missing framebuffer|command_shell.c, shell.s|UART and screen editing suite|
|prompt|Change prompt marker|Prompt, cursor or device handling|Use screen cursor API, guard missing framebuffer|command_shell.c, shell.s|UART and screen editing suite|
|print|Print text|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|platform|Show platform|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|screenmode|Text width 0 or 1|Prompt, cursor or device handling|Use screen cursor API, guard missing framebuffer|command_shell.c, shell.s|UART and screen editing suite|
|sched|Statistics or rr fcfs prio pprio|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|mem|map stats blocks stack dump endian test|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|hw|stats atomic or test (compares two reads of sector zero)|Sector zero overwrite|Compare two reads in interactive test|hardware.c|Read comparison and persistence|
|help|List commands or explain one|Incomplete help or stale output|Categorized help and output update|command_shell.c|UART smoke|
|clear|Clear display|Prompt, cursor or device handling|Use screen cursor API, guard missing framebuffer|command_shell.c, shell.s|UART and screen editing suite|
|about|System description|Incomplete help or stale output|Categorized help and output update|command_shell.c|UART smoke|
|version|System version|Incomplete help or stale output|Categorized help and output update|command_shell.c|UART smoke|
|echo|Print text|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|history|Last eight commands|Prompt, cursor or device handling|Use screen cursor API, guard missing framebuffer|command_shell.c, shell.s|UART and screen editing suite|
|date|Read clock|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|uptime|Ticks and elapsed time|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|ps|List tasks|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|tasks|List tasks|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|cpuinfo|CPU and ISA extensions|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|memmap|Memory regions|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|meminfo|Heap and pages|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|heapinfo|Allocator statistics|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|stackinfo|Task stack|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|interrupts|Interrupt counters|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|devices|Device counters|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|diskinfo|Disk and filesystem state|Device status and initialization unclear|Attach default image and report mount state, confirm format|Makefile, command_shell.c|Blank, mounted and missing disk|
|syscalls|ECALL counters|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|ls|List current or specified directory|Flat storage|Resolve canonical paths and typed directories|system_services.c, command_shell.c|Nested path checks|
|cat|Read text|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|touch|Create without truncating|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|write|Create or replace text|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|rm|Remove writable file|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|df|Storage slots and capacity|Device status and initialization unclear|Attach default image and report mount state, confirm format|Makefile, command_shell.c|Blank, mounted and missing disk|
|pwd|Working directory|Flat storage|Resolve canonical paths and typed directories|system_services.c, command_shell.c|Nested path checks|
|cd|Change directory using / . or ..|Flat storage|Resolve canonical paths and typed directories|system_services.c, command_shell.c|Nested path checks|
|sleep|Wait in ticks|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|scheduler|Same options as sched|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|uart|UART and IRQ statistics|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|virtio|Device statistics|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|timer|Timer statistics|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|top|Task snapshot|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|cp|Copy to new file|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|mv|Move to new file|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|format|Erase attached disk and initialize SFS2|Device status and initialization unclear|Attach default image and report mount state, confirm format|Makefile, command_shell.c|Blank, mounted and missing disk|
|reboot|Restart guest|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|shutdown|Exit QEMU|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|spawn|Launch background ELF|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|kill|Stop worker by task ID|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|priority|Set worker priority 0-255|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|regs|Saved User registers|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|csr|Machine control registers|Numeric states or terse labels|Add state names, ABI names or descriptions|command_shell.c|UART snapshot|
|pmp|Memory protection registers|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|memdump|Read 16 allowed bytes|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|decode|Instruction fields|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|disasm|Inspect four instruction words|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|benchmark|100000 atomic increments|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|theme|Serial ANSI on or off|Incomplete help or stale output|Categorized help and output update|command_shell.c|UART smoke|
|settings|Prompt and color|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|run|Run TAR app with optional arguments|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|archlab|Native observations and simulated models|No separate defect established|Retain handler, shared parser and help|shell.s, command_shell.c|QEMU smoke|
|gui|Check desktop availability|Duplicate error on absent GPU|Explain GUI launcher|command_shell.c|UART without GPU|
|mkdir|Create directory, optional -p for parents|Flat storage|Resolve canonical paths and typed directories|system_services.c, command_shell.c|Nested path checks|
|rmdir|Remove empty directory|Flat storage|Resolve canonical paths and typed directories|system_services.c, command_shell.c|Nested path checks|
|disk|Show storage status|Device status and initialization unclear|Attach default image and report mount state, confirm format|Makefile, command_shell.c|Blank, mounted and missing disk|
|stat|Show file source, type and bytes|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|
|append|Add text to an existing file without an automatic separator|Missing disk or path support|Check storage and resolve paths before file calls|command_shell.c|Disposable disk integration|

## C. New commands

The previously unsupported mkdir now creates directories. New names are
rmdir, stat, append and disk. See the command reference for examples.

## D. Keyboard

The guest keeps a 127-byte line, cursor, draft and eight-entry history.
Editing scrolls within a single row, using the screen cursor API or serial
redraw. Ctrl+C cancels and oversized input cancels on Enter. Tab completes
a unique built-in prefix. The graphical terminal has its own bounded editor.

## E. Storage

The primary CLI and GUI create smkos.img exclusively if absent. An explicit
BLOCK_IMAGE overrides the name. No image is formatted automatically.
The kernel checks the VirtIO device and SFS header. Format yes erases the
attached filesystem. SFS1 mounts read-only. Back up an old image before
reformatting. There is no automatic migration.

SFS2 keeps the SFS family signature and sets the version word to 2. Sector
zero holds the header. Sectors 2 through 17 hold data. Sectors 18 and 19
store 16 records of 64 bytes with canonical paths, size, type and owner.
The root is implicit. Directories consume slots. The maximum depth is 16
single-character directories, further bounded by 51 path bytes, 19 per
component. Files fit in one 512-byte sector. The shell keeps cwd and resolves
absolute paths, dot and parent references. The kernel checks the ancestor
records and blocks removal of nonempty directories. No journal or atomic
multi-sector recovery exists. Move uses copy then remove and needs a free
slot. The GUI lists up to eight file paths, abbreviates labels and keeps
the full path for operations. Directory navigation is in the CLI.

## F. QEMU output excerpts

The excerpts below omit unrelated rows. Addresses and counters vary.

### Before

~~~text
help
help: cls clear echo history date uptime ps cpuinfo memmap meminfo
      heapinfo stackinfo interrupts devices diskinfo syscalls
touch note
Unavailable or not found
write note Hello from SMKOS
Unavailable or not found
mkdir documents
Not supported
pwd
/
cpuinfo
CPU: RISC-V 32-bit, hart 0; extensions detected: A I M S U. Use csr for raw register values.
meminfo
Kernel heap: 0 of 131072 bytes used; 131040 bytes free after metadata.
Physical pages (4 KiB each): 495 free, 1 in use, 16 reserved. Use mem stats for details.
regs
Saved User Mode ECALL trap frame:
x0=0x00000000 x1=0x8000c3ac x2=0x83fffad0 x3=0x8002ca00
ps
0 shell state=2 ticks=0 priority=1
1 idle state=1 ticks=11 priority=0
df
disk mounted=0 files=0/16 max bytes/file=512
~~~

### After

~~~text
help
SMKOS commands - type help NAME for examples
General: help about version history echo print cls clear
Display: prompt screenmode settings theme gui
Files: pwd ls cd mkdir rmdir touch write append cat cp mv rm stat
format Yes
SFS2 formatted and mounted.
mkdir documents
/>
cd documents
/documents>
pwd
/documents
/documents>
touch note.txt
OK /documents/note.txt
/documents>
write note.txt Hello from SMKOS
OK /documents/note.txt
/documents>
touch note.txt
OK /documents/note.txt
/documents>
hw test
block test PASS
/documents>
cat note.txt
Hello from SMKOS
ls -l projects
Directory /documents/projects
FILE  example.txt  16 B
cpuinfo
CPU INFORMATION
CPU: RISC-V 32-bit, hart 0; extensions detected: A I M S U. Use csr for raw register values.
I integer   M multiply/divide   A atomic
meminfo
MEMORY INFORMATION
Kernel heap: 0 of 131072 bytes used; 131040 bytes free after metadata.
Physical pages (4 KiB each): 495 free, 1 in use, 16 reserved. Use mem stats for details.
regs
Saved User Mode ECALL trap frame:
x0=0x00000000 zero 0
x1=0x8000c64c ra 2147534412
ps
TASKS  ID / name / state / CPU ticks / priority
0 shell state=running ticks=0 priority=1
1 idle state=ready ticks=45 priority=0
df
VirtIO block capacity (512-byte sectors): 2048
Directory slots used: 16/16  Free slots: 0  Bytes per file: 512
SFS2 mounted, writable. TAR archive is read-only.
disk mounted=1 files=16/16
mkdir missing/sub
Error: Missing parent or invalid path (19 bytes per name, 51 total).
~~~

The second launcher boot and the shell after Snake, reconstructed from
positioned terminal glyphs, showed the following lines.

~~~text
/> cat docs/note
guest-ok
/> echo restored
restored
/>
~~~

## G. Testing summary

See [test results](CLI_TEST_RESULTS.md) for measured counts and gaps.
The original table had 62 entries, including the unsupported mkdir.
The updated table contains 66. Smoke results include expected rejections. The matrix groups 31 existing commands under repairs or presentation changes and 31 under retained handlers.

## H. Source changes

- src/shell.s and lib/screen.s handle dispatch, prompt storage and screen guards.
- kernel/command_shell.c handles editing, parsing, diagnostics, help and paths.
- kernel/system_services.c and headers/system_services.h implement SFS2.
- kernel/hardware.c detects block feature flags and performs safe read checks.
- kernel/desktop_apps.c, desktop.c and desktop_render.c handle GUI file paths.
- Makefile, advanced/Makefile and app rules reference descriptive source names.
  The original phase10 build targets remain available for compatibility.
- Tests, headers, Assembly sources and the disassembly helper use subsystem
  names. Existing numbered ABI constants and development history are retained.

## I. Command reference

See [all built-ins and app examples](CLI_COMMAND_REFERENCE.md).
