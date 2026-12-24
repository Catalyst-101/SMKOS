# Shell, storage, desktop and programs

## Following a command

`src/shell.s::shell_init` starts the command loop. `kernel/command_shell.c::shell_read_line` handles editing, cursor movement, history and the foreground input path. Assembly `exec_cmd`, `split_cmd` and `parse_cmd` dispatch built-ins or named archive programs. `phase6_shell_cmd` handles extended commands in C. The editor can service GUI requests while awaiting foreground input. A shell command may invoke multiple system calls. `help NAME` returns usage guidance.

### Command catalogue

Examples and descriptions below come from the primary `usage` table. The grouping is editorial. Some lines contain alternatives separated by a vertical bar. Use one alternative at a time. **Formatting erases storage.** The format confirmation below is included only for documentation. Run destructive file, power or task commands only in a disposable environment.

#### Console and session

| Example | Behavior |
|---|---|
| `cls` | Clear display |
| `prompt $` | Change prompt marker |
| `print hello` | Print text |
| `screenmode 1` | Text width 0 or 1 |
| `help mkdir` | List commands or explain one |
| `clear` | Clear display |
| `about` | System description |
| `version` | System version |
| `echo hello` | Print text |
| `history` | Last eight commands |
| `reboot` | Restart guest |
| `shutdown` | Exit QEMU |
| `theme on\|off\|status` | Serial ANSI colors |
| `settings` | Prompt and color |
| `gui` | Check desktop availability |

#### Time and tasks

| Example | Behavior |
|---|---|
| `sched stats` | Statistics or rr fcfs prio pprio |
| `date` | Read clock |
| `uptime` | Ticks and elapsed time |
| `ps` | List tasks |
| `tasks` | List tasks |
| `sleep 10` | Wait in ticks |
| `scheduler rr` | Same options as sched |
| `top` | Task snapshot |
| `spawn spawn-a.elf` | Launch background ELF |
| `kill 3` | Stop worker by task ID |
| `priority 3 10` | Set worker priority 0-255 |

#### CPU and devices

| Example | Behavior |
|---|---|
| `platform` | Show platform |
| `hw stats` | stats atomic or test (compares two reads of sector zero) |
| `cpuinfo` | CPU and ISA extensions |
| `interrupts` | Interrupt counters |
| `devices` | Device counters |
| `syscalls` | ECALL counters |
| `uart` | UART and IRQ statistics |
| `virtio` | Device statistics |
| `timer` | Timer statistics |
| `regs` | Saved User registers |
| `csr` | Machine control registers |
| `pmp` | Memory protection registers |
| `benchmark` | 100000 atomic increments |

#### Memory

| Example | Behavior |
|---|---|
| `mem map` | map stats blocks stack dump endian test |
| `memmap` | Memory regions |
| `meminfo` | Heap and pages |
| `heapinfo` | Allocator statistics |
| `stackinfo` | Task stack |
| `memdump 0x80000000` | Read 16 allowed bytes |

#### Files and directories

| Example | Behavior |
|---|---|
| `diskinfo` | Disk and filesystem state |
| `ls -l /` | List current or specified directory |
| `cat note` | Read text |
| `touch note` | Create without truncating |
| `write note Hello world` | Create or replace text |
| `rm note` | Remove writable file |
| `df` | Storage slots and capacity |
| `pwd` | Working directory |
| `cd ..` | Change directory using / . or .. |
| `cp note copy` | Copy to new file |
| `mv copy moved` | Move to new file |
| `format yes` | Erase attached disk and initialize SFS2 |
| `mkdir -p a/b` | Create directory, optional -p for parents |
| `rmdir a/b` | Remove empty directory |
| `disk` | Show storage status |
| `stat note` | Inspect type, source and size |
| `append note text` | Add text to an existing file |

#### Programs and lab

| Example | Behavior |
|---|---|
| `decode 0x002081b3` | Instruction fields |
| `disasm 0x80000000` | Inspect four instruction words |
| `run hello-c` | Run TAR app with optional arguments |
| `archlab help` | Native observations and simulated models |



### Applications and aliases

| Command | Mechanism and demonstration |
|---|---|
| `run hello-asm`, `run hello-c Saad` | Foreground programs show the assembly and C application boundary. |
| `run ls`, `run date` | Explicit archive selection when a name overlaps a shell built-in. |
| `fbdump` | Raw framebuffer utility with output-mode constraints. |
| `spawn spawn-a.elf`, `spawn spawn-b.elf` | ELF loader creates independently scheduled workers. Inspect returned task IDs with `ps`. |
| `ipc-demo` | Four guest messages, sum 10. Each task has a four-entry mailbox with sender, size and up to 32 data bytes. |
| `sched-demo`, `sched-demo cancel` | Native six-worker run or cancellation path. Use the serial session. |
| `sched-lab 0:5,1:3,2:1` | Simulate scheduling on supplied arrivals and bursts. |
| `snake`, `tetris` | Text-screen apps. Use WASD for Snake. Tetris uses A/D, W, S and Space. See [command guide](../CLI_COMMAND_REFERENCE.md) for controls. |
| `archlab` | Invokes arch-lab. Use `encode`, `decode`, `alu`, `compiler`, `bits`, `regs`, `live`, `memory`, `trace`, `sync`, `alloc`, `perf`, `model`, `datapath`, `hazards`, `branch`, `pipeline`, `cache`, `calc` or `bench`. See [worked examples](ARCHITECTURE_LAB.md). |

