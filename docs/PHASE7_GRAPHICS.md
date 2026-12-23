# Phase 7: guest graphics and input

SMKOS is based on [ddrcode/riscv-os](https://github.com/ddrcode/riscv-os).
The upstream serial and character-screen code remains available. The native
VirtIO GPU, input queues, pixel renderer, and Phase 7 shell integration here
are original SMKOS work. No host program draws the guest's desktop pixels.

## Hardware path

On the primary RV32IMA QEMU `virt` profile, `phase7_init` probes the modern
VirtIO MMIO slots for GPU device ID 16 and input device ID 18. The driver
negotiates `VIRTIO_F_VERSION_1`, builds split queues in guest RAM, and uses
memory fences around descriptor publication and completion. The GPU control
queue sends `GET_DISPLAY_INFO`, `RESOURCE_CREATE_2D`,
`RESOURCE_ATTACH_BACKING`, and `SET_SCANOUT`. Each request sets a fence ID;
the response type, fence ID, used descriptor, and completion are checked
before reusing the request buffers. A timed-out queue is disabled so late
DMA cannot overwrite a recycled request. `TRANSFER_TO_HOST_2D` and
`RESOURCE_FLUSH` present dirty rectangles. The shared PLIC dispatch handles
block, GPU, keyboard, and tablet interrupts on the same kernel.

The guest's 640x480 back buffer is at physical `0x82200000`; its DMA front
buffer is at `0x82000000`. Both are 32-bit B8G8R8X8 pixels, with four bytes
per pixel and stride 2560 bytes. They occupy separate unused guest RAM
ranges on this fixed 64 MiB QEMU board. The renderer clips pixels and
rectangles, performs integer-only lines, circles, triangles, rounded
rectangles, bitmap alpha blending, and text using an original embedded 5x7
ASCII font. It tracks a dirty rectangle, copies the affected pixels to the
DMA buffer, then presents them. The serial terminal keeps its existing text
behavior and is usable when no GPU is attached.

Each input device has a replenished VirtIO event queue. The guest records
raw key press/release events, Shift/Ctrl/Alt/Caps modifier state, basic US
ASCII text, absolute tablet coordinates, relative mouse movement, buttons,
and wheel input in a bounded 128-event ring, with a dropped-event counter in
`P7_INFO`. `gui watch` consumes these
events and moves a software cursor; pressing Esc returns to the serial
prompt. It also returns after 2000 scheduler ticks. There is no host-side
input simulation in the guest path.

## Run it manually

From a WSL shell with QEMU, RISC-V tools, and a working WSLg display:

```sh
make -C apps disc TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
make run-gui OUTPUT_DEV=2 DRIVE=apps/disc.tar \
  TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
```

With Phase 8 installed, the desktop opens automatically in the QEMU window.
The serial `gui` command reports its status. Focus the QEMU window to use
the mouse and keyboard; enter `shutdown` at the serial prompt to exit.
The earlier Phase 7 `gui`/`gui watch` diagnostic remains available in a
custom kernel that does not start the Phase 8 desktop task.

The terminal-only launch is:

```sh
make run-cli DRIVE=apps/disc.tar TOOL=riscv64-unknown-elf \
  CC=riscv64-unknown-elf-gcc
```

`gui` reports that no GPU is present there while the same kernel continues
running its serial shell. `BLOCK_IMAGE=path/to/disposable.img` can be added
to `run-gui` if Phase 6 writable storage is needed. Do not point it at a
valued disk when using the shell's `format YES` command.

## Verification and limits

`make test` passed 20 suites and 345 assertions; legacy passed 9 suites and
140 assertions. `TESTS=graphics_gpu GRAPHICS_DEVICES=1` passed 13 assertions.
`tests/graphics_qmp.py` drove a guest test through QEMU QMP: it captured a
640x480 screenshot and checked background, bar, line, and text pixels, then
sent key press/release, Shift, tablet motion, mouse button, and wheel input.
The guest passed 11 assertions. Graphics and block devices were attached
together while the block, filesystem, and persistence tests passed. See
[implementation status](IMPLEMENTATION_STATUS.md) for exact commands.

The current graphics mode has one fixed scanout and resolution, no hotplug
or resize handling, no Unicode glyphs in the pixel font, and no desktop
window manager. The fixed framebuffers are in shared RAM because full
process isolation is not yet implemented. This is a functional QEMU 2D
device path, not a cycle-accurate GPU model.
