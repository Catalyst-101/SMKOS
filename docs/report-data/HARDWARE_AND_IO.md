# Hardware, I/O and synchronization

The guest accesses devices through memory-mapped registers. Drivers issue loads and stores at physical addresses. Device queues also use RAM visible to the emulated device. `headers/platforms/config-virt.s`, `src/platforms/virt.s` and the device probes are the address sources. The [QEMU virt board](https://www.qemu.org/docs/master/system/riscv/virt.html) supplies the platform.

| Device and region | Code | Path and consumer | Check |
|---|---|---|---|
| NS16550A at 0x10000000 | `src/drivers/uart_ns16550a.s`, `src/hal/uart.s`, `lib/buffer.s` | UART IRQ 10 drains received bytes into a 256-byte ring. Output polls transmit readiness. The shell consumes input and can idle while waiting. | `uart`, type several commands |
| CLINT at 0x02000000 | `src/irq.s` | Time and compare registers generate machine timer interrupts for scheduling, sleep and tick uptime. | `timer` |
| PLIC at 0x0c000000 | `src/drivers/plic.s`, `src/irq.s` | Set source priority, enables and threshold. Claim the hart 0 M-context source, dispatch and complete it. | `interrupts` |
| Goldfish RTC at 0x00101000 | `src/drivers/rtc_goldfish.s`, `src/hal/rtc.s`, `src/sysfn.s` | Read device time and convert to seconds/date for shell, Clock and demo workers. | `date`, `devices` |
| Flash archive at 0x22000000, 32 MiB window | `src/drivers/fs_tarfs.s`, `kernel/system_services.c` | Read headers and payloads of TAR programs/files. | `ls`, `run hello-c` |
| VirtIO block, MMIO slots 0x10001000 through 0x10008000 | `kernel/hardware.c` | Probe ID, negotiate features, configure queue, submit sector requests for SFS2. | `virtio`, `diskinfo` |
| VirtIO GPU, same slot range | `kernel/virtio_graphics.c`, `kernel/framebuffer.c` | GPU control queue creates a resource, attaches RAM, binds scanout, transfers changed pixels and flushes. | `make test-gui` |
| VirtIO input, same slot range | `kernel/virtio_graphics.c`, `kernel/desktop_apps.c` | Posted event buffers return key, button and pointer data. Poll/IRQ processing dispatches events to the focused desktop component. | `tests/graphics_qmp.py`, GUI QMP suite |

The eight VirtIO base addresses are 0x1000 apart. The drivers derive IRQ numbers 1-8 from slot position. Device type is discovered, so avoid a fixed mapping from one base to the GPU. The serial run below samples devices without a graphical desktop.

```text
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
```

The two UART readings are sequential. More input can arrive while issuing the next command. These counters do not imply a one-to-one byte/IRQ ratio.

## Follow one keystroke and its reply

1. In serial mode QEMU delivers a host key as UART receive data. The UART asserts an external interrupt through PLIC. `handle_ext_irq` claims the source, the UART handler transfers bytes into the ring, and the PLIC claim is completed.
2. `shell_read_line` polls `desktop_shell_poll` then calls `lib/io.s::getc`. SYSFN_GET_CHAR reaches `src/sysfn.s::sysfn_getc`, which looks up CFG_STD_IN and calls `uart_getc`. With no byte available the primary editor sleeps for one scheduler tick.
3. The editor interprets escape sequences, editing keys and line endings. On Enter, `shell_command_loop` calls `exec_cmd`. `split_cmd` separates the arguments and `parse_cmd` compares names before trying `file_find`. The chosen path invokes a built-in, `phase6_shell_cmd` or `run_prog`.
4. `lib/io.s::printc` and `prints` obtain INFO_OUTPUT_DEV. Bit 1 selects serial service calls SYSFN_PRINT_CHAR or SYSFN_PRINT_STR. `sysfn_putc` or `sysfn_puts` resolves CFG_STD_OUT, then the HAL and NS16550A transmit bytes to QEMU and the host terminal.
5. Bit 0 instead enables character framebuffer output, including `scr_print` for strings. In the text-screen configuration `video_repaint` refreshes terminal cells on timer interrupts. A graphical terminal receives VirtIO events and captures foreground command output through the [desktop bridge](GUI_AND_APPLICATIONS.md).

## Block I/O under a lock

`phase5_init` probes the block device. `transfer` checks sector, buffer and write permissions. A single lock covers the staging buffer and three chained descriptors for header, 512-byte data and status. The driver publishes the available index with fences, writes the queue notification and polls the used index with a timeout. It acknowledges pending device status in `virtio_block_irq` and checks completion ID and status. PLIC routing exists alongside synchronous polling. This implementation has one outstanding transaction.

## RV32A evidence

* `atomic_fetch_add` uses amoadd.w.aqrl and returns the previous word. The read, addition and write form a single atomic update.
* `atomic_compare_exchange` uses lr.w.aq to read and reserve. A mismatched expected value exits unchanged. sc.w.rl succeeds with status zero. A lost reservation triggers retry. `tests/test_hardware.c` checks matching and mismatching cases.
* `atomic_lock_irqsave` clears the local MIE bit and retains its previous state. amoswap.w.aq spins until it sees zero. Acquire orders later accesses after acquisition. Release orders earlier accesses before unlock. `atomic_unlock_irqrestore` fences, swaps zero with .rl and restores the saved MIE bit. This prevents local re-entry while a lock holder owns shared queue state. It does not establish multicore scalability.

`hw atomic` in `kernel/hardware.c` starts two workers that coordinate after reading the shared ordinary value. Both can store the same incremented value. Each also does one atomic increment. An additional serial session on another image copy returned

```text
hw atomic
HARDWARE
unprotected=1 atomic=2
```

This intentionally staged lost update is deterministic evidence of the difference between operations. It is not a throughput benchmark.