## File and program paths

The archive is a read-only TAR on flash. A binary member contains instructions or ELF data. Printing arbitrary member bytes as text can display meaningless glyphs. The Files component distinguishes archive selection and launching from writable disk text operations. `sysfn_run` uses the legacy foreground window. The separate ELF path in `kernel/system_services.c` checks the image and destination, loads segments, synchronizes instruction fetch and creates a worker. A source directory alone does not prove that the archive contains the executable.

SFS2 uses VirtIO block. The measured image has 2048 sectors of 512 bytes. Sixteen entries share the file and directory budget. Data sectors 2-17 each provide at most 512 bytes per file. Two metadata sectors follow. An entry carries a 52-byte name buffer, size and state. Paths allow 51 characters total and 19 per component. The shell resolves relative paths, dot components and parents before kernel validation. `valid_path` rejects malformed stored components. Four descriptors are available per task. The SFS1 magic still appears in the implementation. Inspect version fields when identifying the on-disk format.

### From a shell write to durable read-back

`headers/system_services.h` assigns P6_OPEN through P6_SEEK to 112-116. The service layer checks flags, caller buffers, descriptor ownership and offsets. An open can select a writable disk entry or fall back to a read-only archive member. The write path updates a sector through `virtio_block_write` and persists changed entry sizes. `disk_flush` writes directory halves to sectors 18 and 19. A failed metadata write clears the mounted flag and records a disk error. Close releases the descriptor. On the next boot `phase6_init` reads the disk and reconstructs the in-memory directory. The old SFS1 reader handles 32-byte records separately. A successful clean reboot verifies persistence for the example. Atomic recovery after an interrupted two-sector update remains unverified.

Thus 1 MiB raw capacity does not mean 1 MiB available to files. Even with all 16 entries used as files the data ceiling is 8192 bytes. The demo started with three free entries, created a directory and file, read back Hello RV32 and recovered it after booting the copy again.

## Graphical path

```mermaid
flowchart LR
  K[VirtIO key and tablet events] --> I[Input buffers and event ring]
  I -->|P7_INPUT| U[U-mode desktop_task]
  U -->|P8_RENDER| D[Machine service checks and copies state]
  D --> R[desktop_render.c]
  R --> F[framebuffer.c drawing buffer]
  F --> G[GPU backing memory]
  G --> Q[Transfer and flush to QEMU scanout]
  U -->|request| S[Foreground shell poll]
  S -->|captured reply| U
```

`phase8_autostart` creates the desktop at priority 20 when available. `desktop_task` opens Terminal and Monitor, handles batches of up to 32 events, refreshes statistics on a tick interval and submits dirty state. `headers/desktop.h` bounds four window slots across eight app types. Focus, z-order, title controls, movement, minimize, maximize and resize are managed inside the desktop. Windows share a task. `kernel/desktop.c::phase8_ecall` handles the protected render and capture requests. Rendering uses clipped drawing, text, controls and compositing in guest RAM. `kernel/virtio_graphics.c` transfers the updated image.

| Component | Implementation and interaction |
|---|---|
| Terminal | `desktop_shell_poll` consumes a synchronized request on the foreground stack, invokes `exec_cmd` and reads captured output in chunks. `gui_limit` directs screen games to CLI, the six-worker demo to serial and limits session controls. |
| Monitor | `refresh_stats` obtains scheduler, memory and device snapshots. A value can change before the next repaint. |
| Calculator | `kernel/calculator.c::p8_calc_decimal` parses and formats decimal operations. Desktop handlers manage entry, keypad and programmer operations. QMP checked negative and hexadecimal cases. |
| Editor | Input handlers modify a bounded buffer with cursor, selection, clipboard and undo state. Save and Open use guest storage services, subject to the file size limit. |
| Files | `file_refresh` and event handlers page through archive or disk entries. Archive launch and disk changes have different permissions. |
| Clock | RTC seconds drive elapsed time for stopwatch and countdown. Backward time rebases without unsigned underflow. Tick uptime is a separate estimate. Repaint delays can affect visible updates. |
| Settings | Loads preferences and applies desktop state. The serial theme command follows its own output path. |
| Architecture Lab | `lab_reset` and desktop events update model state, then redraw pipeline slots, cache lines, register, code and other views. [Lab analysis](ARCHITECTURE_LAB.md) distinguishes live observations and models. |

The main interaction logic is in `kernel/desktop_apps.c`. `kernel/desktop_render.c` draws the visual state. Existing [screenshots](../screenshots/desktop/) are historical presentation material. The automated assertions in this audit are a separate evidence source.
