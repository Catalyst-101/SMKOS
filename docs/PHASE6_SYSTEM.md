# Phase 6: native system services and shell

SMKOS extends [ddrcode/riscv-os](https://github.com/ddrcode/riscv-os).
The inherited TAR loader, library, and command shell remain part of that
upstream base. The private service range, message queues, small writable
filesystem, fixed-slot ELF loader, and editor described here are SMKOS work.

## Guest design

The primary profile executes User Mode `ecall` with service ID in `a5`, up to
three arguments in `a0`-`a2`, a result in `a0`, and an error in `a5`.
`src/irq.s` saves the User Mode register frame, dispatches IDs 110-130 to
`kernel/phase6.c`, and returns through the existing trap path. Successful
calls return error 0; invalid requests return 4; full queues, absent files,
or unavailable storage return 6; unsupported calls return 3. Pointer checks
require the whole buffer to fit accessible guest RAM owned by the caller's
app or current task stack. Legacy pointer-based file and print calls also
receive a range check. The kernel never advances `mepc` on a fault to hide it.

Each task has one four-entry mailbox; each message holds up to 32 bytes and
records its sender. Nonblocking send/receive return 6 on a full/empty queue.
The C wrappers in `headers/phase6_user.h` provide blocking variants: a
receiver waits on a scheduler event and retries, while a sender sleeps one
tick before retrying. Task exit clears its mailbox, owned pages, and open
descriptors. Per-task descriptors 3-6 have independent seek offsets.

The read-only TAR archive uses the existing guest flash device. The new
`SFS1` filesystem stores a superblock in sector 0, a 16-entry directory in
sector 1, and one 512-byte sector for each file in sectors 2-17 on a separate
VirtIO block image. An unformatted image stays unmounted. `format YES`
explicitly initializes the image and erases its previous contents. Mounting
and file data survive a QEMU restart. There are no directories, journal,
transactions, or multi-sector files. Open writable files belong to the
creating task, while the shell can manage any disk file.

`spawn NAME.elf` validates ELF32 little-endian RISC-V headers, load segments,
entry and slot bounds, then copies at most two executable images into fixed
guest RAM slots. It uses `fence.i` before launch. Each spawned task gets a
separate 4 KiB stack and its own kernel task ID; the kernel preserves its own
`gp` on trap entry. These are fixed-address executables, not relocatable
processes. Guest RAM outside the existing PMP protected ranges remains
shared. The inherited `run` command still starts a foreground TAR app.

## Manual QEMU session

Build the app archive with `make -C apps disc`, then boot with a disposable
block image, for example:

```sh
truncate -s 1M build/rv32ima/my-disk.img
make run OUTPUT_DEV=2 TOOL=riscv64-unknown-elf \
  CC=riscv64-unknown-elf-gcc DRIVE=apps/disc.tar \
  BLOCK_IMAGE=build/rv32ima/my-disk.img
```

Run these in the SMKOS prompt:

```text
help
ls
ipc-demo
format YES
write note hello-phase-six
cat note
spawn spawn-a.elf
spawn spawn-b.elf
ps
sleep 110
ps
syscalls
csr
pmp
run hello-c
shutdown
```

Use the same image on the next boot to check `cat note`. `rm note` removes
it. The `history` command lists recent lines; Up/Down recalls them, Left/
Right moves the cursor, Backspace edits, and Tab completes commands. Other
commands include `tasks`, `top`, `cpuinfo`, `memmap`, `meminfo`, `heapinfo`,
`stackinfo`, `interrupts`, `devices`, `diskinfo`, `df`, `touch`, `cp`, `mv`,
`kill ID`, `priority ID VALUE`, `scheduler`, `uart`, `virtio`, `timer`,
`regs`, `decode WORD`, `disasm WORD`, `benchmark`, `theme on`, `settings`,
`archlab [arrival:burst,...]`, `reboot`, and the inherited `sched`, `mem`,
and `hw` commands. The desktop starts automatically with a VirtIO GPU in
Phase 8; `gui` reports its status. `mkdir` remains unsupported. `disasm` currently
reports instruction fields rather than a complete mnemonic disassembly.

## Verification

The primary QEMU suite passed 19 suites and 333 assertions; legacy passed
9 suites and 140 assertions. Dedicated spawn, filesystem, and persistence
tests passed 18, 26, and 12 assertions respectively. The persistence test
booted QEMU again against the same dedicated 1 MiB image. `readelf -h -A`
confirmed ELF32 and the intended RV32IMA/Zicsr/Zifencei attributes. See
[implementation status](IMPLEMENTATION_STATUS.md) for commands and further
observations. These tests exercise QEMU architectural behavior, not a
cycle-accurate processor model.
