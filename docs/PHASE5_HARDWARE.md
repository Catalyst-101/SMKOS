# Phase 5: native hardware and device services

SMKOS Phase 5 code runs on the RISC-V guest. The QEMU `virt` board is a
functional device platform, not a cycle-accurate processor model. Upstream
NS16550A, PLIC, Goldfish RTC, CLINT timer, and buffer code is retained and
extended; the RV32A primitives, VirtIO block transport, and `hw` command are
original SMKOS work. The upstream license and notices remain in place.

## Guest paths and synchronization

- `src/drivers/uart_ns16550a.s` drains receiver-ready and FIFO-timeout
  interrupts into a 256-byte ring. `lib/buffer.s` handles wrapped occupancy
  correctly. The existing UART output polls THR, and the existing `getc`
  supports both direct polling and buffered, nonblocking reads. The shell
  blocks with the existing idle service while waiting for an input IRQ.
  `uart_dropped` counts bytes discarded when the ring fills.
- `src/drivers/plic.s` sets priorities, enables sources, sets the threshold,
  claims and completes interrupts for QEMU hart 0 Machine context. Source
  IDs are bounded before vector indexing. `external_irq_sources` counts
  deliveries by source; `hw stats` exposes UART and block counts.
- CLINT `mtime` drives scheduler ticks at build-time `TICK_MS` (default 16).
  `hw stats` reports ticks and tick-derived uptime. The Goldfish RTC supplies
  wall-clock seconds separately. Existing scheduler sleep and syscall sleep
  remain the timed wait APIs. Tick uptime is approximate; ticks do not measure
  instruction cycles or real-time execution of a host workload.
- `arch/riscv/atomic.s` exports `amoadd.w.aqrl`, LR/SC compare-exchange,
  and an M-mode-only spinlock. Lock acquisition clears and saves `mstatus.MIE`
  before spinning; unlock releases the word then restores only the saved MIE
  bit. The block queue uses this lock. `hw atomic` starts two actual guest
  workers with a controlled read barrier; the unprotected increment loses an
  update (1), while the AMO result is 2.
- `kernel/hardware.c` probes the eight VirtIO MMIO slots at `0x10001000` through
  `0x10008000`, negotiates `VIRTIO_F_VERSION_1`, and configures a split queue
  with 8 descriptors. Read/write requests use a 16-byte header, 512-byte
  staging buffer, and status descriptor. The queue and transport state live in
  PMP-protected kernel memory. Fences order descriptor writes, available index
  publication, notification, and used-ring/status reads. A bounded poll waits
  for one outstanding request while the ECALL holds Machine Mode with local
  interrupts masked. Pending VirtIO interrupts are acknowledged immediately
  after a completion; the PLIC path also acknowledges late interrupts. On a
  timeout the queue is reset and further transfers are rejected. Sector bounds,
  User Mode buffer ranges, and device status are checked. Error code 0 means
  success, 1 no device or out-of-range sector, 2 device/timeout error, and 4
  invalid user buffer.

The command `hw stats` shows clocks, IRQ counts, and block capacity. `hw
atomic` runs the race demonstration. `hw test` performs two reads of **sector 0**
of the attached block image and compares all 512 bytes. Use a dedicated,
disposable raw image; never point `BLOCK_IMAGE` at the app archive or a host
disk containing data you need.

## Manual QEMU run (WSL Linux)

From the Linux-native project copy:

```sh
python3 -c "with open('phase5-disposable.img','xb') as f: f.truncate(1048576)"
make run OUTPUT_DEV=2 BLOCK_IMAGE=phase5-disposable.img \
  TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
```

At the `>` prompt, enter `hw stats`, `hw atomic`, `hw test`, then `hw stats`.
Without `BLOCK_IMAGE`, `virtio_block=0` and `hw test` reports unsupported.
The Makefile selects QEMU modern VirtIO MMIO mode when `BLOCK_IMAGE` is set.
The raw image is a host-side test fixture; all block I/O logic executes in
guest RISC-V code. The existing pflash `DRIVE` used for the app archive is a
separate device.

## Verification and limits

On 2026-12-01, the primary `make test` completed 18 suites and 299 assertions;
the legacy suite completed 9 suites and 140 assertions. `test_phase5` covers
AMO and LR/SC results, clock reporting, absent-device behavior, and invalid
user pointers. The buffer suite exercises wrapped full-ring behavior.
With the 1 MiB disposable image, `make test TESTS=hardware_block
BLOCK_IMAGE=phase5-disposable.img TEST_TIMEOUT=12
TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc` passed 13 more assertions,
including sector bounds, full-sector readback, and interrupt acknowledgment.
`readelf` showed ELF32 RISC-V, 16-byte stack alignment and the RV32IMA ISA;
`objdump` showed AMO, LR/SC, fences, and CSR operations. The QEMU shell run
reported `unprotected=1 atomic=2`, `block test PASS`, and one read, one write,
two block IRQs, zero block errors on a disposable 1 MiB image. A QEMU timeout
ended this interactive run after the commands; it is not a test failure.

The driver supports one modern VirtIO block device, one outstanding 512-byte
request, and a single hart. It does not provide a filesystem, arbitrary
multi-sector I/O, asynchronous task completion, or multi-hart queue ownership.
The bounded poll is an iteration limit rather than a precise time deadline.
This phase does not add a GPU or desktop.
